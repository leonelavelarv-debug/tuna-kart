# Tuna Kart: Tuna GX en lugar de Aurora + Dawn.
#
# Los objetivos aurora::gx/pad/si/vi/mtx que enlazan el runtime y los
# productos (cmake/RuntimeLibrary.cmake, cmake/PublicProducts.cmake) pasan a
# ser alias de mkw_tuna_gfx: la GPU de Tuna (tuna_gx_core + renderer GLES +
# ventana SDL2). Así esos archivos no cambian. De aurora-main solo quedan los
# encabezados del SDK (dolphin/*.h, solo declaraciones); no se compila nada.

set(TUNA_GX_DIR "${CMAKE_CURRENT_LIST_DIR}/../../tuna_gx" CACHE PATH
    "Biblioteca tuna_gx de Tuna Kart (fetch_sources.sh la copia junto a WiiCompiled)")
if(NOT EXISTS "${TUNA_GX_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "No encontré tuna_gx en ${TUNA_GX_DIR}: corre scripts/fetch_sources.sh de Tuna Kart")
endif()

set(TUNA_GX_NO_TESTS ON CACHE BOOL "" FORCE)
set(TUNA_GX_GL ON CACHE BOOL "" FORCE)
add_subdirectory("${TUNA_GX_DIR}" "${CMAKE_BINARY_DIR}/tuna_gx")

add_library(mkw_tuna_gfx INTERFACE)
target_link_libraries(mkw_tuna_gfx INTERFACE tuna_gx_host)
target_include_directories(mkw_tuna_gfx SYSTEM INTERFACE "${MKW_AURORA_DIR}/include")
target_compile_definitions(mkw_tuna_gfx INTERFACE MKW_TUNA_GX=1)
foreach(_tuna_alias gx pad si vi mtx)
    add_library(aurora::${_tuna_alias} ALIAS mkw_tuna_gfx)
endforeach()
unset(_tuna_alias)

message(STATUS "Gráficos: Tuna GX (GLES 3.2 + SDL2), sin Aurora ni Dawn")
