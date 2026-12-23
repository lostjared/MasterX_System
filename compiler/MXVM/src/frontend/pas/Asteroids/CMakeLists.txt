cmake_minimum_required(VERSION 3.18)
project(SpaceRoxAssets NONE)

set(MXVK_SOURCE_DIR "" CACHE PATH "MXVK checkout containing examples/asteroids")
set(source "${MXVK_SOURCE_DIR}/examples/asteroids")
if(NOT EXISTS "${source}/font.ttf")
    message(FATAL_ERROR "Set MXVK_SOURCE_DIR to the MXVK source checkout")
endif()

foreach(file IN ITEMS asteroids.pas SpaceRoxGame.pas SpaceRoxView.pas)
    configure_file("${file}" "${file}" COPYONLY)
endforeach()
configure_file("${source}/font.ttf" data/font.ttf COPYONLY)
configure_file("${source}/data/sprite_vert.spv" data/sprite_vert.spv COPYONLY)

find_program(GLSLC glslc HINTS "$ENV{VULKAN_SDK}/bin" REQUIRED)
set(fragment "${CMAKE_CURRENT_SOURCE_DIR}/space_rox.frag")
set(binary "${CMAKE_CURRENT_BINARY_DIR}/data/space_rox.frag.spv")
add_custom_command(OUTPUT "${binary}"
    COMMAND "${GLSLC}" "${fragment}" -o "${binary}"
    DEPENDS "${fragment}"
    VERBATIM)
add_custom_target(spacerox_assets ALL DEPENDS "${binary}")
