function(mxvm_sdk_bridge module runtime extra)
    string(TOUPPER "${module}" prefix)
    if(MXParser_DIR)
        # Also find the runtime in the sibling SDK discovered by lsc2mxvm.
        get_filename_component(sdk_prefix "${MXParser_DIR}/../../.." ABSOLUTE)
    endif()
    find_file(${prefix}_RUNTIME_LIBRARY NAMES "${runtime}${CMAKE_SHARED_LIBRARY_SUFFIX}" "lib${runtime}${CMAKE_SHARED_LIBRARY_SUFFIX}"
        HINTS ${MXParser_ROOT} ENV MXParser_ROOT ${sdk_prefix} "${CMAKE_INSTALL_PREFIX}"
        PATHS "${CMAKE_INSTALL_FULL_DATADIR}/applications/MasterX"
        PATH_SUFFIXES bin lib modules)
    add_library(mxvm_${module}_static STATIC ${module}.cpp)
    set_target_properties(mxvm_${module}_static PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(mxvm_${module}_static PRIVATE "${PROJECT_SOURCE_DIR}/include")
    if(CMAKE_DL_LIBS)
        target_link_libraries(mxvm_${module}_static PRIVATE ${CMAKE_DL_LIBS})
    endif()
    if(${prefix}_RUNTIME_LIBRARY)
        target_compile_definitions(mxvm_${module}_static PRIVATE ${prefix}_CONFIGURED_LIBRARY="${${prefix}_RUNTIME_LIBRARY}")
        message(STATUS "Found ${runtime} runtime: ${${prefix}_RUNTIME_LIBRARY}")
    else()
        message(STATUS "MXVM ${module} will locate ${runtime} at runtime")
    endif()
    add_library(mxvm_${module} SHARED bindings.cpp)
    target_link_libraries(mxvm_${module} PRIVATE mxvm mxvm_${module}_static ${mxvm_ffi_target})

    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS api.def)
    file(STRINGS api.def declarations REGEX "^${prefix}_API")
    set(manifest "module ${module} {\n")
    foreach(decl IN LISTS declarations)
        string(REGEX REPLACE "^${prefix}_API\\([^,]+, (${module}_[a-z0-9_]+),.*" "\\1" name "${decl}")
        string(APPEND manifest "    extern ${name}\n")
    endforeach()
    string(APPEND manifest "${extra}")
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/${module}.mxvm" "${manifest}}\n")
    set(dest "${CMAKE_INSTALL_LIBDIR}/modules/${module}")
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${module}.mxvm" ${module}.h api.def DESTINATION ${dest})
    install(TARGETS mxvm_${module} mxvm_${module}_static
        LIBRARY DESTINATION ${dest}
        RUNTIME DESTINATION ${dest}
        ARCHIVE DESTINATION ${dest})
endfunction()
