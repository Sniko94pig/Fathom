if(TARGET fathom_schedule1 OR NOT WIN32)
  return()
endif()

set(S1_SRC ${CMAKE_CURRENT_LIST_DIR})

add_library(fathom_schedule1 SHARED
  ${S1_SRC}/ingame/main.cpp
  ${S1_SRC}/ingame/il2cpp.cpp
  ${S1_SRC}/ingame/unity.cpp
  ${S1_SRC}/ingame/game.cpp
  ${S1_SRC}/ingame/player.cpp
  ${S1_SRC}/ingame/money.cpp
  ${S1_SRC}/ingame/production.cpp
  ${S1_SRC}/ingame/world.cpp
  ${S1_SRC}/ingame/vehicles.cpp
  ${S1_SRC}/ingame/weapons.cpp
  ${S1_SRC}/ingame/npcs.cpp
  ${S1_SRC}/ingame/esp.cpp
  ${S1_SRC}/ingame/spawn.cpp
  ${S1_SRC}/ingame/map.cpp
  ${S1_SRC}/ingame/base.cpp
  ${S1_SRC}/ingame/editor.cpp
  ${S1_SRC}/ingame/customers.cpp
  ${S1_SRC}/ingame/casino.cpp
  ${S1_SRC}/ingame/overlay.cpp
  ${S1_SRC}/ingame/log.cpp
  ${S1_SRC}/core/schedule1_features.cpp
  ${minhook_SOURCE_DIR}/src/buffer.c
  ${minhook_SOURCE_DIR}/src/hook.c
  ${minhook_SOURCE_DIR}/src/trampoline.c
  ${minhook_SOURCE_DIR}/src/hde/hde64.c
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp)
target_include_directories(fathom_schedule1 PRIVATE ${S1_SRC} ${minhook_SOURCE_DIR}/include)
target_compile_definitions(fathom_schedule1 PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(fathom_schedule1 PRIVATE fathom_ui d3d11 dxgi)
set_target_properties(fathom_schedule1 PROPERTIES
  OUTPUT_NAME fathom_schedule1
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>)
if(MSVC)
  target_compile_options(fathom_schedule1 PRIVATE /Zi /EHa)
  target_link_options(fathom_schedule1 PRIVATE /DEBUG /PDBALTPATH:fathom_schedule1.pdb /OPT:REF /OPT:ICF)
endif()
