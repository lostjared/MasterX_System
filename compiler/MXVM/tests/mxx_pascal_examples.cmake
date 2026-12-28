if(NOT DEFINED MXX OR NOT EXISTS "${MXX}")
    message(FATAL_ERROR "mxx_pascal_examples: mxx executable was not found: ${MXX}")
endif()

set(pascal_sources)
foreach(example_dir IN ITEMS "${PASCAL_EXAMPLES_DIR}" "${MXVK_EXAMPLES_DIR}" "${EXTRA_PASCAL_EXAMPLES_DIR}")
    if(EXISTS "${example_dir}")
        file(GLOB_RECURSE example_sources LIST_DIRECTORIES FALSE
            "${example_dir}/*.pas")
        list(APPEND pascal_sources ${example_sources})
    endif()
endforeach()
list(REMOVE_DUPLICATES pascal_sources)
list(SORT pascal_sources)

if(NOT pascal_sources)
    message(FATAL_ERROR "mxx_pascal_examples: no .pas examples were found")
endif()

file(MAKE_DIRECTORY "${WORK_DIR}")
set(failures)
set(example_number 0)

foreach(source IN LISTS pascal_sources)
    math(EXPR example_number "${example_number} + 1")
    get_filename_component(source_name "${source}" NAME_WE)
    set(output "${WORK_DIR}/${example_number}_${source_name}.mxvm")

    execute_process(
        COMMAND "${MXX}" -i "${source}" -o "${output}"
        RESULT_VARIABLE result
        OUTPUT_VARIABLE stdout
        ERROR_VARIABLE stderr
    )

    if(result EQUAL 0)
        # Negative call arguments in AsteroidsRound once modified the shared
        # 0.0 literal, corrupting every subsequent ship reset.
        file(STRINGS "${output}" constant_writes
            REGEX "^[ \t]*(add|sub|mul|div|mod|mov)[ \t]+real_const_[0-9]+,")
        if(constant_writes)
            message(FATAL_ERROR "${source} writes to a real constant: ${constant_writes}")
        endif()
        message(STATUS "[PASS] ${source}")
    else()
        list(APPEND failures "${source}")
        message(STATUS "[FAIL] ${source}")
        if(stdout)
            message(STATUS "${stdout}")
        endif()
        if(stderr)
            message(STATUS "${stderr}")
        endif()
    endif()
endforeach()

list(LENGTH pascal_sources example_count)
list(LENGTH failures failure_count)
if(failures)
    string(REPLACE ";" "\n  " failure_report "${failures}")
    message(FATAL_ERROR
        "mxx_pascal_examples: ${failure_count} of ${example_count} examples failed to compile:\n  ${failure_report}")
endif()

message(STATUS "mxx_pascal_examples: compiled all ${example_count} Pascal examples successfully")
