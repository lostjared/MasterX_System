add_executable(mxvm_icode_opt_tests
    test_icode_opt.cpp
)

target_link_libraries(mxvm_icode_opt_tests PRIVATE mxvm)

add_test(NAME mxvm_icode_opt_tests COMMAND mxvm_icode_opt_tests)
get_filename_component(MXVM_TEST_COMPILER_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)

if(NOT EMSCRIPTEN AND NOT CMAKE_CROSSCOMPILING)
    find_program(MXVM_TEST_CLANG NAMES clang HINTS "${MXVM_TEST_COMPILER_DIR}")
    add_test(NAME mxvm_llvm
        COMMAND ${CMAKE_COMMAND}
            "-DMXVMC=$<TARGET_FILE:mxvmc>"
            "-DRUNTIME_DIR=$<TARGET_FILE_DIR:mxvm>"
            "-DCLANG=${MXVM_TEST_CLANG}"
            "-DEXE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}"
            "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/llvm"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/llvm.cmake")
    if(TARGET lsc2mxvm)
        add_test(NAME mxvm_lsc_frontend
            COMMAND ${CMAKE_COMMAND}
                "-DLSC=$<TARGET_FILE:lsc2mxvm>"
                "-DCSTD_RUNTIME=${CSTD_RUNTIME_LIBRARY}"
                "-DMXVMC=$<TARGET_FILE:mxvmc>"
                "-DRUNTIME_DIR=$<TARGET_FILE_DIR:mxvm>"
                "-DEXAMPLE=${CMAKE_CURRENT_SOURCE_DIR}/../src/cfrontend/example.c"
                "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/lsc"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/lsc.cmake")
        set_tests_properties(mxvm_lsc_frontend PROPERTIES TIMEOUT 30)
    endif()

    # Always inspect all three emitters. Link and execute where the native
    # toolchain accepts the target's assembly syntax and calling convention.
    set(register_host "")
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
        set(register_host linux)
    elseif(MINGW AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
        set(register_host windows)
    elseif(APPLE AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$")
        set(register_host macos-arm)
    endif()
    add_test(NAME mxvm_register_allocation
        COMMAND ${CMAKE_COMMAND}
            "-DMXVMC=$<TARGET_FILE:mxvmc>"
            "-DCC=${CMAKE_C_COMPILER}"
            "-DHOST_TARGET=${register_host}"
            "-DEXE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}"
            "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/register_allocation"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/register_allocation.cmake")

    add_executable(mxvm_runtime_memory test_runtime_memory.cpp)
    target_link_libraries(mxvm_runtime_memory PRIVATE mxvm)
    add_test(NAME mxvm_runtime_memory COMMAND mxvm_runtime_memory)
    set_tests_properties(mxvm_runtime_memory PROPERTIES TIMEOUT 20)

    if(TARGET mxvm_sdl_static)
        add_executable(mxvm_sdl_lifetime test_sdl_lifetime.c)
        target_link_libraries(mxvm_sdl_lifetime PRIVATE mxvm_sdl_static)
        add_test(NAME mxvm_sdl_lifetime COMMAND mxvm_sdl_lifetime
            "${CMAKE_CURRENT_SOURCE_DIR}/../mxvm_src/SDL/MasterPiece/icon.bmp")
        set_tests_properties(mxvm_sdl_lifetime PROPERTIES TIMEOUT 20
            ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
        add_executable(mxvm_sdl_gamepad test_sdl_gamepad.c)
        target_link_libraries(mxvm_sdl_gamepad PRIVATE mxvm_sdl_static)
        target_include_directories(mxvm_sdl_gamepad PRIVATE "$<TARGET_PROPERTY:mxvm_sdl_static,INCLUDE_DIRECTORIES>")
        add_test(NAME mxvm_sdl_gamepad COMMAND mxvm_sdl_gamepad)
        set_tests_properties(mxvm_sdl_gamepad PROPERTIES TIMEOUT 20
            ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
    endif()

    function(mxvm_add_ffi_test fixture expected)
        add_test(NAME mxvm_${fixture}
            COMMAND ${CMAKE_COMMAND}
                "-DMXVMC=$<TARGET_FILE:mxvmc>"
                "-DMODULE_DIR=${PROJECT_BINARY_DIR}"
                "-DCOMPILER_DIR=${MXVM_TEST_COMPILER_DIR}"
                "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/${fixture}.mxvm"
                "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/${fixture}"
                "-DEXPECTED=${expected}"
                ${ARGN}
                -P "${CMAKE_CURRENT_SOURCE_DIR}/native_ffi.cmake")
    endfunction()

    if(MSVC AND CMAKE_DUMPBIN)
        set(mxvm_string_export_check "-DDUMPBIN=${CMAKE_DUMPBIN}" "-DSTRING_RUNTIME=$<TARGET_FILE:mxvm_string>")
    endif()
    mxvm_add_ffi_test(native_ffi "2.25\n-4294967297\n1.5\n42 bcd"
        -DCHECK_ARITY=ON ${mxvm_string_export_check})
    if(TARGET mxvm_sdl)
        mxvm_add_ffi_test(native_ffi_sdl "SDL ok")
    endif()
    if(TARGET mxvm_gfx AND GFX_RUNTIME_LIBRARY)
        mxvm_add_ffi_test(native_ffi_gfx "gfx ok"
            "-DGFX_RUNTIME=${GFX_RUNTIME_LIBRARY}"
            "-DGFX_IMAGE=${PROJECT_SOURCE_DIR}/mxvm_src/SDL/MasterPiece/icon.bmp")
    endif()
    if(TARGET mxvm_gfx)
        if(TARGET lsc2mxvm)
            set(gfx_frontend "-DLSC=$<TARGET_FILE:lsc2mxvm>")
        endif()
        add_test(NAME mxvm_gfx_frontends COMMAND ${CMAKE_COMMAND}
            "-DMXX=$<TARGET_FILE:mxx>" "-DMXVMC=$<TARGET_FILE:mxvmc>"
            ${gfx_frontend} "-DRUNTIME_DIR=$<TARGET_FILE_DIR:mxvm>"
            "-DMODULE_DIR=${PROJECT_BINARY_DIR}" "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/gfx_frontends"
            "-DGFX_RUNTIME=${GFX_RUNTIME_LIBRARY}" -P "${CMAKE_CURRENT_SOURCE_DIR}/gfx.cmake")
    endif()
    if(TARGET mxvm_mxvk)
        add_library(mxvm_ffi_mxvk_stub SHARED fixtures/native_ffi_mxvk.c)
        mxvm_add_ffi_test(native_ffi_mxvk "1.25" "-DMXVK_STUB=$<TARGET_FILE:mxvm_ffi_mxvk_stub>")
    endif()
endif()

# Compile every checked-in Pascal example with the mxx built by this tree.
# Keep this as one test so CTest reports all failures from a single run.
add_test(NAME mxx_pascal_examples
    COMMAND ${CMAKE_COMMAND}
        "-DMXX=$<TARGET_FILE:mxx>"
        "-DPASCAL_EXAMPLES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/../src/frontend/pas"
        "-DMXVK_EXAMPLES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/../examples/mxvk"
        "-DEXTRA_PASCAL_EXAMPLES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/../examples/pascal"
        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/mxx_pascal_examples"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/mxx_pascal_examples.cmake"
)

if(NOT EMSCRIPTEN AND NOT CMAKE_CROSSCOMPILING)
    add_test(NAME mxx_pascal_unit_storage
        COMMAND ${CMAKE_COMMAND}
            "-DMXX=$<TARGET_FILE:mxx>"
            "-DMXVMC=$<TARGET_FILE:mxvmc>"
            "-DMODULE_DIR=${PROJECT_BINARY_DIR}"
            "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/pascal_unit_storage"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/pascal_unit_storage.cmake")
    add_test(NAME mxx_pascal_string_ownership
        COMMAND ${CMAKE_COMMAND}
            "-DMXX=$<TARGET_FILE:mxx>"
            "-DMXVMC=$<TARGET_FILE:mxvmc>"
            "-DMODULE_DIR=${PROJECT_BINARY_DIR}"
            "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/pascal_string_ownership"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/pascal_string_ownership.cmake")
endif()

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    add_test(NAME mxvm_generic_pointer_casts
        COMMAND ${CMAKE_COMMAND}
            "-DMXVMC=$<TARGET_FILE:mxvmc>"
            "-DMXX=$<TARGET_FILE:mxx>"
            "-DCC=${CMAKE_C_COMPILER}"
            "-DCC_ID=${CMAKE_C_COMPILER_ID}"
            "-DMUTATRIS_DIR=${CMAKE_CURRENT_SOURCE_DIR}/../examples/mxvk/mutatris"
            "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/generic_pointer_casts"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/generic_pointer_casts.cmake"
    )
    set_tests_properties(mxvm_generic_pointer_casts PROPERTIES
        ENVIRONMENT "PATH=$<TARGET_FILE_DIR:mxvm>\;${MXVM_TEST_COMPILER_DIR}"
    )
    add_test(NAME mxvm_generic_dynamic_format
        COMMAND ${CMAKE_COMMAND}
            "-DMXVMC=$<TARGET_FILE:mxvmc>"
            "-DMXX=$<TARGET_FILE:mxx>"
            "-DCC=${CMAKE_C_COMPILER}"
            "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/generic_dynamic_format"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/generic_dynamic_format.cmake"
    )
    if(WIN32)
        set_tests_properties(mxvm_generic_dynamic_format PROPERTIES
            ENVIRONMENT "PATH=$<TARGET_FILE_DIR:mxvm>\;${MXVM_TEST_COMPILER_DIR}"
        )
    endif()
endif()

if(NOT WIN32 AND CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    add_test(NAME mxvm_generic_heap_ownership
        COMMAND ${CMAKE_COMMAND}
            "-DMXVMC=$<TARGET_FILE:mxvmc>"
            "-DMXX=$<TARGET_FILE:mxx>"
            "-DCC=${CMAKE_C_COMPILER}"
            "-DMODULE_DIR=${PROJECT_BINARY_DIR}"
            "-DSTRING_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/../modules/string/cstring.c"
            "-DFIXTURES=${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
            "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/generic_heap_ownership"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/generic_heap_ownership.cmake"
    )
    add_test(NAME mxvm_generic_string_returns
        COMMAND ${CMAKE_COMMAND}
            "-DMXVMC=$<TARGET_FILE:mxvmc>"
            "-DMXX=$<TARGET_FILE:mxx>"
            "-DCC=${CMAKE_C_COMPILER}"
            "-DMODULE_DIR=${PROJECT_BINARY_DIR}"
            "-DSTRING_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/../modules/string/cstring.c"
            "-DFIXTURES=${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
            "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/generic_string_returns"
            "-DTARGET_BACKEND=generic"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/native_string_returns.cmake"
    )
endif()

if(APPLE AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$")
    add_test(NAME mxvm_arm64_native_abi
        COMMAND ${CMAKE_COMMAND}
            "-DMXVMC=$<TARGET_FILE:mxvmc>"
            "-DFIXTURES=${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
            "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/arm64_native_abi"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/arm64_native_abi.cmake"
    )
    add_test(NAME mxvm_arm64_heap_ownership
        COMMAND ${CMAKE_COMMAND}
            "-DMXVMC=$<TARGET_FILE:mxvmc>"
            "-DMODULE_DIR=${PROJECT_BINARY_DIR}"
            "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/arm64_heap_ownership.mxvm"
            "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/arm64_heap_ownership"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/arm64_heap_ownership.cmake"
    )
    add_test(NAME mxvm_arm64_string_returns
        COMMAND ${CMAKE_COMMAND}
            "-DMXVMC=$<TARGET_FILE:mxvmc>"
            "-DMXX=$<TARGET_FILE:mxx>"
            "-DMODULE_DIR=${PROJECT_BINARY_DIR}"
            "-DFIXTURES=${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
            "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/arm64_string_returns"
            "-DTARGET_BACKEND=macos-arm"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/native_string_returns.cmake"
    )
    add_test(NAME mxvm_arm64_mixed_float
        COMMAND ${CMAKE_COMMAND}
            "-DMXVMC=$<TARGET_FILE:mxvmc>"
            "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/arm64_mixed_float.mxvm"
            "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/arm64_mixed_float"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/arm64_mixed_float.cmake"
    )
endif()

if(MINGW AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND NOT CMAKE_CROSSCOMPILING)
    add_test(NAME mxvm_win64_string_ownership
        COMMAND ${CMAKE_COMMAND}
            "-DMXVMC=$<TARGET_FILE:mxvmc>"
            "-DMXX=$<TARGET_FILE:mxx>"
            "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/win64_string_ownership.pas"
            "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/win64_string_ownership"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/win64_string_ownership.cmake"
    )
    set_tests_properties(mxvm_win64_string_ownership PROPERTIES
        ENVIRONMENT "PATH=$<TARGET_FILE_DIR:mxvm>\;${MXVM_TEST_COMPILER_DIR}"
    )
    add_test(NAME mxvm_win64_frames
        COMMAND ${CMAKE_COMMAND}
            "-DMXVMC=$<TARGET_FILE:mxvmc>"
            "-DCC=${CMAKE_C_COMPILER}"
            "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/win64_frames.mxvm"
            "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/win64_frames"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/win64_frames.cmake"
    )
    set_tests_properties(mxvm_win64_frames PROPERTIES
        ENVIRONMENT "PATH=$<TARGET_FILE_DIR:mxvm>\;${MXVM_TEST_COMPILER_DIR}"
    )
endif()

# Windows loads the native modules and their dependent DLLs from separate directories.
if(WIN32 AND NOT CMAKE_CROSSCOMPILING)
    set(runtime_tests mxvm_icode_opt_tests mxvm_runtime_memory mxvm_register_allocation mxx_pascal_examples
        mxx_pascal_unit_storage mxx_pascal_string_ownership)
    set(runtime_dirs "$<TARGET_FILE_DIR:mxvm>" "$<TARGET_FILE_DIR:mxvm_std>" "${MXVM_TEST_COMPILER_DIR}")
    if(TARGET mxvm_sdl)
        list(APPEND runtime_dirs "$<TARGET_FILE_DIR:mxvm_sdl>")
    endif()
    if(TARGET mxvm_sdl_lifetime)
        list(APPEND runtime_tests mxvm_sdl_lifetime mxvm_sdl_gamepad)
    endif()
    string(REPLACE ";" "\\;" runtime_path "${runtime_dirs}")
    set_property(TEST ${runtime_tests} APPEND PROPERTY ENVIRONMENT "PATH=${runtime_path}")
endif()
