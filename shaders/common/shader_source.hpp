#pragma once

#include <string>

#include "glsl.h"

namespace sushi::shaders {

// C++ facade over the C shader-source helpers. All sources are strict
// GLSL #version 120, OpenGL 2.1 compatible: attribute/varying, gl_FragColor,
// texture2D; no GLSL 3.3 features. Sushi data uses D3D-style clockwise front
// faces, so the caller sets glFrontFace(GL_CW).

inline std::string maxBonesDefine(int maxBones) {
    char buffer[48];
    size_t length = sushi_glsl_append_max_bones(buffer, sizeof buffer, 0, maxBones);
    return std::string(buffer, length);
}

std::string sceneVertex(int maxBones);
const std::string& sceneFragment();

std::string shadowVertex(int maxBones);
const std::string& shadowFragment();

const std::string& particleVertex();
const std::string& particleFragment();
const std::string& splashParticleVertex();
const std::string& splashParticleFragment();
const std::string& dropletParticleVertex();
const std::string& dropletParticleFragment();

const std::string& presentVertex();
const std::string& presentFragment();
const std::string& bloomBrightFragment();
const std::string& bloomBlurFragment();
const std::string& bloomCompositeFragment();
const std::string& brightnessRescaleFragment();
const std::string& copyFragment();
const std::string& overlayVertex();
const std::string& overlayFragment();

}  // namespace sushi::shaders
