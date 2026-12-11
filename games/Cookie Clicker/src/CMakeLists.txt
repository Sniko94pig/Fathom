if(TARGET fathom_cookieclicker OR NOT WIN32)
  return()
endif()

set(CC_SRC ${CMAKE_CURRENT_LIST_DIR})
set(CC_GEN ${CMAKE_BINARY_DIR}/generated/cookieclicker)
file(MAKE_DIRECTORY ${CC_GEN})
add_custom_command(
  OUTPUT ${CC_GEN}/cookie_page_js.cpp
  COMMAND ${CMAKE_COMMAND} -DINPUT=${CC_SRC}/ingame/page.js -DOUTPUT=${CC_GEN}/cookie_page_js.cpp -DNAME=cookie_page_js -P ${CMAKE_SOURCE_DIR}/cmake/embed.cmake
  DEPENDS ${CC_SRC}/ingame/page.js ${CMAKE_SOURCE_DIR}/cmake/embed.cmake
  VERBATIM)

add_library(fathom_cookieclicker SHARED
  ${CC_SRC}/ingame/main.cpp
  ${CC_SRC}/ingame/overlay.cpp
  ${CC_SRC}/ingame/game.cpp
  ${CC_SRC}/ingame/bridge.cpp
  ${CC_SRC}/ingame/v8.cpp
  ${CC_SRC}/ingame/log.cpp
  ${CC_SRC}/core/cookieclicker_features.cpp
  ${CC_GEN}/cookie_page_js.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp)
target_include_directories(fathom_cookieclicker PRIVATE ${CC_SRC})
target_compile_definitions(fathom_cookieclicker PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(fathom_cookieclicker PRIVATE fathom_ui d3d11 dxgi dwmapi)
set_target_properties(fathom_cookieclicker PROPERTIES
  OUTPUT_NAME fathom_cookieclicker
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>)
if(MSVC)
  target_compile_options(fathom_cookieclicker PRIVATE /Zi /EHa)
  target_link_options(fathom_cookieclicker PRIVATE /DEBUG /PDBALTPATH:fathom_cookieclicker.pdb /OPT:REF /OPT:ICF)
endif()
