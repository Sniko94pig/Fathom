if(TARGET fathom_theforest OR NOT WIN32)
  return()
endif()

set(TF_SRC ${CMAKE_CURRENT_LIST_DIR})

add_library(fathom_theforest SHARED
  ${TF_SRC}/ingame/main.cpp
  ${TF_SRC}/ingame/mono.cpp
  ${TF_SRC}/ingame/unity.cpp
  ${TF_SRC}/ingame/game.cpp
  ${TF_SRC}/ingame/player.cpp
  ${TF_SRC}/ingame/combat.cpp
  ${TF_SRC}/ingame/build.cpp
  ${TF_SRC}/ingame/world.cpp
  ${TF_SRC}/ingame/items.cpp
  ${TF_SRC}/ingame/more.cpp
  ${TF_SRC}/ingame/npc.cpp
  ${TF_SRC}/ingame/icons.cpp
  ${TF_SRC}/ingame/overlay.cpp
  ${TF_SRC}/ingame/log.cpp
  ${TF_SRC}/core/theforest_features.cpp
  ${TF_SRC}/maps/maps.rc
  ${minhook_SOURCE_DIR}/src/buffer.c
  ${minhook_SOURCE_DIR}/src/hook.c
  ${minhook_SOURCE_DIR}/src/trampoline.c
  ${minhook_SOURCE_DIR}/src/hde/hde64.c
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp)
target_include_directories(fathom_theforest PRIVATE ${TF_SRC} ${minhook_SOURCE_DIR}/include)
target_compile_definitions(fathom_theforest PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(fathom_theforest PRIVATE fathom_ui d3d11 dxgi)
set_target_properties(fathom_theforest PROPERTIES
  OUTPUT_NAME fathom_theforest
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>)
if(MSVC)
  target_compile_options(fathom_theforest PRIVATE /Zi /EHa)
  target_link_options(fathom_theforest PRIVATE /DEBUG /PDBALTPATH:fathom_theforest.pdb /OPT:REF /OPT:ICF)
endif()
