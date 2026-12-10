if(TARGET fathom_gorillatag OR NOT WIN32)
  return()
endif()

set(GT_SRC ${CMAKE_CURRENT_LIST_DIR})

add_library(fathom_gorillatag SHARED
  ${GT_SRC}/ingame/main.cpp
  ${GT_SRC}/ingame/mono.cpp
  ${GT_SRC}/ingame/unity.cpp
  ${GT_SRC}/ingame/log.cpp
  ${GT_SRC}/ingame/game.cpp
  ${GT_SRC}/ingame/gt.cpp
  ${GT_SRC}/ingame/hud.cpp
  ${GT_SRC}/ingame/hud_draw.cpp
  ${GT_SRC}/ingame/movement.cpp
  ${GT_SRC}/ingame/tagging.cpp
  ${GT_SRC}/ingame/esp.cpp
  ${GT_SRC}/ingame/visual.cpp
  ${GT_SRC}/ingame/players.cpp
  ${GT_SRC}/ingame/roster.cpp
  ${GT_SRC}/ingame/soundpage.cpp
  ${GT_SRC}/ingame/rooms.cpp
  ${GT_SRC}/ingame/roompage.cpp
  ${GT_SRC}/ingame/names.cpp
  ${GT_SRC}/ingame/audio.cpp
  ${GT_SRC}/ingame/picker.cpp
  ${GT_SRC}/ingame/keys.cpp
  ${GT_SRC}/ingame/cosmetics.cpp
  ${GT_SRC}/ingame/cospage.cpp
  ${GT_SRC}/ingame/refresh.cpp
  ${GT_SRC}/vr/gfx.cpp
  ${GT_SRC}/vr/quad.cpp
  ${GT_SRC}/vr/panel.cpp
  ${GT_SRC}/vr/panel_ui.cpp
  ${GT_SRC}/vr/sound.cpp
  ${GT_SRC}/core/gorillatag_features.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp)
target_include_directories(fathom_gorillatag PRIVATE ${GT_SRC})
target_compile_definitions(fathom_gorillatag PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(fathom_gorillatag PRIVATE fathom_ui d3d11 dxgi)
set_target_properties(fathom_gorillatag PROPERTIES
  OUTPUT_NAME fathom_gorillatag
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>)
if(MSVC)
  target_compile_options(fathom_gorillatag PRIVATE /Zi /EHa)
  target_link_options(fathom_gorillatag PRIVATE /DEBUG /PDBALTPATH:fathom_gorillatag.pdb /OPT:REF /OPT:ICF)
endif()
