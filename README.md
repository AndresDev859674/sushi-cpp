<div align="center">
<img width="476" height="225" alt="Untitled2" src="repo/logo.svg" />

  # sushi-cpp

</div>

> [!NOTE]
> This project is still a work in progress, although significant progress is being made.

Universal **ATI Sushi 2.0** engine player in **pure C++17 + SDL2 + OpenGL 2.1
(GLSL `#version 120`) + GLM**. Native Linux. No web abstractions, no Rust
dependency, no wgpu/WebGPU, no Vulkan. Runs on legacy pre-2010 OpenGL 2.1 GPUs
as well as newer systems in compatibility mode.

A standalone C++17 reworking of the Sushi-based ATI demos reverse-engineered in
[`gpu-demo-gallery`](https://github.com/arkits/gpu-demo-gallery): **Double
Cross**, **Pipe Dream**, **Toy Shop**, and other Sushi v18/v21 scenes, starting
with ATI Ruby / Double Cross v1.4. The original Rust + wgpu implementations and
`.wgsl` shaders are reference material, not runtime dependencies; this project's
scene shaders are embedded **GLSL `#version 120`**.

<table align="center">
  <tr>
    <td align="center">
      <strong>Double Cross</strong><br>
      <img src="repo/screenshots/1-double-cross.png" width="300">
    </td>
    <td align="center">
      <strong>ToyShop</strong><br>
      <img src="repo/screenshots/1-toyshop.png" width="300">
    </td>
  </tr>
  <tr>
    <td align="center">
      <strong>PipeDream</strong><br>
      <img src="repo/screenshots/1-pipedream.png" width="300">
    </td>
      <td align="center">
      <strong>Cube Test</strong><br>
      <img src="repo/screenshots/1-cube.png" width="300">
    </td>
  </tr>
</table>

## Production build

```sh
meson setup build --buildtype=release
ninja -C build
```

The original-style loading screen is **off by default**. Enable it with the
Meson option:

```sh
meson setup build --buildtype=release -Dloading_screen=true
# or, on an existing build directory:
meson configure build -Dloading_screen=true
ninja -C build
```

When building inside `gpu-demo-gallery`, run `cd sushi-cpp` first. Meson
`cpp_std=c++17`, optimization `-O2`, warnings enabled; no CMake, no handwritten
Makefile. **Build type `release`.** Final artifact: `build/sushi-cpp`.

Dependencies: `sdl2`, `SDL2_mixer`, `gl`, `zlib`, `glm`. Extension function
pointers (shaders, VBO/IBO, S3TC `glCompressedTexImage2D`, FBO,
`glGenerateMipmap`, ...) are loaded at runtime through `SDL_GL_GetProcAddress`,
with `ARB`/`EXT` fallbacks. No GLFW, no GLEW, no GLAD heavy dependency. FBOs,
shadow and post passes degrade gracefully when unsupported; S3TC/DXT falls back
to CPU decoding when `GL_EXT_texture_compression_s3tc` is absent.

## Run

```sh
./build/sushi-cpp [demo] [options]
```

`demo` selects which demo/asset folder to run. Resolved forms:

- a named Sushi demo folder (`double-cross`, `pipedream`, `toy-shop`, `bear`, ...)
  - searched under `sushi-cpp/data/`, `demos/`, `data/`, repo root, ...
- a folder containing `Sushi.ati`, or a folder containing `data/Sushi.ati`
- a path to `Sushi.ati` itself

**Default: `double-cross`.** `SUSHI_ATI=/path/to/Sushi.ati` overrides.
`SUSHI_ROOT=/repo` sets the repository root. `SUSHI_SOUNDTRACK=SceneIntro.mp3`
overrides music file name (mp3/wav/ogg...). Music is looked up beside
`Sushi.ati`, in `Audio/`, `Audio/SceneIntro.mp3`, `SceneIntro.mp3`, ...

### Options

```
--cube            toggleable floating, rotating cube test mode through the Sushi
                  OpenGL2.1/GLSL120 pipeline (same shader, camera, projection,
                  coordinate conventions); hotkey C in-window; nothing else changes
--fly             optional free-fly camera (WASD + mouse); hotkey F toggles
                  fly in-window. WASD move, Q/E down/up, Space up, Ctrl down,
                  Shift sprint, mouse look
--mute            disable audio
--no-shadows      disable shadow-map pass
--no-post         disable FBO post-processing
--chapter N       start at chapter N (1-based)
--start S         start at time S within chapter
--smoke S         render test run for S seconds, then quit
--screenshot F    render a frame to PPM image F, then quit
--width N --height N
--help
```

### Keys

Space pause · Left/Right seek ∓5s · Home restart · 1..9 chapters · F fly ·
C cube toggle · M mute · L logo overlay · Esc quit

### Assets for `double-cross`

Original files (not redistributable, download your own): `Sushi.ati`,
`Logo2.tga`, `Audio/SceneIntro.mp3`. Put them in `sushi-cpp/data/double-cross/`
(or point `SUSHI_ATI` at an original `Sushi.ati`, e.g. inside an original
Double Cross v1.4 install; `Logo2.tga`/`Audio/` are read beside it).

Automated retrieval (Wayback Machine snapshot of ATI-Demo-DoubleCross-v1.4.exe;
needs Python 3 and `7z`):

```sh
python3 scripts/download-double-cross.py            # into data/double-cross/
python3 scripts/download-double-cross.py my-assets  # into my-assets/
```

```sh
./build/sushi-cpp double-cross
./build/sushi-cpp data/double-cross
./build/sushi-cpp data/double-cross/Sushi.ati
./build/sushi-cpp --cube          # no assets needed
```

**Pipe Dream:** original `Sushi.ati` inside `ATI_Radeon-9700_PipeDream-Demo_v1.1`
(or its `Sushi.ati`, `Audio/AnimusicIntro.mp3`); `sushi-cpp pipedream`, or
`SUSHI_ATI=... SUSHI_SOUNDTRACK=AnimusicIntro.mp3`.

Automated retrieval + extraction (original ATI-9700-PipeDream-Demo-v1.1.exe;
`Sushi.ati`, `Audio/AnimusicIntro.mp3`; needs Python 3 and `7z`):

```sh
python3 scripts/download-pipedream.py            # into data/pipedream/
python3 scripts/download-pipedream.py my-assets  # into my-assets/
sushi-cpp pipedream                              # runs data/pipedream if used above
```

**Toy Shop:** original `Sushi.ati`, `Audio/SceneIntro.wav`; `sushi-cpp toy-shop`.

Automated retrieval + extraction (original ati-demo-toyshop-v1.2.exe; `Sushi.ati`,
`Audio/SceneIntro.wav`; needs Python 3 and `7z`):

```sh
python3 scripts/download-toy-shop.py            # into data/toy-shop/
python3 scripts/download-toy-shop.py my-assets  # into my-assets/
sushi-cpp toy-shop                              # runs data/toy-shop if used above
```

**Subsurface Scattering:** original `Sushi.ati`, `Audio/SceneIntro.wav`,
`Audio/SceneLoop.wav`; `sushi-cpp subsurface-scattering`.

Automated retrieval + extraction (original
ATI-Demo-SubsurfaceScattering-v1.4.exe; needs Python 3 and `7z`):

```sh
python3 scripts/download-subsurface-scattering.py
python3 scripts/download-subsurface-scattering.py my-assets
sushi-cpp subsurface-scattering
```

All download scripts share `scripts/sushi_download.py`; pass `--installer FILE`,
or set `LOCAL_INSTALLER` / `SKIP_DOWNLOAD_INSTALLER`, to reuse an installer.

### Shader inventory

Scan original `.ssh` + `.shl` shader sources inside any `Sushi.ati` without
dumping copyrighted shader bodies:

```sh
python3 scripts/list-shaders.py data/double-cross/Sushi.ati
python3 scripts/list-shaders.py data/pipedream/Sushi.ati --json
```

Reports shader variants, passes, properties, stream maps, `UV(...)`, `AppUpdate`,
includes, textures, editable params, defaults, slots and references. Use it to
choose faithful GLSL120 backports.

## What is implemented

**Binary loaders** (`src/loader.hpp`, `src/reader.*`, `src/archive.*`,
`src/mesh.*`, `src/scene.*`, `src/anim.*`, `src/object.*`, `src/texture.*`,
`src/shader_header.*`, `src/path.*`, `src/settings.*`); all little-endian.

- `Sushi.ati`: ordinary ZIP (stored + deflate), case-insensitive names, either
  slash. Files are decompressed **on demand** and the archive is released after
  loading, instead of keeping every file decompressed for the whole run; on
  Linux the ZIP is mapped read-only and used pages are dropped after each file.
  Measured peak RSS (Mesa llvmpipe-class software GL): Double Cross
  **~345 MB** (was ~581 MB), Toy Shop **~180 MB** (was ~327 MB), Pipe Dream
  **~233 MB**; rendered output of the memory changes was byte-identical on the
  tested frames when separated from the independent skinning correction.
  Scene geometry and scene textures are uploaded once and their CPU copies
  dropped; `Objects/*.so2` mesh data is moved, not copied. Locates
  `Scenes/{scene}.ati`, `Objects/*.so2`, `Objects/*.sa2`,
  `Objects/*.ini`, `FlyPaths/*.pth`, `Scripts/*`, `Shaders/*`, `Sushi2.ini`,
  `Globals.ati`. (xz-packed PDPACK1 repacks are not read.)
- **Versioned chunks.** `SOL RUN00 v00.02.01`; Material **v18**
  (`* ATI Sushi 2.0 Material v18 *`, 0x24 magic, u16 indices, plain vec4
  params, track kinds 1-6, 0x32c/0xd0 scene tables, no v21 blocks; Pipe Dream,
  Bear, Chimp, Car Paint, Natural Light, NPR Hatching) vs **v21**
  (`* ATI Sushi 2.0 Material v21 *`, 0x20 magic + flags, u32-optional indices
  when count top bit set, `Edited` animated params, track kinds 1-39, double/
  float bounds, `BLOCKS`, larger scene tables; Double Cross, Toy Shop, Crowd,
  The Assassin, Dangerous Curves, Subsurface Scattering). Scene magic
  `* ATI Sushi 2.0 File v19 *`. Scene reading matches `scene.rs`: header 0x19a,
  17 fixed tables + per-record data, `Edited::readKeys`, `Chunk`, `Group`,
  `Visibility`, `Mirror`, `ParticleDraw`, `readGlobals`. Object `.so2`: textures
  (0x1ed records + mips per face), meshes (200-byte record; shader header;
  frame keys; per-frame per-stream vertex buffers; index buffers; command lists;
  stream arrays; stream maps; params; `Edited`); shader header `* ATI Shader
  File v2 *`, element kinds 0-3/4/5/10/14 (+chimp 7/12/16 tolerance); `dec3n`
  widening; stream maps; `widen`. Animation `.sa2` `SOA RUN00 v00.02.01`: full
  **kind 1-39** bone tracks (`Matrix`, `Affine`, `FixedPosition`,
  `FixedRotation`, `QuatPosition`, `QuatFixedPosition`, `Position5`, double-time,
  visibility, frame-number families; `long` records; shared lead records;
  quaternion + matrix conversions matching `matrix3`/`quaternion`; per-key
  visible/frame/frames; v18 kinds 1-6), morph header, morph meshes, param
  tracks (`SOLVisibility`, kinds 1/2/3), bounds + bound gaps, blocks. Sampling
  matches `sushi-engine`: `Times::locate`, `wrap`, per-bone component lerp,
  `Clip::bones`, `Clip::visible`, `Clip::params`, `Clip::bounds`, `Edited::at`
  (kinds 0/1/3/5/7 etc.). Element `semantic()`, `Draw::texture`, `Draw::lights`,
  `Group::draw_items`, `ChunkStream::attributes`, `indexBufferOf`, mesh flag
  `CASTS`/`RECEIVES`/`TRANSPARENT`/`HIDDEN`. `Globals.ati`, `screenQuads`
  table, `table_112`, `particles` reading. Fly paths `.pth` `v1.0`, optional
  8-number rows, `flag`, `focus`, `fov`, quaternion (x,y,z,w); `FlyPath::length`,
  `sample`. Scene params `Edited`. `Sushi2.ini` `Settings`: `scene`, `quads`,
  `near/far/fov/filmFormat/maxDOFBlurRadius`, fades, `audioIntroOverlap`,
  chapters (`script`/`scriptAppend`, `call`, `POS`, `Objects`, `Lights`,
  quoted names, titles, comments). `Sushi.ini` beside originals is read by
  original Sushi; engine reads `Sushi2.ini` inside `Sushi.ati`, as upstream.
- **Objects + instances** `Objects/{set}.ini`: `Global`/`SGlobal`, `.so2` +
  `.sa2`, `Start(...)`, `End(...)`, `End(Flypath)`, `Start(Frame,n)`,
  `Name(...)`, `NoNormal`, `NoReflect`, `PG_Global` particle systems,
  `morphMeshes` replace object meshes, `moment`. Other per-part
  `Objects(...)`/`Lights(...)` scene sets beyond scene 0 not loaded in the
  simplified player.

**Particles (`.spg`).** `SushiParticles01.03.00` text tree, per-system shader
header, textures and `KeyFrameTexSize` curves are read. `ParticleSystem`,
`Emitter` `EmissionRate` / `Velocity` / `Color` / `Lifetime` / `Size` /
`Rotation` / `TexFrame` / `AddEmitterVelocity`, `Shape` (Ellipsoid, Box,
Cylinder, Torus, Plane), `Transform` (including `.sa2` animation),
`Action` `AttribAnim` / `ConstAccel` / `Damping` / `Wander` / `Kill` /
`ObjectBasedAdvect`, `Param` `Fixed` / `Random` / `KeyFrame` / `Curve` /
`Additive` / `KeyFrameChannel`, `ShaderParameters`, `TextureTile`,
`MaxParticles`, `WarmUp`, `Sort`, `Start`/`End` are simulated at the original
fixed `1/60` s step with the original repeatable RNG. `PG_Global` lines create
the systems, upload their textures, and draw billboards after scene/objects.
**Shader translation:** `pBBVerticalSplashLit_ObjAmb` / `_Additive` now use a
GLSL120 translation of their original HLSL: animated two-frame `tBase` mask
lerp, per-particle aspect/rotation flips, world-space overhead lightmap
coordinate, object-ambient light vectors and back-lighting specular, and the
original tone-mapped output. `pBBDropletsBumpSpecEnvMap` uses its original
`tOpacity` alpha, `ATI2N` bump basis, cube reflection/refraction,
`SiComputeFresnelApprox` and edge terms. `ATI2N` is never treated as base
color. `pBBTexAnimTranslucent` uses its original two-frame texture animation and tone
map. **Still simplified:** `pPSSeedRipples`, `pExplosionSmoke` and other
shaders not yet translated fall back to one billboard shader; original
particle render targets/composites are still not reproduced.

**Loading screen (optional, `-Dloading_screen=true`).** `src/loading.*` draws an original-style startup screen
before the demo begins: near-black background, "ATI DEMO SUITE" / "ATI SUSHI
ENGINE" titles, demo title, status line ("LOADING...", "WARMING CACHES...",
"STARTING..."), a progress bar with percentage, and the "DEMO V0.1 ENGINE V2.3"
/ "(C) 2002 ATI RESEARCH, INC." footer. The strings and roles come from the
original `SushiDX.exe`; the layout is an approximation, not a recovered pixel
layout. A small built-in 5x7 font is used so no original font/asset is needed.

**Morph shapes.** Animation-supplied `morphMeshes` render instead of ordinary
object meshes. `frameKeys`, `frames`, repeat time, `locate`, `tween`, per-vertex
`pos/normal/tangent/binormal/UV/color` CPU blending between consecutive stored
shape keys are implemented; **CPU-side simplification**, verified to improve
original-vs-port output on Double Cross BombProjector / DataProjector /
Parachute tested frames. Original additive `Weighted`, `weighted_shape`,
`strongest shapes`, `MorphWeight`, `SOLMorphWeightsADB`, `Morph` shader
blending, `morphlerp0/1`, multi-stream shape selection + original per-chapter
scope are not implemented.
- **Mirrors + reflections.** Scene `Mirror` records are parsed (`plane`, 16-float
  reflection matrix, three visibility sets). The floor mirror (number 1) is
  rendered each frame into a 512x384 `cReflection`-sized color+depth target with
  the mirrored view matrix; `rFloor`/`rTable` shaders sample it with
  screen-projected coordinates, a bump-perturbed normal and
  `SiComputeFresnelApprox`. The reflected target is verified nonblack. Script
  render-target switching between floor/table/window reflections and their
  multipass blends is not implemented; mirror surfaces are not spliced into the
  main transparent list yet.
- **Textures.** Sushi embedded formats `L8`, `Argb8`, `Xrgb8`, `Dxt1`, `Dxt5`,
  `Abgr16`, `V16u16`, `A2r10g10b10`, `S8888` (toy-shop), `Ati2n`, `Ati1n`,
  unknown/empty alias records, per-face mip chains; **S3TC/DXT**: `Dxt1`
  (BC1), `Dxt5` (BC3) upload compressed via **`glCompressedTexImage2D`** when
  `GL_EXT_texture_compression_s3tc` + 4-aligned sizes; `Ati1n`/`Ati2n` (BC4/
  BC5) + `Dxt3` (DDS BC2) + DXT CPU decode fallback; `Dxt1`/`Dxt3`/`Dxt5`
  **DDS** (FourCC DXT1/DXT3/DXT5, BC4U/BC5U/ATI1/ATI2, uncompressed
  24/32-bit/L8, mips); **TGA**: uncompressed type 2 (24/32-bit), type 3
  (grayscale), type 10 RLE, origin flip; `Argb8` BGRA conversion; cube maps
  (6 faces) loaded (rendered only as 2D base when 2D); UV **V-axis flip**
  (`1.0 - v`) for OpenGL bottom-up vs Sushi/D3D top-left; projection **depth
  range [0,1] -> [-1,1]**; right-handed projection; D3D9 clockwise front faces
  (`glFrontFace(GL_CW)`); renderer works in gamma space like original.
- **Camera.** `Lens::projection` (horizontal FOV, aspect window policy, near/
  far; converted to OpenGL NDC); `Camera::on_path` Catmull-Rom spline through
  30 Hz samples, `flag` cuts, quaternion alignment, `fov` per shot, `focus`,
  `sample`, `length`, clamped time; `Camera::view`; chapter `Part` selection;
  `Orbit`; `FreeFly` (WASD + mouse); `sceneLighting`.
- **Rendering.** Simplified single-pass GLSL120 scene shader + shadow + post; per-draw base texture slot
  scan (`tBase`, `tBaseMap`, `tDiffuse`, `tColor`, ...); `cBaseColor`,
  `cDiffuseColor`, `cSpecularColor`, `fShininess`, `fOpacity`, `cEmissive...`
  params; opaque + transparent passes (sorted); **skeletal animation**: up to
  100 bone palette, 4 weights/indices, per-draw `slots` (command op1),
  `palette = pose(t)` (original bone matrix, no inverse bind pose), `SiSkinning` formula; `CASTS` /
  `RECEIVES` / `TRANSPARENT` / `HIDDEN`; scene lights read (position,
  direction, color, intensity, spot, range; strongest key + fills); ambient;
  diffuse + specular; instance time; `Clip::visible`; `Geometry`, `SceneDraw`,
  `SceneItem`. Per-draw `Edited` + mesh shader params (op3 + `m.params`):
  `cBaseColor`, `cDiffuseColor`, `cDiffuse`, `cColor`, `cBase`, `cTint`,
  `vColor`, `vBaseColor`, `cSpecularColor`, `cSpecular`, `fShininess`,
  `fSpecularPower`, `specularPower`, `fSpecularExponent`, `fSpecularScale`,
  `fSpecular`, `cEmissiveColor`, `cEmissive`, `cSelfIllum`, `fGlow*`,
  `fOpacity`, `fAlpha`, `fAlphaScale`, `fTransparency`, `fBumpScale`,
  `vBumpScale`, `bumpScale`, `fNormalScale`, ...; simplified **tangent-space
  bump/normal mapping** (`tBump`, `tBumpMap`, `tNormal`, `tNormalMap`,
  `tNormalBump`, `tDetailNormals`, `tNoiseBump`, `tPuddleNormals`;
  `SiComputeNormalATI2N`-style); simplified **lightmap** (`tLightMap`,
  `tLightmap`, `tSecondaryLightMap`, `tLight`, `tOpacity`, `tBaseLit`, ...);
  **Shader-specific `ShaderMode` backports** in addition to simplified shared
  lighting: `oSolidColorSk`; `oBaseFullBrightSk` `Normal*` including original
  `cBase*2` + `ToneMapHDRColor`, `fGlowAmount`, no-lighting + clearing unused
  params; `oGasSignAnimFullBrightSk` `Normal*` `(1-.5*glow)*cBase*.25`;
  `oSkyDomeDOF` unlit; `sLightmapDOF` + `oLightmapSkDOF` lightmap-only;
  `sLightRod` unlit `incandescent + cBase`. Multi-UV / FastRT / render-target /
  `oLampLightFlareSk`/`oStreetLightFlareSk` additive flare
  `ToneMapHDRColor(vColor*cFlare)` with `fBrightness`, `oLampLightBulbSk`
  `4*cBaseColor`, `oLampGlass*` mapped to the environment-glass mode. DOF /
  original per-object Glow / reflection variants are not claimed.
  **`Logo2.tga` overlay**
  (including Rhinofx logo; `L`); remaining lighting/shading simplified.
  **Shadow pass**: FBO shadow map
  from first scene spot light (or fallback sun), `u_shadow_matrix`, shadow
  depth render + shadow factor in fragment; disable with `--no-shadows`.
  **Post-processing**: scene rendered into FBO then fullscreen present;
  `present.wgsl` -> `kPresentFragment`, `copy.wgsl` -> `kCopyFragment`,
  `overlay.wgsl` -> `kOverlay*`; opaque output (alpha holds no shadow data in
  simplified path); disable with `--no-post`.
- **Show state machine.** Chapters + durations from FlyPaths; `go`, `setTime`,
  `advance`, pause, seek, chapter keys, `takeRestart`, `takeSeek`, fades;
  per-chapter restart sync; chapter titles.
- **Audio.** SDL2_mixer soundtrack; scene/chapter restart sync; pause; seek;
  mute; `SceneIntro.mp3` (`SceneIntro.wav`/`AnimusicIntro.mp3`/other `Audio/*`
  fallbacks); original music beside `Sushi.ati`.
- **Floating cube test.** `--cube` / hotkey C: self-contained `FloatingCube`;
  canonical 24-vertex cube, per-face normals + UVs, checkerboard texture;
  floating + rotating; same `SushiEngine::render` shader/camera/projection
  path; no changes to standard playback when disabled. Cube test also proves
  ambient + diffuse response; `--cube` does not require demo assets.

## Shader translation (WGSL/HLSL/D3D9 -> GLSL `#version 120`)

Original scene shaders inside `Sushi.ati` are ATI Sushi HLSL; this port uses a
compatible simplified shader, not a full HLSL recompiler. The required
`sushi-engine` WGSL shaders are translated:

| original | translation |
|---|---|
| `copy.wgsl` `vs/fs` fullscreen triangle + `textureSample` | `kPresentVertex` + `kCopyFragment`, UV remap for GL bottom-up; fullscreen *quad* instead of `@builtin(vertex_index)` triangle (GLSL120 has no `gl_VertexID`) |
| `present.wgsl` `vs`, `fs` (`fs_srgb` not used; gamma-space pipeline) | `kPresentVertex` + `kPresentFragment`; `.rgb`, opaque `1.0`; `1.0 - uv.y` orientation for GL; GLSL120 `attribute`/`varying`, `texture2D`, `gl_FragColor` |
| `overlay.wgsl` `vs/fs` | `kOverlayVertex` + `kOverlayFragment`; `a_pos`,`a_uv`,`a_color`; `texture2D(image,uv) * color`; GLSL120 |

Skinning shader structure follows `SiSkinning.shl` `SiSkin4x4` / `SiSkin3x3`
(4 bones; `a_blendweight`, `a_blendindices`; `u_bones[MAX_BONES]`; `MAX_BONES`
up to 100 clamped to hardware `GL_MAX_VERTEX_UNIFORM_COMPONENTS`, >=8).
**WebGPU/D3D -> OpenGL fixes:** projection `z [0,1] -> [-1,1]`
(`Lens::toOpenGL`, i.e. `z_gl = 2 z_wgpu - w`); texture V orientation
(`1.0 - v`, D3D/Sushi top-left vs OpenGL bottom-left); row-vector Sushi
matrices converted to column-major GLM; transposed `matrix3`; D3D9 clockwise
front; D3DCOLOR BGRA; `short4n`/`dec3n` widening for `kind 10/14`. GLSL120:
`attribute`, `varying`, `gl_FragColor`, `texture2D`, `#version 120`; no
GLSL3.3+ features.

## Simplifications (honest scope notes)

This is a faithful loader + renderer skeleton, not a pixel-perfect reproduction.
Not implemented vs upstream: original HLSL multi-pass shader recompilation and
shader-parameter blocks; Lua `.sds` frame scripting (`Sushi2.ini` picks scene
set + fly path; rendering is scene + objects + cube); full multipass
targets/depth-of-field/original per-object glow (a global bright-pass bloom
approximation is implemented); shadow map quality; scene-local
post-processing; full script-driven per-mirror reflection targets; scene `Lights(...)` per-part switching; `FastRT`
light textures; light *animation* sampling; object-ambient lighting details;
remaining original additive morph shape weights (`Weights`, `weighted_shape`,
strongest shapes, `MorphWeight`, `SOLMorphWeightsADB`, `Morph` shader
blending, `morphlerp0/1`, multi-stream shape selection); original `pBB*`
particle shaders and particle render targets (`.spg` simulation is
implemented); Lua `.sds` scripting; `dec3n` GPU widening (implemented on load); extra
texture formats rendering (half float, snorm, 10-bit, PCA `S8888` are *loaded*;
rendered as converted RGBA8); external `.so2` `.sa2` in `morphMeshes`; chapter
`jumps`; overlays
beyond `Logo2.tga` (chip logo / font); scene-specific render
scripts per chapter part; `Lights()`; full multipass `DrawReflections`; `DrawQuad`;
scene `Globals.ati` pictures. `renderCube()` convenience delegates to `render`
with a cube `DrawCall`. Rendering picks sensible renderable streams when a
mesh's multi-stream map can't be reproduced. Simplified lightmap + bump use
base-UV; separate `UV(Bump)`, `UV(Opacity)`, `UV(LightMap)`, multi-UV sets and
scene-compiler UV assignments are not fully reproduced.

## Provenance

Format readers, scene logic, shaders and engine structure were cross-checked
against the original Rust + wgpu ports in
[`gpu-demo-gallery`](https://github.com/arkits/gpu-demo-gallery), especially
`demos/double-cross`, `demos/pipedream`, `demos/toy-shop`, `demos/bear`,
`demos/chimp`, `demos/car-paint`, `demos/crowd`, `demos/the-assassin`,
`demos/dangerous-curves`, `demos/subsurface-scattering`, `demos/natural-light`
and `demos/npr-hatching`. **No upstream Rust source or `.wgsl` shader is used at
runtime, modified, or required to build.**

## Source map

`src/main.cpp` CLI/SDL/events · `src/renderer.*` SushiEngine · `src/gl.*`
OpenGL2.1 · `src/shaders.hpp` embedded GLSL120 · `src/cube.*` floating cube ·
`src/audio.*` SDL2_mixer · `src/show.*` chapters/clock · `src/loader.hpp`
loader umbrella · `src/{reader,archive,mesh,scene,anim,object,texture,...}.*`
formats · `tests/test_loader.cpp` · `scripts/download-*.py`.

## License

The **C++17 source code in this folder is MIT licensed**; see [`LICENSE`](LICENSE).
`meson.build` declares `license: 'MIT'`.

Original ATI/Sushi demo assets are **not** included and are **not** covered by
this MIT license. Original files (ATI, Animusic, Rhinofx, etc.) are copyrighted;
obtain and use them only if your own license permits. The MIT grant covers only
the original code in this folder, not upstream game assets, original demo
executables, screenshots, music, models, textures, shaders, or other materials.
No redistribution of ATI/Animusic/Rhinofx material is implied; original asset
licenses remain with their rights holders. Source references in
[`gpu-demo-gallery`](https://github.com/arkits/gpu-demo-gallery) keep their own
licenses and are not required at runtime.
