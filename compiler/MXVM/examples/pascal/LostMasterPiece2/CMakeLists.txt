cmake_minimum_required(VERSION 3.18)
project(LostMasterPiece2Assets NONE)

set(game_units LostBoard LostView)
set(game_sources LostBoard.pas LostView.pas lostmasterpiece2.pas)
foreach(file IN LISTS game_sources)
    configure_file("${file}" "${file}" COPYONLY)
endforeach()
file(GLOB assets RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" CONFIGURE_DEPENDS
    data/*.png data/*.ttf data/*.ogg data/*.wav data/*.obj data/*.mtl data/*.tex data/*.mxmod)
foreach(asset IN LISTS assets)
    configure_file("${asset}" "${asset}" COPYONLY)
endforeach()
configure_file(README.md README.md COPYONLY)
configure_file(../../../licenses/Hack.txt Hack-LICENSE.txt COPYONLY)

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
add_custom_target(lostmasterpiece2_assets ALL DEPENDS ${compiled_shaders})

option(LOSTMASTERPIECE2_BUILD_WINDOWS "Build the native Windows game with MSVC" OFF)
if(LOSTMASTERPIECE2_BUILD_WINDOWS)
    if(NOT WIN32)
        message(FATAL_ERROR "The native Windows target requires Windows.")
    endif()
    enable_language(C)
    if(NOT MSVC)
        message(FATAL_ERROR "Use the Visual Studio developer shell with the MSVC MXVM tools.")
    endif()
    find_program(MXX_EXECUTABLE mxx REQUIRED)
    find_program(MXVMC_EXECUTABLE mxvmc REQUIRED)
    set(LOSTMASTERPIECE2_MXVK_RUNTIME "" CACHE FILEPATH
        "Optional installed ls-mxvk.dll to deploy alongside LostMasterPiece2.exe")
    set(MXVM_HOST_LIBRARY_DIR "" CACHE PATH "MXVM library directory containing modules/")
    foreach(module IN ITEMS mxvk std string)
        set(archive "${MXVM_HOST_LIBRARY_DIR}/modules/${module}/mxvm_${module}_static.lib")
        if(NOT EXISTS "${archive}")
            message(FATAL_ERROR "Set MXVM_HOST_LIBRARY_DIR to the MSVC MXVM library directory. Missing ${archive}.")
        endif()
        list(APPEND libraries "${archive}")
    endforeach()

    set(generated "${CMAKE_CURRENT_BINARY_DIR}/LostMasterPiece2.c")
    foreach(unit IN LISTS game_units)
        list(APPEND unit_sources "${CMAKE_CURRENT_BINARY_DIR}/${unit}.c")
    endforeach()
    add_custom_command(OUTPUT "${generated}" ${unit_sources}
        COMMAND "${MXX_EXECUTABLE}" -c ${game_sources}
        COMMAND "${MXVMC_EXECUTABLE}" LostMasterPiece2.mxvm --action translate --target generic
            --object-path . --path "${MXVM_HOST_LIBRARY_DIR}" -o "${generated}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        DEPENDS ${game_sources} "${MXX_EXECUTABLE}" "${MXVMC_EXECUTABLE}"
        VERBATIM)

    add_executable(LostMasterPiece2 WIN32 "${generated}" ${unit_sources} windows/launch.c windows/LostMasterPiece2.rc)
    add_dependencies(LostMasterPiece2 lostmasterpiece2_assets)
    if(LOSTMASTERPIECE2_MXVK_RUNTIME)
        add_custom_target(lostmasterpiece2_runtime
            COMMAND "${CMAKE_COMMAND}"
                "-DMXVK_RUNTIME=${LOSTMASTERPIECE2_MXVK_RUNTIME}"
                "-DRUNTIME_DESTINATION=${CMAKE_CURRENT_BINARY_DIR}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/windows/deploy-runtime.cmake"
            VERBATIM)
        add_dependencies(LostMasterPiece2 lostmasterpiece2_runtime)
    endif()
    target_link_libraries(LostMasterPiece2 PRIVATE ${libraries} user32)
    set_source_files_properties(windows/LostMasterPiece2.rc PROPERTIES
        OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/windows/LostMasterPiece2.ico")
    set_target_properties(LostMasterPiece2 PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_CURRENT_BINARY_DIR}>")
endif()

