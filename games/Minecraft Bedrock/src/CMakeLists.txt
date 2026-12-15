if(TARGET fathom_mcbe OR NOT WIN32)
  return()
endif()

set(MCBE_SRC ${CMAKE_CURRENT_LIST_DIR})

add_library(fathom_mcbe SHARED
  ${MCBE_SRC}/ingame/main.cpp
  ${MCBE_SRC}/ingame/log.cpp
  ${MCBE_SRC}/ingame/overlay.cpp
  ${MCBE_SRC}/game/mem.cpp
  ${MCBE_SRC}/game/game.cpp
  ${MCBE_SRC}/game/mobicons.cpp
  ${MCBE_SRC}/game/mcstructure.cpp
  ${MCBE_SRC}/game/schemrules.cpp
  ${MCBE_SRC}/core/mcbe_features.cpp
  ${minhook_SOURCE_DIR}/src/buffer.c
  ${minhook_SOURCE_DIR}/src/hook.c
  ${minhook_SOURCE_DIR}/src/trampoline.c
  ${minhook_SOURCE_DIR}/src/hde/hde64.c
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx12.cpp)
target_include_directories(fathom_mcbe PRIVATE ${MCBE_SRC} ${minhook_SOURCE_DIR}/include)
target_compile_definitions(fathom_mcbe PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(fathom_mcbe PRIVATE fathom_ui d3d11 d3d12 dxgi version)
set_target_properties(fathom_mcbe PROPERTIES
  OUTPUT_NAME fathom_mcbe
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>)
if(MSVC)
  target_compile_options(fathom_mcbe PRIVATE /Zi /EHa)
  target_link_options(fathom_mcbe PRIVATE /DEBUG /PDBALTPATH:fathom_mcbe.pdb /OPT:REF /OPT:ICF)
endif()
