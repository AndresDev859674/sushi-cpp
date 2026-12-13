# Shader modules

Shader management for `sushi-cpp`, split by role. All generated GLSL targets
OpenGL 2.1 / `#version 120`.

```
shaders/
├── common/          GLSL building blocks + C helpers
│   ├── glsl.c/.h            version constant, append/max-bones helpers (C)
│   ├── shader_source.hpp    C++ facade returning std::string sources
│   ├── scene_vertex.cpp     scene vertex shader
│   ├── scene_fragment.cpp   scene fragment shader + mode dispatch
│   ├── shadow.cpp           shadow pass
│   ├── fullscreen.cpp       present/copy/overlay/bloom
│   └── particles.cpp        particle/splash/droplet programs
├── includes/        Si*.shl helpers (C, `extern "C"`)
│   ├── si_math.*            shadowFactor, sushiUv
│   ├── si_skinning.*        skinPoint, skinNormal
│   ├── si_obj_amb_light.*   per-object ambient light loop
│   ├── si_filter.*         separable Gaussian used by bloom
│   └── si_depth_of_field.* circle-of-confusion helper (not wired to a pass yet)
├── registry/        lookup/dispatch
│   ├── shader_name.*       lower/base-name/trim path helpers
│   ├── shader_mode.*       ShaderMode enum + exact-name mapping
│   ├── shader_mode_glsl.*  numeric selectors shared with GLSL
│   ├── shader_hints.*      `--dynamic` archive metadata scan
│   └── shader_registry.*   facade used by the renderer
├── demos/legacy/    per-mode GLSL backports moved out of shaders.hpp
├── toyshop/         Toy Shop shader modules + includes/ helpers
├── global/          Shaders/Global inventory (catalogued, not implemented)
└── subsurface/      Shaders/Subsurface inventory (one shader per future task)
```

## Honest status

- The renderer's existing GLSL was moved here without changing its behavior.
- `ShaderMode` backports are per-shader approximations, not a full HLSL
  transpiler. Each mode's original shader reference is documented next to its
  code.
- `--dynamic` reads archive metadata hints only; it does not transpile
  `.ssh`/`.shl` sources or claim unsupported variants/passes.
- Toy Shop modules in `toyshop/` implement the HDR lightmap decode/tone map,
  fog, alpha-test/blend pass states, wireframe fills, and approximate
  reflection modulation. They are not a full port of every Toy Shop pass:
  multi-UV lightmap coordinates, the script-driven `cReflection` target,
  droplet simulation targets, and object-ambient lighting remain pending.
- `global/` and `subsurface/` contain inventory documentation only. Original
  shader sources are not in this repository, so no translation is claimed.
