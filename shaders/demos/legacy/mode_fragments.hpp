#pragma once

namespace sushi::shaders::legacy {

// GLSL 1.20 functions used by the scene fragment shader. Each function returns
// the color the original Sushi pixel shader would write for that variant. They
// are honest per-shader backports, not a general HLSL transpiler.

const char* solidColorFragment();

const char* fullBrightFragment();
const char* gasSignFullBrightFragment();

const char* unlitTextureFragment();
const char* unlitAddFragment();

const char* lightmapOnlyFragment();
const char* lightmapBaseFragment();
const char* lightmapIlluminateFragment();
const char* lightmapEnvFragment();

const char* envGlassFragment();
const char* colorVertexFragment();

// Shared by rFloor/rTable; `table` adds the cGlow tint of rTable.
const char* planarReflectionFragment();

const char* lampFlareFragment();
const char* lampBulbFragment();

const char* lightConeFragment();
const char* lightConeAngledFragment();

}  // namespace sushi::shaders::legacy
