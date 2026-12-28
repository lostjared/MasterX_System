cmake_minimum_required(VERSION 3.14)
project(sdl-mod VERSION 1.0 LANGUAGES CXX)

include(GNUInstallDirs)
find_package(SDL3 3.2 CONFIG REQUIRED)
find_package(SDL3_ttf 3.2 CONFIG REQUIRED)
add_library(sdl-mod SHARED sdl-module.cpp)
target_compile_features(sdl-mod PRIVATE cxx_std_20)
if(TARGET mxcmd)
    target_link_libraries(sdl-mod PRIVATE mxcmd)
    # Keep the module beside the CLI in the build tree.
    set_target_properties(sdl-mod PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY "${mxcmd_cxx_BINARY_DIR}"
        RUNTIME_OUTPUT_DIRECTORY "${mxcmd_cxx_BINARY_DIR}")
else()
    find_package(libmxcmd CONFIG REQUIRED)
    target_link_libraries(sdl-mod PRIVATE libmxcmd::mxcmd)
    target_include_directories(sdl-mod PRIVATE "${LIBCMD_INCLUDE_DIRS}/mxcmd")
endif()
target_link_libraries(sdl-mod PRIVATE SDL3::SDL3 SDL3_ttf::SDL3_ttf)
if(WIN32)
    set_target_properties(sdl-mod PROPERTIES PREFIX "" WINDOWS_EXPORT_ALL_SYMBOLS ON)
    target_compile_definitions(sdl-mod PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

set(MODULE_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}" CACHE PATH "MXCMD app module directory")
install(TARGETS sdl-mod ${mxcmd_dependencies}
    LIBRARY DESTINATION "${MODULE_INSTALL_DIR}"
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
