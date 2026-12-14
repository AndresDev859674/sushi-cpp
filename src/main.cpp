// sushi-cpp: universal ATI Sushi 2.0 player, C++17 + SDL2 + OpenGL 2.1 (GLSL 120).
//
//   sushi-cpp [demo-folder|Sushi.ati] [options]
//
//   --cube            floating rotating cube test mode through the Sushi pipeline
//   --fly             optional free-fly camera (WASD + mouse; F toggles in-window)
//   --mute            no audio
//   --no-shadows      disable shadow pass
//   --no-post         disable post-processing FBO
//   --chapter N       start at chapter N (1-based)
//   --start SECONDS   start at time within chapter
//   --smoke SECONDS   render hidden/fast test run for N seconds, then quit
//   --screenshot FILE render one frame to a PPM image, then quit
//   --width N / --height N
//   --help
//
// Demo selection: name of a Sushi demo folder ("double-cross", "pipedream",
// "toy-shop", ...), a folder containing Sushi.ati, a folder containing
// data/Sushi.ati, or a path to Sushi.ati itself. Default: "double-cross".
// Environment: SUSHI_ATI (path to Sushi.ati), SUSHI_ROOT (repository root),
//              SUSHI_SOUNDTRACK (music file name).

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <filesystem>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "audio.hpp"
#ifdef SUSHI_LOADING_SCREEN
#include "loading.hpp"
#endif
#include "cube.hpp"
#include "loader.hpp"
#include "renderer.hpp"
#include "show.hpp"

namespace fs = std::filesystem;

namespace {

std::string getenvStr(const char* name) { const char* v = std::getenv(name); return v ? v : ""; }

std::string lower(std::string s) { for (char& c : s) c = char(std::tolower(uint8_t(c))); return s; }

bool endsWith(const std::string& s, const std::string& suffix) {
    std::string l = lower(s), x = lower(suffix);
    return l.size() >= x.size() && l.compare(l.size() - x.size(), x.size(), x) == 0;
}

// ---------- asset resolution ----------

struct AssetLocation { std::string atiPath; std::string dataDir; bool found = false; };

bool fileExists(const fs::path& p) { std::error_code ec; return fs::exists(p, ec); }

AssetLocation checkAti(const fs::path& ati) {
    AssetLocation r;
    if (fileExists(ati)) { r.atiPath = ati.string(); r.dataDir = ati.parent_path().string(); r.found = true; }
    return r;
}

AssetLocation checkDir(const fs::path& d) {
    AssetLocation r;
    // exact Sushi.ati
    if (AssetLocation a = checkAti(d / "Sushi.ati"); a.found) return a;
    if (AssetLocation a = checkAti(d / "data" / "Sushi.ati"); a.found) return a;
    // case-insensitive scan
    std::error_code ec;
    if (fs::is_directory(d, ec)) {
        for (const auto& e : fs::directory_iterator(d, ec)) {
            if (e.is_regular_file(ec) && lower(e.path().filename().string()) == "sushi.ati") return checkAti(e.path());
        }
    }
    return r;
}

std::vector<fs::path> roots() {
    std::vector<fs::path> out;
    std::string envRoot = getenvStr("SUSHI_ROOT");
    if (!envRoot.empty()) out.push_back(envRoot);
    fs::path cwd = fs::current_path();
    out.push_back(cwd);
    out.push_back(cwd / "sushi-cpp");
    out.push_back(cwd.parent_path());
    // executable directory
    if (char* base = SDL_GetBasePath()) { out.push_back(base); out.push_back(fs::path(base).parent_path()); SDL_free(base); }
    // repository root derived from source location
#ifdef SUSHI_SOURCE_DIR
    out.push_back(SUSHI_SOURCE_DIR);
    out.push_back(fs::path(SUSHI_SOURCE_DIR).parent_path());
#endif
    return out;
}

std::string findSushiAti(const std::string& whichIn) {
    std::string which = whichIn.empty() ? "double-cross" : whichIn;

    // env override
    std::string env = getenvStr("SUSHI_ATI");
    if (!env.empty()) { if (AssetLocation a = checkAti(env); a.found) return a.atiPath; }

    // explicit .ati file
    if (endsWith(which, ".ati")) { if (AssetLocation a = checkAti(which); a.found) return a.atiPath; }
    // directory paths
    if (which.find('/') != std::string::npos || which.find('\\') != std::string::npos || which == "." || which == "..") {
        if (AssetLocation a = checkDir(which); a.found) return a.atiPath;
        if (AssetLocation a = checkDir(which + "/"); a.found) return a.atiPath;
    }
    // named demo
    std::string name = which;
    // strip trailing slashes
    while (!name.empty() && (name.back() == '/' || name.back() == '\\')) name.pop_back();
    // aliases
    std::vector<std::string> aliases = {name};
    if (name == "pipe-dream") aliases.push_back("pipedream");
    if (name == "pipedream") aliases.push_back("pipe-dream");
    if (name == "double-cross") aliases.push_back("doublecross");
    if (name == "toy-shop") aliases.push_back("toyshop");

    for (const auto& root : roots()) {
        for (const auto& alias : aliases) {
            if (AssetLocation a = checkDir(root / alias); a.found) return a.atiPath;
            if (AssetLocation a = checkDir(root / "demos" / alias); a.found) return a.atiPath;
            if (AssetLocation a = checkDir(root / "sushi-cpp" / "data" / alias); a.found) return a.atiPath;
            if (AssetLocation a = checkDir(root / "data" / alias); a.found) return a.atiPath;
            if (AssetLocation a = checkDir(root / alias / "data"); a.found) return a.atiPath;
        }
    }
    return "";
}

std::string dataDirOf(const std::string& atiPath) { return fs::path(atiPath).parent_path().string(); }

// ---------- camera helpers ----------

sushi::Camera makeLookAt(const glm::vec3& pos, const glm::vec3& target, const glm::vec3& upHint = glm::vec3(0, 1, 0)) {
    sushi::Camera cam;
    cam.position = pos;
    glm::vec3 f = target - pos;
    if (glm::length(f) < 1e-4f) f = glm::vec3(0, 0, -1);
    f = glm::normalize(f);
    glm::vec3 z = -f;   // camera +Z points backwards
    glm::vec3 x = glm::normalize(glm::cross(upHint, z));
    if (glm::length(x) < 1e-4f) x = glm::vec3(1, 0, 0);
    glm::vec3 y = glm::cross(z, x);
    glm::mat3 m;
    m[0] = x; m[1] = y; m[2] = z;   // columns
    cam.rotation = glm::normalize(glm::quat_cast(m));
    return cam;
}

// ---------- scene bounds ----------

void sceneBounds(sushi::Archive& arc, const std::string& sceneName, glm::vec3& center, float& radius) {
    // cheap scan of scene chunk float triples at Position offsets is complex;
    // sample raw floats for sane framing. Fall back to defaults.
    center = glm::vec3(0.0f);
    radius = 500.0f;
    std::vector<uint8_t> data;
    if (!arc.read("Scenes/" + sceneName + ".ati", data) || data.size() < 0x100) return;
    // just scan for plausible float triples in a window; rough heuristic
    size_t n = std::min<size_t>(data.size(), 1 << 20);
    std::vector<float> xs, ys, zs;
    for (size_t i = 0; i + 12 < n; i += 12) {
        float x, y, z;
        std::memcpy(&x, data.data() + i, 4);
        std::memcpy(&y, data.data() + i + 4, 4);
        std::memcpy(&z, data.data() + i + 8, 4);
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) continue;
        if (std::fabs(x) > 1e5f || std::fabs(y) > 1e5f || std::fabs(z) > 1e5f) continue;
        if (std::fabs(x) < 1e-4f && std::fabs(y) < 1e-4f && std::fabs(z) < 1e-4f) continue;
        xs.push_back(x); ys.push_back(y); zs.push_back(z);
        if (xs.size() > 20000) break;
    }
    if (xs.size() < 100) return;
    // percentile-ish trim
    auto trim = [](std::vector<float>& v) {
        std::sort(v.begin(), v.end());
        size_t k = v.size() / 50;
        return std::make_pair(v[k], v[v.size() - 1 - k]);
    };
    auto [x0, x1] = trim(xs); auto [y0, y1] = trim(ys); auto [z0, z1] = trim(zs);
    glm::vec3 lo(x0, y0, z0), hi(x1, y1, z1);
    center = (lo + hi) * 0.5f;
    radius = std::max(10.0f, glm::length(hi - lo) * 0.5f);
}

// ---------- screenshot ----------

bool writePpm(const std::string& path, int w, int h, const std::vector<uint8_t>& rgb) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    std::fprintf(f, "P6\n%d %d\n255\n", w, h);
    std::fwrite(rgb.data(), 1, rgb.size(), f);
    std::fclose(f);
    return true;
}

void screenshot(const std::string& path, int w, int h) {
    std::vector<uint8_t> rgb(size_t(w) * h * 3);
    std::vector<uint8_t> flip(size_t(w) * h * 3);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
    // flip vertical
    for (int y = 0; y < h; ++y) std::memcpy(flip.data() + size_t(y) * w * 3, rgb.data() + size_t(h - 1 - y) * w * 3, size_t(w) * 3);
    if (!endsWith(lower(path), ".ppm")) {
        // still write PPM bytes; extension user's choice
        writePpm(path, w, h, flip);
    } else writePpm(path, w, h, flip);
}

// ---------- main ----------

struct Options {
    std::string demo;
    bool cube = false;
    bool fly = false;
    bool mute = false;
    bool shadows = true;
    bool post = true;
    bool smoke = false;
    double smokeSeconds = 0.0;
    std::string screenshot;
    int chapter = 0;
    float start = 0.0f;
    int width = 1024;
    int height = 768;
    bool debug = false;
    bool dynamic = false;
    bool help = false;
};

Options parseOptions(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&](const std::string& name) -> std::string {
            if (i + 1 < argc) return argv[++i];
            throw sushi::Error(name + " needs a value");
        };
        if (a == "--cube") o.cube = true;
        else if (a == "--fly") o.fly = true;
        else if (a == "--mute") o.mute = true;
        else if (a == "--no-shadows") o.shadows = false;
        else if (a == "--no-post") o.post = false;
        else if (a == "--chapter") o.chapter = std::atoi(next("--chapter").c_str()) - 1;
        else if (a == "--start") o.start = std::atof(next("--start").c_str());
        else if (a == "--smoke") { o.smoke = true; o.smokeSeconds = std::atof(next("--smoke").c_str()); o.mute = true; }
        else if (a == "--screenshot") o.screenshot = next("--screenshot");
        else if (a == "--width") o.width = std::atoi(next("--width").c_str());
        else if (a == "--height") o.height = std::atoi(next("--height").c_str());
        else if (a == "--debug") o.debug = true;
        else if (a == "--dynamic") o.dynamic = true;
        else if (a == "--help" || a == "-h") o.help = true;
        else if (a == "--mute-sound") o.mute = true;
        else if (a.rfind("--", 0) == 0) { /* ignore unknown */ }
        else if (o.demo.empty()) o.demo = a;
    }
    if (o.chapter < 0) o.chapter = 0;
    if (o.width < 1) o.width = 1;
    if (o.height < 1) o.height = 1;
    return o;
}

void printHelp() {
    std::printf(
        "sushi-cpp - universal ATI Sushi 0.2.0 player (C++17 + SDL2 + OpenGL 2.1 / GLSL 120)\n"
        "\n"
        "usage: sushi-cpp [demo] [options]\n"
        "\n"
        "demo:   double-cross (default) | pipedream | toy-shop | ... | folder | Sushi.ati\n"
        "--cube      floating rotating cube test mode\n"
        "--fly       free-fly camera (WASD + mouse); F toggles in window\n"
        "--mute      disable audio\n"
        "--no-shadows / --no-post\n"
        "--chapter N   start at chapter N (1-based)\n"
        "--start S   start at time S within chapter\n"
        "--smoke S   run S seconds then quit\n"
        "--screenshot FILE   render frame to PPM\n"
        "--width N / --height N\n"
        "\n"
        "keys:   Space pause   Left/Right seek   Home restart   1..9 chapters   F fly\n"
        "        C cube toggle   M mute   L logo   Esc quit   (fly: WASD QE Space/Ctrl Shift mouse)\n"
        "        --debug enables: W wireframe   G transform/draw snapshot\n"
        "        --dynamic       experimental: load .ssh shader sources from archive for material state hints\n");
}

}  // namespace

int main(int argc, char** argv) {
    Options opt;
    try { opt = parseOptions(argc, argv); }
    catch (const std::exception& e) { std::fprintf(stderr, "%s\n", e.what()); return 2; }
    if (opt.help) { printHelp(); return 0; }

    bool hidden = opt.smoke || !opt.screenshot.empty();

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS | SDL_INIT_TIMER) != 0) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

    Uint32 windowFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE;
    if (hidden) windowFlags |= SDL_WINDOW_HIDDEN; else windowFlags |= SDL_WINDOW_SHOWN;

    SDL_Window* window = SDL_CreateWindow("sushi-cpp", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, opt.width, opt.height, windowFlags);
    if (!window) { std::fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError()); SDL_Quit(); return 1; }

    SDL_GLContext glCtx = SDL_GL_CreateContext(window);
    if (!glCtx) { std::fprintf(stderr, "SDL_GL_CreateContext: %s\n", SDL_GetError()); SDL_DestroyWindow(window); SDL_Quit(); return 1; }
    SDL_GL_MakeCurrent(window, glCtx);
    SDL_GL_SetSwapInterval(1);

    if (!sushi::gl::load(reinterpret_cast<sushi::gl::ProcLoader>(SDL_GL_GetProcAddress))) {
        std::fprintf(stderr, "OpenGL 2.1 extensions unavailable\n");
        return 1;
    }
    if (const char* ver = reinterpret_cast<const char*>(glGetString(GL_VERSION)))
        std::fprintf(stderr, "OpenGL: %s\n", ver);
    if (const char* rend = reinterpret_cast<const char*>(glGetString(GL_RENDERER)))
        std::fprintf(stderr, "Renderer: %s\n", rend);

    // ---- audio
    sushi::Audio audio;
    bool audioOn = !opt.mute;
    bool mixerOk = false;
    if (audioOn) { mixerOk = audio.init(); }
    audio.setMuted(!audioOn);

    // ---- engine
    sushi::SushiEngine engine;
    engine.shadows = opt.shadows;
    engine.dynamicShaders = opt.dynamic;
    engine.postProcess = opt.post;
    if (!engine.init(80)) { std::fprintf(stderr, "renderer init failed\n"); return 1; }

    int width = opt.width, height = opt.height;
    engine.setScreenSize(width, height);

    // ---- cube test mode
    if (opt.cube) {
        sushi::FloatingCube cube;
        if (!cube.init()) { std::fprintf(stderr, "cube init failed\n"); return 1; }
        engine.lens.near = 0.1f;   // cube test is a close-up inspection
        engine.lens.far = 1000.0f;

        sushi::Camera cam = makeLookAt(glm::vec3(0.0f, 0.0f, 3.2f), glm::vec3(0.0f, 0.0f, 0.0f));
        sushi::FreeFly fly; fly.reset(cam);
        bool flyMode = opt.fly;

        double startWall = double(SDL_GetTicks()) / 1000.0;
        double lastWall = startWall;
        bool run = true;
        bool shotTaken = false;
        while (run) {
            double wall = double(SDL_GetTicks()) / 1000.0;
            float time = float(wall - startWall);
            double dt = wall - lastWall; lastWall = wall;

            SDL_Event ev;
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_QUIT) run = false;
                else if (ev.type == SDL_KEYDOWN) {
                    SDL_Keycode k = ev.key.keysym.sym;
                    if (k == SDLK_ESCAPE || k == SDLK_q) run = false;
                    else if (k == SDLK_f) { flyMode = !flyMode; SDL_SetRelativeMouseMode(flyMode ? SDL_TRUE : SDL_FALSE); if (flyMode) fly.reset(cam); }
                    else if (k == SDLK_m) audio.setMuted(!audio.muted());
                } else if (ev.type == SDL_MOUSEMOTION && flyMode) fly.look(float(ev.motion.xrel), float(ev.motion.yrel));
                else if (ev.type == SDL_MOUSEWHEEL && flyMode) { /*speed*/ }
            }

            SDL_GetWindowSize(window, &width, &height); if (width < 1) width = 1; if (height < 1) height = 1;

            if (flyMode) {
                const uint8_t* keys = SDL_GetKeyboardState(nullptr);
                float fwd = (keys[SDL_SCANCODE_W] ? 1 : 0) - (keys[SDL_SCANCODE_S] ? 1 : 0);
                float rgt = (keys[SDL_SCANCODE_D] ? 1 : 0) - (keys[SDL_SCANCODE_A] ? 1 : 0);
                float up = (keys[SDL_SCANCODE_SPACE] ? 1 : 0) - ((keys[SDL_SCANCODE_LCTRL] || keys[SDL_SCANCODE_RCTRL]) ? 1 : 0);
                if (keys[SDL_SCANCODE_Q]) up -= 1;
                if (keys[SDL_SCANCODE_E]) up += 1;
                float speed = keys[SDL_SCANCODE_LSHIFT] ? 3.0f : 1.0f;
                fly.move(fwd, rgt, up, speed, float(dt));
                cam = fly.camera(cam);
            } else cam = makeLookAt(glm::vec3(0.0f, 0.0f, 3.2f), glm::vec3(0.0f, 0.0f, 0.0f));

            sushi::Camera renderCam = cam;

            // render
            cube.render(engine, renderCam, time, width, height, glm::vec3(0.0f, 0.0f, 0.0f));
            if (!opt.screenshot.empty() && !shotTaken) { screenshot(opt.screenshot, width, height); shotTaken = true; run = false; }
            SDL_GL_SwapWindow(window);
            if (opt.smoke && time >= opt.smokeSeconds) run = false;
            if (opt.smoke && opt.smokeSeconds == 0.0) run = false;
        }
        // cleanup
        cube.release();
        engine.shutdown();
        audio.shutdown();
        SDL_GL_DeleteContext(glCtx);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    }

    // ---- scene demo
    std::string which = opt.demo.empty() ? "double-cross" : opt.demo;
    std::string atiPath = findSushiAti(which);
    if (atiPath.empty()) {
        std::fprintf(stderr,
            "Sushi.ati not found for demo \"%s\".\n"
            "\n"
            "Provide a Sushi demo folder or Sushi.ati path, or place original files at:\n"
            "  sushi-cpp/data/double-cross/Sushi.ati\n"
            "  demos/double-cross/data/Sushi.ati\n"
            "or set SUSHI_ATI=/path/to/Sushi.ati\n"
            "\n"
            "Download originals (ATI Double Cross v1.4; files are ATI's, not redistributable):\n"
            "  the original ATI-Demo-DoubleCross-v1.4.exe installer contains Sushi.ati\n"
            "\n"
            "To verify the renderer without assets, run: sushi-cpp --cube\n", which.c_str());
        return 1;
    }
    std::string dataDir = dataDirOf(atiPath);
    std::fprintf(stderr, "Loading %s\n", atiPath.c_str());

#ifdef SUSHI_LOADING_SCREEN
    std::string loadingTitle = which;
    for (char& c : loadingTitle) c = c == '-' ? ' ' : char(std::toupper(uint8_t(c)));
    sushi::LoadingScreen loading;
    auto showLoading = [&](const char* status, float progress) {
        loading.draw(status, progress, loadingTitle, width, height);
        SDL_GL_SwapWindow(window);
    };
#else
    auto showLoading = [](const char*, float) {};
#endif
    showLoading("LOADING...", 0.05f);

    sushi::Archive arc;
    try { arc.openFile(atiPath); }
    catch (const std::exception& e) { std::fprintf(stderr, "archive: %s\n", e.what()); return 1; }
    std::fprintf(stderr, "archive: %zu files\n", arc.size());
    showLoading("LOADING...", 0.30f);

    sushi::Settings settings;
    bool haveSettings = false;
    std::vector<uint8_t> ini;
    if (arc.read("Sushi2.ini", ini)) {
        try { settings = sushi::parseSettings(std::string(ini.begin(), ini.end())); haveSettings = true; }
        catch (const std::exception& e) { std::fprintf(stderr, "Sushi2.ini: %s (using defaults)\n", e.what()); }
    }
    if (!haveSettings) {
        settings.scenes = {"Scene"};
        settings.chapters = {{"Chapter 1", {{"Dummy.sds", "Dummy()", "SequenceA.pth", false, "", false, ""}}}};
    }

    engine.lens.near = settings.near;
    engine.lens.far = settings.far;
    engine.lens.film = settings.film;
    engine.lens.blur = settings.blur;
    engine.lens.maxDofBlur = settings.blur;

    std::string sceneName = settings.scenes.empty() ? "Scene" : settings.scenes[0];
    std::string err;
    if (!engine.loadScene(arc, sceneName, err)) std::fprintf(stderr, "scene: %s\n", err.c_str());
    else {
        // merge additional scene-set scenes when available; rendering per-chapter switching still simplified
        if (settings.scenes.size() > 1) {
            std::string extraName = settings.scenes[1];
            if (extraName != sceneName) {
                std::string extraErr;
                if (!engine.loadSceneExtra(arc, extraName, extraErr)) std::fprintf(stderr, "extra scene %s: %s\n", extraName.c_str(), extraErr.c_str());
            }
        }
        std::fprintf(stderr, "scene %s: %zu draws, %zu items, %zu lights\n", sceneName.c_str(), engine.sceneDraws(), engine.sceneItems(), engine.sceneLights());
        showLoading("LOADING...", 0.60f);
    }

    // objects
    std::string objectSet = sceneName;
    if (!settings.chapters.empty() && !settings.chapters[0].parts.empty() && settings.chapters[0].parts[0].hasObjects)
        objectSet = settings.chapters[0].parts[0].objects;
    if (!engine.loadObjects(arc, objectSet, err)) std::fprintf(stderr, "objects: %s\n", err.c_str());
    else std::fprintf(stderr, "objects %s: %zu instances, %zu meshes\n", objectSet.c_str(), engine.objectCount(), engine.meshCount());
    showLoading("WARMING CACHES...", 0.85f);

    // scene framing
    glm::vec3 center(0.0f); float radius = 500.0f;
    sceneBounds(arc, sceneName, center, radius);
    engine.sceneCenter = center; engine.sceneRadius = radius;
    std::fprintf(stderr, "scene bounds: center=(%.1f %.1f %.1f) radius=%.1f\n", center.x, center.y, center.z, radius);

    // chapters + fly paths
    struct PartR { float start = 0; sushi::FlyPath path; std::string call; };
    struct ChapterR { std::string title; std::vector<PartR> parts; float duration = 0; };
    std::vector<ChapterR> chapters;
    for (const auto& c : settings.chapters) {
        ChapterR cr; cr.title = c.title;
        float start = 0.0f;
        for (const auto& p : c.parts) {
            PartR pr; pr.start = start; pr.call = p.call;
            std::string pathName = p.path.empty() ? "SequenceA.pth" : p.path;
            std::vector<uint8_t> pthData;
            if (arc.read("FlyPaths/" + pathName, pthData)) {
                try { pr.path = sushi::readPath(std::string(pthData.begin(), pthData.end())); }
                catch (const std::exception& e) { std::fprintf(stderr, "path %s: %s\n", pathName.c_str(), e.what()); }
            } else std::fprintf(stderr, "no FlyPaths/%s\n", pathName.c_str());
            if (pr.path.frames.empty()) { sushi::PathFrame f; pr.path.frames.push_back(f); pr.path.step = 1.0f; }
            start += pr.path.length();
            cr.parts.push_back(pr);
        }
        cr.duration = start;
        if (cr.duration < 1.0f) cr.duration = 1.0f;
        chapters.push_back(cr);
    }
    if (chapters.empty()) { ChapterR c; c.title = "Chapter 1"; c.duration = 1.0f; chapters.push_back(c); }

    // Everything from the archive is loaded; free the compressed ZIP data.
    arc.release();
    showLoading("STARTING...", 1.0f);

    // show
    std::vector<double> durations; std::vector<std::string> titles;
    for (auto& c : chapters) { durations.push_back(c.duration); titles.push_back(c.title); }
    sushi::Show show(durations, titles, settings.fadeIn, settings.fadeOut);
    if (opt.chapter > 0) show.go(size_t(opt.chapter));
    if (opt.start > 0.0f) show.setTime(opt.start);
    std::fprintf(stderr, "%zu chapters; total %.1f s\n", chapters.size(), show.totalDuration());

    // audio
    if (audioOn && mixerOk) {
        std::string track = getenvStr("SUSHI_SOUNDTRACK");
        if (track.empty()) track = "SceneIntro.mp3";
        if (audio.loadMusic(dataDir, track)) { audio.play(); std::fprintf(stderr, "audio: %s\n", audio.musicPath_.c_str()); }
    }

    // optional logo overlay: Logo2.tga beside Sushi.ati (original `Logo2Texture`, chip logo style)
    std::unique_ptr<sushi::gl::Texture> logoTex;
    float logoAspect = 1.0f;
    bool logosOn = true;
    bool logoPinned = false;   // user toggled it: stop the intro auto-fade
    {
        sushi::Level logoLevel;
        std::string logoPath = (fs::path(dataDir) / "Logo2.tga").string();
        if (sushi::readTgaFile(logoPath, logoLevel)) {
            sushi::flipVertical(logoLevel);
            logoTex = std::make_unique<sushi::gl::Texture>();
            logoTex->uploadRgba8(logoLevel.width, logoLevel.height, logoLevel.rgba.data());
            logoAspect = float(logoLevel.width) / float(logoLevel.height);
            std::fprintf(stderr, "logo: %s\n", logoPath.c_str());
        }
    }

    sushi::FreeFly fly;
    bool flyMode = opt.fly;
    sushi::Orbit orbit;
    bool orbitMode = false;
    bool cubeToggle = false;
    sushi::FloatingCube cube;
    if (cubeToggle) cube.init();
    // lazily init cube
    bool cubeReady = false;

    if (flyMode) SDL_SetRelativeMouseMode(SDL_TRUE);

    double startWall = double(SDL_GetTicks()) / 1000.0;
    double lastWall = startWall;
    bool run = true;
    bool shotTaken = false;
    bool wasRestart = false;

    while (run) {
        double wall = double(SDL_GetTicks()) / 1000.0;
        double now = wall - startWall;
        double dt = wall - lastWall; lastWall = wall;

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) run = false;
            else if (ev.type == SDL_KEYDOWN) {
                SDL_Keycode k = ev.key.keysym.sym;
                if (k == SDLK_ESCAPE) run = false;
                else if (k == SDLK_SPACE) show.togglePause();
                else if (k == SDLK_LEFT) show.setTime(show.time() - 5.0);
                else if (k == SDLK_RIGHT) show.setTime(show.time() + 5.0);
                else if (k == SDLK_HOME) show.go(0);
                else if (k == SDLK_f) {
                    flyMode = !flyMode;
                    SDL_SetRelativeMouseMode(flyMode ? SDL_TRUE : SDL_FALSE);
                    orbitMode = false;
                } else if (k == SDLK_c) {
                    cubeToggle = !cubeToggle;
                    if (cubeToggle && !cubeReady) { cube.init(); cubeReady = true; }
                } else if (k == SDLK_m) { audio.setMuted(!audio.muted()); }
                else if (k == SDLK_l) { logosOn = !logosOn; logoPinned = true; }
                else if (k == SDLK_w) {
                    if (opt.debug) { engine.wireframe = !engine.wireframe; std::fprintf(stderr, "wireframe: %s\n", engine.wireframe ? "on" : "off"); }
                } else if (k == SDLK_g) {
                    if (opt.debug) { engine.debugDumpFrames = 1; engine.debugTransforms = true; std::fprintf(stderr, "debug transforms: snapshot requested (next rendered frame)\n"); }
                }
                else if (k >= SDLK_1 && k <= SDLK_9) {
                    size_t n = size_t(k - SDLK_1);
                    if (n < chapters.size()) show.go(n);
                }
                // show.key handles named keys too
            } else if (ev.type == SDL_MOUSEMOTION && flyMode) fly.look(float(ev.motion.xrel), float(ev.motion.yrel));
            else if (ev.type == SDL_MOUSEMOTION && orbitMode) orbit.rotate(float(ev.motion.xrel), float(ev.motion.yrel));
            else if (ev.type == SDL_MOUSEWHEEL && orbitMode) orbit.zoom(float(ev.wheel.y) * -0.1f);
            else if (ev.type == SDL_WINDOWEVENT && ev.window.event == SDL_WINDOWEVENT_RESIZED) { /*size queried each frame*/ }
        }

        show.advance(now);

        SDL_GetWindowSize(window, &width, &height); if (width < 1) width = 1; if (height < 1) height = 1;

        size_t chapter = show.chapter();
        float time = show.time();
        sushi::Camera sceneCam;
        // which part
        if (chapter < chapters.size() && !chapters[chapter].parts.empty()) {
            const PartR* part = &chapters[chapter].parts[0];
            for (const PartR& p : chapters[chapter].parts)
                if (p.start <= time + 1e-3f) part = &p;
            float local = time - part->start;
            sceneCam = sushi::Camera::onPath(part->path, local, settings.fov);
        } else sceneCam = makeLookAt(center + glm::vec3(0, 0, radius), center);

        sushi::Camera renderCam = sceneCam;
        if (flyMode) {
            // free-fly movement
            if (show.paused()) {}  // still allow movement
            float fwd = 0, rgt = 0, up = 0;
            const uint8_t* keys = SDL_GetKeyboardState(nullptr);
            fwd = (keys[SDL_SCANCODE_W] ? 1 : 0) - (keys[SDL_SCANCODE_S] ? 1 : 0);
            rgt = (keys[SDL_SCANCODE_D] ? 1 : 0) - (keys[SDL_SCANCODE_A] ? 1 : 0);
            up = (keys[SDL_SCANCODE_SPACE] ? 1 : 0) - ((keys[SDL_SCANCODE_LCTRL] || keys[SDL_SCANCODE_RCTRL]) ? 1 : 0);
            if (keys[SDL_SCANCODE_Q]) up -= 1;
            if (keys[SDL_SCANCODE_E]) up += 1;
            float speedScale = keys[SDL_SCANCODE_LSHIFT] ? 4.0f : 1.0f;
            static bool flySeeded = false;
            if (!flySeeded) { fly.reset(sceneCam); flySeeded = true; }
            float speed = (radius * 0.1f + 10.0f) * speedScale;
            fly.move(fwd, rgt, up, speed, float(dt));
            renderCam = fly.camera(sceneCam);
        } else if (orbitMode) renderCam = orbit.camera(sceneCam);

        // render
        if (cubeToggle) {
            // render scene + floating cube
            sushi::DrawCall c = cube.drawCall(time, engine.sceneCenter + glm::vec3(0.0f, radius * 0.1f, 0.0f), radius * 0.05f);
            // scale/position cube; cube test standalone uses renderCube path; here render scene + cube
            std::vector<sushi::DrawCall> extra = {c};
            engine.render(renderCam, time, width, height, extra);
        } else engine.render(renderCam, time, width, height);

        float logoAlpha = 1.0f;
        bool showLogo = logosOn;
        if (!logoPinned) {
            // The ATI/chip logo belongs to the intro; fade it out instead of
            // leaving a remnant over the main scene.
            const float hold = 4.0f, fade = 2.0f;
            if (time >= hold + fade) showLogo = false;
            else if (time > hold) logoAlpha = 1.0f - (time - hold) / fade;
        }
        if (showLogo && logoAlpha > 0.0f && logoTex && logoTex->valid())
            engine.renderLogoOverlay(logoTex->id(), logoAspect, width, height, 0.27f, logoAlpha);

        if (!opt.screenshot.empty() && !shotTaken) { screenshot(opt.screenshot, width, height); shotTaken = true; run = false; }

        SDL_GL_SwapWindow(window);

        // audio sync
        bool restart = show.takeRestart();
        bool seek = show.takeSeek();
        if (restart && !wasRestart) { if (audio.available() && !audio.muted()) audio.restart(); }
        else if (seek && audio.available() && !audio.muted()) audio.seek(show.time());
        wasRestart = restart;
        if (show.paused()) audio.pause(); else if (audio.available() && !audio.muted()) audio.resume();

        if (opt.smoke) {
            // render test run
            if (now >= opt.smokeSeconds) run = false;
        }
    }

    cube.release();
    logoTex.reset();
#ifdef SUSHI_LOADING_SCREEN
    loading.shutdown();
#endif
    engine.shutdown();
    audio.shutdown();
    SDL_SetRelativeMouseMode(SDL_FALSE);
    SDL_GL_DeleteContext(glCtx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
