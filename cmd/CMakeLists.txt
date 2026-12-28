cmake_minimum_required(VERSION 3.10)
project(mxcmd_cxx VERSION 1.12 LANGUAGES CXX C)


if(WITH_MXCMD)
    set(CMD ON)
    set(MXCMD_BUILD_SDL ON)
else()
    option(CMD "Build command line interface" OFF)
    option(MXCMD_BUILD_SDL "Build the SDL3 app module" OFF)
endif()
option(CONSOLE "Build graphical console" OFF)
option(SHARED "Build shared version of library" OFF)
option(RELEASE "Build with Optimization" OFF)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_INSTALL_RPATH ${CMAKE_INSTALL_PREFIX}/lib)
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)
set(CMAKE_POSITION_INDEPENDENT_CODE ON) 
if(RELEASE)
    set(CMAKE_BUILD_TYPE Release)
elseif(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# The shell and dynamically loaded module must share one interpreter state.
set(mxcmd_library_type STATIC)
if(SHARED OR MXCMD_BUILD_SDL)
    set(mxcmd_library_type SHARED)
    set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
endif()

add_library(mxcmd ${mxcmd_library_type}
    src/scanner.cpp
    src/string_buffer.cpp
    src/types.cpp
    src/command.cpp
    src/stdlib.cpp
    src/ast.cpp
    src/html.cpp
    src/command_reg.cpp
)

set(mxcmd_headers
    ${CMAKE_CURRENT_SOURCE_DIR}/include/command.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/include/scanner.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/include/types.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/include/string_buffer.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/include/ast.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/include/parser.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/include/game_state.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/include/html.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/include/command_reg.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/include/library.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/include/version_info.hpp
)
target_include_directories(mxcmd PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include/mxcmd>")
if(WIN32)
    target_compile_definitions(mxcmd PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
if(MSVC)
    set(mxcmd_warnings /W3 /utf-8)
    if(mxcmd_library_type STREQUAL "SHARED")
        target_compile_definitions(mxcmd INTERFACE MXCMD_IMPORT_DATA)
    endif()
else()
    set(mxcmd_warnings -Wall -pedantic)
endif()

target_compile_options(mxcmd PRIVATE ${mxcmd_warnings})

option(MXCMD_PCRE2 "Enable Perl-compatible regex commands when PCRE2 is available" ON)
set(mxcmd_has_pcre2 OFF)
if(MXCMD_PCRE2)
    find_path(MXCMD_PCRE2_INCLUDE pcre2.h)
    find_library(MXCMD_PCRE2_LIBRARY NAMES pcre2-8)
    if(MXCMD_PCRE2_INCLUDE AND MXCMD_PCRE2_LIBRARY)
        target_include_directories(mxcmd PRIVATE "${MXCMD_PCRE2_INCLUDE}")
        target_link_libraries(mxcmd PRIVATE "${MXCMD_PCRE2_LIBRARY}")
        target_compile_definitions(mxcmd PRIVATE MXCMD_PCRE2)
        set(mxcmd_has_pcre2 ON)
    else()
        message(STATUS "PCRE2 not found. Building MXCMD with legacy regex commands only.")
    endif()
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(mxcmd PRIVATE util)
endif()

if(MSVC AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.21)
    set(mxcmd_dependencies RUNTIME_DEPENDENCY_SET mxcmd_runtime)
endif()

if(CMD)
    add_executable(mxcmd-cli src/cmd.cpp)
    target_link_libraries(mxcmd-cli PRIVATE mxcmd)
    target_compile_options(mxcmd-cli PRIVATE ${mxcmd_warnings})
    find_library(Readline_LIBRARIES NAMES readline)
    find_path(Readline_INCLUDE_DIRS NAMES readline/readline.h)
    if(Readline_LIBRARIES AND Readline_INCLUDE_DIRS)
        target_compile_definitions(mxcmd-cli PRIVATE MXCMD_READLINE)
        target_include_directories(mxcmd-cli PRIVATE ${Readline_INCLUDE_DIRS})
        target_link_libraries(mxcmd-cli PRIVATE ${Readline_LIBRARIES})
    else()
        message(STATUS "Building mxcmd-cli with standard input (no Readline history)")
    endif()
    if(WIN32)
        enable_language(RC)
        target_sources(mxcmd-cli PRIVATE data/icon.rc)
        target_include_directories(mxcmd-cli PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/data)
    endif()
endif()

if(MXCMD_BUILD_SDL)
    add_subdirectory(modules/sdl)
endif()

if(CONSOLE)
    find_package(SDL2 REQUIRED)
    find_package(SDL2_ttf REQUIRED)
    find_package(SDL2_mixer REQUIRED)
    find_package(libmx2 REQUIRED)
    find_Package(glm REQUIRED)
    add_executable(cmd-console
        src/console_full.cpp
    )
    target_include_directories(cmd-console PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${libmx2_INCLUDE_DIRS}
        ${SDL2_INCLUDE_DIRS} 
        ${SDL2_TTF_INCLUDE_DIRS}
        ${SDL2_MIXER_INCLUDE_DIRS}
	    ${GLM_INCLUDE_DIRS}
    )
    if(WIN32)
        set_target_properties(cmd-console PROPERTIES WIN32_EXECUTABLE TRUE)
    endif()
    
    target_link_libraries(cmd-console PRIVATE
        mxcmd
        libmx2::mx 
        ${SDL2_LIBRARIES} 
        ${SDL2_TTF_LIBRARIES} 
        ${SDL2_MIXER_LIBRARIES}    
    )
    target_compile_options(cmd-console PRIVATE -Wall -pedantic)
if(WIN32)
  set(RESOURCE_FILE "${CMAKE_CURRENT_SOURCE_DIR}/data/icon.rc")
  set_source_files_properties(
    ${RESOURCE_FILE}
    PROPERTIES
      LANGUAGE RC
  )
  target_sources(cmd-console PRIVATE ${RESOURCE_FILE})
endif()

endif()

include(GNUInstallDirs)

set_target_properties(mxcmd PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    PUBLIC_HEADER "${mxcmd_headers}"
    OUTPUT_NAME "mxcmd"  
)


install(TARGETS mxcmd
    EXPORT mxcmdTargets
    ${mxcmd_dependencies}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}      
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}      
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}      
    PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/mxcmd  
)

install(
    FILES ${CMAKE_CURRENT_SOURCE_DIR}/include/3rdparty/dylib.hpp
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/mxcmd/3rdparty
)

install(EXPORT mxcmdTargets
    FILE mxcmdTargets.cmake
    NAMESPACE libmxcmd::  
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/libmxcmd
)

include(CMakePackageConfigHelpers)

configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/libmxcmdConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/libmxcmdConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/libmxcmd  
    PATH_VARS CMAKE_INSTALL_INCLUDEDIR  
)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/libmxcmdConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

export(
    TARGETS mxcmd
    FILE ${CMAKE_CURRENT_BINARY_DIR}/libmxcmdTargets.cmake
    NAMESPACE libmxcmd::
)


install(
    FILES
        ${CMAKE_CURRENT_BINARY_DIR}/libmxcmdConfig.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/libmxcmdConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/libmxcmd
)

install(
    EXPORT mxcmdTargets
    FILE libmxcmdTargets.cmake
    NAMESPACE libmxcmd::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/libmxcmd
)

if(CMD)
    install(TARGETS mxcmd-cli ${mxcmd_dependencies}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
    install(DIRECTORY scripts/ DESTINATION scripts COMPONENT MXCMDScripts
        FILES_MATCHING PATTERN "*.mxcmd" PATTERN "*.c" PATTERN "Makefile")
    install(FILES README.md DESTINATION scripts COMPONENT MXCMDScripts)
    if(TARGET sdl-mod)
        install(DIRECTORY modules/sdl/ DESTINATION scripts/sdl COMPONENT MXCMDScripts
            FILES_MATCHING PATTERN "*.mxcmd" PATTERN "*.bmp" PATTERN "*.ttf"
            PATTERN "build*" EXCLUDE PATTERN "CMakeFiles" EXCLUDE)
        install(FILES ../compiler/MXVM/licenses/Hack.txt
            DESTINATION scripts/sdl/res COMPONENT MXCMDScripts OPTIONAL)
    endif()
    include(CTest)
    if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
        add_test(NAME mxcmd_cli
            COMMAND ${CMAKE_COMMAND} "-DCLI=$<TARGET_FILE:mxcmd-cli>"
                    "-DHAS_PCRE2=${mxcmd_has_pcre2}"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.cmake")
        add_test(NAME mxcmd_glob
            COMMAND ${CMAKE_COMMAND} "-DCLI=$<TARGET_FILE:mxcmd-cli>"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/glob.cmake")
        add_test(NAME mxcmd_scripts
            COMMAND ${CMAKE_COMMAND} "-DCLI=$<TARGET_FILE:mxcmd-cli>"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/scripts.cmake")
        if(TARGET sdl-mod)
            add_test(NAME mxcmd_sdl
                COMMAND ${CMAKE_COMMAND} "-DCLI=$<TARGET_FILE:mxcmd-cli>"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/sdl.cmake")
            set_tests_properties(mxcmd_sdl PROPERTIES ENVIRONMENT
                "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;LD_LIBRARY_PATH=$<TARGET_FILE_DIR:sdl-mod>;DYLD_LIBRARY_PATH=$<TARGET_FILE_DIR:sdl-mod>")
        endif()
    endif()
endif()


if(mxcmd_dependencies)
    if(POLICY CMP0207)
        cmake_policy(SET CMP0207 NEW)
    endif()
    install(RUNTIME_DEPENDENCY_SET mxcmd_runtime
        DIRECTORIES "$<TARGET_FILE_DIR:mxcmd>"
        PRE_EXCLUDE_REGEXES "^api-ms-" "^ext-ms-"
        POST_EXCLUDE_REGEXES "[/\\\\][Ss][Yy][Ss][Tt][Ee][Mm]32[/\\\\]"
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

if(NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    return()
endif()

if(NOT TARGET uninstall)
  add_custom_target(uninstall
    COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake
    COMMENT "Uninstalling ${PROJECT_NAME}..."
  )
endif()


file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake
"
if(NOT EXISTS \"${CMAKE_CURRENT_BINARY_DIR}/install_manifest.txt\")
  message(FATAL_ERROR \"Cannot find install manifest: ${CMAKE_CURRENT_BINARY_DIR}/install_manifest.txt\")
endif()

file(READ \"${CMAKE_CURRENT_BINARY_DIR}/install_manifest.txt\" files)
string(REGEX REPLACE \"\\n\" \";\" files \"\${files}\")

foreach(file \${files})
  message(STATUS \"Uninstalling: \${file}\")
  if(EXISTS \"\${file}\")
    execute_process(
      COMMAND \${CMAKE_COMMAND} -E remove_directory \"\${file}\"
      COMMAND \${CMAKE_COMMAND} -E remove \"\${file}\"
      OUTPUT_QUIET
      ERROR_QUIET
    )
    # Check if it was a directory and if it's now empty, try to remove it
    # This is a simplified approach; more robust directory removal might be needed
    if(IS_DIRECTORY \"\${file}\")
        # This part is tricky as 'remove_directory' might fail if not empty due to other files
        # A more robust solution would involve listing contents and removing them first
        # or using platform-specific commands.
        # For now, we rely on the fact that install_manifest.txt lists files individually.
        # If a directory is listed, it's usually because it was created by 'install(DIRECTORY...)'.
    endif()
  else()
    message(STATUS \"File not found: \${file}\")
  endif()
endforeach()
message(STATUS \"Uninstallation complete.\")
"
)
