if(TARGET fathom_cyberpunk OR NOT WIN32)
  return()
endif()

set(CP_SRC ${CMAKE_CURRENT_LIST_DIR})

add_library(fathom_cyberpunk SHARED
  ${CP_SRC}/ingame/main.cpp
  ${CP_SRC}/ingame/log.cpp
  ${CP_SRC}/ingame/overlay.cpp
  ${CP_SRC}/game/red.cpp
  ${CP_SRC}/game/hooks.cpp
  ${CP_SRC}/game/native.cpp
  ${CP_SRC}/game/tweak.cpp
  ${CP_SRC}/game/util.cpp
  ${CP_SRC}/game/game.cpp
  ${CP_SRC}/game/player.cpp
  ${CP_SRC}/game/movement.cpp
  ${CP_SRC}/game/weapons.cpp
  ${CP_SRC}/game/aim.cpp
  ${CP_SRC}/game/progression.cpp
  ${CP_SRC}/game/world.cpp
  ${CP_SRC}/map/archive.cpp
  ${CP_SRC}/map/cr2w.cpp
  ${CP_SRC}/map/mapdata.cpp
  ${CP_SRC}/map/pins.cpp
  ${CP_SRC}/map/raster.cpp
  ${CP_SRC}/map/labels.cpp
  ${CP_SRC}/game/mapgame.cpp
  ${CP_SRC}/core/cyberpunk_features.cpp
  ${minhook_SOURCE_DIR}/src/buffer.c
  ${minhook_SOURCE_DIR}/src/hook.c
  ${minhook_SOURCE_DIR}/src/trampoline.c
  ${minhook_SOURCE_DIR}/src/hde/hde64.c
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx12.cpp)
target_include_directories(fathom_cyberpunk PRIVATE ${CP_SRC} ${minhook_SOURCE_DIR}/include)
target_compile_definitions(fathom_cyberpunk PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(fathom_cyberpunk PRIVATE fathom_ui d3d11 d3d12 dxgi version)
set_target_properties(fathom_cyberpunk PROPERTIES
  OUTPUT_NAME fathom_cyberpunk
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>)
if(MSVC)
  target_compile_options(fathom_cyberpunk PRIVATE /Zi /EHa)
  target_link_options(fathom_cyberpunk PRIVATE /DEBUG /PDBALTPATH:fathom_cyberpunk.pdb /OPT:REF /OPT:ICF)
endif()
