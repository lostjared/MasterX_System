find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
find_program(GLSLC glslc HINTS "$ENV{VULKAN_SDK}/bin" REQUIRED)
set(work "${CMAKE_CURRENT_BINARY_DIR}")
set(game "examples/lsc/Mutatris3D")
set(output "${CMAKE_BINARY_DIR}/${game}")
set(dest "${masterx_data_dir}/${game}")
set(shared "${CMAKE_CURRENT_SOURCE_DIR}/../..")

add_custom_command(OUTPUT "${work}/Mutatris3D.mxvm"
    COMMAND "${MASTERX_LSC2MXVM_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/mutatris3d.c" -o Mutatris3D.mxvm
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/mutatris3d.c" "${MASTERX_LSC2MXVM_EXECUTABLE}" VERBATIM)

set(files data/strip.obj data/plane.obj data/line.wav data/font.ttf
    data/blocks.vert.spv data/blocks.frag.spv data/arena.vert.spv data/arena.frag.spv
    MXVK-LICENSE.txt Hack-LICENSE.txt)
list(TRANSFORM files PREPEND "${output}/")
add_custom_command(OUTPUT ${files}
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/assets.py" "${output}" --glslc "${GLSLC}"
    DEPENDS assets.py blocks.vert blocks.frag arena.vert arena.frag "${GLSLC}"
        "${shared}/mxvk/mutatris/data/line.wav" "${shared}/pascal/Pong/data/font.ttf"
        "${shared}/pascal/Pong/MXVK-LICENSE.txt" "${shared}/pascal/Pong/Hack-LICENSE.txt"
    VERBATIM)
add_custom_target(mutatris3d_assets DEPENDS ${files})
foreach(file IN ITEMS default.ttf sprite.vert.spv sprite.frag.spv text.vert.spv text.frag.spv)
    configure_file("${MASTERX_MXPARSER_ROOT}/bin/data/${file}" "${output}/data/${file}" COPYONLY)
endforeach()
masterx_game(Mutatris3D "${work}" "${dest}" OUTPUT_DIR "${output}"
    MODULES cstd lsc mxvk std ASSETS mutatris3d_assets)
install(FILES "${output}/MXVK-LICENSE.txt" "${output}/Hack-LICENSE.txt"
    DESTINATION "${dest}" COMPONENT Mutatris3D)
install(DIRECTORY "${output}/data" DESTINATION "${dest}" COMPONENT Mutatris3D)
