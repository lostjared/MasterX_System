cmake_minimum_required(VERSION 3.16)
project(mxvm LANGUAGES C CXX VERSION 2.2.0)

# Ninja and Makefile generators use one configuration. Release is the useful
# default for installed compiler tools when callers do not provide a build
# type explicitly.
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build configuration" FORCE)
endif()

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
    # /O2 is MSVC's maximum supported speed-optimization preset.  Do not add
    # /GL here: this project links mixed C/C++ module objects and some MSVC
    # toolchain versions reject those objects during DLL linking with /GL.
    set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} /O2")
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /O2")
else()
    if(CMAKE_BUILD_TYPE STREQUAL "Release")
        # GCC/Clang use their highest standard optimization level.  IPO is
        # enabled on Unix; MinGW's export-all-symbols DLL linking is not
        # compatible with LTO-generated symbol types.
        if(NOT WIN32 AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
            set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
        endif()
        set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -O3")
        set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3")
    else()
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g")
    endif()
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -pedantic -fPIC")
endif()

option(WITH_SDL "Build with SDL module support" OFF)
option(WITH_GFX "Build the MXVM bridge to the ls-C graphics runtime" ON)

# Use the configured install layout for runtime discovery as well.
include(GNUInstallDirs)

if(NOT EMSCRIPTEN)
    find_package(unofficial-libffi CONFIG QUIET)
    if(TARGET unofficial::libffi::libffi)
        set(mxvm_ffi_target unofficial::libffi::libffi)
    else()
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND AND NOT LibFFI_INCLUDE_DIR AND NOT LibFFI_LIBRARY)
            pkg_check_modules(LIBFFI QUIET IMPORTED_TARGET libffi)
        endif()
        if(TARGET PkgConfig::LIBFFI)
            set(mxvm_ffi_target PkgConfig::LIBFFI)
        else()
            if(APPLE)
                execute_process(COMMAND xcrun --show-sdk-path
                    OUTPUT_VARIABLE mxvm_apple_sdk OUTPUT_STRIP_TRAILING_WHITESPACE)
            endif()
            find_path(LibFFI_INCLUDE_DIR ffi.h HINTS "${mxvm_apple_sdk}/usr/include/ffi" PATH_SUFFIXES ffi)
            find_library(LibFFI_LIBRARY NAMES ffi libffi HINTS "${mxvm_apple_sdk}/usr/lib")
            if(NOT LibFFI_INCLUDE_DIR OR NOT LibFFI_LIBRARY)
                message(FATAL_ERROR "MXVM requires the libffi development library and headers.")
            endif()
            add_library(mxvm_libffi UNKNOWN IMPORTED)
            set_target_properties(mxvm_libffi PROPERTIES
                IMPORTED_LOCATION "${LibFFI_LIBRARY}"
                INTERFACE_INCLUDE_DIRECTORIES "${LibFFI_INCLUDE_DIR}")
            set(mxvm_ffi_target mxvm_libffi)
        endif()
    endif()
endif()

# MXVK is a runtime-compatible optional module.  Enable it automatically when
# an installed ls-C/MXVK runtime is discoverable, while allowing projects to
# force either behavior with -DWITH_MXVK=ON/OFF.
set(mxvk_data_dir "$ENV{XDG_DATA_HOME}")
if(UNIX AND NOT IS_ABSOLUTE "${mxvk_data_dir}" AND IS_ABSOLUTE "$ENV{HOME}")
    set(mxvk_data_dir "$ENV{HOME}/.local/share")
endif()
if(IS_ABSOLUTE "${mxvk_data_dir}")
    set(mxvk_user_modules "${mxvk_data_dir}/applications/MasterX/modules")
endif()
if(WIN32)
    set(mxvk_runtime_names ls-mxvk.dll)
else()
    # Never let a Windows runtime satisfy a Linux/macOS configure.  Besides
    # being unusable by the native loader, a stale CMake cache can otherwise
    # make a WSL build silently select a DLL from a mounted Windows install.
    if(APPLE)
        set(mxvk_runtime_names libls-mxvk.dylib)
    else()
        set(mxvk_runtime_names libls-mxvk.so)
    endif()
endif()
find_file(MXVK_RUNTIME_LIBRARY
    NAMES ${mxvk_runtime_names}
    PATHS
        "${CMAKE_INSTALL_PREFIX}/bin"
        "${CMAKE_INSTALL_PREFIX}/lib"
        "${CMAKE_INSTALL_PREFIX}/modules"
        "${CMAKE_INSTALL_PREFIX}/lib/modules/mxvk"
        "${CMAKE_INSTALL_FULL_LIBDIR}"
        "${CMAKE_INSTALL_FULL_DATADIR}/applications/MasterX/modules"
        ${mxvk_user_modules}
        "$ENV{MXVK_ROOT}/bin"
        "$ENV{MXVK_ROOT}/lib"
        "/usr/local/lib"
        "/usr/lib"
)
set(MXVM_MXVK_DEFAULT OFF)
if(MXVK_RUNTIME_LIBRARY)
    set(MXVM_MXVK_DEFAULT ON)
endif()
option(WITH_MXVK "Build the MXVK compatibility module" ${MXVM_MXVK_DEFAULT})
option(WITH_MUTATRIS "Install the MXVM Pascal Mutatris example and resources" OFF)
option(WITH_ASTEROIDS "Install the MXVM Pascal Asteroids example resources" OFF)
set(MXVM_ASTEROIDS_ASSET_DEFAULT "${CMAKE_BINARY_DIR}/asteroids-pascal")
if(NOT DEFINED MXVM_ASTEROIDS_ASSET_DIR OR
   "${MXVM_ASTEROIDS_ASSET_DIR}" STREQUAL "")
    set(MXVM_ASTEROIDS_ASSET_DIR "${MXVM_ASTEROIDS_ASSET_DEFAULT}" CACHE PATH
        "Built Asteroids asset directory containing data/")
else()
    set(MXVM_ASTEROIDS_ASSET_DIR "${MXVM_ASTEROIDS_ASSET_DIR}" CACHE PATH
        "Built Asteroids asset directory containing data/")
endif()
set(MXVM_MUTATRIS_ASSET_DEFAULT
    "${CMAKE_CURRENT_SOURCE_DIR}/examples/mxvk/mutatris")
if(NOT DEFINED MXVM_MUTATRIS_ASSET_DIR OR
   "${MXVM_MUTATRIS_ASSET_DIR}" STREQUAL "")
    set(MXVM_MUTATRIS_ASSET_DIR "${MXVM_MUTATRIS_ASSET_DEFAULT}" CACHE PATH
        "Built Mutatris asset directory containing MutatrisAssets.pas, data/, and shaders/"
        FORCE)
else()
    set(MXVM_MUTATRIS_ASSET_DIR "${MXVM_MUTATRIS_ASSET_DIR}" CACHE PATH
        "Built Mutatris asset directory containing MutatrisAssets.pas, data/, and shaders/")
endif()
if(WITH_MUTATRIS AND NOT WITH_MXVK)
    message(FATAL_ERROR "WITH_MUTATRIS requires WITH_MXVK=ON")
endif()
if(WITH_MUTATRIS)
    if(NOT MXVM_MUTATRIS_ASSET_DIR OR
       NOT EXISTS "${MXVM_MUTATRIS_ASSET_DIR}/MutatrisAssets.pas" OR
       NOT EXISTS "${MXVM_MUTATRIS_ASSET_DIR}/data" OR
       NOT EXISTS "${MXVM_MUTATRIS_ASSET_DIR}/shaders")
        message(FATAL_ERROR
            "WITH_MUTATRIS requires MXVM_MUTATRIS_ASSET_DIR to point to the "
            "built Mutatris asset directory containing MutatrisAssets.pas, data/, and shaders/")
    endif()
endif()
if(WITH_ASTEROIDS AND NOT WITH_MXVK)
    message(FATAL_ERROR "WITH_ASTEROIDS requires WITH_MXVK=ON")
endif()
if(WITH_ASTEROIDS)
    foreach(asset IN ITEMS font.ttf sprite_vert.spv space_rox.frag.spv)
        if(NOT EXISTS "${MXVM_ASTEROIDS_ASSET_DIR}/data/${asset}")
            message(FATAL_ERROR
                "WITH_ASTEROIDS requires MXVM_ASTEROIDS_ASSET_DIR to point to "
                "the built Asteroids directory containing data/${asset}")
        endif()
    endforeach()
endif()
if(WITH_MXVK AND NOT MXVK_RUNTIME_LIBRARY)
    message(STATUS "MXVK compatibility module enabled; runtime DLL will be resolved at launch")
elseif(MXVK_RUNTIME_LIBRARY)
    message(STATUS "Found MXVK runtime: ${MXVK_RUNTIME_LIBRARY}")
endif()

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
    src/icode_gen_c.cpp
    src/icode_gen_x64.cpp
    src/icode_gen_arm64.cpp
    src/icode_exec.cpp
    src/bytecode.cpp
    src/icode_opt.cpp
    src/ast.cpp
    src/valid.cpp
    src/function.cpp
    src/html_gen.cpp
)

target_link_libraries(mxvm PUBLIC scanner)
if(WIN32 AND NOT MSVC)
    # Keep MinGW builds self-contained.  The repository includes dlfcn-win32;
    # adding it as a subdirectory also propagates its dlfcn.h include directory
    # to MXVM through the PUBLIC target link below.
    set(MXVM_DLFCN_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/dlfcn-win32-1.4.2")
    if(EXISTS "${MXVM_DLFCN_SOURCE_DIR}/CMakeLists.txt")
        add_subdirectory("${MXVM_DLFCN_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/dlfcn-win32" EXCLUDE_FROM_ALL)
        target_include_directories(mxvm PUBLIC "${MXVM_DLFCN_SOURCE_DIR}/src")
        if(NOT TARGET dlfcn-win32::dl)
            add_library(dlfcn-win32::dl ALIAS dl)
        endif()
    else()
        find_package(dlfcn-win32 REQUIRED)
    endif()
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
if(WITH_MXVK)
    add_subdirectory(modules/mxvk)
endif()
add_compile_definitions()
add_subdirectory(src/vm)
add_subdirectory(src/html_gen)
add_subdirectory(src/frontend)
if(NOT EMSCRIPTEN)
    set(WITH_LSC "AUTO" CACHE STRING "Build lsc2mxvm with the MXParser SDK (AUTO, ON, OFF)")
    set_property(CACHE WITH_LSC PROPERTY STRINGS AUTO ON OFF)
    string(TOUPPER "${WITH_LSC}" mxvm_lsc_mode)
    if(NOT mxvm_lsc_mode MATCHES "^(AUTO|ON|OFF)$")
        message(FATAL_ERROR "WITH_LSC must be AUTO, ON or OFF")
    endif()
    if(NOT mxvm_lsc_mode STREQUAL "OFF")
        add_subdirectory(src/cfrontend)
        if(TARGET lsc2mxvm)
            add_subdirectory(modules/lsc)
            add_dependencies(lsc2mxvm mxvm_lsc mxvm_std mxvm_io mxvm_string)
        endif()
    endif()
    include(modules/sdk_bridge.cmake)
    add_subdirectory(modules/cstd)
    if(TARGET lsc2mxvm)
        add_dependencies(lsc2mxvm mxvm_cstd)
    endif()
    if(WITH_GFX)
        add_subdirectory(modules/gfx)
        if(TARGET lsc2mxvm)
            add_dependencies(lsc2mxvm mxvm_gfx)
        endif()
    endif()
endif()

# Clang cannot link GCC-only LTO objects. Keep the native code alongside
# GCC's optimization data in archives consumed by mxvmc --target llvm.
if(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    foreach(module IN ITEMS std io string sdl mxvk lsc cstd gfx)
        if(TARGET mxvm_${module}_static)
            target_compile_options(mxvm_${module}_static PRIVATE
                "$<$<AND:$<CONFIG:Release>,$<COMPILE_LANG_AND_ID:C,GNU>>:-ffat-lto-objects>"
                "$<$<AND:$<CONFIG:Release>,$<COMPILE_LANG_AND_ID:CXX,GNU>>:-ffat-lto-objects>")
        endif()
    endforeach()
endif()
if(WITH_ASTEROIDS)
    set(MXVM_ASTEROIDS_BYTECODE "${MXVM_ASTEROIDS_ASSET_DIR}/Asteroids.mx")
    if(WIN32)
        set(mxvm_path_separator ";")
    else()
        set(mxvm_path_separator ":")
    endif()
    add_custom_command(OUTPUT "${MXVM_ASTEROIDS_BYTECODE}"
        COMMAND "${CMAKE_COMMAND}" -E env
            "PATH=$<TARGET_FILE_DIR:mxvm>${mxvm_path_separator}$ENV{PATH}"
            $<TARGET_FILE:mxx> -c
            SpaceRoxGame.pas SpaceRoxView.pas asteroids.pas
        COMMAND "${CMAKE_COMMAND}" -E env
            "PATH=$<TARGET_FILE_DIR:mxvm>${mxvm_path_separator}$ENV{PATH}"
            $<TARGET_FILE:mxvmc>
            Asteroids.mxvm --action translate --target bytecode
        WORKING_DIRECTORY "${MXVM_ASTEROIDS_ASSET_DIR}"
        DEPENDS mxx mxvmc mxvm_std mxvm_io mxvm_string mxvm_mxvk
            "${MXVM_ASTEROIDS_ASSET_DIR}/asteroids.pas"
            "${MXVM_ASTEROIDS_ASSET_DIR}/SpaceRoxGame.pas"
            "${MXVM_ASTEROIDS_ASSET_DIR}/SpaceRoxView.pas"
        VERBATIM)
    add_custom_target(asteroids_bytecode ALL DEPENDS "${MXVM_ASTEROIDS_BYTECODE}")
    install(FILES "${MXVM_ASTEROIDS_BYTECODE}"
        DESTINATION examples/pascal/Asteroids)
endif()
include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
# Install the language and VM examples with the compiler so an installation is
# self-contained and can be used as a project/template directory.  Copy the
# complete trees because the examples use companion assets such as fonts and
# bitmaps in addition to their source files.
install(FILES licenses/Hack.txt licenses/DejaVu-Sans.txt DESTINATION licenses)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/mxvm_src/
    DESTINATION examples/mxvm)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/src/frontend/pas/
    DESTINATION examples/pascal)
if(WITH_MXVK)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/examples/mxvk/darkside.pas
        DESTINATION examples/mxvk)
    if(WITH_MUTATRIS)
        install(FILES
            ${CMAKE_CURRENT_SOURCE_DIR}/examples/mxvk/mutatris/mutatris.pas
            ${CMAKE_CURRENT_SOURCE_DIR}/examples/mxvk/mutatris/MutatrisAssets.pas.in
            ${CMAKE_CURRENT_SOURCE_DIR}/examples/mxvk/mutatris/README.md
            DESTINATION examples/mxvk/mutatris)
        install(FILES "${MXVM_MUTATRIS_ASSET_DIR}/MutatrisAssets.pas"
            DESTINATION examples/mxvk/mutatris)
        install(DIRECTORY "${MXVM_MUTATRIS_ASSET_DIR}/data/"
            DESTINATION examples/mxvk/mutatris/data)
        install(DIRECTORY "${MXVM_MUTATRIS_ASSET_DIR}/shaders/"
            DESTINATION examples/mxvk/mutatris/shaders)
    endif()
    if(WITH_ASTEROIDS)
        install(DIRECTORY "${MXVM_ASTEROIDS_ASSET_DIR}/data/"
            DESTINATION examples/pascal/Asteroids/data)
    endif()
    # Keep the Pascal Darkside example runnable from an installed SDK on all
    # supported platforms.  The program resolves its assets from ./data.
    install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/examples/mxvk/data/
        DESTINATION examples/mxvk/data)
endif()

if(WIN32)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/scripts/init-mx.ps1
        DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
if(MSVC)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION ${CMAKE_INSTALL_BINDIR})
    include(InstallRequiredSystemLibraries)
    install(FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/scripts/setup-msvc-x64.bat
        ${CMAKE_CURRENT_SOURCE_DIR}/scripts/setup-msvc-x64.ps1
        DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
endif()
if(MINGW)
    # CMake cannot reliably scan MinGW PE dependencies when the install is
    # generated on a non-Windows host.  Install the MinGW runtime DLLs
    # explicitly so the SDK is self-contained on Windows.
    get_filename_component(mingw_bin_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(MXVM_MINGW_RUNTIME_DIR "${mingw_bin_dir}" CACHE PATH
        "Directory containing the MinGW runtime DLLs")
    set(mxvm_mingw_runtime_dlls
        "${MXVM_MINGW_RUNTIME_DIR}/libstdc++-6.dll"
        "${MXVM_MINGW_RUNTIME_DIR}/libgcc_s_seh-1.dll"
        "${MXVM_MINGW_RUNTIME_DIR}/libwinpthread-1.dll"
    )
    install(FILES ${mxvm_mingw_runtime_dlls}
        DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
endif()
install(TARGETS mxvm
    EXPORT mxvmTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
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

