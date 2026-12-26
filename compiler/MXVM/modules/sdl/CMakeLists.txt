cmake_minimum_required(VERSION 3.10)
project(mxvm_sdl)

if(APPLE)
    list(APPEND CMAKE_PREFIX_PATH "/opt/homebrew" "/usr/local")
endif()

set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(WIN32 OR APPLE)
    find_package(SDL3 CONFIG REQUIRED)
    find_package(SDL3_ttf CONFIG REQUIRED)
    if(TARGET SDL3_ttf::SDL3_ttf)
        set(mxvm_sdl_ttf SDL3_ttf::SDL3_ttf)
    else()
        set(mxvm_sdl_ttf SDL3_ttf::SDL3_ttf-static)
    endif()
    set(mxvm_sdl_dependencies SDL3::SDL3 ${mxvm_sdl_ttf})
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL3 REQUIRED IMPORTED_TARGET sdl3)
    pkg_search_module(SDL3_TTF REQUIRED IMPORTED_TARGET sdl3-ttf SDL3_ttf)
    set(mxvm_sdl_dependencies PkgConfig::SDL3 PkgConfig::SDL3_TTF)
endif()

add_library(mxvm_sdl_static STATIC sdl.c)
add_library(mxvm_sdl SHARED sdl.cpp)

target_include_directories(mxvm_sdl_static PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/include/mxvm
)

target_include_directories(mxvm_sdl PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/include/mxvm
)

target_link_libraries(mxvm_sdl_static PRIVATE 
    ${mxvm_sdl_dependencies}
    mxvm
)

target_link_libraries(mxvm_sdl PRIVATE 
    mxvm_sdl_static
    ${mxvm_sdl_dependencies}
    mxvm
    ${mxvm_ffi_target}
)

set_target_properties(mxvm_sdl PROPERTIES
    INSTALL_RPATH "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/modules/sdl"
)

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/sdl.mxvm ${CMAKE_CURRENT_BINARY_DIR}/sdl.mxvm COPYONLY)

install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/sdl.mxvm
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/sdl
    RENAME sdl.mxvm
)

if(WIN32 AND NOT CMAKE_CROSSCOMPILING)
    set(mxvm_sdl_install RUNTIME_DEPENDENCY_SET mxvm_sdl_runtime)
endif()
install(TARGETS mxvm_sdl mxvm_sdl_static
    ${mxvm_sdl_install}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/sdl
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/sdl
    RUNTIME DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/sdl
)
if(WIN32)
    install(FILES
        "$<TARGET_FILE:SDL3::SDL3>"
        "$<TARGET_FILE:${mxvm_sdl_ttf}>"
        DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
    # Generic C programs linked with MSVC use the static MXVM SDL wrapper and
    # therefore also need the SDL import libraries at link time.
    install(FILES
        "$<TARGET_LINKER_FILE:SDL3::SDL3>"
        "$<TARGET_LINKER_FILE:${mxvm_sdl_ttf}>"
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/sdl
    )
    if(CMAKE_CROSSCOMPILING AND TARGET Freetype::Freetype)
        install(FILES "$<TARGET_FILE:Freetype::Freetype>"
            DESTINATION ${CMAKE_INSTALL_BINDIR}
        )
    elseif(CMAKE_CROSSCOMPILING)
        find_file(mxvm_freetype_runtime freetype.dll
            PATHS ${CMAKE_PREFIX_PATH}
            PATH_SUFFIXES bin
            NO_DEFAULT_PATH
        )
        if(mxvm_freetype_runtime)
            install(FILES "${mxvm_freetype_runtime}"
                DESTINATION ${CMAKE_INSTALL_BINDIR}
            )
        endif()
    endif()
endif()
if(WIN32 AND NOT CMAKE_CROSSCOMPILING)
    if(POLICY CMP0207)
        cmake_policy(SET CMP0207 NEW)
    endif()
    install(RUNTIME_DEPENDENCY_SET mxvm_sdl_runtime
        DIRECTORIES "$<TARGET_FILE_DIR:mxvm_sdl>" "$<TARGET_FILE_DIR:SDL3::SDL3>"
        PRE_EXCLUDE_REGEXES "^[Aa][Pp][Ii]-[Mm][Ss]-" "^[Ee][Xx][Tt]-[Mm][Ss]-"
            "^(lib)?mxvm[.]dll$" "^(lib)?ffi([.-].*)?[.]dll$"
        POST_EXCLUDE_REGEXES "[/\\\\][Ss][Yy][Ss][Tt][Ee][Mm]32[/\\\\]"
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
endif()
