cmake_minimum_required(VERSION 3.16)
project(mxvm LANGUAGES C CXX VERSION 1.1.0)

# CMake 4.3 normalizes runtime-dependency paths before applying the Windows
# exclusion regexes below.  Set the policy explicitly to keep installs quiet
# and deterministic while remaining compatible with older CMake releases.
if(POLICY CMP0207)
    cmake_policy(SET CMP0207 NEW)
endif()

if(WIN32)
    cmake_minimum_required(VERSION 3.21)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
    # Native module entry points have C linkage and can throw C++ exceptions.
    string(REPLACE "/EHsc" "/EHs" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
else()
    if(CMAKE_BUILD_TYPE STREQUAL "Release")
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3")
    else()
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g")
    endif()
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -pedantic -fPIC")
endif()

option(WITH_SDL "Build with SDL module support" OFF)

include(CheckIncludeFileCXX)

check_include_file_cxx("fcntl.h" HAVE_FCNTL_H)
check_include_file_cxx("sys/types.h" HAVE_SYS_TYPES_H)
check_include_file_cxx("sys/stat.h" HAVE_SYS_STAT_H)
check_include_file_cxx("errno.h" HAVE_ERRNO_H)
check_include_file_cxx("cstdint" HAVE_STDINT_H)
check_include_file_cxx("cstring" HAVE_STRING_H)
check_include_file_cxx("cmath" HAVE_MATH_H)
check_include_file_cxx("stdio.h" HAVE_STDIO_H)
check_include_file_cxx("stdlib.h" HAVE_STDLIB_H)
check_include_file_cxx("stdint.h" HAVE_STDINT__H)

if(NOT HAVE_FCNTL_H)
    message(FATAL_ERROR "Missing required header: fcntl.h")
endif()
if(NOT HAVE_SYS_TYPES_H)
    message(FATAL_ERROR "Missing required header: sys/types.h")
endif()
if(NOT HAVE_SYS_STAT_H)
    message(FATAL_ERROR "Missing required header: sys/stat.h")
endif()
if(NOT HAVE_ERRNO_H)
    message(FATAL_ERROR "Missing required header: errno.h")
endif()
if(NOT HAVE_STDINT_H)
    message(FATAL_ERROR "Missing required header: cstdint")
endif()
if(NOT HAVE_STDINT__H)
    message(FATAL_ERROR "Missing required header: stdint.h")
endif()
if(NOT HAVE_STRING_H)
    message(FATAL_ERROR "Missing required header: cstring")
endif()
if(NOT HAVE_MATH_H)
    message(FATAL_ERROR "Missing required header: cmath")
endif()
if(NOT HAVE_STDIO_H)
    message(FATAL_ERROR "Missing required header: stdio.h")
endif()
if(NOT HAVE_STDLIB_H)
    message(FATAL_ERROR "Missing required header: stdlib.h")
endif()

add_library(mxvm SHARED
    src/mxvm.cpp
    src/parser.cpp
    src/instruct.cpp
    src/icode.cpp
    src/icode_gen.cpp
    src/icode_gen_x64.cpp
    src/icode_gen_arm64.cpp
    src/icode_exec.cpp
    src/icode_opt.cpp
    src/ast.cpp
    src/valid.cpp
    src/function.cpp
    src/html_gen.cpp
)

target_link_libraries(mxvm PUBLIC scanner)
if(WIN32 AND NOT MSVC)
    find_package(dlfcn-win32 REQUIRED)
    target_link_libraries(mxvm PUBLIC dlfcn-win32::dl)
elseif(NOT WIN32)
    target_link_libraries(mxvm PUBLIC ${CMAKE_DL_LIBS})
endif()

add_subdirectory(src/scanner)

if(WITH_SDL)
    add_subdirectory(modules/sdl)
endif()
target_include_directories(mxvm PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/include/mxvm
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scanner/include
)

add_subdirectory(modules/io)
add_subdirectory(modules/std)
add_subdirectory(modules/string)
add_compile_definitions()
add_subdirectory(src/vm)
add_subdirectory(src/html_gen)
add_subdirectory(src/frontend)
include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
include(GNUInstallDirs)

# Install the language and VM examples with the compiler so an installation is
# self-contained and can be used as a project/template directory.  Copy the
# complete trees because the examples use companion assets such as fonts and
# bitmaps in addition to their source files.
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/mxvm_src/
    DESTINATION examples/mxvm)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/src/frontend/pas/
    DESTINATION examples/pascal)

if(MSVC)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION ${CMAKE_INSTALL_BINDIR})
    include(InstallRequiredSystemLibraries)
endif()
if(MINGW)
    set(mxvm_runtime_install RUNTIME_DEPENDENCY_SET mxvm_runtime)
endif()
# The generated install script runs in its own policy scope.  Set CMP0207
# there as well so CMake 4.3+ does not warn while resolving DLL dependencies.
install(CODE [[
    if(POLICY CMP0207)
        cmake_policy(SET CMP0207 NEW)
    endif()
]])
install(TARGETS mxvm
    EXPORT mxvmTargets
    ${mxvm_runtime_install}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
if(MINGW)
    get_filename_component(mingw_bin_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
    install(RUNTIME_DEPENDENCY_SET mxvm_runtime
        DIRECTORIES "${mingw_bin_dir}"
        PRE_EXCLUDE_REGEXES "^[Aa][Pp][Ii]-[Mm][Ss]-" "^[Ee][Xx][Tt]-[Mm][Ss]-"
        POST_EXCLUDE_REGEXES "[/\\\\][Ss][Yy][Ss][Tt][Ee][Mm]32[/\\\\]"
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
endif()
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

message(STATUS "CXX_FLAGS: ${CMAKE_CXX_FLAGS}")
message(STATUS "Set CMAKE_BUILD_TYPE to Debug/Release")
if(WITH_SDL)
    message(STATUS "Building with SDL3/SDL3_ttf Support")
else()
    message(STATUS "Building without SDL3/SDL3_ttf Support use -DWITH_SDL=ON")
endif()

