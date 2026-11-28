# Tuna GX: la GPU de Tuna como biblioteca para el runtime de WiiCompiled.
# Sale de GalaxyQuest (dominio público) con los cambios de Tuna para la
# Mali-G31, copiada aquí: no depende del repo tuna.
#
#   tuna_gx_core  intérprete de comandos GX + grabador de cuadros + pipe
#   tuna_gx_gl    renderer GLES 3.2 (EGL)
#   tuna_gx_host  ventana SDL2 + presentación (tuna_host.h)
add_library(tuna_gx_core STATIC
  src/gpu_cp.cpp
  src/gx_recorder.cpp
  src/tex_decode.cpp
  src/pipe.cpp
  src/port_shim.cpp
  src/tuna_stats.cpp)
target_include_directories(tuna_gx_core PUBLIC include src)
target_compile_definitions(tuna_gx_core PUBLIC TARGET_PC=1 TUNA_KNULLI=1)
target_compile_features(tuna_gx_core PUBLIC cxx_std_20)
target_link_libraries(tuna_gx_core PUBLIC ${CMAKE_DL_LIBS})
set_target_properties(tuna_gx_core PROPERTIES POSITION_INDEPENDENT_CODE ON UNITY_BUILD OFF)

# Renderer GLES (hilo principal + hilo de preparación) y la ventana.
option(TUNA_GX_GL "Compila el renderer GLES de Tuna y su ventana SDL2" ON)
if(TUNA_GX_GL)
  find_package(Threads REQUIRED)
  # GLES/EGL: los del sistema (Mesa en la PC, libmali en la consola).
  # TUNA_GLES_INCLUDE_DIR permite apuntar a encabezados de Khronos sueltos.
  set(TUNA_GLES_INCLUDE_DIR "" CACHE PATH "Encabezados GLES3/EGL/KHR (vacío: los del sistema)")
  find_library(TUNA_GLESV2_LIBRARY NAMES GLESv2 mali)
  find_library(TUNA_EGL_LIBRARY NAMES EGL mali)
  if(NOT TUNA_GLESV2_LIBRARY OR NOT TUNA_EGL_LIBRARY)
    message(WARNING "tuna_gx: no encontré libGLESv2/libEGL; se enlaza por nombre (instala libgles2-mesa-dev libegl1-mesa-dev)")
    set(TUNA_GLESV2_LIBRARY GLESv2)
    set(TUNA_EGL_LIBRARY EGL)
  endif()

  add_library(tuna_gx_gl STATIC src/gl_renderer.cpp src/gl_shadergen.cpp)
  target_link_libraries(tuna_gx_gl PUBLIC tuna_gx_core ${TUNA_GLESV2_LIBRARY} ${TUNA_EGL_LIBRARY} Threads::Threads)
  if(TUNA_GLES_INCLUDE_DIR)
    target_include_directories(tuna_gx_gl SYSTEM PUBLIC "${TUNA_GLES_INCLUDE_DIR}")
  endif()
  set_target_properties(tuna_gx_gl PROPERTIES POSITION_INDEPENDENT_CODE ON UNITY_BUILD OFF)

  # SDL2: el del sistema (KNULLI lo trae; en WSL libsdl2-dev).
  if(NOT TARGET tuna::sdl2)
    find_package(SDL2 CONFIG QUIET)
    if(TARGET SDL2::SDL2)
      add_library(tuna_sdl2 INTERFACE)
      target_link_libraries(tuna_sdl2 INTERFACE SDL2::SDL2)
    else()
      find_package(PkgConfig REQUIRED)
      pkg_check_modules(TUNA_SDL2 REQUIRED IMPORTED_TARGET sdl2)
      add_library(tuna_sdl2 INTERFACE)
      target_link_libraries(tuna_sdl2 INTERFACE PkgConfig::TUNA_SDL2)
    endif()
    add_library(tuna::sdl2 ALIAS tuna_sdl2)
  endif()

  add_library(tuna_gx_host STATIC src/host.cpp)
  target_link_libraries(tuna_gx_host PUBLIC tuna_gx_gl tuna::sdl2 ${CMAKE_DL_LIBS})
  set_target_properties(tuna_gx_host PROPERTIES POSITION_INDEPENDENT_CODE ON UNITY_BUILD OFF)
endif()

# Prueba sin GPU: flujo de comandos -> cuadro grabado.
if(NOT TUNA_GX_NO_TESTS)
  add_executable(tuna_gx_selftest tests/tuna_gx_selftest.cpp tests/no_gl_stub.cpp)
  target_link_libraries(tuna_gx_selftest PRIVATE tuna_gx_core)
  add_test(NAME tuna_gx_selftest COMMAND tuna_gx_selftest)
endif()
