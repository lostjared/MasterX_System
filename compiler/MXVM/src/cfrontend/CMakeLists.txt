# Search normal CMake prefixes first, then SDKs staged beside MasterX_System
# or a standalone MXVM checkout. Do not build or modify the sibling sources.
foreach(root IN ITEMS "${PROJECT_SOURCE_DIR}/../../.." "${PROJECT_SOURCE_DIR}/..")
    get_filename_component(sibling "${root}/MXParser" ABSOLUTE)
    list(APPEND sdk_paths "${sibling}/build_release/install" "${sibling}/build/install"
        "${sibling}/install" "${sibling}")
endforeach()

# MXParserConfig calls find_dependency(MXLex REQUIRED) even for a quiet
# lookup. Check it first so AUTO works when only MXParser is installed.
find_package(MXLex CONFIG QUIET HINTS ${MXParser_ROOT} ENV MXParser_ROOT PATHS ${sdk_paths})
if(MXLex_FOUND)
    find_package(MXParser CONFIG QUIET PATHS ${sdk_paths})
endif()
if(NOT TARGET mxparser::mxparser)
    if(mxvm_lsc_mode STREQUAL "ON")
        message(FATAL_ERROR "WITH_LSC=ON requires MXParser and MXLex. Set CMAKE_PREFIX_PATH to their SDK installation.")
    endif()
    message(STATUS "Skipping lsc2mxvm (MXParser and MXLex SDK not found)")
    return()
endif()
message(STATUS "Building lsc2mxvm with MXParser from ${MXParser_DIR}")

add_executable(lsc2mxvm main.cpp codegen.cpp imports.cpp)
target_link_libraries(lsc2mxvm PRIVATE mxparser::mxparser)
install(TARGETS lsc2mxvm RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES example.c modules.c scores.c DESTINATION examples/lsc2mxvm)
