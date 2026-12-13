cmake_minimum_required(VERSION 3.21...4.3)
project(MasterX LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED True)
option(MASTERX_USE_SDL2 "Use SDL2 for older desktop runtimes" OFF)
if(MASTERX_USE_SDL2)
  find_package(SDL2 CONFIG REQUIRED)
  find_package(SDL2_ttf CONFIG REQUIRED)
else()
  find_package(SDL3 CONFIG REQUIRED)
  find_package(SDL3_ttf CONFIG REQUIRED)
endif()
find_package(PNG REQUIRED)

add_executable(MasterX
  src/main.cpp src/window.cpp src/gl_context.cpp src/splash.cpp src/dimension.cpp
  src/terminal.cpp src/terminal_tabs.cpp src/mx_editor.cpp src/mx_controls.cpp
  src/mx_window.cpp src/mx_system_bar.cpp src/mx_event.cpp src/loadpng.cpp
  src/masterpiece.cpp src/cfg.cpp src/matrix.cpp src/mx_menu.cpp
  src/asteroid_window.cpp src/tetris_window.cpp src/messagebox.cpp
  src/pac_window.cpp src/pong_window.cpp
)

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
  target_compile_definitions(MasterX PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _USE_MATH_DEFINES)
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
  endif()
  add_custom_target(MasterXModules
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:MasterX>/modules"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      ${mxparser_modules} "$<TARGET_FILE_DIR:MasterX>/modules"
    VERBATIM
  )
  add_dependencies(MasterX MasterXModules)
  install(FILES ${mxparser_modules} DESTINATION modules)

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
    install(DIRECTORY "${MASTERX_MXPARSER_ROOT}/bin/darkside"
      DESTINATION examples/mxvk OPTIONAL)
  else()
    message(WARNING "Set MASTERX_LSC_EXAMPLES_DIR to the MXParser examples directory to install the ls-c examples.")
  endif()
  install(DIRECTORY examples/masterx DESTINATION examples
    FILES_MATCHING PATTERN "*.c" PATTERN "*.png")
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
else()
  find_package(OpenGL REQUIRED COMPONENTS GLES2)
  target_link_libraries(MasterX PRIVATE OpenGL::GLES2)
  install(TARGETS MasterX RUNTIME DESTINATION bin)
  install(DIRECTORY assets DESTINATION share/applications/MasterX)
  install(FILES MasterX_System.desktop DESTINATION share/applications)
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
