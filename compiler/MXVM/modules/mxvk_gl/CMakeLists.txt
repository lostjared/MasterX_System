cmake_minimum_required(VERSION 3.18)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(mxvk_gl LANGUAGES C CXX)
    set(mxvk_gl_examples_default ON)
else()
    set(mxvk_gl_examples_default OFF)
endif()

if(NOT EMSCRIPTEN)
    message(FATAL_ERROR "Configure mxvk_gl with emcmake and the Emscripten SDK.")
endif()

set(mxvm_dir "${CMAKE_CURRENT_SOURCE_DIR}/../..")
add_library(mxvk_gl STATIC mxvk_gl.cpp web_audio.cpp)
target_compile_features(mxvk_gl PRIVATE cxx_std_20)
target_include_directories(mxvk_gl PUBLIC "${mxvm_dir}/modules/mxvk")
set(mxvk_gl_ports
    "-sUSE_SDL=2"
    "-sUSE_SDL_IMAGE=2"
    "-sSDL2_IMAGE_FORMATS=['png']"
    "-sUSE_SDL_TTF=2"
)
target_compile_options(mxvk_gl PRIVATE ${mxvk_gl_ports})
target_link_options(mxvk_gl INTERFACE
    ${mxvk_gl_ports}
    "-sMIN_WEBGL_VERSION=2"
    "-sMAX_WEBGL_VERSION=2"
    "-sASYNCIFY"
    "-sASYNCIFY_STACK_SIZE=65536"
    "-sALLOW_MEMORY_GROWTH=1"
)

add_library(mxvk_gl_mxvm_runtime STATIC
    "${mxvm_dir}/modules/std/std.c"
    "${mxvm_dir}/modules/io/io.c"
    "${mxvm_dir}/modules/string/cstring.c"
)
target_include_directories(mxvk_gl_mxvm_runtime PRIVATE "${mxvm_dir}/modules/std/include")

option(MXVK_GL_BUILD_EXAMPLES "Build MXVM Pascal example pages" ${mxvk_gl_examples_default})
if(NOT MXVK_GL_BUILD_EXAMPLES)
    return()
endif()

find_program(MXX_EXECUTABLE mxx NO_CMAKE_FIND_ROOT_PATH REQUIRED)
find_program(MXVMC_EXECUTABLE mxvmc NO_CMAKE_FIND_ROOT_PATH REQUIRED)
find_program(SPIRV_CROSS_EXECUTABLE spirv-cross HINTS "$ENV{VULKAN_SDK}/bin"
    NO_CMAKE_FIND_ROOT_PATH REQUIRED)
set(MXVM_HOST_LIBRARY_DIR "" CACHE PATH "Host MXVM library directory containing modules/")

function(mxvk_gl_asset target output)
    set_source_files_properties("${output}" PROPERTIES HEADER_FILE_ONLY TRUE)
    target_sources(${target} PRIVATE "${output}")
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${output}")
endfunction()

function(mxvk_gl_example target program_name asset_dir main_source)
    set(sources ${ARGN} "${main_source}")
    set(directory "${CMAKE_CURRENT_BINARY_DIR}/${target}")
    file(MAKE_DIRECTORY "${directory}")
    set(generated "${directory}/${program_name}.c")
    set(units "")
    foreach(source IN LISTS ARGN)
        get_filename_component(name "${source}" NAME_WE)
        list(APPEND units "${directory}/${name}.c")
    endforeach()
    set(path_args "")
    if(MXVM_HOST_LIBRARY_DIR)
        list(APPEND path_args --path "${MXVM_HOST_LIBRARY_DIR}")
    endif()
    add_custom_command(OUTPUT "${generated}" ${units}
        COMMAND "${MXX_EXECUTABLE}" -c ${sources}
        COMMAND "${MXVMC_EXECUTABLE}" "${program_name}.mxvm" --action translate --target generic
            --object-path "${directory}" ${path_args} -o "${generated}"
        WORKING_DIRECTORY "${directory}"
        DEPENDS ${sources} "${MXX_EXECUTABLE}" "${MXVMC_EXECUTABLE}"
        VERBATIM
    )
    add_executable(${target} "${generated}" ${units})
    target_link_libraries(${target} PRIVATE mxvk_gl mxvk_gl_mxvm_runtime)
    set_target_properties(${target} PROPERTIES
        SUFFIX ".html"
        RUNTIME_OUTPUT_DIRECTORY "${directory}"
        LINKER_LANGUAGE CXX
    )

    # Keep the paths baked into the Pascal sources. Ship the assets used by
    # the examples and the GLSL ES sidecars produced from their SPIR-V.
    file(GLOB data CONFIGURE_DEPENDS
        "${asset_dir}/data/*.png" "${asset_dir}/data/*.ttf" "${asset_dir}/data/*.obj"
        "${asset_dir}/data/*.ogg" "${asset_dir}/data/*.wav"
        "${asset_dir}/data/*.tex" "${asset_dir}/data/*.mtl"
    )
    foreach(asset IN LISTS data)
        get_filename_component(name "${asset}" NAME)
        set(output "${directory}/assets/data/${name}")
        add_custom_command(OUTPUT "${output}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${directory}/assets/data"
            COMMAND "${CMAKE_COMMAND}" -E copy "${asset}" "${output}"
            DEPENDS "${asset}"
            VERBATIM
        )
        mxvk_gl_asset(${target} "${output}")
    endforeach()

    set(shell "${directory}/shell.html")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/shell.html" "${shell}" @ONLY)
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${shell}")
    target_link_options(${target} PRIVATE
        "SHELL:--preload-file \"${directory}/assets@/\""
        "SHELL:--shell-file \"${shell}\""
        "-sEXIT_RUNTIME=1"
    )
endfunction()

function(mxvk_gl_shader target asset_dir relative_path)
    set(source "${asset_dir}/${relative_path}")
    set(output "${CMAKE_CURRENT_BINARY_DIR}/${target}/assets/${relative_path}.gles")
    get_filename_component(directory "${output}" DIRECTORY)
    add_custom_command(OUTPUT "${output}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${directory}"
        COMMAND "${SPIRV_CROSS_EXECUTABLE}" "${source}" --es --version 300 ${ARGN} --output "${output}"
        DEPENDS "${source}" "${SPIRV_CROSS_EXECUTABLE}"
        VERBATIM
    )
    mxvk_gl_asset(${target} "${output}")
endfunction()

set(examples "${mxvm_dir}/examples/mxvk")
mxvk_gl_example(darkside DarksideDemo "${examples}" "${examples}/darkside.pas")
foreach(shader IN ITEMS beam3d.vert beam3d.frag dark.vert dark.frag gradient_mix.frag)
    mxvk_gl_shader(darkside "${examples}" "data/${shader}.spv" --glsl-emit-push-constant-as-ubo)
endforeach()

set(mutatris "${examples}/mutatris")
mxvk_gl_example(mutatris Mutatris "${mutatris}" "${mutatris}/mutatris.pas" "${mutatris}/MutatrisAssets.pas")
mxvk_gl_shader(mutatris "${mutatris}" shaders/background.vert.spv --glsl-emit-push-constant-as-ubo --flip-vert-y)
foreach(shader IN ITEMS background fade crt)
    mxvk_gl_shader(mutatris "${mutatris}" "shaders/${shader}.frag.spv" --glsl-emit-push-constant-as-ubo)
endforeach()
file(GLOB effects RELATIVE "${mutatris}" CONFIGURE_DEPENDS "${mutatris}/shaders/effects/*.spv")
foreach(effect IN LISTS effects)
    if(effect MATCHES "/[0-9]+\\.spv$")
        mxvk_gl_shader(mutatris "${mutatris}" "${effect}" --glsl-emit-push-constant-as-ubo)
    endif()
endforeach()

set(MXVK_GL_ASTEROIDS_ASSETS "" CACHE PATH "Staged MXVM Asteroids directory containing data/")
if(MXVK_GL_ASTEROIDS_ASSETS)
    set(asteroids "${mxvm_dir}/src/frontend/pas/Asteroids")
    foreach(file IN ITEMS font.ttf sprite_vert.spv space_rox.frag.spv)
        if(NOT EXISTS "${MXVK_GL_ASTEROIDS_ASSETS}/data/${file}")
            message(FATAL_ERROR "Asteroids needs data/${file} in MXVK_GL_ASTEROIDS_ASSETS.")
        endif()
    endforeach()
    mxvk_gl_example(asteroids Asteroids "${MXVK_GL_ASTEROIDS_ASSETS}" "${asteroids}/asteroids.pas"
        "${asteroids}/SpaceRoxGame.pas" "${asteroids}/SpaceRoxView.pas")
    mxvk_gl_shader(asteroids "${MXVK_GL_ASTEROIDS_ASSETS}" data/sprite_vert.spv
        --glsl-emit-push-constant-as-ubo --flip-vert-y)
    mxvk_gl_shader(asteroids "${MXVK_GL_ASTEROIDS_ASSETS}" data/space_rox.frag.spv
        --flatten-ubo --rename-interface-variable in 0 out_uv)
endif()

set(MXVK_GL_ASTEROIDS3D_ASSETS "" CACHE PATH "Staged Asteroids 3D directory containing data/")
if(MXVK_GL_ASTEROIDS3D_ASSETS)
    set(asteroids3d "${mxvm_dir}/examples/pascal/Asteroids3D")
    mxvk_gl_example(asteroids3d Asteroids3D "${MXVK_GL_ASTEROIDS3D_ASSETS}" "${asteroids3d}/asteroids3d.pas"
        "${asteroids3d}/AsteroidsFlight.pas" "${asteroids3d}/AsteroidsRound.pas" "${asteroids3d}/AsteroidsCamera.pas"
        "${asteroids3d}/AsteroidsDisplay.pas")
    foreach(notice IN ITEMS MXVK-LICENSE.txt Hack-LICENSE.txt LICENSE.noto-fonts-cjk.txt)
        configure_file("${MXVK_GL_ASTEROIDS3D_ASSETS}/${notice}" "asteroids3d/${notice}" COPYONLY)
    endforeach()
    foreach(shader IN ITEMS model.vert model.frag sprite3d.vert sprite3d.frag crt.frag intro.frag rain.frag
            stars.vert stars.frag flame.vert flame.frag explosion.vert explosion.frag)
        mxvk_gl_shader(asteroids3d "${MXVK_GL_ASTEROIDS3D_ASSETS}" "data/${shader}.spv"
            --glsl-emit-push-constant-as-ubo)
    endforeach()
    mxvk_gl_shader(asteroids3d "${MXVK_GL_ASTEROIDS3D_ASSETS}" data/sprite.vert.spv
        --glsl-emit-push-constant-as-ubo --flip-vert-y)
    mxvk_gl_shader(asteroids3d "${MXVK_GL_ASTEROIDS3D_ASSETS}" data/tint.frag.spv --flatten-ubo)
endif()

set(MXVK_GL_DEFENDER_ASSETS "" CACHE PATH "Staged Defender directory containing data/")
if(MXVK_GL_DEFENDER_ASSETS)
    set(defender "${mxvm_dir}/examples/pascal/Defender")
    mxvk_gl_example(defender Defender "${MXVK_GL_DEFENDER_ASSETS}" "${defender}/defender.pas"
        "${defender}/DefenderWorld.pas" "${defender}/DefenderView.pas")
    foreach(notice IN ITEMS MXVK-LICENSE.txt Hack-LICENSE.txt LICENSE.noto-fonts-cjk.txt)
        configure_file("${MXVK_GL_DEFENDER_ASSETS}/${notice}" "defender/${notice}" COPYONLY)
    endforeach()
    foreach(shader IN ITEMS model.vert model.frag sprite3d.vert sprite3d.frag
            saucer.frag alien.frag crt.frag intro.frag rain.frag
            stars.vert stars.frag flame.vert flame.frag explosion.vert explosion.frag)
        mxvk_gl_shader(defender "${MXVK_GL_DEFENDER_ASSETS}" "data/${shader}.spv"
            --glsl-emit-push-constant-as-ubo)
    endforeach()
    mxvk_gl_shader(defender "${MXVK_GL_DEFENDER_ASSETS}" data/sprite.vert.spv
        --glsl-emit-push-constant-as-ubo --flip-vert-y)
    mxvk_gl_shader(defender "${MXVK_GL_DEFENDER_ASSETS}" data/tint.frag.spv --flatten-ubo)
endif()

set(MXVK_GL_BREAKOUT3D_ASSETS "" CACHE PATH "Staged Breakout 3D directory containing data/")
if(MXVK_GL_BREAKOUT3D_ASSETS)
    set(breakout3d "${mxvm_dir}/examples/pascal/Breakout3D")
    mxvk_gl_example(breakout3d Breakout3D "${MXVK_GL_BREAKOUT3D_ASSETS}" "${breakout3d}/breakout3d.pas"
        "${breakout3d}/BreakoutBoard.pas" "${breakout3d}/BreakoutDisplay.pas")
    foreach(notice IN ITEMS MXVK-LICENSE.txt Hack-LICENSE.txt LICENSE.noto-fonts-cjk.txt)
        configure_file("${MXVK_GL_BREAKOUT3D_ASSETS}/${notice}" "breakout3d/${notice}" COPYONLY)
    endforeach()
    foreach(shader IN ITEMS model.vert model.frag background.frag)
        mxvk_gl_shader(breakout3d "${MXVK_GL_BREAKOUT3D_ASSETS}" "data/${shader}.spv"
            --glsl-emit-push-constant-as-ubo)
    endforeach()
endif()

set(MXVK_GL_PONG_ASSETS "" CACHE PATH "Staged Pong directory containing data/")
if(MXVK_GL_PONG_ASSETS)
    set(pong "${mxvm_dir}/examples/pascal/Pong")
    mxvk_gl_example(pong Pong "${MXVK_GL_PONG_ASSETS}" "${pong}/pong.pas"
        "${pong}/PongBoard.pas" "${pong}/PongView.pas")
    foreach(notice IN ITEMS MXVK-LICENSE.txt Hack-LICENSE.txt LICENSE.noto-fonts-cjk.txt)
        configure_file("${MXVK_GL_PONG_ASSETS}/${notice}" "pong/${notice}" COPYONLY)
    endforeach()
    foreach(shader IN ITEMS model.vert model.frag stars.vert stars.frag burst.vert burst.frag)
        mxvk_gl_shader(pong "${MXVK_GL_PONG_ASSETS}" "data/${shader}.spv")
    endforeach()
endif()

set(MXVK_GL_LOSTMASTERPIECE2_ASSETS "" CACHE PATH "Staged LostMasterPiece2 directory containing data/")
if(MXVK_GL_LOSTMASTERPIECE2_ASSETS)
    set(lostmasterpiece2 "${mxvm_dir}/examples/pascal/LostMasterPiece2")
    mxvk_gl_example(lostmasterpiece2 LostMasterPiece2 "${MXVK_GL_LOSTMASTERPIECE2_ASSETS}" "${lostmasterpiece2}/lostmasterpiece2.pas"
        "${lostmasterpiece2}/LostBoard.pas" "${lostmasterpiece2}/LostView.pas")
    foreach(shader IN ITEMS model.vert model.frag screen.vert screen.frag)
        mxvk_gl_shader(lostmasterpiece2 "${MXVK_GL_LOSTMASTERPIECE2_ASSETS}" "data/${shader}.spv")
    endforeach()
    foreach(index RANGE 0 24)
        mxvk_gl_shader(lostmasterpiece2 "${MXVK_GL_LOSTMASTERPIECE2_ASSETS}" "data/effect${index}.frag.spv")
    endforeach()
endif()

set(MXVK_GL_TETRIS3D_ASSETS "" CACHE PATH "Staged Tetris 3D directory containing data/")
if(MXVK_GL_TETRIS3D_ASSETS)
    set(tetris3d "${mxvm_dir}/examples/pascal/Tetris3D")
    mxvk_gl_example(tetris3d Tetris3D "${MXVK_GL_TETRIS3D_ASSETS}" "${tetris3d}/tetris3d.pas"
        "${tetris3d}/TetrisBoard.pas" "${tetris3d}/TetrisView.pas")
    foreach(notice IN ITEMS MXVK-LICENSE.txt Hack-LICENSE.txt LICENSE.noto-fonts-cjk.txt)
        configure_file("${MXVK_GL_TETRIS3D_ASSETS}/${notice}" "tetris3d/${notice}" COPYONLY)
    endforeach()
    file(GLOB manifests CONFIGURE_DEPENDS "${MXVK_GL_TETRIS3D_ASSETS}/data/manifest_*.txt")
    foreach(manifest IN LISTS manifests)
        get_filename_component(name "${manifest}" NAME)
        set(output "${CMAKE_CURRENT_BINARY_DIR}/tetris3d/assets/data/${name}")
        configure_file("${manifest}" "${output}" COPYONLY)
        mxvk_gl_asset(tetris3d "${output}")
    endforeach()
    mxvk_gl_shader(tetris3d "${MXVK_GL_TETRIS3D_ASSETS}" data/sprite.vert.spv
        --glsl-emit-push-constant-as-ubo --flip-vert-y)
    foreach(shader IN ITEMS model.vert model.frag background.frag tetris_piece.frag preview.frag intro.frag)
        mxvk_gl_shader(tetris3d "${MXVK_GL_TETRIS3D_ASSETS}" "data/${shader}.spv"
            --glsl-emit-push-constant-as-ubo)
    endforeach()
endif()
