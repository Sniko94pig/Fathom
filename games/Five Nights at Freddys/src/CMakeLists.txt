if(TARGET fathom_fnaf1 OR NOT WIN32)
  return()
endif()

set(FNAF1_SRC ${CMAKE_CURRENT_LIST_DIR})

if(CMAKE_SIZEOF_VOID_P EQUAL 4)
  add_library(fathom_fnaf1 SHARED
    ${FNAF1_SRC}/ingame/main.cpp
    ${FNAF1_SRC}/ingame/fusion.cpp
    ${FNAF1_SRC}/ingame/game.cpp
    ${FNAF1_SRC}/ingame/esp.cpp
    ${FNAF1_SRC}/ingame/assets.cpp
    ${FNAF1_SRC}/ingame/overlay.cpp
    ${FNAF1_SRC}/ingame/log.cpp
    ${FNAF1_SRC}/core/fnaf1_features.cpp
    ${minhook_SOURCE_DIR}/src/buffer.c
    ${minhook_SOURCE_DIR}/src/hook.c
    ${minhook_SOURCE_DIR}/src/trampoline.c
    ${minhook_SOURCE_DIR}/src/hde/hde32.c
    ${imgui_SOURCE_DIR}/backends/imgui_impl_dx9.cpp)
  target_include_directories(fathom_fnaf1 PRIVATE ${FNAF1_SRC} ${minhook_SOURCE_DIR}/include)
  target_compile_definitions(fathom_fnaf1 PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(fathom_fnaf1 PRIVATE fathom_ui d3d9 winmm shell32 ole32)
  set_target_properties(fathom_fnaf1 PROPERTIES
    OUTPUT_NAME fathom_fnaf1
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>)
  if(MSVC)
    target_compile_options(fathom_fnaf1 PRIVATE /Zi /EHa)
    target_link_options(fathom_fnaf1 PRIVATE /DEBUG /PDBALTPATH:fathom_fnaf1.pdb /OPT:REF /OPT:ICF)
  endif()
elseif(CMAKE_GENERATOR MATCHES "Visual Studio")
  include(ExternalProject)
  set(FNAF1_X86 ${CMAKE_BINARY_DIR}/fnaf1_x86)
  set(FNAF1_ARGS
    -DFETCHCONTENT_FULLY_DISCONNECTED=ON
    -DFETCHCONTENT_SOURCE_DIR_IMGUI=${imgui_SOURCE_DIR}
    -DFETCHCONTENT_SOURCE_DIR_JSON=${json_SOURCE_DIR}
    -DFETCHCONTENT_SOURCE_DIR_STB=${stb_SOURCE_DIR}
    -DFETCHCONTENT_SOURCE_DIR_MINHOOK=${minhook_SOURCE_DIR}
    -DFETCHCONTENT_SOURCE_DIR_KIERO=${kiero_SOURCE_DIR})
  if(CMAKE_PROJECT_INCLUDE)
    list(APPEND FNAF1_ARGS -DCMAKE_PROJECT_INCLUDE=${CMAKE_PROJECT_INCLUDE})
  endif()
  ExternalProject_Add(fathom_fnaf1_x86
    SOURCE_DIR ${CMAKE_SOURCE_DIR}
    BINARY_DIR ${FNAF1_X86}
    CMAKE_GENERATOR ${CMAKE_GENERATOR}
    CMAKE_GENERATOR_PLATFORM Win32
    CMAKE_ARGS ${FNAF1_ARGS}
    BUILD_COMMAND ${CMAKE_COMMAND} --build ${FNAF1_X86} --config $<CONFIG> --target fathom_fnaf1
    INSTALL_COMMAND ""
    BUILD_ALWAYS TRUE
    EXCLUDE_FROM_ALL TRUE)
  add_custom_target(fathom_fnaf1
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${FNAF1_X86}/$<CONFIG>/fathom_fnaf1.dll ${CMAKE_BINARY_DIR}/$<CONFIG>/fathom_fnaf1.dll
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${FNAF1_X86}/$<CONFIG>/fathom_fnaf1.pdb ${CMAKE_BINARY_DIR}/$<CONFIG>/fathom_fnaf1.pdb
    DEPENDS fathom_fnaf1_x86
    VERBATIM)
endif()
