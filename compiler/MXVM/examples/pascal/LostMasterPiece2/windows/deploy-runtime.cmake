cmake_minimum_required(VERSION 3.18)
if(POLICY CMP0207)
    cmake_policy(SET CMP0207 NEW)
endif()

if(NOT EXISTS "${MXVK_RUNTIME}")
    message(FATAL_ERROR "The configured MXVK runtime does not exist: ${MXVK_RUNTIME}")
endif()

# Resolve the dependencies from the same installation as the selected DLL.
get_filename_component(runtime_directory "${MXVK_RUNTIME}" DIRECTORY)
file(GET_RUNTIME_DEPENDENCIES
    RESOLVED_DEPENDENCIES_VAR runtime_dependencies
    LIBRARIES "${MXVK_RUNTIME}"
    DIRECTORIES "${runtime_directory}"
    PRE_EXCLUDE_REGEXES "^(api-ms-|ext-ms-)"
    POST_EXCLUDE_REGEXES "[/\\\\][Ss]ystem32[/\\\\]")
file(COPY "${MXVK_RUNTIME}" ${runtime_dependencies} DESTINATION "${RUNTIME_DESTINATION}")
