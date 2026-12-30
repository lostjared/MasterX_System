# Build the desktop game with the same ls-C source as the WebGL version.
if(NOT MASTERX_LSC2MXVM_EXECUTABLE OR NOT MASTERX_MXVMC_EXECUTABLE)
    message(FATAL_ERROR "3D Pool requires lsc2mxvm and mxvmc. Build MXVM with WITH_LSC=ON.")
endif()
find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
find_program(GLSLC glslc HINTS "$ENV{VULKAN_SDK}/bin" REQUIRED)
set(game_dir "examples/lsc/Pool")
set(pool "${CMAKE_BINARY_DIR}/${game_dir}")
set(demo "${MASTERX_POOL_DEMO_DIR}/data")
if(NOT EXISTS "${demo}/pooltable_felt.mxmod.z")
    message(FATAL_ERROR "Set MASTERX_POOL_DEMO_DIR to the MXVK examples/pool_demo directory.")
endif()

add_custom_command(OUTPUT "${pool}/Pool.mx"
    BYPRODUCTS "${CMAKE_CURRENT_BINARY_DIR}/Pool.mxvm"
    COMMAND "${MASTERX_LSC2MXVM_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/pool.c" -o Pool.mxvm
    COMMAND "${MASTERX_MXVMC_EXECUTABLE}" Pool.mxvm
        --action translate --target bytecode -o "${pool}/Pool.mx"
    DEPENDS pool.c "${MASTERX_LSC2MXVM_EXECUTABLE}" "${MASTERX_MXVMC_EXECUTABLE}"
    VERBATIM)

set(images background.png logo.png scores.png start.png table.png)
set(inputs ${images} pooltable_felt.mxmod.z pooltable_wood.mxmod.z
    pooltable_pocket.mxmod.z geosphere.mxmod.z cube.mxmod.z
    vertex.vert fragment.frag bend_dir.frag)
list(TRANSFORM inputs PREPEND "${demo}/")
set(assets ${images} background.obj background.txt background.vert.spv background.frag.spv
    felt.txt pooltable_felt.obj pooltable_wood.obj
    pooltable_pocket.obj geosphere.obj cue.obj guide.obj model.vert.spv
    model.frag.spv bend.frag.spv ball.vert.spv ball.frag.spv)
list(TRANSFORM assets PREPEND "${pool}/data/")
add_custom_command(OUTPUT ${assets} "${pool}/MXVK-LICENSE.txt"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/pool_assets.py"
        "${MASTERX_POOL_DEMO_DIR}" "${pool}" --glslc "${GLSLC}"
    DEPENDS pool_assets.py ball.vert ball.frag background.vert background.frag ${inputs} "${GLSLC}"
        "${MASTERX_POOL_DEMO_DIR}/../../LICENSE"
    VERBATIM)
add_custom_target(MasterXPoolBytecode DEPENDS "${pool}/Pool.mx" ${assets} "${pool}/MXVK-LICENSE.txt")

# MXVK also searches the game's working directory for its default resources.
foreach(file IN ITEMS default.ttf sprite.vert.spv sprite.frag.spv text.vert.spv text.frag.spv)
    configure_file("${MASTERX_MXPARSER_ROOT}/bin/data/${file}" "${pool}/data/${file}" COPYONLY)
endforeach()
configure_file("../../licenses/Hack.txt" "${pool}/Hack-LICENSE.txt" COPYONLY)
if(NOT WIN32)
    set(game_dir "${CMAKE_INSTALL_DATADIR}/applications/MasterX/${game_dir}")
endif()
install(FILES "${pool}/Pool.mx" "${pool}/MXVK-LICENSE.txt" "${pool}/Hack-LICENSE.txt"
    DESTINATION "${game_dir}" COMPONENT Pool)
install(DIRECTORY "${pool}/data/" DESTINATION "${game_dir}/data" COMPONENT Pool)
