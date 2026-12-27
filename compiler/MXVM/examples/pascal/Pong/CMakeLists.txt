cmake_minimum_required(VERSION 3.18)
project(PongAssets NONE)

set(game_units PongBoard PongView)
set(game_sources PongBoard.pas PongView.pas pong.pas)
foreach(file IN LISTS game_sources)
    configure_file("${file}" "${file}" COPYONLY)
endforeach()
file(GLOB assets RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" CONFIGURE_DEPENDS
    data/*.png data/*.ttf data/*.ogg data/*.wav data/*.obj data/*.mtl data/*.tex data/*.mxmod)
foreach(asset IN LISTS assets)
    configure_file("${asset}" "${asset}" COPYONLY)
endforeach()
foreach(notice IN ITEMS MXVK-LICENSE.txt Hack-LICENSE.txt LICENSE.noto-fonts-cjk.txt)
    configure_file("${notice}" "${notice}" COPYONLY)
endforeach()

find_program(GLSLC glslc HINTS "$ENV{VULKAN_SDK}/bin" REQUIRED)
file(GLOB shaders CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.vert"
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.frag")
foreach(input IN LISTS shaders)
    get_filename_component(name "${input}" NAME)
    set(output "${CMAKE_CURRENT_BINARY_DIR}/data/${name}.spv")
    add_custom_command(OUTPUT "${output}"
        COMMAND "${GLSLC}" "${input}" -o "${output}"
        DEPENDS "${input}" VERBATIM)
    list(APPEND compiled_shaders "${output}")
endforeach()
function(pong_billboards name count)
    set(output "${CMAKE_CURRENT_BINARY_DIR}/data/${name}.obj")
    add_custom_command(OUTPUT "${output}"
        COMMAND "${CMAKE_COMMAND}" "-Doutput=${output}" "-Dcount=${count}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/billboards.cmake"
        DEPENDS billboards.cmake VERBATIM)
endfunction()
pong_billboards(stars 30000)
pong_billboards(burst 35)
add_custom_target(pong_assets ALL DEPENDS ${compiled_shaders}
    "${CMAKE_CURRENT_BINARY_DIR}/data/stars.obj" "${CMAKE_CURRENT_BINARY_DIR}/data/burst.obj")

option(PONG_BUILD_WINDOWS "Build the native Windows game with MSVC" OFF)
if(PONG_BUILD_WINDOWS)
    if(NOT WIN32)
        message(FATAL_ERROR "The native Windows target requires Windows.")
    endif()
    enable_language(C)
    if(NOT MSVC)
        message(FATAL_ERROR "Use the Visual Studio developer shell with the MSVC MXVM tools.")
    endif()
    find_program(MXX_EXECUTABLE mxx REQUIRED)
    find_program(MXVMC_EXECUTABLE mxvmc REQUIRED)
    set(PONG_MXVK_RUNTIME "" CACHE FILEPATH
        "Optional installed ls-mxvk.dll to deploy alongside Pong.exe")
    set(MXVM_HOST_LIBRARY_DIR "" CACHE PATH "MXVM library directory containing modules/")
    foreach(module IN ITEMS mxvk std string)
        set(archive "${MXVM_HOST_LIBRARY_DIR}/modules/${module}/mxvm_${module}_static.lib")
        if(NOT EXISTS "${archive}")
            message(FATAL_ERROR "Set MXVM_HOST_LIBRARY_DIR to the MSVC MXVM library directory. Missing ${archive}.")
        endif()
        list(APPEND libraries "${archive}")
    endforeach()

    set(generated "${CMAKE_CURRENT_BINARY_DIR}/Pong.c")
    foreach(unit IN LISTS game_units)
        list(APPEND unit_sources "${CMAKE_CURRENT_BINARY_DIR}/${unit}.c")
    endforeach()
    add_custom_command(OUTPUT "${generated}" ${unit_sources}
        COMMAND "${MXX_EXECUTABLE}" -c ${game_sources}
        COMMAND "${MXVMC_EXECUTABLE}" Pong.mxvm --action translate --target generic
            --object-path . --path "${MXVM_HOST_LIBRARY_DIR}" -o "${generated}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        DEPENDS ${game_sources} "${MXX_EXECUTABLE}" "${MXVMC_EXECUTABLE}"
        VERBATIM)

    add_executable(Pong WIN32 "${generated}" ${unit_sources} windows/launch.c windows/Pong.rc)
    add_dependencies(Pong pong_assets)
    if(PONG_MXVK_RUNTIME)
        add_custom_target(pong_runtime
            COMMAND "${CMAKE_COMMAND}"
                "-DMXVK_RUNTIME=${PONG_MXVK_RUNTIME}"
                "-DRUNTIME_DESTINATION=${CMAKE_CURRENT_BINARY_DIR}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/windows/deploy-runtime.cmake"
            VERBATIM)
        add_dependencies(Pong pong_runtime)
    endif()
    target_link_libraries(Pong PRIVATE ${libraries} user32)
    set_source_files_properties(windows/Pong.rc PROPERTIES
        OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/windows/Pong.ico")
    set_target_properties(Pong PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_CURRENT_BINARY_DIR}>")
endif()

