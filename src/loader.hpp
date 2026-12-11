#pragma once

// Universal Sushi engine loader: versioned binary chunks for Sushi.ati scenes,
// .so2 objects/meshes, .sa2 animation, embedded + external textures (S3TC/DXT,
// DDS, TGA), shader headers, fly paths and scene settings.
//
// Layouts match ATI Sushi 2.0 (reverse-engineering notes in
// demos/double-cross/docs + demos/pipedream/docs + demos/toy-shop/docs),
// covering Material v18 (Pipe Dream / Bear / Chimp / Car Paint / Natural Light /
// NPR Hatching) and Material v21 (Double Cross / Toy Shop / The Assassin /
// Crowd / Dangerous Curves / Subsurface Scattering) variants; version-specific
// differences are isolated inside the loader.

#include "anim.hpp"
#include "archive.hpp"
#include "mesh.hpp"
#include "object.hpp"
#include "path.hpp"
#include "reader.hpp"
#include "scene.hpp"
#include "shader_header.hpp"
#include "settings.hpp"
#include "texture.hpp"

namespace sushi {

// convenience
inline SushiTexture readSushiTextureAt(Reader& r, const uint8_t* raw) { return readSushiTexture(r, raw); }

}  // namespace sushi
