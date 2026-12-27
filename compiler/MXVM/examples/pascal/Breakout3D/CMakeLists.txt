cmake_minimum_required(VERSION 3.18)
project(Breakout3DAssets NONE)

set(game_units BreakoutBoard BreakoutDisplay)
set(game_sources BreakoutBoard.pas BreakoutDisplay.pas breakout3d.pas)
foreach(file IN LISTS game_sources)
    configure_file("${file}" "${file}" COPYONLY)
endforeach()
file(GLOB assets RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" CONFIGURE_DEPENDS
    data/*.png data/*.ttf data/*.ogg data/*.wav data/*.obj data/*.mtl data/*.tex)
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
add_custom_target(breakout3d_assets ALL DEPENDS ${compiled_shaders})

option(BREAKOUT3D_BUILD_WINDOWS "Build the native Windows game with MSVC" OFF)
if(BREAKOUT3D_BUILD_WINDOWS)
    if(NOT WIN32)
        message(FATAL_ERROR "The native Windows target requires Windows.")
    endif()
    enable_language(C)
    if(NOT MSVC)
        message(FATAL_ERROR "Use the Visual Studio developer shell with the MSVC MXVM tools.")
    endif()
    find_program(MXX_EXECUTABLE mxx REQUIRED)
    find_program(MXVMC_EXECUTABLE mxvmc REQUIRED)
    set(BREAKOUT3D_MXVK_RUNTIME "" CACHE FILEPATH
        "Optional installed ls-mxvk.dll to deploy alongside Breakout3D.exe")
    set(MXVM_HOST_LIBRARY_DIR "" CACHE PATH "MXVM library directory containing modules/")
    foreach(module IN ITEMS mxvk std string)
        set(archive "${MXVM_HOST_LIBRARY_DIR}/modules/${module}/mxvm_${module}_static.lib")
        if(NOT EXISTS "${archive}")
            message(FATAL_ERROR "Set MXVM_HOST_LIBRARY_DIR to the MSVC MXVM library directory. Missing ${archive}.")
        endif()
        list(APPEND libraries "${archive}")
    endforeach()

    set(generated "${CMAKE_CURRENT_BINARY_DIR}/Breakout3D.c")
    foreach(unit IN LISTS game_units)
        list(APPEND unit_sources "${CMAKE_CURRENT_BINARY_DIR}/${unit}.c")
    endforeach()
    add_custom_command(OUTPUT "${generated}" ${unit_sources}
        COMMAND "${MXX_EXECUTABLE}" -c ${game_sources}
        COMMAND "${MXVMC_EXECUTABLE}" Breakout3D.mxvm --action translate --target generic
            --object-path . --path "${MXVM_HOST_LIBRARY_DIR}" -o "${generated}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        DEPENDS ${game_sources} "${MXX_EXECUTABLE}" "${MXVMC_EXECUTABLE}"
        VERBATIM)

    add_executable(Breakout3D WIN32 "${generated}" ${unit_sources} windows/launch.c windows/Breakout3D.rc)
    add_dependencies(Breakout3D breakout3d_assets)
    if(BREAKOUT3D_MXVK_RUNTIME)
        add_custom_target(breakout3d_runtime
            COMMAND "${CMAKE_COMMAND}"
                "-DMXVK_RUNTIME=${BREAKOUT3D_MXVK_RUNTIME}"
                "-DRUNTIME_DESTINATION=${CMAKE_CURRENT_BINARY_DIR}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/windows/deploy-runtime.cmake"
            VERBATIM)
        add_dependencies(Breakout3D breakout3d_runtime)
    endif()
    target_link_libraries(Breakout3D PRIVATE ${libraries} user32)
    set_source_files_properties(windows/Breakout3D.rc PROPERTIES
        OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/windows/Breakout3D.ico")
    set_target_properties(Breakout3D PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_CURRENT_BINARY_DIR}>")
endif()

