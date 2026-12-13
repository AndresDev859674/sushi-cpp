#pragma once

#include <string>

namespace sushi::shaders {

// Faithful per-shader backports. Generic keeps the simplified shared lighting;
// other modes mirror the original Sushi shader pixel output for specific
// shaders. Values must match shader_mode_glsl.h.
enum class ShaderMode : int {
    Generic = 0,
    SolidColor = 1,          // Rhino/oSolidColorSk.ssh
    FullBright = 2,          // ToyShop/oBaseFullBrightSk.ssh
    GasSignFullBright = 3,   // ToyShop/oGasSignAnimFullBrightSk.ssh
    UnlitTexture = 4,        // Rhino/oSkyDomeDOF.ssh
    LightmapOnly = 5,        // sLightmapDOF / oLightmapSkDOF
    UnlitAdd = 6,            // sLightRod
    LightmapBase = 7,        // sBaseLightmapDOF / oBaseLightmapSkDOF
    LightmapIlluminate = 8,  // sBaseLightmapIlluminateDOF
    LightmapEnv = 9,         // sBaseLightmapMetalDOF reflection term
    EnvGlass = 10,           // sChandelierGlass
    ColorVertex = 11,        // sColorDOF
    FloorReflection = 12,    // rFloor (cReflection projected)
    TableReflection = 13,    // rTable (cReflection projected + glow)
    LampFlare = 14,          // oLampLightFlareSk
    LampFlareStreet = 15,    // oStreetLightFlareSk
    LampBulb = 16,           // oLampLightBulbSk
    LightCone = 17,          // oLightConeSk
    LightConeAngled = 18,    // oLightConeAngledSk / rain variants
    WireFrame = 19,          // ToyShop/gWireFrame.ssh
    ToyShopBase = 20,        // oBase*LightMap*.ssh family
    ToyShopPuddles = 21,     // oStreetPuddlesSk.ssh
    ToyShopSidewalk = 22,    // oSidewalkRefl.ssh
};

// Exact original shader-file leaf name -> backport mode. Unknown shaders fall
// back to Generic; no variant or pass is claimed beyond what each mode ports.
ShaderMode shaderModeForName(const std::string& shaderName);

// Shaders that call `SiComputeNormalATI2Nxy` instead of `SiComputeNormalATI2N`.
bool shaderUsesBumpXyScale(const std::string& shaderName);

}  // namespace sushi::shaders
