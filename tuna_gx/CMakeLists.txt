# Tuna GX: la GPU de Tuna como biblioteca para el runtime de WiiCompiled.
# Sale de GalaxyQuest (dominio público) con los cambios de Tuna para la
# Mali-G31, copiada aquí: no depende del repo tuna.
add_library(tuna_gx_core STATIC
  src/gpu_cp.cpp
  src/gx_recorder.cpp
  src/tex_decode.cpp
  src/pipe.cpp
  src/port_shim.cpp)
target_include_directories(tuna_gx_core PUBLIC include src)
target_compile_definitions(tuna_gx_core PUBLIC TARGET_PC=1 TUNA_KNULLI=1)
target_compile_features(tuna_gx_core PUBLIC cxx_std_20)

# Renderer GLES (hilo principal + hilo de preparación).
option(TUNA_GX_GL "Compila el renderer GLES de Tuna" ON)
if(TUNA_GX_GL)
  add_library(tuna_gx_gl STATIC src/gl_renderer.cpp src/gl_shadergen.cpp)
  target_link_libraries(tuna_gx_gl PUBLIC tuna_gx_core GLESv2 EGL pthread)
endif()

# Prueba sin GPU: flujo de comandos -> cuadro grabado.
add_executable(tuna_gx_selftest tests/tuna_gx_selftest.cpp tests/no_gl_stub.cpp)
target_link_libraries(tuna_gx_selftest PRIVATE tuna_gx_core)
add_test(NAME tuna_gx_selftest COMMAND tuna_gx_selftest)
