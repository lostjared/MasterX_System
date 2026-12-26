cmake_minimum_required(VERSION 3.18)
project(SuperMasterKongMXVM LANGUAGES NONE)

find_program(MXX_EXECUTABLE NAMES mxx mingw-mxx REQUIRED)
find_program(MXVMC_EXECUTABLE NAMES mxvmc mingw-mxvmc REQUIRED)
set(MXVM_MODULE_ROOT "" CACHE PATH "Directory containing the MXVM modules directory")

set(pascal_units KongFiles KongVideo KongGame KongMenus SuperMasterKong)
foreach(unit IN LISTS pascal_units)
    list(APPEND pascal_sources "${CMAKE_CURRENT_SOURCE_DIR}/${unit}.pas")
endforeach()

foreach(unit IN LISTS pascal_units)
    set(output "${CMAKE_CURRENT_BINARY_DIR}/${unit}.mxvm")
    add_custom_command(
        OUTPUT "${output}"
        COMMAND "${MXX_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/${unit}.pas" "${output}"
        DEPENDS ${pascal_sources} "${MXX_EXECUTABLE}"
        VERBATIM
    )
    list(APPEND mxvm_objects "${output}")
endforeach()

add_custom_target(supermasterkong ALL DEPENDS ${mxvm_objects})

set(runtime_args -x "${CMAKE_CURRENT_BINARY_DIR}")
if(MXVM_MODULE_ROOT)
    list(APPEND runtime_args -p "${MXVM_MODULE_ROOT}" -I "${MXVM_MODULE_ROOT}/modules")
endif()

file(GLOB_RECURSE example_assets CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "assets/*")
foreach(asset IN LISTS example_assets)
    configure_file("${asset}" "${asset}" COPYONLY)
endforeach()

add_custom_target(run
    COMMAND "${MXVMC_EXECUTABLE}" "${CMAKE_CURRENT_BINARY_DIR}/SuperMasterKong.mxvm" ${runtime_args}
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    DEPENDS supermasterkong
    USES_TERMINAL
    VERBATIM
)
