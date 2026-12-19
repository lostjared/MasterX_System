cmake_minimum_required(VERSION 3.10)
project(mxvm_std)
set(SOURCES std.cpp)
add_library(mxvm_std SHARED ${SOURCES})
if(MSVC)
    target_link_options(mxvm_std PRIVATE /EXPORT:set_program_args /EXPORT:free_program_args)
endif()
add_library(mxvm_std_static STATIC std.c)
set_target_properties(mxvm_std_static PROPERTIES POSITION_INDEPENDENT_CODE ON)
include(CheckFunctionExists)
target_include_directories(mxvm_std
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_SOURCE_DIR}/include/mxvm
)
target_link_libraries(mxvm_std
    PRIVATE 
    mxvm
    mxvm_std_static
)
target_include_directories(mxvm_std_static
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_SOURCE_DIR}/include/mxvm
)
target_link_libraries(mxvm_std_static
    PRIVATE 
    mxvm
)

set_target_properties(mxvm_std PROPERTIES
    INSTALL_RPATH "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/modules/std"
)

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/std.mxvm ${CMAKE_CURRENT_BINARY_DIR}/std.mxvm COPYONLY)

install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/std.mxvm
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/std
    RENAME std.mxvm
)

install(TARGETS mxvm_std mxvm_std_static
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/std
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/std
)

if(WIN32)
    install(TARGETS mxvm_std
        RUNTIME DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/std
    )
endif()

