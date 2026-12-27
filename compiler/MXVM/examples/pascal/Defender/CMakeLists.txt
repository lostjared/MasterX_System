cmake_minimum_required(VERSION 3.18)
project(DefenderAssets NONE)

set(game_units DefenderWorld DefenderView)
set(game_sources DefenderWorld.pas DefenderView.pas defender.pas)
foreach(file IN ITEMS ${game_sources} DefenderCheck.pas)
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

# MXVK's model loaders use a texture manifest. Keep the material order.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/data/starship.mtl" material_maps REGEX "^map_Kd ")
set(manifest "")
foreach(map IN LISTS material_maps)
    string(REGEX REPLACE "^map_Kd +" "" texture "${map}")
    string(APPEND manifest "${texture}\n")
endforeach()
file(CONFIGURE OUTPUT "data/starship.tex" CONTENT "@manifest@" @ONLY)
file(CONFIGURE OUTPUT "data/stars.tex" CONTENT "particle_star.png\n")
file(CONFIGURE OUTPUT "data/explosion.tex" CONTENT "particle_explosion.png\n")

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
add_custom_command(OUTPUT data/stars.obj data/flame.obj data/explosion.obj
    COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_SOURCE_DIR}/effects.cmake"
    DEPENDS effects.cmake VERBATIM)
add_custom_target(defender_assets ALL DEPENDS ${compiled_shaders} data/stars.obj data/flame.obj data/explosion.obj)

option(DEFENDER_BUILD_WINDOWS "Build the native Windows game with MSVC" OFF)
if(DEFENDER_BUILD_WINDOWS)
    if(NOT WIN32)
        message(FATAL_ERROR "The native Windows target requires Windows.")
    endif()
    enable_language(C)
    if(NOT MSVC)
        message(FATAL_ERROR "Use the Visual Studio developer shell with the MSVC MXVM tools.")
    endif()
    find_program(MXX_EXECUTABLE mxx REQUIRED)
    find_program(MXVMC_EXECUTABLE mxvmc REQUIRED)
    set(MXVM_HOST_LIBRARY_DIR "" CACHE PATH "MXVM library directory containing modules/")
    foreach(module IN ITEMS mxvk std string)
        set(archive "${MXVM_HOST_LIBRARY_DIR}/modules/${module}/mxvm_${module}_static.lib")
        if(NOT EXISTS "${archive}")
            message(FATAL_ERROR "Set MXVM_HOST_LIBRARY_DIR to the MSVC MXVM library directory. Missing ${archive}.")
        endif()
        list(APPEND libraries "${archive}")
    endforeach()

    set(generated "${CMAKE_CURRENT_BINARY_DIR}/Defender.c")
    foreach(unit IN LISTS game_units)
        list(APPEND unit_sources "${CMAKE_CURRENT_BINARY_DIR}/${unit}.c")
    endforeach()
    add_custom_command(OUTPUT "${generated}" ${unit_sources}
        COMMAND "${MXX_EXECUTABLE}" -c ${game_sources}
        COMMAND "${MXVMC_EXECUTABLE}" Defender.mxvm --action translate --target generic
            --object-path . --path "${MXVM_HOST_LIBRARY_DIR}" -o "${generated}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        DEPENDS ${game_sources} "${MXX_EXECUTABLE}" "${MXVMC_EXECUTABLE}"
        VERBATIM)

    add_executable(Defender WIN32 "${generated}" ${unit_sources} windows/launch.c)
    add_dependencies(Defender defender_assets)
    target_link_libraries(Defender PRIVATE ${libraries} user32)
    set_target_properties(Defender PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_CURRENT_BINARY_DIR}>")
endif()
