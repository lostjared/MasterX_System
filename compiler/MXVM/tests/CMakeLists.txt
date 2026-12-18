add_executable(mxvm_icode_opt_tests
    test_icode_opt.cpp
)

target_link_libraries(mxvm_icode_opt_tests PRIVATE mxvm)

add_test(NAME mxvm_icode_opt_tests COMMAND mxvm_icode_opt_tests)
get_filename_component(MXVM_TEST_COMPILER_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
set_tests_properties(mxvm_icode_opt_tests PROPERTIES
    ENVIRONMENT "PATH=$<TARGET_FILE_DIR:mxvm>\;${MXVM_TEST_COMPILER_DIR}"
)
