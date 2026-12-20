cmake_minimum_required(VERSION 3.10)
project(mxvm_mxvk)

add_library(mxvm_mxvk_static STATIC mxvk.c)
target_include_directories(mxvm_mxvk_static PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
if(NOT WIN32)
    target_link_libraries(mxvm_mxvk_static PRIVATE ${CMAKE_DL_LIBS})
endif()

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/mxvk.mxvm ${CMAKE_CURRENT_BINARY_DIR}/mxvk.mxvm COPYONLY)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/mxvk.mxvm ${CMAKE_CURRENT_SOURCE_DIR}/mxvk.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mxvk_api.h
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/mxvk)
install(TARGETS mxvm_mxvk_static
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/mxvk)
