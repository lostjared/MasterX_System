find_package(MXParser CONFIG REQUIRED)

add_executable(lsc2mxvm main.cpp codegen.cpp)
target_link_libraries(lsc2mxvm PRIVATE mxparser::mxparser)
install(TARGETS lsc2mxvm RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES example.c DESTINATION examples/lsc2mxvm)
