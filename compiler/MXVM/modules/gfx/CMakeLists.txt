# The VM and native programs use the same runtime without linking MXParser.
if(MXParser_DIR)
    # Also find the runtime in the sibling SDK discovered by lsc2mxvm.
    get_filename_component(gfx_sdk "${MXParser_DIR}/../../.." ABSOLUTE)
endif()
find_file(GFX_RUNTIME_LIBRARY NAMES "ls-graphics${CMAKE_SHARED_LIBRARY_SUFFIX}" "libls-graphics${CMAKE_SHARED_LIBRARY_SUFFIX}"
    HINTS ${MXParser_ROOT} ENV MXParser_ROOT ${gfx_sdk} "${CMAKE_INSTALL_PREFIX}"
    PATHS "${CMAKE_INSTALL_FULL_DATADIR}/applications/MasterX"
    PATH_SUFFIXES bin lib modules)
add_library(mxvm_gfx_static STATIC gfx.cpp)
set_target_properties(mxvm_gfx_static PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(mxvm_gfx_static PRIVATE "${PROJECT_SOURCE_DIR}/include")
if(CMAKE_DL_LIBS)
    target_link_libraries(mxvm_gfx_static PRIVATE ${CMAKE_DL_LIBS})
endif()
if(GFX_RUNTIME_LIBRARY)
    target_compile_definitions(mxvm_gfx_static PRIVATE GFX_CONFIGURED_LIBRARY="${GFX_RUNTIME_LIBRARY}")
    message(STATUS "Found ls-graphics runtime: ${GFX_RUNTIME_LIBRARY}")
else()
    message(STATUS "MXVM gfx will locate ls-graphics at runtime")
endif()
add_library(mxvm_gfx SHARED bindings.cpp)
target_link_libraries(mxvm_gfx PRIVATE mxvm mxvm_gfx_static ${mxvm_ffi_target})

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS api.def)
file(STRINGS api.def declarations REGEX "^GFX_API")
set(manifest "module gfx {\n")
foreach(decl IN LISTS declarations)
    string(REGEX REPLACE "^GFX_API\\([^,]+, (gfx_[a-z_]+),.*" "\\1" name "${decl}")
    string(APPEND manifest "    extern ${name}\n")
endforeach()
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/gfx.mxvm" "${manifest}}\n")
set(dest "${CMAKE_INSTALL_LIBDIR}/modules/gfx")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/gfx.mxvm" gfx.h api.def DESTINATION ${dest})
install(FILES "${PROJECT_SOURCE_DIR}/examples/gfx/demo.c" DESTINATION examples/gfx)
install(TARGETS mxvm_gfx mxvm_gfx_static
    LIBRARY DESTINATION ${dest}
    RUNTIME DESTINATION ${dest}
    ARCHIVE DESTINATION ${dest})
