if(TARGET fathom_totf OR NOT WIN32)
  return()
endif()

set(TOTF_SRC ${CMAKE_CURRENT_LIST_DIR})

add_library(fathom_totf SHARED
  ${TOTF_SRC}/ingame/main.cpp
  ${TOTF_SRC}/ingame/mono.cpp
  ${TOTF_SRC}/ingame/unity.cpp
  ${TOTF_SRC}/ingame/log.cpp
  ${TOTF_SRC}/ingame/game.cpp
  ${TOTF_SRC}/ingame/totf.cpp
  ${TOTF_SRC}/ingame/hud.cpp
  ${TOTF_SRC}/ingame/core.cpp
  ${TOTF_SRC}/ingame/fight.cpp
  ${TOTF_SRC}/ingame/defense.cpp
  ${TOTF_SRC}/ingame/spam.cpp
  ${TOTF_SRC}/ingame/world.cpp
  ${TOTF_SRC}/vr/gfx.cpp
  ${TOTF_SRC}/vr/quad.cpp
  ${TOTF_SRC}/vr/panel.cpp
  ${TOTF_SRC}/vr/panel_ui.cpp
  ${TOTF_SRC}/vr/sound.cpp
  ${TOTF_SRC}/core/thrillofthefight_features.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp)
target_include_directories(fathom_totf PRIVATE ${TOTF_SRC})
target_compile_definitions(fathom_totf PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(fathom_totf PRIVATE fathom_ui d3d11 dxgi)
set_target_properties(fathom_totf PROPERTIES
  OUTPUT_NAME fathom_totf
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>)
if(MSVC)
  target_compile_options(fathom_totf PRIVATE /Zi /EHa)
  target_link_options(fathom_totf PRIVATE /DEBUG /PDBALTPATH:fathom_totf.pdb /OPT:REF /OPT:ICF)
endif()
