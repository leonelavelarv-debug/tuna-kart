# Tuna Kart: Tuna GX en lugar de Aurora + Dawn.
#
# La copia para Tuna no trae aurora-main: los gráficos, la ventana, el bucle
# de cuadro, los eventos y los mandos son de Tuna (tuna_gx_core + renderer
# GLES + host SDL2), y los tipos del SDK que usa el runtime están en
# runtime/include/dolphin. El runtime y los productos enlazan mkw::tuna_gfx.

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
target_compile_definitions(mkw_tuna_gfx INTERFACE MKW_TUNA_GX=1)
add_library(mkw::tuna_gfx ALIAS mkw_tuna_gfx)

message(STATUS "Gráficos: Tuna GX (GLES 3.2 + SDL2), sin Aurora ni Dawn")
