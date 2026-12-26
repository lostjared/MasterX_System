cmake_minimum_required(VERSION 3.10)
project(mxvm_mxvk)

add_library(mxvm_mxvk_static STATIC mxvk.c)
target_include_directories(mxvm_mxvk_static PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# Keep the configured runtime available to programs that link the static
# wrapper without an rpath. Relocated installations can still use discovery.
if(MXVK_RUNTIME_LIBRARY AND NOT WIN32)
    target_compile_definitions(mxvm_mxvk_static PRIVATE
        MXVK_CONFIGURED_LIBRARY="${MXVK_RUNTIME_LIBRARY}")
endif()
add_library(mxvm_mxvk SHARED mxvk.c mxvk_runtime.cpp)
target_include_directories(mxvm_mxvk PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
if(MXVK_RUNTIME_LIBRARY AND NOT WIN32)
    target_compile_definitions(mxvm_mxvk PRIVATE
        MXVK_CONFIGURED_LIBRARY="${MXVK_RUNTIME_LIBRARY}")
endif()
target_include_directories(mxvm_mxvk PRIVATE ${CMAKE_SOURCE_DIR}/include)
if(NOT WIN32)
    target_link_libraries(mxvm_mxvk_static PRIVATE ${CMAKE_DL_LIBS})
    target_link_libraries(mxvm_mxvk PRIVATE ${CMAKE_DL_LIBS})
endif()
target_link_libraries(mxvm_mxvk PRIVATE mxvm ${mxvm_ffi_target})

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/mxvk.mxvm ${CMAKE_CURRENT_BINARY_DIR}/mxvk.mxvm COPYONLY)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/mxvk.mxvm ${CMAKE_CURRENT_SOURCE_DIR}/mxvk.h
    ${CMAKE_CURRENT_SOURCE_DIR}/mxvk_api.h
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/mxvk)
install(TARGETS mxvm_mxvk_static
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/mxvk)
install(TARGETS mxvm_mxvk
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/mxvk
    RUNTIME DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/mxvk
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/mxvk)
