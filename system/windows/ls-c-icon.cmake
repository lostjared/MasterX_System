# Loaded through CMAKE_PROJECT_INCLUDE when configuring the MXParser SDK.
function(masterx_attach_ls_c_icon)
  if(TARGET ls-c)
    target_sources(ls-c PRIVATE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/MasterX.rc")
    target_include_directories(ls-c PRIVATE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
  endif()
endfunction()

if(WIN32 AND CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  enable_language(RC)
  cmake_language(DEFER CALL masterx_attach_ls_c_icon)
endif()
