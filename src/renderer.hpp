#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <glm/glm.hpp>

#include "anim.hpp"
#include "archive.hpp"
#include "camera.hpp"
#include "gl.hpp"
#include "mesh.hpp"
#include "object.hpp"
#include "particles.hpp"
#include "registry/shader_registry.hpp"
#include "scene.hpp"
#include "settings.hpp"
#include "texture.hpp"

namespace sushi {

namespace sds { class Runtime; }

// Shader classification lives under shaders/registry/; keep the historical
// unqualified names available for renderer and tests.
using shaders::ShaderMode;
using shaders::shaderModeForName;

// One indexed triangle list inside a mesh, with per-draw palette + textures scanned
// from Sushi command lists.
struct SubDraw {
    uint32_t start = 0;
    uint32_t count = 0;
    int slots[100];        // palette slot -> animation bone
    int baseTexIndex = -1; // mesh texture bound to our base shader slot; -1 none
    int lightTexIndex = -1;// mesh texture bound to lightmap shader slot; -1 none
    int bumpTexIndex = -1; // mesh texture bound to bump/normal shader slot; -1 none
    int cubeTexIndex = -1; // mesh texture bound to environment cube slot; -1 none
    int glossTexIndex = -1;// mesh texture bound to gloss/specular shader slot; -1 none
    int puddleTexIndex = -1;// mesh texture bound to puddle mask shader slot; -1 none
    std::vector<Edited> params;   // per-draw `Edited` shader-parameter selections (op3)
    int vbSlot = 0;        // which per-stream-array set (op4 a)
    int ibSlot = 0;        // which index buffer
    int vbGlobal = 0;      // which vertex buffer for stream 0
    size_t mapIndex = 0;   // stream map used by this subdraw
    bool any = false;
};

std::vector<SubDraw> scanMeshDraws(const Mesh& m, size_t streamArrayIdx = 0);

// Convert one Sushi mesh vertex buffer (frame 0) to canonical GPU vertices.
bool meshStreamToCanonical(const Mesh& m, size_t vbGlobal, std::vector<gl::CanonicalVertex>& verts, size_t frame = 0);

// Convert scene chunk stream+vertex buffer to canonical GPU vertices + chosen indices.
bool sceneChunkStreamToCanonical(const Chunk& chunk, size_t streamIdx, size_t vbInStream, size_t ibSlot,
                                 std::vector<gl::CanonicalVertex>& verts, std::vector<uint32_t>& indicesOut);

struct DrawLight {
    glm::vec4 pos{0.0f};         // xyz position, w = 1/range (0 = unlimited)
    glm::vec4 color{0.0f};       // rgb = color * intensity * 0.5
    glm::vec4 params{0.0f};      // x=cone degrees, y=inner degrees, z=cosOuter, w=cosInner
    glm::vec4 dir{0.0f};         // xyz direction, w = extra
    glm::vec4 components{0.0f};  // x=diffuse mask, y=specular mask, z=cosOuter, w=cosInner
    glm::vec3 diffuseColor{0.0f};
    glm::vec3 specularColor{0.0f};
};

struct DrawCall {
    gl::Mesh* mesh = nullptr;
    uint32_t start = 0;
    uint32_t count = 0;
    glm::mat4 model{1.0f};
    std::vector<glm::mat4> palette;
    bool skinned = false;
    GLuint baseTexture = 0;
    GLuint lightmapTexture = 0;
    GLuint bumpTexture = 0;
    GLuint cubeTexture = 0;
    GLuint glossTexture = 0;
    GLuint puddleTexture = 0;
    bool transparent = false;
    bool fullBright = false;   // original shaders marked no-lighting (e.g. oBaseFullBrightSk)
    bool wireframe = false;    // original pass FillMode Wireframe
    bool alphaTest = false;    // original pass AlphaTest TRUE
    float alphaRef = 0.0f;     // alpha-test reference value
    bool noZWrite = false;     // original pass Z Write(FALSE)
    bool depthTest = true;     // original pass Z FALSE disables depth testing
    bool blendEnabled = false;
    GLenum blendSrc = GL_SRC_ALPHA;
    GLenum blendDst = GL_ONE_MINUS_SRC_ALPHA;
    ShaderMode shaderMode = ShaderMode::Generic;   // exact shader backport when known
    glm::vec3 baseColor{1.0f};
    glm::vec3 specularColor{1.0f};
    glm::vec3 emissive{0.0f};
    float shininess = 32.0f;
    float bumpScale = 1.0f;
    bool bumpXyScale = false;   // original `SiComputeNormalATI2Nxy` vs `SiComputeNormalATI2N`
    GLuint reflectionTexture = 0;   // planar/captured reflection for `tReflection`
    float reflectionStrength = 0.1f;
    glm::vec3 reflectionTint{0.4f};
    float opacity = 1.0f;
    bool castsShadow = true;
    bool reflectionOnly = false; // contributes only to reflection targets
    bool additiveBlend = false;   // original Src(SrcAlpha) Dest(One)
    int lightCount = 0;          // object-ambient lights affecting this draw
    DrawLight lights[3];
};

class SushiEngine {
public:
    SushiEngine();
    ~SushiEngine();

    bool init(int maxBones = 80);
    void shutdown();

    bool loadScene(Archive& arc, const std::string& name, std::string& err);
    bool loadSceneExtra(Archive& arc, const std::string& name, std::string& err);
    bool loadObjects(Archive& arc, const std::string& set, std::string& err);

    // Render one frame. `extraCalls` appended (used by cube test mode).
    void render(const Camera& camera, float time, int width, int height,
                const std::vector<DrawCall>& extraCalls = {});

    // 2D logo overlay (bottom-right; `Logo2.tga` / chip logo style), alpha-blended.
    void renderLogoOverlay(GLuint texture, float logoAspect, int width, int height, float widthFrac = 0.27f, float alpha = 1.0f);

    // Standalone floating cube convenience (cube test helper uses render() with extra calls).
    void renderCube(const Camera& camera, float time, int width, int height, const glm::mat4& model, GLuint texture);

    // Fill `calls` for scene + objects + extras; exposed for tests.
    std::vector<DrawCall> collectCalls(float time, const glm::vec3& camPos, const std::vector<DrawCall>& extra = {}) const;

    bool shadows = true;
    bool postProcess = true;
    int maxBones = 80;
    void setScreenSize(int w, int h) { screenWidth_ = w; screenHeight_ = h; }

    size_t sceneDraws() const { return scene_.draws.size(); }
    size_t sceneItems() const { return sceneItems_.size(); }
    size_t sceneLights() const { return scene_.lights.size(); }
    size_t objectCount() const { return instances_.size(); }
    size_t meshCount() const;
    size_t paletteSize() const { return size_t(maxBones); }
    bool sceneLoaded() const { return sceneLoaded_; }

    Lens lens;
    float ambientScale = 1.0f;
    float renderTime_ = 0.0f;
    bool wireframe = false;
    bool debugTransforms = false;
    int debugDumpFrames = 0;   // when >0, emit a detailed per-draw snapshot and decrement
    bool dynamicShaders = false; // --dynamic: experimental runtime .ssh shader hints

    using ShaderHints = shaders::ShaderHints;
    std::unordered_map<std::string, ShaderHints> shaderHints_;
    std::unordered_map<std::string, ShaderHints> materialHints_;
    ShaderHints dynamicShaderHints(Archive& arc, const std::string& shaderName);
    ShaderHints materialHints(Archive& arc, const std::string& shaderName);
    Archive* dynamicArc_ = nullptr;
    float sceneRadius = 1000.0f;
    glm::vec3 sceneCenter{0.0f};

    // lighting (scene lights when present, else this fallback)
    glm::vec3 lightDir{ -0.4f, -0.8f, -0.4f };   // direction light shines
    glm::vec3 lightColor{1.0f};
    glm::vec3 ambient{0.35f};

    GLuint checkerTexture() const { return checkerTexture_; }
    GLuint blankTexture() const { return blankTexture_; }

private:
    SceneFile sceneFile_;
    Scene& scene_ = sceneFile_.scene;
    bool sceneLoaded_ = false;
    std::string sceneName_;

    // active light state for current frame
    bool lightPositional_ = false;
    bool lightSpot_ = false;
    glm::vec3 lightPos_{0.0f};
    float lightCone_ = 90.0f;    // full cone in degrees
    float lightInner_ = 45.0f;   // inner cone in degrees
    float lightRange_ = 1e6f;

    struct SceneItem { size_t draw; size_t vb; uint32_t start; uint32_t count; };
    std::vector<SceneItem> sceneItems_;

    std::unordered_map<uint64_t, std::unique_ptr<gl::Mesh>> sceneMeshCache_;
    std::vector<long> sceneTexIds_;   // GL ids by scene texture index, kept across scene merges
    std::vector<int> sceneBaseSlot_;
    std::vector<GLuint> sceneBaseTex_;
    std::vector<std::vector<GLuint>> sceneSlotTex_;   // per draw: GL texture by shader texture slot
    std::vector<GLuint> sceneLightTex_;               // per draw: lightmap slot
    std::vector<GLuint> sceneBumpTex_;                // per draw: bump slot
    std::vector<GLuint> sceneCubeTex_;                // per draw: cube slot
    std::vector<GLuint> sceneGlossTex_;               // per draw: gloss/specular slot
    std::vector<GLuint> scenePuddleTex_;              // per draw: puddle mask slot

    struct Model {
        std::string name;
        std::vector<Mesh> meshes;
        std::vector<std::vector<SubDraw>> subdraws;   // per mesh
        std::vector<GLuint> textures;                 // per mesh-texture
        glm::vec3 center{0.0f};
        float radius = 0.0f;      // bounding-sphere radius from the object bounds
        bool morph = false;       // original animation-supplied morph meshes
    };
    struct Instance {
        std::string name;
        size_t model = 0;
        Clip clip;
        float start = 0.0f, end = 1e30f;
        bool normal = true, reflect = true;
    };
    std::vector<std::unique_ptr<Model>> models_;
    std::vector<Instance> instances_;

    // `PG_Global` particle systems.
    struct ParticleInstance {
        std::unique_ptr<particles::System> system;
        std::string shader;
        bool splash = false;       // pBBVerticalSplashLit_* uses the faithful splash program
        bool droplets = false;     // pBBDropletsBumpSpecEnvMap
        bool texAnim = false;      // pBBTexAnimTranslucent
        bool additive = false;
        GLuint colorTexture = 0;   // DXT/ARGB color (e.g. tLightMap)
        GLuint maskTexture = 0;    // ATI1N/L8 mask (e.g. tBase, tOpacity)
        GLuint bumpTexture = 0;    // ATI2N bump
        GLuint envTexture = 0;     // cube environment
        glm::vec2 tile{1.0f, 1.0f};
        std::unique_ptr<gl::Mesh> mesh;
        std::vector<uint32_t> indices;
    };
    std::vector<ParticleInstance> particleSets_;
    std::unordered_map<uint64_t, std::unique_ptr<gl::Mesh>> objMeshCache_;   // per (model,mesh,vb,ib)
    std::vector<std::unique_ptr<gl::Mesh>> morphScratch_;   // per-frame CPU morph output, valid until render returns

    std::vector<std::unique_ptr<gl::Texture>> ownedTextures_;
    std::unordered_map<std::string, GLuint> byName_;
    std::unordered_set<GLuint> cubeTextureIds_;
    GLuint blankTexture_ = 0;
    GLuint checkerTexture_ = 0;
    GLuint blankCubeTexture_ = 0;

    gl::Program sceneProgram_;
    gl::Program particleProgram_;
    gl::Program splashProgram_;
    gl::Program dropletsProgram_;
    gl::Program shadowProgram_;
    gl::Program presentProgram_;
    gl::Program bloomBrightProgram_;
    gl::Program bloomBlurProgram_;
    gl::Program bloomCompositeProgram_;
    gl::Program brightnessProgram_;
    gl::Program copyProgram_;
    gl::Program overlayProgram_;

    std::unique_ptr<gl::Fbo> sceneFbo_;
    std::unique_ptr<gl::Fbo> bloomFboA_;
    std::unique_ptr<gl::Fbo> bloomFboB_;
    std::unique_ptr<gl::Fbo> reflectionFbo_;
    int renderWidth_ = 0, renderHeight_ = 0;
    std::unique_ptr<gl::Fbo> shadowFbo_;
    std::unique_ptr<gl::Fbo> postFbo_;
    int fboW_ = 0, fboH_ = 0;
    int shadowSize_ = 2048;
    bool shadowErrorLogged_ = false;

    GLuint quadVbo_ = 0;

    gl::Mesh* sceneMesh(size_t geom, size_t vb);
    void rebuildSceneResources();
    gl::Mesh* objMesh(size_t modelIdx, size_t meshIdx, size_t vbGlobal, size_t ibSlot, uint32_t& startOut, uint32_t& countOut);
    // build/find per-subdraw mesh
    gl::Mesh* objSubdrawMesh(size_t modelIdx, size_t meshIdx, const SubDraw& sub, uint32_t& startOut, uint32_t& countOut, int frame = 0);

    void renderCalls(const std::vector<DrawCall>& calls, bool shadowPass, const glm::mat4& viewProj,
                     const glm::mat4& shadowMatrix, const glm::vec3& camPos, const glm::vec3& lightDir,
                     const glm::vec3& lightColor, const glm::vec3& ambient, GLuint shadowTex, bool shadowsEnabled,
                     bool transparentPass);
    void renderFullscreen(GLuint texture, gl::Program& prog, const std::string& samplerName,
                          GLuint texture2 = 0, const std::string& samplerName2 = "");
    void renderShadowPass(const std::vector<DrawCall>& shadowCalls, const glm::mat4& lightViewProj);
    void renderParticles(float time, const glm::mat4& view, const glm::mat4& projection);
    void ensureFbo(int w, int h);
    void ensureQuad();

    GLuint uploadSushiTexture(const SushiTexture& t);
    GLuint findNamedTexture(const std::string& name);
    void registerTexture(const SushiTexture& t, GLuint id);

    bool pickShadowLight(float time, glm::vec3& pos, glm::vec3& dir, float& range) const;
    void sceneLighting(float time, glm::vec3& lightDirOut, glm::vec3& lightColorOut, glm::vec3& ambientOut);
    void preloadMaterialHints(Archive& arc);
    void assignDrawLights(DrawCall& call, const glm::vec3& center, float radius) const;
    void loadSdsScripts(Archive& arc);

    std::unique_ptr<sds::Runtime> sdsRuntime_;
    int screenWidth_ = 1024;
    int screenHeight_ = 768;
    bool applyAllPassStates_ = false;   // Toy Shop: honor every pass state from the real .ssh files
};

}  // namespace sushi
