add_library(mxvm_lsc_static STATIC runtime.cpp)
set_target_properties(mxvm_lsc_static PROPERTIES POSITION_INDEPENDENT_CODE ON)
add_library(mxvm_lsc SHARED bindings.cpp)
target_link_libraries(mxvm_lsc PRIVATE mxvm mxvm_lsc_static ${mxvm_ffi_target})

# Keep the manifest in sync with the C ABI used by all three consumers.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS api.def)
file(STRINGS api.def declarations REGEX "^LSC_API")
set(manifest "module lsc {\n")
foreach(decl IN LISTS declarations)
    string(REGEX REPLACE "^LSC_API\\([^,]+, ([a-z0-9_]+),.*" "\\1" name "${decl}")
    string(APPEND manifest "    extern ${name}\n")
endforeach()
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/lsc.mxvm" "${manifest}}\n")
set(dest "${CMAKE_INSTALL_LIBDIR}/modules/lsc")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/lsc.mxvm" DESTINATION ${dest})
install(TARGETS mxvm_lsc mxvm_lsc_static
    LIBRARY DESTINATION ${dest}
    RUNTIME DESTINATION ${dest}
    ARCHIVE DESTINATION ${dest})
