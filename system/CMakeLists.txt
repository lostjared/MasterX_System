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

if(WIN32)
  enable_language(RC)
endif()
include(MXVMGames.cmake)

set(MASTERX_MUTATRIS_BYTECODE "" CACHE FILEPATH "Precompiled Mutatris.mx file to install")
set(MASTERX_MUTATRIS_RESOURCE_DIR "${MASTERX_MXVM_SOURCE_DIR}/examples/mxvk/mutatris"
  CACHE PATH "Mutatris data and shader resource directory")
set(MASTERX_SUPERMASTERKONG_SOURCE_DIR "${MASTERX_MXVM_SOURCE_DIR}/src/frontend/pas/SuperMasterKong"
  CACHE PATH "SuperMasterKong Pascal source and asset directory")
set(MASTERX_ASTEROIDS_ASSET_DIR "" CACHE PATH "Built SpaceRox assets and Pascal sources")

set(mutatris_dest "${masterx_data_dir}/examples/mxvk/Mutatris")
set(mutatris_source "${MASTERX_MUTATRIS_RESOURCE_DIR}")
if(IS_DIRECTORY "${mutatris_source}/data" AND IS_DIRECTORY "${mutatris_source}/shaders")
  if(NOT MASTERX_NATIVE_GAMES AND MASTERX_MUTATRIS_BYTECODE)
    install(FILES "${MASTERX_MUTATRIS_BYTECODE}" DESTINATION "${mutatris_dest}" COMPONENT Mutatris)
  elseif(MASTERX_MXX_EXECUTABLE AND MASTERX_MXVMC_EXECUTABLE AND
         EXISTS "${mutatris_source}/MutatrisAssets.pas" AND EXISTS "${mutatris_source}/mutatris.pas")
    masterx_pascal_game(Mutatris "${mutatris_source}" "${CMAKE_BINARY_DIR}/mutatris-pascal"
      "${mutatris_dest}" SOURCES MutatrisAssets.pas mutatris.pas MODULES io mxvk std string)
  elseif(NOT MASTERX_NATIVE_GAMES)
    foreach(candidate IN ITEMS "${CMAKE_BINARY_DIR}/mutatris-pascal/Mutatris.mx"
        "${CMAKE_CURRENT_SOURCE_DIR}/../build/mutatris-pascal/Mutatris.mx"
        "${MASTERX_MXVM_SOURCE_DIR}/examples/mxvk/mutatris/Mutatris.mx")
      if(EXISTS "${candidate}")
        install(FILES "${candidate}" DESTINATION "${mutatris_dest}" COMPONENT Mutatris)
        set(MASTERX_MUTATRIS_BYTECODE "${candidate}")
        break()
      endif()
    endforeach()
  endif()
  if(TARGET MasterXMutatrisNative OR TARGET MasterXMutatrisBytecode OR MASTERX_MUTATRIS_BYTECODE)
    install(DIRECTORY "${mutatris_source}/data" "${mutatris_source}/shaders"
      DESTINATION "${mutatris_dest}" COMPONENT Mutatris)
  endif()
endif()

if(MASTERX_ASTEROIDS_ASSET_DIR)
  set(asteroids_dest "${masterx_data_dir}/examples/pascal/Asteroids")
  if(MASTERX_NATIVE_GAMES)
    masterx_pascal_game(Asteroids "${MASTERX_ASTEROIDS_ASSET_DIR}"
      "${CMAKE_BINARY_DIR}/asteroids-pascal" "${asteroids_dest}"
      SOURCES SpaceRoxGame.pas SpaceRoxView.pas asteroids.pas MODULES mxvk std string)
  else()
    install(FILES "${MASTERX_ASTEROIDS_ASSET_DIR}/Asteroids.mx"
      DESTINATION "${asteroids_dest}" COMPONENT Asteroids)
  endif()
  install(DIRECTORY "${MASTERX_ASTEROIDS_ASSET_DIR}/data"
    DESTINATION "${asteroids_dest}" COMPONENT Asteroids)
endif()

if(MASTERX_MXX_EXECUTABLE AND MASTERX_MXVMC_EXECUTABLE)
  set(pascal "${MASTERX_MXVM_SOURCE_DIR}/src/frontend/pas")
  set(kong "${MASTERX_SUPERMASTERKONG_SOURCE_DIR}")
  if(EXISTS "${kong}/SuperMasterKong.pas")
    set(dest "${masterx_data_dir}/examples/pascal/SuperMasterKong")
    masterx_pascal_game(SuperMasterKong "${kong}" "${CMAKE_BINARY_DIR}/supermasterkong-pascal"
      "${dest}" SOURCES KongFiles.pas KongVideo.pas KongGame.pas KongMenus.pas SuperMasterKong.pas
      MODULES io sdl std string)
    install(DIRECTORY "${kong}/assets" DESTINATION "${dest}" COMPONENT SuperMasterKong)
  endif()

  if(EXISTS "${pascal}/breakout/breakout.pas")
    set(dest "${masterx_data_dir}/examples/pascal/Breakout")
    set(work "${CMAKE_BINARY_DIR}/breakout-pascal")
    configure_file("${pascal}/breakout/font.ttf" "${work}/font.ttf" COPYONLY)
    masterx_pascal_game(Breakout "${pascal}/breakout" "${work}" "${dest}"
      SOURCES breakout.pas MODULES sdl std string)
    install(FILES "${pascal}/breakout/font.ttf" DESTINATION "${dest}" COMPONENT Breakout)
  endif()

  if(EXISTS "${pascal}/MasterPiece/MasterPiece.pas")
    set(dest "${masterx_data_dir}/examples/pascal/MasterPiece")
    set(work "${CMAKE_BINARY_DIR}/masterpiece-pascal")
    file(COPY "${pascal}/MasterPiece/img" DESTINATION "${work}")
    masterx_pascal_game(MasterPiece "${pascal}/MasterPiece" "${work}" "${dest}"
      SOURCES BlockTypes.pas PieceUnit.pas GridUnit.pas GameUI.pas MasterPiece.pas
      MODULES io sdl std string)
    install(DIRECTORY "${pascal}/MasterPiece/img" DESTINATION "${dest}" COMPONENT MasterPiece)
  endif()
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

add_dependencies(MasterX MasterXGames)

set(MASTERX_POOL_DEMO_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../MXVK/examples/pool_demo"
  CACHE PATH "Original MXVK pool_demo assets")
find_program(MASTERX_LSC2MXVM_EXECUTABLE lsc2mxvm HINTS "${mxvm_bin}")
set(pool_default OFF)
if(MASTERX_LSC2MXVM_EXECUTABLE AND MASTERX_MXVMC_EXECUTABLE AND
   EXISTS "${MASTERX_POOL_DEMO_DIR}/data" AND EXISTS "${MASTERX_MXPARSER_ROOT}/bin/data/default.ttf")
  set(pool_default ON)
endif()
option(MASTERX_BUILD_POOL "Build and install the ls-C 3D Pool desktop game" ${pool_default})
if(MASTERX_BUILD_POOL)
  add_subdirectory("${MASTERX_MXVM_SOURCE_DIR}/examples/lsc" pool-lsc)
endif()

set(mutatris3d_default OFF)
if(MASTERX_LSC2MXVM_EXECUTABLE AND MASTERX_MXVMC_EXECUTABLE AND
   EXISTS "${MASTERX_MXPARSER_ROOT}/bin/data/default.ttf" AND
   (NOT MASTERX_NATIVE_GAMES OR NOT DEFINED MASTERX_NATIVE_MXVK OR MASTERX_NATIVE_MXVK))
  set(mutatris3d_default ON)
endif()
option(MASTERX_BUILD_MUTATRIS3D "Build and install the ls-C Mutatris 3D game" ${mutatris3d_default})
if(MASTERX_BUILD_MUTATRIS3D)
  add_subdirectory("${MASTERX_MXVM_SOURCE_DIR}/examples/lsc/Mutatris3D" mutatris3d-lsc)
endif()

function(masterx_mxvk_game name)
  # Linux can build the SDL games without installing the MXVK static library.
  if(MASTERX_NATIVE_GAMES AND DEFINED MASTERX_NATIVE_MXVK AND NOT MASTERX_NATIVE_MXVK)
    return()
  endif()
  string(TOUPPER "${name}" option_name)
  string(TOLOWER "${name}" key)
  option(MASTERX_BUILD_${option_name} "Build and install the MXVK ${name} game" ON)
  if(NOT MASTERX_BUILD_${option_name} OR NOT MASTERX_MXX_EXECUTABLE OR NOT MASTERX_MXVMC_EXECUTABLE)
    return()
  endif()
  find_program(GLSLC glslc HINTS "$ENV{VULKAN_SDK}/bin")
  if(NOT GLSLC)
    message(STATUS "${name} requires glslc. Install the Vulkan SDK or shader compiler to build it.")
    return()
  endif()
  set(source "${MASTERX_MXVM_SOURCE_DIR}/examples/pascal/${name}")
  set(work "${CMAKE_CURRENT_BINARY_DIR}/${key}-pascal")
  set(dest "${masterx_data_dir}/examples/pascal/${name}")
  add_subdirectory("${source}" "${work}" EXCLUDE_FROM_ALL)
  # Each game's asset project has already staged its Pascal sources.
  masterx_pascal_game("${name}" "${work}" "${work}" "${dest}" SOURCES ${ARGN}
    MODULES io mxvk std string ASSETS "${key}_assets")
  if(name STREQUAL "LostMasterPiece2")
    install(FILES "${work}/README.md" "${work}/Hack-LICENSE.txt"
      DESTINATION "${dest}" COMPONENT "${name}")
  else()
    install(FILES "${work}/MXVK-LICENSE.txt" "${work}/Hack-LICENSE.txt"
      "${work}/LICENSE.noto-fonts-cjk.txt" DESTINATION "${dest}" COMPONENT "${name}")
  endif()
  install(DIRECTORY "${work}/data" DESTINATION "${dest}" COMPONENT "${name}")
endfunction()

masterx_mxvk_game(Asteroids3D AsteroidsFlight.pas AsteroidsRound.pas AsteroidsCamera.pas
  AsteroidsDisplay.pas asteroids3d.pas)
masterx_mxvk_game(Defender DefenderWorld.pas DefenderView.pas defender.pas)
masterx_mxvk_game(Breakout3D BreakoutBoard.pas BreakoutDisplay.pas breakout3d.pas)
masterx_mxvk_game(Tetris3D TetrisBoard.pas TetrisView.pas tetris3d.pas)
masterx_mxvk_game(Pong PongBoard.pas PongView.pas pong.pas)
masterx_mxvk_game(LostMasterPiece2 LostBoard.pas LostView.pas lostmasterpiece2.pas)

# Only rewrite MXVM launchers. The original path= entries keep every game
# in its own working directory, even when the executable lives under bin/.
if(MASTERX_NATIVE_GAMES)
  string(REGEX MATCHALL "program=examples/[^\n\r]+[.]mx[\n\r]" programs "${config}")
  foreach(program IN LISTS programs)
    string(STRIP "${program}" program)
    get_filename_component(game "${program}" NAME_WE)
    if(TARGET MasterX${game}Native)
      string(REPLACE "${program}" "program=bin/${game}${CMAKE_EXECUTABLE_SUFFIX}" config "${config}")
    else()
      # An empty program hides optional games that were disabled at configure time.
      string(REPLACE "${program}" "program=" config "${config}")
    endif()
  endforeach()
  set(desktop_config "${CMAKE_CURRENT_BINARY_DIR}/native/mx.cfg")
  file(CONFIGURE OUTPUT "${desktop_config}" CONTENT "@config@" @ONLY)
  install(DIRECTORY "${MASTERX_MXPARSER_ROOT}/bin/data"
    DESTINATION "${masterx_data_dir}/bin" OPTIONAL)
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
  install(DIRECTORY assets DESTINATION . PATTERN "*~" EXCLUDE PATTERN "mx.cfg" EXCLUDE)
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
  file(RELATIVE_PATH masterx_data_from_bin "${CMAKE_INSTALL_FULL_BINDIR}"
    "${CMAKE_INSTALL_FULL_DATADIR}/applications/MasterX")
  target_compile_definitions(MasterX PRIVATE "MASTERX_DATA_FROM_BIN=\"${masterx_data_from_bin}\"")
  install(TARGETS MasterX RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
  install(DIRECTORY assets DESTINATION "${masterx_data_dir}" PATTERN "*~" EXCLUDE PATTERN "mx.cfg" EXCLUDE)
  install(DIRECTORY system_shaders DESTINATION "${masterx_data_dir}/assets"
    FILES_MATCHING PATTERN "*.glsl" PATTERN "*.frag")
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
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

install(FILES "${desktop_config}" DESTINATION "${masterx_data_dir}/assets")
# Game-only builds can switch modes without relinking MasterX. Stage the
# selected launchers at generation time, and restore them after the full
# desktop's asset copy (which includes the bytecode version of mx.cfg).
file(GENERATE OUTPUT "$<TARGET_FILE_DIR:MasterX>/assets/mx.cfg" INPUT "${desktop_config}")
add_custom_command(TARGET MasterX POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${desktop_config}"
    "$<TARGET_FILE_DIR:MasterX>/assets/mx.cfg" VERBATIM)
set_property(TARGET MasterX APPEND PROPERTY LINK_DEPENDS "${desktop_config}")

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
