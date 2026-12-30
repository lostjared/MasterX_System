cmake_minimum_required(VERSION 3.21...4.3)
project(MasterX LANGUAGES CXX VERSION 1.8.0)

include(GNUInstallDirs)
option(WITH_MXCMD "Build and install the MXCMD shell and SDL3 app module" OFF)
if(WITH_MXCMD)
  include(CTest)
  add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../cmd" mxcmd)
  install(FILES assets/scripts/validate_ip.mxcmd DESTINATION scripts COMPONENT MXCMDScripts)
endif()

set(MASTERX_LSC_EXECUTABLE "" CACHE FILEPATH "Standalone ls-C interpreter from the MXParser SDK")

# Ship compiler examples alongside the desktop installation.  The example
# projects include companion assets such as fonts and bitmaps, so copy each
# complete tree while preserving its subdirectory layout.
set(MASTERX_MXVM_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../compiler/MXVM")
install(FILES
  assets/fonts/Nunito-OFL.txt
  font-licenses/Fonts.md
  font-licenses/JetBrainsMono-NerdFont-OFL.txt
  font-licenses/Nerd-Fonts-LICENSE.txt
  font-licenses/Nerd-Fonts-license-audit.md
  font-licenses/KeiFont-Apache-2.0.txt
  font-licenses/KeiFont-Mplus-License-English.txt
  font-licenses/KeiFont-Mplus-License-Japanese.txt
  font-licenses/KeiFont-Original-Readme.txt
  "${MASTERX_MXVM_SOURCE_DIR}/licenses/DejaVu-Sans.txt"
  "${MASTERX_MXVM_SOURCE_DIR}/licenses/Hack.txt"
  DESTINATION licenses COMPONENT MasterXFonts)
install(DIRECTORY "${MASTERX_MXVM_SOURCE_DIR}/mxvm_src/"
  DESTINATION examples/mxvm)
install(DIRECTORY "${MASTERX_MXVM_SOURCE_DIR}/src/frontend/pas/"
  DESTINATION examples/pascal
  PATTERN "*.mxvm" EXCLUDE)

# Install the precompiled MXVM Mutatris example as a self-contained example.
# The bytecode is produced by the Mutatris Pascal build, while its data and
# shader resources live beside the MXVM example sources.
set(MASTERX_MUTATRIS_BYTECODE ""
  CACHE FILEPATH "Precompiled Mutatris.mx file to install")
set(MASTERX_MUTATRIS_RESOURCE_DIR
  "${MASTERX_MXVM_SOURCE_DIR}/examples/mxvk/mutatris"
  CACHE PATH "Mutatris data and shader resource directory")
if(WIN32)
  set(MASTERX_MUTATRIS_INSTALL_DIR "examples/mxvk/Mutatris")
else()
  set(MASTERX_MUTATRIS_INSTALL_DIR
    "${CMAKE_INSTALL_DATADIR}/applications/MasterX/examples/mxvk/Mutatris")
endif()

# If the Pascal tools are available, regenerate the distributable bytecode as
# part of the normal MasterX build.  The two Pascal units are compiled to MXVM
# IR first; mxvmc then packages the complete module graph into one .mx file.
set(MASTERX_MUTATRIS_BUILD_DIR "${CMAKE_BINARY_DIR}/mutatris-pascal")
if(NOT MASTERX_MUTATRIS_BYTECODE)
  if(EXISTS "${CMAKE_INSTALL_PREFIX}/bin/mxx.exe")
    set(MASTERX_MXX_EXECUTABLE "${CMAKE_INSTALL_PREFIX}/bin/mxx.exe")
  else()
    find_program(MASTERX_MXX_EXECUTABLE NAMES mxx mxx.exe)
  endif()
  if(EXISTS "${CMAKE_INSTALL_PREFIX}/bin/mxvmc.exe")
    set(MASTERX_MXVMC_EXECUTABLE "${CMAKE_INSTALL_PREFIX}/bin/mxvmc.exe")
  else()
    find_program(MASTERX_MXVMC_EXECUTABLE NAMES mxvmc mxvmc.exe)
  endif()
  if(MASTERX_MXX_EXECUTABLE AND MASTERX_MXVMC_EXECUTABLE AND
     EXISTS "${MASTERX_MUTATRIS_RESOURCE_DIR}/MutatrisAssets.pas" AND
     EXISTS "${MASTERX_MUTATRIS_RESOURCE_DIR}/mutatris.pas")
    file(MAKE_DIRECTORY "${MASTERX_MUTATRIS_BUILD_DIR}")
    set(MASTERX_MUTATRIS_BYTECODE
      "${MASTERX_MUTATRIS_BUILD_DIR}/Mutatris.mx")
    add_custom_command(
      OUTPUT "${MASTERX_MUTATRIS_BYTECODE}"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${MASTERX_MUTATRIS_RESOURCE_DIR}/MutatrisAssets.pas"
        "${MASTERX_MUTATRIS_BUILD_DIR}/MutatrisAssets.pas"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${MASTERX_MUTATRIS_RESOURCE_DIR}/mutatris.pas"
        "${MASTERX_MUTATRIS_BUILD_DIR}/mutatris.pas"
      COMMAND "${MASTERX_MXX_EXECUTABLE}" -c MutatrisAssets.pas mutatris.pas
      COMMAND "${MASTERX_MXVMC_EXECUTABLE}" Mutatris.mxvm
        --action translate --target bytecode -o Mutatris.mx
      DEPENDS
        "${MASTERX_MXX_EXECUTABLE}"
        "${MASTERX_MXVMC_EXECUTABLE}"
        "${MASTERX_MUTATRIS_RESOURCE_DIR}/MutatrisAssets.pas"
        "${MASTERX_MUTATRIS_RESOURCE_DIR}/mutatris.pas"
      WORKING_DIRECTORY "${MASTERX_MUTATRIS_BUILD_DIR}"
      VERBATIM)
    add_custom_target(MasterXMutatrisBytecode
      DEPENDS "${MASTERX_MUTATRIS_BYTECODE}")
  endif()
endif()

if(NOT MASTERX_MUTATRIS_BYTECODE)
  foreach(mut_tris_candidate
      "${CMAKE_BINARY_DIR}/mutatris-pascal/Mutatris.mx"
      "${CMAKE_CURRENT_SOURCE_DIR}/../build/mutatris-pascal/Mutatris.mx"
      "${MASTERX_MXVM_SOURCE_DIR}/examples/mxvk/mutatris/Mutatris.mx")
    if(EXISTS "${mut_tris_candidate}")
      set(MASTERX_MUTATRIS_BYTECODE "${mut_tris_candidate}")
      break()
    endif()
  endforeach()
endif()

if(MASTERX_MUTATRIS_BYTECODE AND
   IS_DIRECTORY "${MASTERX_MUTATRIS_RESOURCE_DIR}/data" AND
   IS_DIRECTORY "${MASTERX_MUTATRIS_RESOURCE_DIR}/shaders")
  install(FILES "${MASTERX_MUTATRIS_BYTECODE}"
    DESTINATION "${MASTERX_MUTATRIS_INSTALL_DIR}")
  install(DIRECTORY "${MASTERX_MUTATRIS_RESOURCE_DIR}/data/"
    DESTINATION "${MASTERX_MUTATRIS_INSTALL_DIR}/data")
  install(DIRECTORY "${MASTERX_MUTATRIS_RESOURCE_DIR}/shaders/"
    DESTINATION "${MASTERX_MUTATRIS_INSTALL_DIR}/shaders")
else()
  message(WARNING
    "Mutatris bytecode/resources not installed. Build Mutatris.mx or set "
    "MASTERX_MUTATRIS_BYTECODE and MASTERX_MUTATRIS_RESOURCE_DIR.")
endif()

# Build and install the self-contained SuperMasterKong Pascal example.
set(MASTERX_SUPERMASTERKONG_SOURCE_DIR
  "${MASTERX_MXVM_SOURCE_DIR}/src/frontend/pas/SuperMasterKong"
  CACHE PATH "SuperMasterKong Pascal source and asset directory")
set(MASTERX_SUPERMASTERKONG_BUILD_DIR
  "${CMAKE_BINARY_DIR}/supermasterkong-pascal")
if(NOT MASTERX_MXX_EXECUTABLE)
  if(EXISTS "${CMAKE_INSTALL_PREFIX}/bin/mxx.exe")
    set(MASTERX_MXX_EXECUTABLE "${CMAKE_INSTALL_PREFIX}/bin/mxx.exe")
  else()
    find_program(MASTERX_MXX_EXECUTABLE NAMES mxx mxx.exe)
  endif()
endif()
if(NOT MASTERX_MXVMC_EXECUTABLE)
  if(EXISTS "${CMAKE_INSTALL_PREFIX}/bin/mxvmc.exe")
    set(MASTERX_MXVMC_EXECUTABLE "${CMAKE_INSTALL_PREFIX}/bin/mxvmc.exe")
  else()
    find_program(MASTERX_MXVMC_EXECUTABLE NAMES mxvmc mxvmc.exe)
  endif()
endif()
if(MASTERX_MXX_EXECUTABLE AND MASTERX_MXVMC_EXECUTABLE AND
   EXISTS "${MASTERX_SUPERMASTERKONG_SOURCE_DIR}/SuperMasterKong.pas")
  file(MAKE_DIRECTORY "${MASTERX_SUPERMASTERKONG_BUILD_DIR}")
  set(MASTERX_SUPERMASTERKONG_BYTECODE
    "${MASTERX_SUPERMASTERKONG_BUILD_DIR}/SuperMasterKong.mx")
  add_custom_command(
    OUTPUT "${MASTERX_SUPERMASTERKONG_BYTECODE}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${MASTERX_SUPERMASTERKONG_SOURCE_DIR}/KongFiles.pas"
      "${MASTERX_SUPERMASTERKONG_BUILD_DIR}/KongFiles.pas"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${MASTERX_SUPERMASTERKONG_SOURCE_DIR}/KongVideo.pas"
      "${MASTERX_SUPERMASTERKONG_BUILD_DIR}/KongVideo.pas"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${MASTERX_SUPERMASTERKONG_SOURCE_DIR}/KongGame.pas"
      "${MASTERX_SUPERMASTERKONG_BUILD_DIR}/KongGame.pas"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${MASTERX_SUPERMASTERKONG_SOURCE_DIR}/KongMenus.pas"
      "${MASTERX_SUPERMASTERKONG_BUILD_DIR}/KongMenus.pas"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${MASTERX_SUPERMASTERKONG_SOURCE_DIR}/SuperMasterKong.pas"
      "${MASTERX_SUPERMASTERKONG_BUILD_DIR}/SuperMasterKong.pas"
    COMMAND "${MASTERX_MXX_EXECUTABLE}" -c
      KongFiles.pas KongVideo.pas KongGame.pas KongMenus.pas SuperMasterKong.pas
    COMMAND "${MASTERX_MXVMC_EXECUTABLE}" SuperMasterKong.mxvm
      --action translate --target bytecode -o SuperMasterKong.mx
    DEPENDS "${MASTERX_MXX_EXECUTABLE}" "${MASTERX_MXVMC_EXECUTABLE}"
      "${MASTERX_SUPERMASTERKONG_SOURCE_DIR}/KongFiles.pas"
      "${MASTERX_SUPERMASTERKONG_SOURCE_DIR}/KongVideo.pas"
      "${MASTERX_SUPERMASTERKONG_SOURCE_DIR}/KongGame.pas"
      "${MASTERX_SUPERMASTERKONG_SOURCE_DIR}/KongMenus.pas"
      "${MASTERX_SUPERMASTERKONG_SOURCE_DIR}/SuperMasterKong.pas"
    WORKING_DIRECTORY "${MASTERX_SUPERMASTERKONG_BUILD_DIR}"
    VERBATIM)
  add_custom_target(MasterXSuperMasterKongBytecode
    DEPENDS "${MASTERX_SUPERMASTERKONG_BYTECODE}")
  if(WIN32)
    set(MASTERX_SUPERMASTERKONG_INSTALL_DIR
      "examples/pascal/SuperMasterKong")
  else()
    set(MASTERX_SUPERMASTERKONG_INSTALL_DIR
      "${CMAKE_INSTALL_DATADIR}/applications/MasterX/examples/pascal/SuperMasterKong")
  endif()
  install(FILES "${MASTERX_SUPERMASTERKONG_BYTECODE}"
    DESTINATION "${MASTERX_SUPERMASTERKONG_INSTALL_DIR}")
  install(DIRECTORY "${MASTERX_SUPERMASTERKONG_SOURCE_DIR}/assets/"
    DESTINATION "${MASTERX_SUPERMASTERKONG_INSTALL_DIR}/assets")
endif()

# Build and install the Breakout Pascal example as a self-contained program.
set(MASTERX_BREAKOUT_SOURCE_DIR
  "${MASTERX_MXVM_SOURCE_DIR}/src/frontend/pas/breakout")
set(MASTERX_BREAKOUT_BUILD_DIR "${CMAKE_BINARY_DIR}/breakout-pascal")
if(MASTERX_MXX_EXECUTABLE AND MASTERX_MXVMC_EXECUTABLE AND
   EXISTS "${MASTERX_BREAKOUT_SOURCE_DIR}/breakout.pas")
  file(MAKE_DIRECTORY "${MASTERX_BREAKOUT_BUILD_DIR}")
  set(MASTERX_BREAKOUT_BYTECODE "${MASTERX_BREAKOUT_BUILD_DIR}/Breakout.mx")
  add_custom_command(
    OUTPUT "${MASTERX_BREAKOUT_BYTECODE}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${MASTERX_BREAKOUT_SOURCE_DIR}/breakout.pas"
      "${MASTERX_BREAKOUT_BUILD_DIR}/breakout.pas"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${MASTERX_BREAKOUT_SOURCE_DIR}/font.ttf"
      "${MASTERX_BREAKOUT_BUILD_DIR}/font.ttf"
    COMMAND "${MASTERX_MXX_EXECUTABLE}" -c breakout.pas
    COMMAND "${MASTERX_MXVMC_EXECUTABLE}" Breakout.mxvm
      --action translate --target bytecode -o Breakout.mx
    DEPENDS "${MASTERX_MXX_EXECUTABLE}" "${MASTERX_MXVMC_EXECUTABLE}"
      "${MASTERX_BREAKOUT_SOURCE_DIR}/breakout.pas"
      "${MASTERX_BREAKOUT_SOURCE_DIR}/font.ttf"
    WORKING_DIRECTORY "${MASTERX_BREAKOUT_BUILD_DIR}"
    VERBATIM)
  add_custom_target(MasterXBreakoutBytecode
    DEPENDS "${MASTERX_BREAKOUT_BYTECODE}")
  if(WIN32)
    set(MASTERX_BREAKOUT_INSTALL_DIR "examples/pascal/Breakout")
  else()
    set(MASTERX_BREAKOUT_INSTALL_DIR
      "${CMAKE_INSTALL_DATADIR}/applications/MasterX/examples/pascal/Breakout")
  endif()
  install(FILES "${MASTERX_BREAKOUT_BYTECODE}"
    DESTINATION "${MASTERX_BREAKOUT_INSTALL_DIR}")
  install(FILES "${MASTERX_BREAKOUT_SOURCE_DIR}/font.ttf"
    DESTINATION "${MASTERX_BREAKOUT_INSTALL_DIR}")
endif()

# Build and install the multi-unit MasterPiece Pascal example.
set(MASTERX_MASTERPIECE_SOURCE_DIR
  "${MASTERX_MXVM_SOURCE_DIR}/src/frontend/pas/MasterPiece")
set(MASTERX_MASTERPIECE_BUILD_DIR "${CMAKE_BINARY_DIR}/masterpiece-pascal")
set(MASTERX_MASTERPIECE_UNITS
  BlockTypes PieceUnit GridUnit GameUI MasterPiece)
if(MASTERX_MXX_EXECUTABLE AND MASTERX_MXVMC_EXECUTABLE AND
   EXISTS "${MASTERX_MASTERPIECE_SOURCE_DIR}/MasterPiece.pas")
  file(MAKE_DIRECTORY "${MASTERX_MASTERPIECE_BUILD_DIR}")
  set(MASTERX_MASTERPIECE_BYTECODE
    "${MASTERX_MASTERPIECE_BUILD_DIR}/MasterPiece.mx")
  set(MASTERX_MASTERPIECE_PASCAL_SOURCES)
  foreach(unit IN LISTS MASTERX_MASTERPIECE_UNITS)
    list(APPEND MASTERX_MASTERPIECE_PASCAL_SOURCES
      "${MASTERX_MASTERPIECE_SOURCE_DIR}/${unit}.pas")
  endforeach()
  add_custom_command(
    OUTPUT "${MASTERX_MASTERPIECE_BYTECODE}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      ${MASTERX_MASTERPIECE_PASCAL_SOURCES}
      "${MASTERX_MASTERPIECE_BUILD_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${MASTERX_MASTERPIECE_SOURCE_DIR}/img"
      "${MASTERX_MASTERPIECE_BUILD_DIR}/img"
    COMMAND "${MASTERX_MXX_EXECUTABLE}" -c
      BlockTypes.pas PieceUnit.pas GridUnit.pas GameUI.pas MasterPiece.pas
    COMMAND "${MASTERX_MXVMC_EXECUTABLE}" MasterPiece.mxvm
      --action translate --target bytecode -o MasterPiece.mx
    DEPENDS "${MASTERX_MXX_EXECUTABLE}" "${MASTERX_MXVMC_EXECUTABLE}"
      ${MASTERX_MASTERPIECE_PASCAL_SOURCES}
      "${MASTERX_MASTERPIECE_SOURCE_DIR}/img/font.ttf"
    WORKING_DIRECTORY "${MASTERX_MASTERPIECE_BUILD_DIR}"
    VERBATIM)
  add_custom_target(MasterXMasterPieceBytecode
    DEPENDS "${MASTERX_MASTERPIECE_BYTECODE}")
  if(WIN32)
    set(MASTERX_MASTERPIECE_INSTALL_DIR "examples/pascal/MasterPiece")
  else()
    set(MASTERX_MASTERPIECE_INSTALL_DIR
      "${CMAKE_INSTALL_DATADIR}/applications/MasterX/examples/pascal/MasterPiece")
  endif()
  install(FILES "${MASTERX_MASTERPIECE_BYTECODE}"
    DESTINATION "${MASTERX_MASTERPIECE_INSTALL_DIR}")
  install(DIRECTORY "${MASTERX_MASTERPIECE_SOURCE_DIR}/img/"
    DESTINATION "${MASTERX_MASTERPIECE_INSTALL_DIR}/img")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MASTERX_USE_SDL2 "Use SDL2 for older desktop runtimes" OFF)
if(MASTERX_USE_SDL2)
  find_package(SDL2 CONFIG REQUIRED)
  find_package(SDL2_ttf 2.0.18 CONFIG REQUIRED)
else()
  find_package(SDL3 3.2 CONFIG REQUIRED)
  find_package(SDL3_ttf 3.2 CONFIG REQUIRED)
endif()
find_package(PNG REQUIRED)

add_executable(MasterX
  src/main.cpp src/window.cpp src/gl_context.cpp src/splash.cpp src/dimension.cpp
  src/terminal.cpp src/terminal_tabs.cpp src/mx_editor.cpp src/mx_controls.cpp src/mx_item_views.cpp
  src/mx_window.cpp src/mx_system_bar.cpp src/mx_event.cpp src/loadpng.cpp
  src/masterpiece.cpp src/cfg.cpp src/matrix.cpp src/mx_menu.cpp
  src/asteroid_window.cpp src/tetris_window.cpp src/messagebox.cpp
  src/pac_window.cpp src/pong_window.cpp
)

if(WITH_MXCMD)
  # Mirror the installed tools directory for launches from the build tree.
  set_target_properties(mxcmd mxcmd-cli sdl-mod PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:MasterX>/bin"
    LIBRARY_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:MasterX>/bin")
  add_dependencies(MasterX mxcmd-cli sdl-mod)
  target_compile_definitions(MasterX PRIVATE MASTERX_MXCMD)
endif()

if(TARGET MasterXMutatrisBytecode)
  add_dependencies(MasterX MasterXMutatrisBytecode)
endif()
if(TARGET MasterXSuperMasterKongBytecode)
  add_dependencies(MasterX MasterXSuperMasterKongBytecode)
endif()
if(TARGET MasterXBreakoutBytecode)
  add_dependencies(MasterX MasterXBreakoutBytecode)
endif()
if(TARGET MasterXMasterPieceBytecode)
  add_dependencies(MasterX MasterXMasterPieceBytecode)
endif()

set(MASTERX_POOL_DEMO_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../MXVK/examples/pool_demo"
  CACHE PATH "Original MXVK pool_demo assets")
get_filename_component(mxvm_bin "${MASTERX_MXVMC_EXECUTABLE}" DIRECTORY)
find_program(MASTERX_LSC2MXVM_EXECUTABLE lsc2mxvm HINTS "${mxvm_bin}")
set(pool_default OFF)
if(MASTERX_LSC2MXVM_EXECUTABLE AND MASTERX_MXVMC_EXECUTABLE AND
   EXISTS "${MASTERX_POOL_DEMO_DIR}/data" AND EXISTS "${MASTERX_MXPARSER_ROOT}/bin/data/default.ttf")
  set(pool_default ON)
endif()
option(MASTERX_BUILD_POOL "Build and install the ls-C 3D Pool desktop game" ${pool_default})
if(MASTERX_BUILD_POOL)
  add_subdirectory("${MASTERX_MXVM_SOURCE_DIR}/examples/lsc" pool-lsc)
  add_dependencies(MasterX MasterXPoolBytecode)
endif()

option(MASTERX_BUILD_ASTEROIDS3D "Build and install the Asteroids 3D desktop game" ON)
if(MASTERX_BUILD_ASTEROIDS3D AND MASTERX_MXX_EXECUTABLE AND MASTERX_MXVMC_EXECUTABLE)
  find_program(GLSLC glslc HINTS "$ENV{VULKAN_SDK}/bin")
  if(GLSLC)
    set(asteroids3d_source "${MASTERX_MXVM_SOURCE_DIR}/examples/pascal/Asteroids3D")
    set(asteroids3d_build "${CMAKE_CURRENT_BINARY_DIR}/asteroids3d-pascal")
    add_subdirectory("${asteroids3d_source}" "${asteroids3d_build}" EXCLUDE_FROM_ALL)
    set(asteroids3d_sources AsteroidsFlight.pas AsteroidsRound.pas AsteroidsCamera.pas
      AsteroidsDisplay.pas asteroids3d.pas)
    set(asteroids3d_bytecode "${asteroids3d_build}/Asteroids3D.mx")
    set(asteroids3d_dependencies ${asteroids3d_sources})
    list(TRANSFORM asteroids3d_dependencies PREPEND "${asteroids3d_source}/")
    add_custom_command(OUTPUT "${asteroids3d_bytecode}"
      COMMAND "${MASTERX_MXX_EXECUTABLE}" -c ${asteroids3d_sources}
      COMMAND "${MASTERX_MXVMC_EXECUTABLE}" Asteroids3D.mxvm
        --action translate --target bytecode -o Asteroids3D.mx
      DEPENDS "${MASTERX_MXX_EXECUTABLE}" "${MASTERX_MXVMC_EXECUTABLE}"
        ${asteroids3d_dependencies}
      WORKING_DIRECTORY "${asteroids3d_build}"
      VERBATIM)
    add_custom_target(MasterXAsteroids3DBytecode DEPENDS "${asteroids3d_bytecode}")
    add_dependencies(MasterXAsteroids3DBytecode asteroids3d_assets)
    add_dependencies(MasterX MasterXAsteroids3DBytecode)

    set(asteroids3d_install "examples/pascal/Asteroids3D")
    if(NOT WIN32)
      set(asteroids3d_install "${CMAKE_INSTALL_DATADIR}/applications/MasterX/${asteroids3d_install}")
    endif()
    install(FILES "${asteroids3d_bytecode}" "${asteroids3d_build}/MXVK-LICENSE.txt"
        "${asteroids3d_build}/Hack-LICENSE.txt" "${asteroids3d_build}/LICENSE.noto-fonts-cjk.txt"
      DESTINATION "${asteroids3d_install}" COMPONENT Asteroids3D)
    install(DIRECTORY "${asteroids3d_build}/data/"
      DESTINATION "${asteroids3d_install}/data" COMPONENT Asteroids3D)
  else()
    message(STATUS "Asteroids 3D requires glslc. Install the Vulkan SDK or shader compiler to build it.")
  endif()
endif()

option(MASTERX_BUILD_DEFENDER "Build and install the Defender desktop game" ON)
if(MASTERX_BUILD_DEFENDER AND MASTERX_MXX_EXECUTABLE AND MASTERX_MXVMC_EXECUTABLE)
  find_program(GLSLC glslc HINTS "$ENV{VULKAN_SDK}/bin")
  if(GLSLC)
    set(defender_source "${MASTERX_MXVM_SOURCE_DIR}/examples/pascal/Defender")
    set(defender_build "${CMAKE_CURRENT_BINARY_DIR}/defender-pascal")
    add_subdirectory("${defender_source}" "${defender_build}" EXCLUDE_FROM_ALL)
    set(defender_sources DefenderWorld.pas DefenderView.pas defender.pas)
    set(defender_dependencies ${defender_sources})
    list(TRANSFORM defender_dependencies PREPEND "${defender_source}/")
    set(defender_bytecode "${defender_build}/Defender.mx")
    add_custom_command(OUTPUT "${defender_bytecode}"
      COMMAND "${MASTERX_MXX_EXECUTABLE}" -c ${defender_sources}
      COMMAND "${MASTERX_MXVMC_EXECUTABLE}" Defender.mxvm
        --action translate --target bytecode -o Defender.mx
      DEPENDS "${MASTERX_MXX_EXECUTABLE}" "${MASTERX_MXVMC_EXECUTABLE}"
        ${defender_dependencies}
      WORKING_DIRECTORY "${defender_build}"
      VERBATIM)
    add_custom_target(MasterXDefenderBytecode DEPENDS "${defender_bytecode}")
    add_dependencies(MasterXDefenderBytecode defender_assets)
    add_dependencies(MasterX MasterXDefenderBytecode)

    set(defender_install "examples/pascal/Defender")
    if(NOT WIN32)
      set(defender_install "${CMAKE_INSTALL_DATADIR}/applications/MasterX/${defender_install}")
    endif()
    install(FILES "${defender_bytecode}" "${defender_build}/MXVK-LICENSE.txt"
        "${defender_build}/Hack-LICENSE.txt" "${defender_build}/LICENSE.noto-fonts-cjk.txt"
      DESTINATION "${defender_install}" COMPONENT Defender)
    install(DIRECTORY "${defender_build}/data/"
      DESTINATION "${defender_install}/data" COMPONENT Defender)
  else()
    message(STATUS "Defender requires glslc. Install the Vulkan SDK or shader compiler to build it.")
  endif()
endif()

option(MASTERX_BUILD_BREAKOUT3D "Build and install the MXVK Breakout 3D game" ON)
if(MASTERX_BUILD_BREAKOUT3D AND MASTERX_MXX_EXECUTABLE AND MASTERX_MXVMC_EXECUTABLE)
  find_program(GLSLC glslc HINTS "$ENV{VULKAN_SDK}/bin")
  if(GLSLC)
    set(breakout3d_source "${MASTERX_MXVM_SOURCE_DIR}/examples/pascal/Breakout3D")
    set(breakout3d_build "${CMAKE_CURRENT_BINARY_DIR}/breakout3d-pascal")
    add_subdirectory("${breakout3d_source}" "${breakout3d_build}" EXCLUDE_FROM_ALL)
    set(breakout3d_sources BreakoutBoard.pas BreakoutDisplay.pas breakout3d.pas)
    set(breakout3d_dependencies ${breakout3d_sources})
    list(TRANSFORM breakout3d_dependencies PREPEND "${breakout3d_source}/")
    set(breakout3d_bytecode "${breakout3d_build}/Breakout3D.mx")
    add_custom_command(OUTPUT "${breakout3d_bytecode}"
      COMMAND "${MASTERX_MXX_EXECUTABLE}" -c ${breakout3d_sources}
      COMMAND "${MASTERX_MXVMC_EXECUTABLE}" Breakout3D.mxvm
        --action translate --target bytecode -o Breakout3D.mx
      DEPENDS "${MASTERX_MXX_EXECUTABLE}" "${MASTERX_MXVMC_EXECUTABLE}"
        ${breakout3d_dependencies}
      WORKING_DIRECTORY "${breakout3d_build}"
      VERBATIM)
    add_custom_target(MasterXBreakout3DBytecode DEPENDS "${breakout3d_bytecode}")
    add_dependencies(MasterXBreakout3DBytecode breakout3d_assets)
    add_dependencies(MasterX MasterXBreakout3DBytecode)

    set(breakout3d_install "examples/pascal/Breakout3D")
    if(NOT WIN32)
      set(breakout3d_install "${CMAKE_INSTALL_DATADIR}/applications/MasterX/${breakout3d_install}")
    endif()
    install(FILES "${breakout3d_bytecode}" "${breakout3d_build}/MXVK-LICENSE.txt"
        "${breakout3d_build}/Hack-LICENSE.txt" "${breakout3d_build}/LICENSE.noto-fonts-cjk.txt"
      DESTINATION "${breakout3d_install}" COMPONENT Breakout3D)
    install(DIRECTORY "${breakout3d_build}/data/"
      DESTINATION "${breakout3d_install}/data" COMPONENT Breakout3D)
  else()
    message(STATUS "Breakout 3D requires glslc. Install the Vulkan SDK or shader compiler to build it.")
  endif()
endif()

option(MASTERX_BUILD_TETRIS3D "Build and install the MXVK Tetris 3D game" ON)
if(MASTERX_BUILD_TETRIS3D AND MASTERX_MXX_EXECUTABLE AND MASTERX_MXVMC_EXECUTABLE)
  find_program(GLSLC glslc HINTS "$ENV{VULKAN_SDK}/bin")
  if(GLSLC)
    set(tetris3d_source "${MASTERX_MXVM_SOURCE_DIR}/examples/pascal/Tetris3D")
    set(tetris3d_build "${CMAKE_CURRENT_BINARY_DIR}/tetris3d-pascal")
    add_subdirectory("${tetris3d_source}" "${tetris3d_build}" EXCLUDE_FROM_ALL)
    set(tetris3d_sources TetrisBoard.pas TetrisView.pas tetris3d.pas)
    set(tetris3d_dependencies ${tetris3d_sources})
    list(TRANSFORM tetris3d_dependencies PREPEND "${tetris3d_source}/")
    set(tetris3d_bytecode "${tetris3d_build}/Tetris3D.mx")
    add_custom_command(OUTPUT "${tetris3d_bytecode}"
      COMMAND "${MASTERX_MXX_EXECUTABLE}" -c ${tetris3d_sources}
      COMMAND "${MASTERX_MXVMC_EXECUTABLE}" Tetris3D.mxvm
        --action translate --target bytecode -o Tetris3D.mx
      DEPENDS "${MASTERX_MXX_EXECUTABLE}" "${MASTERX_MXVMC_EXECUTABLE}"
        ${tetris3d_dependencies}
      WORKING_DIRECTORY "${tetris3d_build}"
      VERBATIM)
    add_custom_target(MasterXTetris3DBytecode DEPENDS "${tetris3d_bytecode}")
    add_dependencies(MasterXTetris3DBytecode tetris3d_assets)
    add_dependencies(MasterX MasterXTetris3DBytecode)

    set(tetris3d_install "examples/pascal/Tetris3D")
    if(NOT WIN32)
      set(tetris3d_install "${CMAKE_INSTALL_DATADIR}/applications/MasterX/${tetris3d_install}")
    endif()
    install(FILES "${tetris3d_bytecode}" "${tetris3d_build}/MXVK-LICENSE.txt"
        "${tetris3d_build}/Hack-LICENSE.txt" "${tetris3d_build}/LICENSE.noto-fonts-cjk.txt"
      DESTINATION "${tetris3d_install}" COMPONENT Tetris3D)
    install(DIRECTORY "${tetris3d_build}/data/"
      DESTINATION "${tetris3d_install}/data" COMPONENT Tetris3D)
  else()
    message(STATUS "Tetris 3D requires glslc. Install the Vulkan SDK or shader compiler to build it.")
  endif()
endif()

option(MASTERX_BUILD_PONG "Build and install the MXVK Pong game" ON)
if(MASTERX_BUILD_PONG AND MASTERX_MXX_EXECUTABLE AND MASTERX_MXVMC_EXECUTABLE)
  find_program(GLSLC glslc HINTS "$ENV{VULKAN_SDK}/bin")
  if(GLSLC)
    set(pong_source "${MASTERX_MXVM_SOURCE_DIR}/examples/pascal/Pong")
    set(pong_build "${CMAKE_CURRENT_BINARY_DIR}/pong-pascal")
    add_subdirectory("${pong_source}" "${pong_build}" EXCLUDE_FROM_ALL)
    set(pong_sources PongBoard.pas PongView.pas pong.pas)
    set(pong_dependencies ${pong_sources})
    list(TRANSFORM pong_dependencies PREPEND "${pong_source}/")
    set(pong_bytecode "${pong_build}/Pong.mx")
    add_custom_command(OUTPUT "${pong_bytecode}"
      COMMAND "${MASTERX_MXX_EXECUTABLE}" -c ${pong_sources}
      COMMAND "${MASTERX_MXVMC_EXECUTABLE}" Pong.mxvm
        --action translate --target bytecode -o Pong.mx
      DEPENDS "${MASTERX_MXX_EXECUTABLE}" "${MASTERX_MXVMC_EXECUTABLE}"
        ${pong_dependencies}
      WORKING_DIRECTORY "${pong_build}"
      VERBATIM)
    add_custom_target(MasterXPongBytecode DEPENDS "${pong_bytecode}")
    add_dependencies(MasterXPongBytecode pong_assets)
    add_dependencies(MasterX MasterXPongBytecode)

    set(pong_install "examples/pascal/Pong")
    if(NOT WIN32)
      set(pong_install "${CMAKE_INSTALL_DATADIR}/applications/MasterX/${pong_install}")
    endif()
    install(FILES "${pong_bytecode}" "${pong_build}/MXVK-LICENSE.txt"
        "${pong_build}/Hack-LICENSE.txt" "${pong_build}/LICENSE.noto-fonts-cjk.txt"
      DESTINATION "${pong_install}" COMPONENT Pong)
    install(DIRECTORY "${pong_build}/data/"
      DESTINATION "${pong_install}/data" COMPONENT Pong)
  else()
    message(STATUS "Pong requires glslc. Install the Vulkan SDK or shader compiler to build it.")
  endif()
endif()

option(MASTERX_BUILD_LOSTMASTERPIECE2 "Build and install the MXVK LostMasterPiece2 game" ON)
if(MASTERX_BUILD_LOSTMASTERPIECE2 AND MASTERX_MXX_EXECUTABLE AND MASTERX_MXVMC_EXECUTABLE)
  find_program(GLSLC glslc HINTS "$ENV{VULKAN_SDK}/bin")
  if(GLSLC)
    set(lostmasterpiece2_source "${MASTERX_MXVM_SOURCE_DIR}/examples/pascal/LostMasterPiece2")
    set(lostmasterpiece2_build "${CMAKE_CURRENT_BINARY_DIR}/lostmasterpiece2-pascal")
    add_subdirectory("${lostmasterpiece2_source}" "${lostmasterpiece2_build}" EXCLUDE_FROM_ALL)
    set(lostmasterpiece2_sources LostBoard.pas LostView.pas lostmasterpiece2.pas)
    set(lostmasterpiece2_dependencies ${lostmasterpiece2_sources})
    list(TRANSFORM lostmasterpiece2_dependencies PREPEND "${lostmasterpiece2_source}/")
    set(lostmasterpiece2_bytecode "${lostmasterpiece2_build}/LostMasterPiece2.mx")
    add_custom_command(OUTPUT "${lostmasterpiece2_bytecode}"
      COMMAND "${MASTERX_MXX_EXECUTABLE}" -c ${lostmasterpiece2_sources}
      COMMAND "${MASTERX_MXVMC_EXECUTABLE}" LostMasterPiece2.mxvm
        --action translate --target bytecode -o LostMasterPiece2.mx
      DEPENDS "${MASTERX_MXX_EXECUTABLE}" "${MASTERX_MXVMC_EXECUTABLE}"
        ${lostmasterpiece2_dependencies}
      WORKING_DIRECTORY "${lostmasterpiece2_build}"
      VERBATIM)
    add_custom_target(MasterXLostMasterPiece2Bytecode DEPENDS "${lostmasterpiece2_bytecode}")
    add_dependencies(MasterXLostMasterPiece2Bytecode lostmasterpiece2_assets)
    add_dependencies(MasterX MasterXLostMasterPiece2Bytecode)

    set(lostmasterpiece2_install "examples/pascal/LostMasterPiece2")
    if(NOT WIN32)
      set(lostmasterpiece2_install "${CMAKE_INSTALL_DATADIR}/applications/MasterX/${lostmasterpiece2_install}")
    endif()
    install(FILES "${lostmasterpiece2_bytecode}" "${lostmasterpiece2_build}/README.md"
      DESTINATION "${lostmasterpiece2_install}" COMPONENT LostMasterPiece2)
    install(DIRECTORY "${lostmasterpiece2_build}/data/"
      DESTINATION "${lostmasterpiece2_install}/data" COMPONENT LostMasterPiece2)
  else()
    message(STATUS "LostMasterPiece2 requires glslc. Install the Vulkan SDK or shader compiler to build it.")
  endif()
endif()

add_custom_target(MasterXShaders
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/system_shaders" "$<TARGET_FILE_DIR:MasterX>/assets/system_shaders"
  VERBATIM
)
add_dependencies(MasterX MasterXShaders)

if(MSVC)
  target_compile_options(MasterX PRIVATE /W3 /utf-8)
else()
  target_compile_options(MasterX PRIVATE -Wall)
endif()

if(WIN32)
  enable_language(RC)
  find_package(OpenGL REQUIRED)
  get_filename_component(sibling_mxparser
    "${CMAKE_CURRENT_SOURCE_DIR}/../../MXParser/build_release/install" ABSOLUTE)
  set(MASTERX_MXPARSER_ROOT "${sibling_mxparser}" CACHE PATH
    "Installed MXParser and MXLex static libraries")
  list(PREPEND CMAKE_PREFIX_PATH "${MASTERX_MXPARSER_ROOT}")
  find_package(MXParser CONFIG REQUIRED)
  set_target_properties(MasterX PROPERTIES WIN32_EXECUTABLE TRUE)
  target_compile_definitions(MasterX PRIVATE MASTERX_DESKTOP_LAUNCHERS MASTERX_LSC NOMINMAX WIN32_LEAN_AND_MEAN _USE_MATH_DEFINES)
  target_link_libraries(MasterX PRIVATE OpenGL::GL mxparser::mxparser ole32 uuid comdlg32 crypt32)
  target_sources(MasterX PRIVATE src/windows_shell.cpp src/ls_c_desktop.cpp
    src/ls_c_text_view.cpp windows/MasterX.rc)
  set_source_files_properties(windows/MasterX.rc PROPERTIES
    OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/windows/MasterX.ico")
  target_include_directories(MasterX PRIVATE
    "$<$<COMPILE_LANGUAGE:RC>:${CMAKE_CURRENT_SOURCE_DIR}/windows>")

  foreach(module IN ITEMS cstd mxvk graphics)
    if((NOT EXISTS "${MASTERX_MXPARSER_ROOT}/bin/${module}.dll" AND
        NOT EXISTS "${MASTERX_MXPARSER_ROOT}/bin/ls-${module}.dll") OR
       NOT EXISTS "${MASTERX_MXPARSER_ROOT}/share/ls-c/${module}.ls-h")
      message(FATAL_ERROR
        "The MXParser install at ${MASTERX_MXPARSER_ROOT} must include the ${module} module DLL and ${module}.ls-h.")
    endif()
  endforeach()
  file(GLOB mxparser_modules CONFIGURE_DEPENDS LIST_DIRECTORIES FALSE
    "${MASTERX_MXPARSER_ROOT}/bin/*.dll"
    "${MASTERX_MXPARSER_ROOT}/share/ls-c/*.ls-h"
  )
  if(NOT MASTERX_USE_SDL2)
    list(FILTER mxparser_modules EXCLUDE REGEX "/SDL3(_ttf)?\\.dll$")
    list(APPEND mxparser_modules "$<TARGET_FILE:SDL3::SDL3>" "$<TARGET_FILE:SDL3_ttf::SDL3_ttf>")
  endif()
  if(NOT MASTERX_LSC_EXECUTABLE)
    set(MASTERX_LSC_EXECUTABLE "${MASTERX_MXPARSER_ROOT}/bin/ls-c.exe")
  endif()
  if(NOT EXISTS "${MASTERX_LSC_EXECUTABLE}")
    message(FATAL_ERROR "Missing standalone ls-C interpreter: ${MASTERX_LSC_EXECUTABLE}")
  endif()
  add_custom_target(MasterXModules
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:MasterX>/modules"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      ${mxparser_modules} "$<TARGET_FILE_DIR:MasterX>/modules"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${MASTERX_LSC_EXECUTABLE}"
      "$<TARGET_FILE_DIR:MasterX>/modules/ls-c.exe"
    VERBATIM
  )
  if(IS_DIRECTORY "${MASTERX_MXPARSER_ROOT}/bin/data")
    add_custom_command(TARGET MasterXModules POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_directory "${MASTERX_MXPARSER_ROOT}/bin/data"
        "$<TARGET_FILE_DIR:MasterX>/modules/data" VERBATIM)
  endif()
  add_dependencies(MasterX MasterXModules)
  install(FILES ${mxparser_modules} DESTINATION modules)
  install(PROGRAMS "${MASTERX_LSC_EXECUTABLE}" DESTINATION modules RENAME ls-c.exe)
  install(DIRECTORY "${MASTERX_MXPARSER_ROOT}/bin/data" DESTINATION modules OPTIONAL)
  # MXVK looks for its default shaders and font beside the host executable.
  install(DIRECTORY "${MASTERX_MXPARSER_ROOT}/bin/data" DESTINATION . OPTIONAL)

  set(mxparser_examples "${MASTERX_MXPARSER_ROOT}/share/ls-c/examples")
  if(NOT IS_DIRECTORY "${mxparser_examples}")
    get_filename_component(mxparser_examples
      "${CMAKE_CURRENT_SOURCE_DIR}/../../MXParser/examples" ABSOLUTE)
  endif()
  set(MASTERX_LSC_EXAMPLES_DIR "${mxparser_examples}" CACHE PATH "Path to the ls-c examples")
  if(IS_DIRECTORY "${MASTERX_LSC_EXAMPLES_DIR}")
    install(DIRECTORY "${MASTERX_LSC_EXAMPLES_DIR}/" DESTINATION examples
      FILES_MATCHING
      PATTERN "*.c"
      PATTERN "*.ls-h"
      PATTERN "*.md"
      PATTERN "*.bmp"
      PATTERN "*.png"
      PATTERN "*.ttf"
      PATTERN "*.spv"
      PATTERN "*.obj"
      PATTERN "*.txt"
      PATTERN "*.vert"
      PATTERN "*.frag"
      PATTERN "CMakeLists.txt" EXCLUDE
      PATTERN "module.ls-h" EXCLUDE
    )
    # Older SDK example trees can omit the optional MXVK declaration.
    if(EXISTS "${MASTERX_LSC_EXAMPLES_DIR}/mxvk/mxvk.ls-h")
      install(FILES "${MASTERX_LSC_EXAMPLES_DIR}/mxvk/mxvk.ls-h" DESTINATION modules)
      add_custom_command(TARGET MasterX POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${MASTERX_LSC_EXAMPLES_DIR}/mxvk/mxvk.ls-h"
          "$<TARGET_FILE_DIR:MasterX>/modules/mxvk.ls-h"
        VERBATIM)
    endif()
    install(DIRECTORY "${MASTERX_MXPARSER_ROOT}/bin/darkside"
      DESTINATION examples/mxvk OPTIONAL)
  else()
    message(WARNING "Set MASTERX_LSC_EXAMPLES_DIR to the MXParser examples directory to install the ls-c examples.")
  endif()
  install(DIRECTORY examples/masterx DESTINATION examples
    FILES_MATCHING PATTERN "*.c" PATTERN "*.png" PATTERN "*.vert" PATTERN "*.frag")
  install(DIRECTORY "${MASTERX_MXPARSER_ROOT}/share/ls-c/examples/mxvk/circuit-stack"
    DESTINATION examples/mxvk OPTIONAL)
  install(FILES examples/masterx/masterx-desktop.c DESTINATION examples)
  install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/../MasterX_API.md" DESTINATION .)
  add_custom_command(TARGET MasterX POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:MasterX>/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${CMAKE_CURRENT_SOURCE_DIR}/examples/masterx" "$<TARGET_FILE_DIR:MasterX>/examples/masterx"
    VERBATIM
  )
  install(TARGETS MasterX RUNTIME_DEPENDENCY_SET masterx_runtime RUNTIME DESTINATION .)
  install(RUNTIME_DEPENDENCY_SET masterx_runtime
    DIRECTORIES "$<TARGET_FILE_DIR:MasterX>"
    PRE_EXCLUDE_REGEXES "^api-ms-" "^ext-ms-"
    POST_EXCLUDE_REGEXES "[/\\\\][Ss][Yy][Ss][Tt][Ee][Mm]32[/\\\\]"
    RUNTIME DESTINATION .
  )
  if(MSVC)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
    include(InstallRequiredSystemLibraries)
  endif()
  install(DIRECTORY assets DESTINATION . PATTERN "*~" EXCLUDE)
  install(DIRECTORY system_shaders DESTINATION assets
    FILES_MATCHING PATTERN "*.glsl" PATTERN "*.frag")
else()
  include(GNUInstallDirs)
  # macOS exposes desktop OpenGL through the system framework. Linux keeps
  # using GLES2 because that is the context requested by the native desktop.
  if(APPLE)
    find_package(OpenGL REQUIRED)
    target_link_libraries(MasterX PRIVATE OpenGL::GL)
  else()
    find_package(OpenGL REQUIRED COMPONENTS GLES2)
    target_link_libraries(MasterX PRIVATE OpenGL::GLES2)
  endif()
  set(masterx_data_dir "${CMAKE_INSTALL_DATADIR}/applications/MasterX")
  file(RELATIVE_PATH masterx_data_from_bin "${CMAKE_INSTALL_FULL_BINDIR}"
    "${CMAKE_INSTALL_FULL_DATADIR}/applications/MasterX")
  target_compile_definitions(MasterX PRIVATE "MASTERX_DATA_FROM_BIN=\"${masterx_data_from_bin}\"")
  install(TARGETS MasterX RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
  install(DIRECTORY assets DESTINATION "${masterx_data_dir}" PATTERN "*~" EXCLUDE)
  install(DIRECTORY system_shaders DESTINATION "${masterx_data_dir}/assets"
    FILES_MATCHING PATTERN "*.glsl" PATTERN "*.frag")
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(MASTERX_ASTEROIDS_ASSET_DIR "" CACHE PATH
      "Directory containing the built Asteroids.mx and its data")
    if(MASTERX_ASTEROIDS_ASSET_DIR)
      install(FILES "${MASTERX_ASTEROIDS_ASSET_DIR}/Asteroids.mx"
        DESTINATION "${masterx_data_dir}/examples/pascal/Asteroids")
      install(DIRECTORY "${MASTERX_ASTEROIDS_ASSET_DIR}/data/"
        DESTINATION "${masterx_data_dir}/examples/pascal/Asteroids/data")
    endif()
    install(FILES MasterX_System.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
    install(FILES assets/images/xicon.png
      DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps"
      RENAME MasterX_System.png)
  endif()

  add_custom_command(TARGET MasterX POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:MasterX>/assets"
    VERBATIM)

  if(CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin)$")
    target_compile_definitions(MasterX PRIVATE MASTERX_DESKTOP_LAUNCHERS)
    find_library(MASTERX_UTIL_LIBRARY util)
    if(MASTERX_UTIL_LIBRARY)
      target_link_libraries(MasterX PRIVATE "${MASTERX_UTIL_LIBRARY}")
    endif()
    set(MASTERX_LSC "AUTO" CACHE STRING "Enable ls-C desktop scripting (AUTO, ON, OFF)")
    set_property(CACHE MASTERX_LSC PROPERTY STRINGS AUTO ON OFF)
    set(MASTERX_MXPARSER_ROOT "" CACHE PATH "MXParser and MXLex SDK installation")
    if(NOT MASTERX_LSC MATCHES "^(AUTO|ON|OFF)$")
      message(FATAL_ERROR "MASTERX_LSC must be AUTO, ON or OFF")
    endif()
    if(NOT MASTERX_LSC STREQUAL "OFF" AND NOT MASTERX_USE_SDL2)
      if(MASTERX_MXPARSER_ROOT)
        file(REAL_PATH "${MASTERX_MXPARSER_ROOT}" mxparser_prefix)
        list(PREPEND CMAKE_PREFIX_PATH "${mxparser_prefix}")
        # A previous configure may have found packages in a different SDK.
        foreach(package IN ITEMS MXParser MXLex)
          if(${package}_DIR)
            file(REAL_PATH "${${package}_DIR}" cached_package_dir)
            cmake_path(IS_PREFIX mxparser_prefix "${cached_package_dir}" NORMALIZE in_sdk)
            if(NOT in_sdk)
              unset(${package}_DIR CACHE)
            endif()
          endif()
        endforeach()
        find_package(MXParser CONFIG QUIET PATHS "${mxparser_prefix}" NO_DEFAULT_PATH)
      else()
        find_package(MXParser CONFIG QUIET)
      endif()
      # Resolve the modules and their matching declarations from the same SDK.
      get_filename_component(mxparser_lib_dir "${MXParser_DIR}/../.." ABSOLUTE)
      if(NOT MASTERX_MXPARSER_ROOT)
        get_filename_component(mxparser_prefix "${mxparser_lib_dir}/.." ABSOLUTE)
        if(NOT EXISTS "${mxparser_prefix}/share/ls-c/cstd.ls-h")
          get_filename_component(mxparser_prefix "${mxparser_prefix}/.." ABSOLUTE)
        endif()
      endif()
      set(mxparser_import_dir "${mxparser_prefix}/share/ls-c")
      set(mxparser_shared_suffix "${CMAKE_SHARED_LIBRARY_SUFFIX}")
      if(MXParser_FOUND AND EXISTS "${mxparser_lib_dir}/libcstd${mxparser_shared_suffix}"
          AND EXISTS "${mxparser_import_dir}/cstd.ls-h")
        find_package(Threads REQUIRED)
        target_compile_definitions(MasterX PRIVATE MASTERX_LSC)
        target_link_libraries(MasterX PRIVATE mxparser::mxparser Threads::Threads)
        target_sources(MasterX PRIVATE src/linux_shell.cpp src/ls_c_desktop.cpp src/ls_c_text_view.cpp)

        set(mxparser_modules "${mxparser_lib_dir}/libcstd${mxparser_shared_suffix}" "${mxparser_import_dir}/cstd.ls-h")
        foreach(module IN ITEMS graphics mxvk)
          if(EXISTS "${mxparser_lib_dir}/libls-${module}${mxparser_shared_suffix}" AND
              EXISTS "${mxparser_import_dir}/${module}.ls-h")
            list(APPEND mxparser_modules "${mxparser_lib_dir}/libls-${module}${mxparser_shared_suffix}"
              "${mxparser_import_dir}/${module}.ls-h")
          endif()
        endforeach()
        set(mxparser_examples "${mxparser_import_dir}/examples")
        if(NOT IS_DIRECTORY "${mxparser_examples}" AND
            IS_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../../MXParser/examples")
          get_filename_component(mxparser_examples
            "${CMAKE_CURRENT_SOURCE_DIR}/../../MXParser/examples" ABSOLUTE)
        endif()
        set(MASTERX_LSC_EXAMPLES_DIR "${mxparser_examples}" CACHE PATH "Path to the ls-C examples")
        if(NOT MASTERX_LSC_EXECUTABLE)
          set(MASTERX_LSC_EXECUTABLE "${mxparser_prefix}/bin/ls-c")
        endif()
        if(NOT EXISTS "${MASTERX_LSC_EXECUTABLE}")
          message(FATAL_ERROR "Missing standalone ls-C interpreter: ${MASTERX_LSC_EXECUTABLE}")
        endif()
        add_custom_target(MasterXLinuxModules
          COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:MasterX>/modules"
          COMMAND ${CMAKE_COMMAND} -E copy_if_different ${mxparser_modules} "$<TARGET_FILE_DIR:MasterX>/modules"
          COMMAND ${CMAKE_COMMAND} -E copy_if_different "${MASTERX_LSC_EXECUTABLE}"
            "$<TARGET_FILE_DIR:MasterX>/modules/ls-c"
          COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/examples/masterx"
            "$<TARGET_FILE_DIR:MasterX>/examples/masterx"
          VERBATIM)
        add_dependencies(MasterX MasterXLinuxModules)
        if(IS_DIRECTORY "${mxparser_prefix}/bin/data")
          add_custom_command(TARGET MasterXLinuxModules POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${mxparser_prefix}/bin/data"
              "$<TARGET_FILE_DIR:MasterX>/data"
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${mxparser_prefix}/bin/data"
              "$<TARGET_FILE_DIR:MasterX>/modules/data" VERBATIM)
        endif()
        install(FILES ${mxparser_modules} DESTINATION "${masterx_data_dir}/modules")
        install(PROGRAMS "${MASTERX_LSC_EXECUTABLE}"
          DESTINATION "${masterx_data_dir}/modules" RENAME ls-c)
        install(DIRECTORY "${mxparser_prefix}/bin/data" DESTINATION "${masterx_data_dir}/modules" OPTIONAL)
        install(DIRECTORY "${mxparser_prefix}/bin/data" DESTINATION "${CMAKE_INSTALL_BINDIR}" OPTIONAL)
        if(IS_DIRECTORY "${MASTERX_LSC_EXAMPLES_DIR}")
          install(DIRECTORY "${MASTERX_LSC_EXAMPLES_DIR}/" DESTINATION "${masterx_data_dir}/examples"
            FILES_MATCHING PATTERN "*.c" PATTERN "*.ls-h" PATTERN "*.md" PATTERN "*.bmp"
            PATTERN "*.png" PATTERN "*.ttf" PATTERN "*.spv" PATTERN "*.obj" PATTERN "*.txt"
            PATTERN "*.vert" PATTERN "*.frag" PATTERN "CMakeLists.txt" EXCLUDE
            PATTERN "module.ls-h" EXCLUDE)
        endif()
        set(MASTERX_DARKSIDE_ASSET_DIR "" CACHE PATH
          "Directory containing the built Darkside data")
        if(MASTERX_DARKSIDE_ASSET_DIR)
          install(DIRECTORY "${MASTERX_DARKSIDE_ASSET_DIR}/data/"
            DESTINATION "${masterx_data_dir}/examples/mxvk/darkside/data")
        else()
          install(DIRECTORY "${mxparser_prefix}/bin/darkside"
            DESTINATION "${masterx_data_dir}/examples/mxvk" OPTIONAL)
        endif()
        install(DIRECTORY "${mxparser_import_dir}/examples/mxvk/circuit-stack"
          DESTINATION "${masterx_data_dir}/examples/mxvk" OPTIONAL)
        install(DIRECTORY examples/masterx DESTINATION "${masterx_data_dir}/examples"
          FILES_MATCHING PATTERN "*.c" PATTERN "*.png" PATTERN "*.vert" PATTERN "*.frag")
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/../MasterX_API.md" DESTINATION "${masterx_data_dir}")
        message(STATUS "MasterX ls-C scripting enabled")
      elseif(MASTERX_LSC STREQUAL "ON" OR MASTERX_MXPARSER_ROOT)
        message(FATAL_ERROR
          "MasterX ls-C scripting requires the POSIX MXParser/MXLex SDK with cstd. "
          "MASTERX_MXPARSER_ROOT='${MASTERX_MXPARSER_ROOT}', MXParser_DIR='${MXParser_DIR}'. "
          "Install MXParser with WITH_NATIVE_MODULES=ON, then set MASTERX_MXPARSER_ROOT to its install prefix. "
          "See the Linux or macOS build instructions in README.md.")
      else()
        message(STATUS "MXParser SDK with cstd not found. MasterX will use the Bash terminal.")
      endif()
    elseif(MASTERX_LSC STREQUAL "ON")
      message(FATAL_ERROR "MasterX ls-C scripting on POSIX requires SDL3")
    endif()
  endif()

endif()

target_link_libraries(MasterX PRIVATE PNG::PNG)
if(MASTERX_USE_SDL2)
  if(WIN32)
    target_link_libraries(MasterX PRIVATE SDL2::SDL2main)
  endif()
  target_link_libraries(MasterX PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf)
else()
  target_compile_definitions(MasterX PRIVATE MASTERX_SDL3)
  target_link_libraries(MasterX PRIVATE SDL3::SDL3 SDL3_ttf::SDL3_ttf)
endif()
