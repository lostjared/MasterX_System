cmake_minimum_required(VERSION 3.16)
project(MutatrisAssets C)

set(MXVK_SOURCE_DIR "" CACHE PATH "MXVK source checkout containing examples/mutatris")
set(source "${MXVK_SOURCE_DIR}/examples/mutatris")
if(NOT EXISTS "${source}/data/font.ttf" OR NOT EXISTS "${MXVK_SOURCE_DIR}/mxvk/shaders/sprite.vert")
    message(FATAL_ERROR "Set MXVK_SOURCE_DIR to the original MXVK source checkout")
endif()
find_program(GLSLC glslc HINTS "$ENV{VULKAN_SDK}/bin" REQUIRED)

function(compile_shader input output stage)
    set(binary "${CMAKE_CURRENT_BINARY_DIR}/shaders/${output}.spv")
    get_filename_component(directory "${binary}" DIRECTORY)
    add_custom_command(OUTPUT "${binary}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${directory}"
        COMMAND "${GLSLC}" "-fshader-stage=${stage}" "${input}" -o "${binary}"
        DEPENDS "${input}"
        VERBATIM)
    list(APPEND shader_binaries "${binary}")
    set(shader_binaries "${shader_binaries}" PARENT_SCOPE)
endfunction()

compile_shader("${MXVK_SOURCE_DIR}/mxvk/shaders/sprite.vert" background.vert vert)
foreach(shader IN ITEMS background fade crt)
    compile_shader("${source}/shaders/${shader}.frag" "${shader}.frag" frag)
endforeach()
file(GLOB effects CONFIGURE_DEPENDS "${source}/shaders/effects/*.glsl")
list(LENGTH effects effect_count)
set(effect_index 0)
set(effect_names "")
foreach(effect IN LISTS effects)
    compile_shader("${effect}" "effects/${effect_index}" frag)
    get_filename_component(effect_name "${effect}" NAME)
    string(REPLACE "'" "''" effect_name "${effect_name}")
    string(APPEND effect_names "    ${effect_index}: result := '${effect_name}.spv';\n")
    math(EXPR effect_index "${effect_index} + 1")
endforeach()

configure_file(mutatris.pas mutatris.pas COPYONLY)
configure_file(MutatrisAssets.pas.in MutatrisAssets.pas @ONLY)
file(GLOB data_files CONFIGURE_DEPENDS "${source}/data/*")
foreach(data_file IN LISTS data_files)
    get_filename_component(data_name "${data_file}" NAME)
    configure_file("${data_file}" "data/${data_name}" COPYONLY)
endforeach()
find_package(SDL3 3.4 CONFIG REQUIRED)
find_package(SDL3_ttf CONFIG REQUIRED)
add_executable(menu_labels menu_labels.c)
target_link_libraries(menu_labels PRIVATE SDL3::SDL3 SDL3_ttf::SDL3_ttf)
add_custom_command(OUTPUT data/title_text.png data/start_text.png
    COMMAND menu_labels
    DEPENDS menu_labels "${source}/data/font.ttf"
    VERBATIM)
add_custom_target(mutatris_assets ALL DEPENDS ${shader_binaries} data/title_text.png data/start_text.png)
