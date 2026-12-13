#pragma once

namespace sushi::shaders::toyshop {

// Toy Shop GLSL 120 modules. Each function returns a fragment-shader snippet
// implementing one original `.ssh` family; the exact reference is documented
// next to the code.

const char* wireframeFragment();       // Shaders/ToyShop/gWireFrame.ssh
const char* baseLightMapFragment();    // oBase*LightMap*.ssh
const char* streetPuddlesFragment();   // oStreetPuddlesSk.ssh
const char* sidewalkReflFragment();    // oSidewalkRefl.ssh

}  // namespace sushi::shaders::toyshop
