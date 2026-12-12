project(
  'sushi-cpp',
  'cpp',
  version: '0.1.0',
  license: 'MIT',
  default_options: [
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
)

if get_option('loading_screen')
  sushi_sources += files('src/loading.cpp')
  add_project_arguments('-DSUSHI_LOADING_SCREEN=1', language: 'cpp')
endif

sushi_inc = include_directories('src')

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
