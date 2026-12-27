cmake_minimum_required(VERSION 3.18)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(Asteroids3DAssets NONE)
endif()

set(game_units AsteroidsFlight AsteroidsRound AsteroidsCamera AsteroidsDisplay)
set(game_sources "")
foreach(unit IN LISTS game_units)
    list(APPEND game_sources "${unit}.pas")
endforeach()
list(APPEND game_sources asteroids3d.pas)
foreach(file IN ITEMS ${game_sources} AsteroidsCheck.pas)
    configure_file("${file}" "${file}" COPYONLY)
endforeach()
foreach(asset IN ITEMS
        asteroid.obj asteroid2.obj asteroid3.obj asteroid.mtl asteroid2.mtl asteroid3.mtl
        starship.obj starship.mtl rock.tex rock2.tex
        ship_engine_side.png plane.png ship_cockpit_red.png ship_fin.png ship_engine.png
        rock.png rock2.png intro.png particle_star.png particle_projectile.png particle_explosion.png
        font.ttf cannon.wav music.ogg crash.wav asteroid.wav rain.png)
    configure_file("data/${asset}" "data/${asset}" COPYONLY)
endforeach()
# The original uses the OBJ materials. Its legacy .tex lists different textures.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/data/starship.mtl" maps REGEX "^map_Kd ")
set(manifest "")
foreach(map IN LISTS maps)
    string(REGEX REPLACE "^map_Kd +" "" texture "${map}")
    string(APPEND manifest "${texture}\n")
endforeach()
file(CONFIGURE OUTPUT "data/starship.tex" CONTENT "@manifest@" @ONLY)
foreach(notice IN ITEMS MXVK-LICENSE.txt Hack-LICENSE.txt LICENSE.noto-fonts-cjk.txt)
    configure_file("${notice}" "${notice}" COPYONLY)
endforeach()

find_program(GLSLC glslc HINTS "$ENV{VULKAN_SDK}/bin" REQUIRED)
foreach(shader IN ITEMS
        sprite.vert sprite3d.vert sprite3d.frag model.vert model.frag
        crt.frag intro.frag rain.frag tint.frag
        stars.vert stars.frag flame.vert flame.frag explosion.vert explosion.frag)
    set(input "${CMAKE_CURRENT_SOURCE_DIR}/${shader}")
    set(output "${CMAKE_CURRENT_BINARY_DIR}/data/${shader}.spv")
    add_custom_command(OUTPUT "${output}"
        COMMAND "${GLSLC}" "${input}" -o "${output}"
        DEPENDS "${input}"
        VERBATIM)
    list(APPEND asteroids3d_shaders "${output}")
endforeach()
file(CONFIGURE OUTPUT "data/explosion.tex" CONTENT "particle_explosion.png\n")
file(CONFIGURE OUTPUT "data/stars.tex" CONTENT "particle_star.png\n")
add_custom_command(OUTPUT data/stars.obj data/flame.obj data/explosion.obj
    COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_SOURCE_DIR}/effects.cmake"
    DEPENDS effects.cmake VERBATIM)
add_custom_target(asteroids3d_assets ALL DEPENDS ${asteroids3d_shaders} data/stars.obj data/flame.obj data/explosion.obj)

option(ASTEROIDS3D_BUILD_WINDOWS "Build the Windows desktop game with MSVC" OFF)
if(ASTEROIDS3D_BUILD_WINDOWS)
    if(NOT WIN32)
        message(FATAL_ERROR "The Windows desktop target requires Windows.")
    endif()
    enable_language(C)
    if(NOT MSVC)
        message(FATAL_ERROR "Use a Visual Studio developer shell and MSVC to build the Windows desktop target.")
    endif()
    enable_language(RC)
    find_program(MXX_EXECUTABLE mxx REQUIRED)
    find_program(MXVMC_EXECUTABLE mxvmc REQUIRED)
    set(MXVM_HOST_LIBRARY_DIR "" CACHE PATH "MXVM library directory containing modules/")
    set(libraries "")
    foreach(module IN ITEMS mxvk std string)
        set(archive "${MXVM_HOST_LIBRARY_DIR}/modules/${module}/mxvm_${module}_static.lib")
        if(NOT EXISTS "${archive}")
            message(FATAL_ERROR "Set MXVM_HOST_LIBRARY_DIR to the MSVC MXVM library directory. Missing ${archive}.")
        endif()
        list(APPEND libraries "${archive}")
    endforeach()

    set(generated "${CMAKE_CURRENT_BINARY_DIR}/Asteroids3D.c")
    set(unit_sources "")
    foreach(unit IN LISTS game_units)
        list(APPEND unit_sources "${CMAKE_CURRENT_BINARY_DIR}/${unit}.c")
    endforeach()
    add_custom_command(OUTPUT "${generated}" ${unit_sources}
        COMMAND "${MXX_EXECUTABLE}" -c ${game_sources}
        COMMAND "${MXVMC_EXECUTABLE}" Asteroids3D.mxvm --action translate --target generic
            --object-path . --path "${MXVM_HOST_LIBRARY_DIR}" -o "${generated}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        DEPENDS ${game_sources} "${MXX_EXECUTABLE}" "${MXVMC_EXECUTABLE}"
        VERBATIM)

    add_executable(Asteroids3D WIN32
        "${generated}" ${unit_sources} windows/launch.c windows/Asteroids3D.rc)
    add_dependencies(Asteroids3D asteroids3d_assets)
    target_link_libraries(Asteroids3D PRIVATE ${libraries} user32)
    target_include_directories(Asteroids3D PRIVATE
        "$<$<COMPILE_LANGUAGE:RC>:${CMAKE_CURRENT_SOURCE_DIR}/windows>")
    set_source_files_properties(windows/Asteroids3D.rc PROPERTIES
        OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/windows/Asteroids3D.ico")
    set_target_properties(Asteroids3D PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_CURRENT_BINARY_DIR}>")
endif()
