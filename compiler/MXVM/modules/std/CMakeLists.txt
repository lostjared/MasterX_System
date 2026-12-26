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
    ${mxvm_ffi_target}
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

if(WIN32 AND NOT CMAKE_CROSSCOMPILING)
    install(TARGETS mxvm_std
        RUNTIME_DEPENDENCY_SET mxvm_ffi_runtime
        RUNTIME DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/std
    )
    get_filename_component(mxvm_compiler_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(mxvm_ffi_runtime_dirs "$<TARGET_FILE_DIR:mxvm_std>" "${mxvm_compiler_bin}")
    if(TARGET unofficial::libffi::libffi OR TARGET mxvm_libffi)
        list(APPEND mxvm_ffi_runtime_dirs "$<TARGET_FILE_DIR:${mxvm_ffi_target}>/../bin")
    endif()
    if(LIBFFI_PREFIX)
        list(APPEND mxvm_ffi_runtime_dirs "${LIBFFI_PREFIX}/bin")
    endif()
    install(RUNTIME_DEPENDENCY_SET mxvm_ffi_runtime
        DIRECTORIES ${mxvm_ffi_runtime_dirs}
        PRE_INCLUDE_REGEXES "^(lib)?ffi([.-].*)?[.]dll$"
        PRE_EXCLUDE_REGEXES ".*"
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
elseif(WIN32)
    install(TARGETS mxvm_std
        RUNTIME DESTINATION ${CMAKE_INSTALL_LIBDIR}/modules/std
    )
    # Cross builds cannot use the Windows runtime dependency scanner.
    get_filename_component(mxvm_compiler_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    find_file(MXVM_FFI_RUNTIME NAMES libffi-8.dll ffi-8.dll libffi.dll ffi.dll
        HINTS "${LIBFFI_PREFIX}/bin" "${mxvm_compiler_bin}" NO_DEFAULT_PATH)
    if(MXVM_FFI_RUNTIME)
        install(FILES "${MXVM_FFI_RUNTIME}" DESTINATION ${CMAKE_INSTALL_BINDIR})
    endif()
endif()

