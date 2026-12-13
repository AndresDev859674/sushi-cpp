project(
  'sushi-cpp',
  ['c', 'cpp'],
  version: '0.1.0',
  license: 'MIT',
  default_options: [
    'c_std=c11',
    'cpp_std=c++17',
    'optimization=2',
    'warning_level=2',
    'werror=false',
    'b_ndebug=false',
  ],
)

cpp = meson.get_compiler('cpp')

# --- dependencies ------------------------------------------------------------
sdl2 = dependency('sdl2')
sdl2_mixer = dependency('SDL2_mixer')
gl = dependency('gl')
zlib = dependency('zlib')

# GLM (header-only)
glm_dep = dependency('glm', required: false)
if not glm_dep.found()
  glm_dep = declare_dependency(include_directories: include_directories('/usr/include'))
endif

math = cpp.find_library('m', required: false)

# --- sources -----------------------------------------------------------------
# Shader management is split by role under shaders/: common GLSL building
# blocks, includes/ helpers, registry/ lookup, and demos/legacy/ backports.
sushi_sources = files(
  'src/reader.cpp',
  'src/archive.cpp',
  'src/shader_header.cpp',
  'src/mesh.cpp',
  'src/scene.cpp',
  'src/anim.cpp',
  'src/object.cpp',
  'src/texture.cpp',
  'src/path.cpp',
  'src/camera.cpp',
  'src/settings.cpp',
  'src/gl.cpp',
  'src/renderer.cpp',
  'src/cube.cpp',
  'src/particles.cpp',
  'src/audio.cpp',
  'src/show.cpp',
  # C helpers shared by the shader modules.
  'shaders/common/glsl.c',
  'shaders/includes/si_math.c',
  'shaders/includes/si_skinning.c',
  'shaders/includes/si_obj_amb_light.c',
  'shaders/includes/si_filter.c',
  'shaders/includes/si_depth_of_field.c',
  'shaders/toyshop/includes/hdr_lightmap.c',
  'shaders/toyshop/includes/fog.c',
  'shaders/toyshop/includes/normal.c',
  'shaders/toyshop/includes/reflection.c',
  'shaders/registry/shader_mode_glsl.c',
  # Shader source builders.
  'shaders/common/scene_vertex.cpp',
  'shaders/common/scene_fragment.cpp',
  'shaders/common/shadow.cpp',
  'shaders/common/fullscreen.cpp',
  'shaders/common/particles.cpp',
  # C++ lookup/dispatch layer.
  'shaders/registry/shader_name.cpp',
  'shaders/registry/shader_mode.cpp',
  'shaders/registry/shader_hints.cpp',
  'shaders/registry/shader_registry.cpp',
  # Per-shader legacy backports.
  'shaders/demos/legacy/solid_color.cpp',
  'shaders/demos/legacy/full_bright.cpp',
  'shaders/demos/legacy/unlit.cpp',
  'shaders/demos/legacy/lightmap.cpp',
  'shaders/demos/legacy/env_glass.cpp',
  'shaders/demos/legacy/reflections.cpp',
  'shaders/demos/legacy/lamps.cpp',
  'shaders/demos/legacy/light_cone.cpp',
  # Toy Shop shader modules.
  'shaders/toyshop/g_wireframe.cpp',
  'shaders/toyshop/o_base_lightmap.cpp',
  'shaders/toyshop/o_street_puddles.cpp',
  'shaders/toyshop/o_sidewalk_refl.cpp',
)

if get_option('loading_screen')
  sushi_sources += files('src/loading.cpp')
  add_project_arguments('-DSUSHI_LOADING_SCREEN=1', language: 'cpp')
endif

sushi_inc = include_directories('src', 'shaders')

# Source directory for asset resolution during in-repo runs.
add_project_arguments('-DSUSHI_SOURCE_DIR="' + meson.current_source_dir() + '"', language: 'cpp')

sushi_lib = static_library(
  'sushi',
  sushi_sources,
  include_directories: sushi_inc,
  dependencies: [sdl2, sdl2_mixer, gl, zlib, glm_dep, math],
)

sushi_dep = declare_dependency(
  link_with: sushi_lib,
  include_directories: sushi_inc,
  dependencies: [sdl2, sdl2_mixer, gl, zlib, glm_dep, math],
)

executable(
  'sushi-cpp',
  'src/main.cpp',
  dependencies: [sushi_dep, sdl2, sdl2_mixer, gl, zlib, glm_dep],
  install: true,
)

# --- tests -------------------------------------------------------------------
if get_option('tests')
  test_loader = executable(
    'test-loader',
    'tests/test_loader.cpp',
    dependencies: [sushi_dep, sdl2, sdl2_mixer, gl, zlib, glm_dep],
  )
  test('loader', test_loader)
endif
