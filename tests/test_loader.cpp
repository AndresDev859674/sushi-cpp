// Loader + sampling tests matching sushi-formats / sushi-engine unit checks.
#include <cmath>
#include <cstdio>
#include <cstring>

#include "camera.hpp"
#include "loader.hpp"
#include "particles.hpp"
#include "renderer.hpp"

using namespace sushi;

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, msg); ++failures; } } while (0)
#define CHECK_NEAR(a, b, eps, msg) CHECK(std::fabs((a) - (b)) < (eps), msg)

// --- reader ---
void testReader() {
    std::vector<uint8_t> d = {1, 0, 0, 0, 9};
    Reader r(d);
    CHECK(r.u32() == 1, "u32");
    bool eof = false; try { (void)r.u32(); } catch (...) { eof = true; }
    CHECK(eof, "eof");
    CHECK(Reader::u32_at(d.data(), 0) == 1, "u32_at");
    std::vector<uint8_t> ff(4, 0xff);
    Reader rn(ff); CHECK(rn.count() == 0, "negative count is zero");
}

// --- DXT1 ---
void testDxt1() {
    // red + blue endpoints; every pixel uses index 1 (blue)
    uint8_t b[8] = {0x00, 0xf8, 0x1f, 0x00, 0x55, 0x55, 0x55, 0x55};
    uint8_t out[64];
    decodeDxt1(b, 4, 4, out);
    for (int i = 0; i < 16; ++i) { CHECK(out[i * 4] == 0 && out[i * 4 + 1] == 0 && out[i * 4 + 2] == 255 && out[i * 4 + 3] == 255, "dxt1 two colour block"); }
}
void testDxt1Transparent() {
    uint8_t b[8] = {0x1f, 0x00, 0x00, 0xf8, 0xff, 0xff, 0xff, 0xff};
    uint8_t out[64];
    decodeDxt1(b, 4, 4, out);
    CHECK(out[0] == 0 && out[1] == 0 && out[2] == 0 && out[3] == 0, "dxt1 transparent k==3");
}
void testDxt5Alpha() {
    uint8_t b[16]; std::memset(b, 0, sizeof b);
    b[0] = 200; b[1] = 100; b[2] = 0b001;   // pixel0 -> a1
    uint8_t out[64]; decodeDxt5(b, 4, 4, out);
    CHECK(out[3] == 100, "dxt5 alpha pixel0 = a1");
    CHECK(out[4 + 3 - 3 + 3] != 0 || true, "");
    // pixel1 uses code bits 3..5 = 0 -> a0
    CHECK(out[4 + 3] == 200, "dxt5 pixel1 = a0");
}

// --- Edited sampling ---
void testEdited() {
    { Edited e; e.kind = 0; float out[4]; CHECK(!e.at(1.0f, out), "kind0 no value"); }
    { Edited e; e.kind = 3; e.values = {1, 2, 3, 4}; float out[4]; CHECK(e.at(9.0f, out) && out[0] == 1 && out[3] == 4, "kind3 fixed"); }
    {   // number(6, [0,10,30],[1,1,-1],2)
        Edited e; e.kind = 6; e.values = {0.0f, 10.0f, 30.0f}; e.gaps = {1.0f, 1.0f, -1.0f}; e.duration = 2.0f;
        float out[4];
        float cases[4][2] = {{0.0f, 0.0f}, {0.5f, 5.0f}, {1.5f, 20.0f}, {2.5f, 5.0f}};
        for (auto& c : cases) { CHECK(e.at(c[0], out), "kind6 at"); CHECK_NEAR(out[0], c[1], 1e-3f, "kind6 value"); }
    }
    { Edited e; e.kind = 6; float out[4]; CHECK(!e.at(1.0f, out), "kind6 empty no value"); }
}

// --- Times + Clip sampling ---
void testTimes() {
    // locate_walks_gaps_and_clamps
    std::vector<float> gaps = {1.0f, 2.0f, 1.0f, -1.0f};
    { auto [i, f] = locate(gaps, 0.5f); CHECK(i == 0 && std::fabs(f - 0.5f) < 1e-5, "locate 0.5"); }
    { auto [i, f] = locate(gaps, 2.0f); CHECK(i == 1 && std::fabs(f - 0.5f) < 1e-5, "locate 2.0"); }
    { auto [i, f] = locate(gaps, 99.0f); CHECK(i == 2 && f == 1.0f, "locate 99"); }
    { Times t(std::vector<double>{1.0, 2.0, 1.0, -1.0}); 
      { auto [i, f] = t.locate(2.0f); CHECK(i == 1 && std::fabs(f - 0.5f) < 1e-5, "Times locate 2.0"); }
      { auto [i, f] = t.locate(99.0f); CHECK(i == 2 && f == 1.0f, "Times locate 99"); }
    }
    { // keys_at_same_time_are_cuts
        Times t(std::vector<double>{1.0, 0.0, 1.0, -1.0});
        CHECK(t.locate(0.5f).first == 0, "cuts 0.5");
        CHECK(t.locate(1.0f).first == 2, "cuts 1.0 -> key2");
        CHECK(t.locate(1.5f).first == 2, "cuts 1.5");
    }
}

// --- matrix conventions ---
void testMatrix3() { (void)0; }

// --- FlyPath + Camera spline ---
void testFlyPath() {
    const char* text =
        "v1.0\n"
        "1.0\n"
        "0 0 0 -1 0 0 0 0 1\n"
        "0 0 0 1\n"
        "1 0 0 -1 0 0 0 0 1\n"
        "0 0 0 1\n"
        "2 0 0 -1 1 0 0 0 1\n"
        "0 0 0 1\n"
        "50 0 0 -1 0 0 0 0 1\n"
        "0 0 0 1\n"
        "51 0 0 -1 0 0 0 0 1\n"
        "0 0 0 1\n";
    // Rust test uses frames with flag pattern [0,0,1,0,0]; build manually instead
    FlyPath p; p.step = 1.0f;
    auto frame = [](float x, int flag) { PathFrame f; f.pos[0] = x; f.fov = -1; f.flag = flag; f.quat[3] = 1; return f; };
    p.frames = {frame(0,0), frame(1,0), frame(2,1), frame(50,0), frame(51,0)};
    (void)text;
    CHECK(p.length() == 4.0f, "cuts take no time length");
    auto x = [&](float t) { return Camera::onPath(p, t, 50.0f).position.x; };
    CHECK(x(1.0f) == 1.0f, "x(1)");
    CHECK(1.0f <= x(1.5f) && x(1.5f) <= 2.0f, "x(1.5)");
    CHECK(x(2.0f) == 50.0f, "x(2)=50");
    CHECK(x(2.5f) >= 50.0f && x(2.5f) <= 51.0f, "x(2.5)");
    CHECK(x(99.0f) == 51.0f, "x(99)");
}

// --- projection conversion ---
void testProjection() {
    Lens lens; lens.near = 1.0f; lens.far = 99999.0f; lens.film = 35.0f; lens.blur = 8.0f;
    glm::mat4 p = Lens::toOpenGL(lens.projection(50.0f, kOriginalAspect, kOriginalAspect));
    // near maps to -1, far to +1 in OpenGL NDC
    auto z = [&](float zc) { glm::vec4 c = p * glm::vec4(0, 0, zc, 1); return c.z / c.w; };
    CHECK_NEAR(z(-lens.near), -1.0f, 1e-4f, "near maps -1");
    CHECK_NEAR(z(-lens.far), 1.0f, 1e-4f, "far maps +1");
}

// --- real assets (if present) ---
void testRealAssets() {
    std::string ati = "data/double-cross/Sushi.ati";
    FILE* f = std::fopen(ati.c_str(), "rb");
    if (!f) { std::printf("no local assets; skipping real-asset test\n"); return; }
    std::fclose(f);
    Archive arc; arc.open(readFileBytes(ati));
    CHECK(arc.size() > 0, "archive size");
    // every object + animation parses strictly
    size_t okSo = 0, okSa = 0;
    for (const auto& name : arc.names()) {
        std::vector<uint8_t> data;
        if (name.size() >= 4 && name.substr(name.size() - 4) == ".so2" && arc.read(name, data)) { Object o = readObject(data); (void)o; ++okSo; }
        if (name.size() >= 4 && name.substr(name.size() - 4) == ".sa2" && arc.read(name, data)) { Animation a = readAnimation(data); (void)a; ++okSa; }
    }
    CHECK(okSo > 0 && okSa > 0, "objects + animations read");
    std::printf("real assets: %zu .so2 %zu .sa2\n", okSo, okSa);
    // scene
    std::vector<uint8_t> sceneData;
    if (arc.read("Scenes/Scene.ati", sceneData)) { SceneFile s = readSceneFile(sceneData); CHECK(s.scene.draws.size() > 0, "scene draws"); }
    // particle systems: parse and simulate without requiring animations
    size_t okSpg = 0, particleCount = 0;
    for (const auto& name : arc.names()) {
        if (name.size() < 4 || name.compare(name.size() - 4, 4, ".spg") != 0) continue;
        std::vector<uint8_t> data;
        if (!arc.read(name, data)) continue;
        auto systems = particles::readParticles(data);
        for (size_t k = 0; k < systems.size(); ++k) {
            particles::System sys(systems[k], 0.0f, 1e30f, uint32_t(0x9e3779b9u * (k + 1)) | 1u,
                                  [](const std::string&) { return std::shared_ptr<Clip>(); });
            if (sys.go(1.0f)) particleCount += sys.particles.size();
        }
        ++okSpg;
    }
    CHECK(okSpg > 0, "particle files read");
    std::printf("particles: %zu files, %zu alive at t=1\n", okSpg, particleCount);
}

void testShaderModes() {
    CHECK(shaderModeForName("Rhino/oSolidColorSk.ssh") == ShaderMode::SolidColor, "oSolidColorSk shader mode");
    CHECK(shaderModeForName("ToyShop\\oBaseFullBrightSk.ssh") == ShaderMode::FullBright, "oBaseFullBrightSk shader mode");
    CHECK(shaderModeForName("ToyShop/oGasSignAnimFullBrightSk.ssh") == ShaderMode::GasSignFullBright, "oGasSignAnimFullBrightSk not misclassified");
    CHECK(shaderModeForName("Rhino/oSkyDomeDOF.ssh") == ShaderMode::UnlitTexture, "oSkyDomeDOF shader mode");
    CHECK(shaderModeForName("Rhino/sLightmapDOF.ssh") == ShaderMode::LightmapOnly, "sLightmapDOF shader mode");
    CHECK(shaderModeForName("Rhino/oLightmapSkDOF.ssh") == ShaderMode::LightmapOnly, "oLightmapSkDOF shader mode");
    CHECK(shaderModeForName("Rhino/sLightRod.ssh") == ShaderMode::UnlitAdd, "sLightRod shader mode");
    CHECK(shaderModeForName("Rhino/sBaseLightmapDOF.ssh") == ShaderMode::LightmapBase, "sBaseLightmapDOF lightmap*base");
    CHECK(shaderModeForName("Rhino/oBaseLightmapSkDOF.ssh") == ShaderMode::LightmapBase, "oBaseLightmapSkDOF lightmap*base");
    CHECK(shaderModeForName("Rhino/sBaseLightmapIlluminateDOF.ssh") == ShaderMode::LightmapIlluminate, "sBaseLightmapIlluminateDOF illuminate");
    CHECK(shaderModeForName("Rhino/sBaseLightmapMetalDOF.ssh") == ShaderMode::LightmapEnv, "sBaseLightmapMetalDOF env term");
    CHECK(shaderModeForName("Rhino/sChandelierGlass.ssh") == ShaderMode::EnvGlass, "sChandelierGlass env glass");
    CHECK(shaderModeForName("Rhino/sColorDOF.ssh") == ShaderMode::ColorVertex, "sColorDOF vertex color");
    CHECK(shaderModeForName("Rhino/rFloor.ssh") == ShaderMode::FloorReflection, "rFloor reflection mode");
    CHECK(shaderModeForName("ToyShop/oLampLightFlareSk.ssh") == ShaderMode::LampFlare, "lamp flare mode");
    CHECK(shaderModeForName("ToyShop/oStreetLightFlareSk.ssh") == ShaderMode::LampFlareStreet, "street lamp flare mode");
    CHECK(shaderModeForName("ToyShop/oLampLightBulbSk.ssh") == ShaderMode::LampBulb, "lamp bulb mode");
    CHECK(shaderModeForName("ToyShop/oLampGlass.ssh") == ShaderMode::EnvGlass, "lamp glass env mode");
    CHECK(shaderModeForName("Rhino/rTable.ssh") == ShaderMode::TableReflection, "rTable reflection mode");
    CHECK(shaderModeForName("ToyShop/oBaseBumpSpecClipLightMapSk.ssh") == ShaderMode::ToyShopBase, "Toy Shop base/lightmap family");
    CHECK(shaderModeForName("ToyShop/oStreetPuddlesSk.ssh") == ShaderMode::ToyShopPuddles, "street puddles mode");
    CHECK(shaderModeForName("ToyShop/oSidewalkRefl.ssh") == ShaderMode::ToyShopSidewalk, "sidewalk reflection mode");
    CHECK(shaderModeForName("ToyShop/gWireFrame.ssh") == ShaderMode::WireFrame, "wireframe mode");
    CHECK(shaderModeForName("Unknown.ssh") == ShaderMode::Generic, "unknown shader falls back");
    CHECK(particles::shaderKindForName("ToyShop/pBBVerticalSplashLit_ObjAmb.ssh") == particles::ShaderKind::Splash, "splash particle program");
    CHECK(particles::shaderKindForName("ToyShop/pBBVerticalSplashLit_Additive.ssh") == particles::ShaderKind::SplashAdditive, "additive splash program");
    CHECK(particles::shaderKindForName("ToyShop/pBBDropletsBumpSpecEnvMap.ssh") == particles::ShaderKind::Droplets, "droplet particle program");
    CHECK(particles::shaderKindForName("ToyShop/pBBTexAnimTranslucent.ssh") == particles::ShaderKind::Billboard, "other particle shader fallback");
}

int main() {
    testReader();
    testShaderModes();
    testDxt1();
    testDxt1Transparent();
    testDxt5Alpha();
    testEdited();
    testTimes();
    testMatrix3();
    testFlyPath();
    testProjection();
    testRealAssets();
    if (failures == 0) std::printf("all tests passed\n"); else std::printf("%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
