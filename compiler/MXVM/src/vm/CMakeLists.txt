cmake_minimum_required(VERSION 3.16)
project(vm LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_executable(mxvmc main.cpp ../icode_gen_llvm.cpp)
if(WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../resources/mxvmc.rc")
    target_sources(mxvmc PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../resources/mxvmc.rc")
endif()
target_include_directories(mxvmc
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/include/mxvm
        ${CMAKE_CURRENT_SOURCE_DIR}/src/vm/include
)
target_link_libraries(mxvmc PUBLIC mxvm)
if(APPLE AND MXVK_RUNTIME_LIBRARY)
    target_compile_definitions(mxvmc PRIVATE
        MXVK_CONFIGURED_LIBRARY="${MXVK_RUNTIME_LIBRARY}")
endif()

if(MSVC)
    target_compile_options(mxvmc PRIVATE "$<$<CONFIG:Release>:/O2>")
else()
    target_compile_options(mxvmc PRIVATE "$<$<CONFIG:Release>:-O3>")
endif()

target_compile_definitions(mxvmc PRIVATE
    MXVM_MODULE_PATH="${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}"
    MXVM_MODULE_INCLUDE_PATH="${CMAKE_INSTALL_PREFIX}/include/mxvm/modules"
    MXVM_INSTALL_LIBDIR="${CMAKE_INSTALL_LIBDIR}"
)
include(GNUInstallDirs)
if(APPLE)
    set_target_properties(mxvmc PROPERTIES INSTALL_RPATH "@loader_path/../${CMAKE_INSTALL_LIBDIR}")
else()
    set_target_properties(mxvmc PROPERTIES
        INSTALL_RPATH "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}"
    )
endif()
install(TARGETS mxvmc
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
