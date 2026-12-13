#include "shader_mode.hpp"

#include "shader_mode_glsl.h"
#include "shader_name.hpp"

namespace sushi::shaders {

static_assert(int(ShaderMode::Generic) == SUSHI_SHADER_GENERIC, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::SolidColor) == SUSHI_SHADER_SOLID_COLOR, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::FullBright) == SUSHI_SHADER_FULL_BRIGHT, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::GasSignFullBright) == SUSHI_SHADER_GAS_SIGN_FULL_BRIGHT, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::UnlitTexture) == SUSHI_SHADER_UNLIT_TEXTURE, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::LightmapOnly) == SUSHI_SHADER_LIGHTMAP_ONLY, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::UnlitAdd) == SUSHI_SHADER_UNLIT_ADD, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::LightmapBase) == SUSHI_SHADER_LIGHTMAP_BASE, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::LightmapIlluminate) == SUSHI_SHADER_LIGHTMAP_ILLUMINATE, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::LightmapEnv) == SUSHI_SHADER_LIGHTMAP_ENV, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::EnvGlass) == SUSHI_SHADER_ENV_GLASS, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::ColorVertex) == SUSHI_SHADER_COLOR_VERTEX, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::FloorReflection) == SUSHI_SHADER_FLOOR_REFLECTION, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::TableReflection) == SUSHI_SHADER_TABLE_REFLECTION, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::LampFlare) == SUSHI_SHADER_LAMP_FLARE, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::LampFlareStreet) == SUSHI_SHADER_LAMP_FLARE_STREET, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::LampBulb) == SUSHI_SHADER_LAMP_BULB, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::LightCone) == SUSHI_SHADER_LIGHT_CONE, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::LightConeAngled) == SUSHI_SHADER_LIGHT_CONE_ANGLED, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::WireFrame) == SUSHI_SHADER_WIRE_FRAME, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::ToyShopBase) == SUSHI_SHADER_TOYSHOP_BASE, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::ToyShopPuddles) == SUSHI_SHADER_TOYSHOP_PUDDLES, "ShaderMode must match GLSL selector");
static_assert(int(ShaderMode::ToyShopSidewalk) == SUSHI_SHADER_TOYSHOP_SIDEWALK, "ShaderMode must match GLSL selector");

bool shaderUsesBumpXyScale(const std::string& shaderName) {
    // Original shaders containing `SiComputeNormalATI2Nxy`, verified across
    // Double Cross + Toy Shop + Pipe Dream.
    static const char* names[] = {
        "gtexture.ssh", "oawningoverhangsk.ssh", "oawningtopsk.ssh", "obasebumplightmapnoshadowinglightsk.ssh", "obasebumplightmapsk.ssh",
        "obasebumpspeccliplightmapsk.ssh", "obasebumpspeclightmapcube2lmsk.ssh", "obasebumpspeclightmapcubeaask.ssh", "obasebumpspeclightmapcubemasksk.ssh",
        "obasebumpspeclightmapcubenosatsk.ssh", "obasebumpspeclightmapcubesk.ssh", "obasebumpspeclightmapdrpshdnoreflsk.ssh", "obasebumpspeclightmapdrpshdsk.ssh",
        "obasebumpspeclightmapshadcubesk.ssh", "obasebumpspeclightmapshadowanimsk.ssh", "obasebumpspeclightmapshadrrcubesk.ssh", "obasebumpspeclightmapsk.ssh",
        "ocarglassnowiperssk.ssh", "ocarglasswiperssk.ssh", "ocarheadtaillightsk.ssh", "ocarpaintsk.ssh", "ocarrimssk.ssh", "ocartiressk.ssh", "oconessk.ssh",
        "odomemetalarchesskdof.ssh", "odomemetalframeskdof.ssh", "odrybasebumpspeclightmapcubesk.ssh", "ofirehydrantsk.ssh", "olampglassdroplets.ssh",
        "opipesbasebumpspeclightmapcubesk.ssh", "opombumpglosslightmapcubeshadowreflsk.ssh", "opombumpglosslightmapcubeshadowsk.ssh", "opombumpglosslightmapcubesk.ssh",
        "oroof.ssh", "oroofledgepuddles.ssh", "oroofpuddle.ssh", "oroofshadow.ssh", "orooftopplexiglass.ssh", "osidewalkcurb.ssh", "osidewalkrefl.ssh",
        "ostarchromesk.ssh", "ostreetpuddlessk.ssh", "ostreetsk.ssh", "otrafficlight.ssh", "otrafficlightnoblink.ssh", "otrashbagsk.ssh", "otrashcansk.ssh",
        "otreadtrail.ssh", "owindowenvmapbumpcolorspeclm.ssh", "owindowenvmapbumpcolorspeclmopaque.ssh", "owindowenvmapbumpcolorspecsk.ssh",
        "pbbdropletsbumpspecenvmap.ssh", "sbaselightmapmetaldof.ssh"
    };
    std::string n = lower(baseName(shaderName));
    for (const char* want : names)
        if (n == want) return true;
    return false;
}

ShaderMode shaderModeForName(const std::string& shaderName) {
    std::string n = lower(baseName(shaderName));
    if (n == "osolidcolorsk.ssh") return ShaderMode::SolidColor;
    if (n == "obasefullbrightsk.ssh") return ShaderMode::FullBright;
    if (n == "ogassignanimfullbrightsk.ssh") return ShaderMode::GasSignFullBright;
    if (n == "oskydomedof.ssh") return ShaderMode::UnlitTexture;
    if (n == "slightmapdof.ssh" || n == "olightmapskdof.ssh") return ShaderMode::LightmapOnly;
    if (n == "slightrod.ssh") return ShaderMode::UnlitAdd;
    if (n == "sbaselightmapdof.ssh" || n == "obaselightmapskdof.ssh") return ShaderMode::LightmapBase;
    if (n == "sbaselightmapilluminatedof.ssh") return ShaderMode::LightmapIlluminate;
    if (n == "sbaselightmapmetaldof.ssh") return ShaderMode::LightmapEnv;
    if (n == "schandelierglass.ssh") return ShaderMode::EnvGlass;
    if (n == "scolordof.ssh") return ShaderMode::ColorVertex;
    if (n == "rfloor.ssh") return ShaderMode::FloorReflection;
    if (n == "rtable.ssh") return ShaderMode::TableReflection;
    if (n == "olamplightflaresk.ssh") return ShaderMode::LampFlare;
    if (n == "ostreetlightflaresk.ssh") return ShaderMode::LampFlareStreet;
    if (n == "olamplightbulbsk.ssh") return ShaderMode::LampBulb;
    if (n == "olampglass.ssh" || n == "olampglassdroplets.ssh") return ShaderMode::EnvGlass;
    if (n == "orooftopplexiglass.ssh" || n == "ocarglassnowiperssk.ssh" || n == "ocarglasswiperssk.ssh"
        || n == "owindowenvmapbumpspeccolorssk.ssh" || n == "owindowenvmapbumpcolorspecsk.ssh"
        || n == "owindowenvmapbumpcolorspeclm.ssh" || n == "owindowenvmapbumpcolorspeclmopaque.ssh"
        || n == "owindowenvmapspecsk.ssh") return ShaderMode::EnvGlass;
    if (n == "osignlightsk.ssh") return ShaderMode::FullBright;
    if (n == "olightconesk.ssh") return ShaderMode::LightCone;
    if (n == "olightconeangledsk.ssh" || n == "olightconerainsk.ssh" || n == "olightconerainfinsk.ssh" || n == "ocarlightconesk.ssh")
        return ShaderMode::LightConeAngled;
    // PipeDream / Animusic
    if (n == "ocolor_am.ssh" || n == "ocolorspec_am.ssh" || n == "sanimusiccolor.ssh") return ShaderMode::ColorVertex;
    if (n == "ocolorspecenvmap_am.ssh" || n == "sanimusicchrome.ssh") return ShaderMode::LightmapEnv;
    if (n == "omarimbaglow.ssh") return ShaderMode::UnlitAdd;
    if (n == "qlogo.ssh") return ShaderMode::UnlitTexture;
    if (n == "ostrings_am.ssh") return ShaderMode::Generic; // transparent handled by the name hints

    // Toy Shop families. Exact mappings above take precedence.
    if (n == "gwireframe.ssh") return ShaderMode::WireFrame;
    if (n == "ostreetpuddlessk.ssh") return ShaderMode::ToyShopPuddles;
    if (n == "osidewalkrefl.ssh") return ShaderMode::ToyShopSidewalk;
    if (n.rfind("obase", 0) == 0 && n.find("lightmap") != std::string::npos) return ShaderMode::ToyShopBase;
    return ShaderMode::Generic;
}

}  // namespace sushi::shaders
