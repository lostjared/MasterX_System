# Both desktop modes start with the same MXVM IR. Keep the native toolchain
# under CMake's control so it matches the installed MXVM static libraries.
option(MASTERX_NATIVE_GAMES "Compile MXVM desktop games to native executables" OFF)
if(WIN32)
  set(masterx_data_dir ".")
else()
  set(masterx_data_dir "${CMAKE_INSTALL_DATADIR}/applications/MasterX")
endif()
find_program(MASTERX_MXX_EXECUTABLE NAMES mxx HINTS "${CMAKE_INSTALL_PREFIX}/bin")
find_program(MASTERX_MXVMC_EXECUTABLE NAMES mxvmc HINTS "${CMAKE_INSTALL_PREFIX}/bin")
get_filename_component(mxvm_bin "${MASTERX_MXVMC_EXECUTABLE}" DIRECTORY)
add_custom_target(MasterXGames)
if(MASTERX_NATIVE_GAMES)
  enable_language(C)
  if(NOT MASTERX_MXX_EXECUTABLE OR NOT MASTERX_MXVMC_EXECUTABLE)
    message(FATAL_ERROR "Native games require mxx and mxvmc from the MXVM installation.")
  endif()
  get_filename_component(mxvm_modules "${mxvm_bin}/../lib/modules" ABSOLUTE)
endif()

# The caller generates <name>.mxvm and any unit IR files in work.
function(masterx_game name work destination)
  cmake_parse_arguments(GAME "" "OUTPUT_DIR;ASSETS" "UNITS;MODULES" ${ARGN})
  set(ir "${work}/${name}.mxvm")
  if(MASTERX_NATIVE_GAMES)
    set(target "MasterX${name}Native")
    set(sources "${work}/${name}.c")
    foreach(unit IN LISTS GAME_UNITS)
      list(APPEND sources "${work}/${unit}.c")
      list(APPEND ir "${work}/${unit}.mxvm")
    endforeach()
    add_custom_command(OUTPUT ${sources}
      COMMAND "${MASTERX_MXVMC_EXECUTABLE}" "${name}.mxvm" --action translate
        --target generic --object-path . -o "${name}.c"
      WORKING_DIRECTORY "${work}"
      DEPENDS ${ir} "${MASTERX_MXVMC_EXECUTABLE}" VERBATIM)
    add_executable(${target} ${sources})
    set_target_properties(${target} PROPERTIES OUTPUT_NAME "${name}"
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin" LINKER_LANGUAGE CXX)
    foreach(module IN LISTS GAME_MODULES)
      set(archive "${mxvm_modules}/${module}/${CMAKE_STATIC_LIBRARY_PREFIX}mxvm_${module}_static${CMAKE_STATIC_LIBRARY_SUFFIX}")
      if(NOT EXISTS "${archive}")
        message(FATAL_ERROR "Missing MXVM static module for ${name}: ${archive}")
      endif()
      target_link_libraries(${target} PRIVATE "${archive}")
    endforeach()
    if("sdl" IN_LIST GAME_MODULES)
      target_link_libraries(${target} PRIVATE SDL3::SDL3 SDL3_ttf::SDL3_ttf)
    endif()
    if(MSVC)
      # Generated C uses main(). Keep desktop games free of console windows.
      target_link_options(${target} PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
    else()
      target_link_libraries(${target} PRIVATE m ${CMAKE_DL_LIBS})
    endif()
    install(TARGETS ${target} RUNTIME DESTINATION "${masterx_data_dir}/bin" COMPONENT "${name}")
  else()
    set(target "MasterX${name}Bytecode")
    if(NOT GAME_OUTPUT_DIR)
      set(GAME_OUTPUT_DIR "${work}")
    endif()
    set(bytecode "${GAME_OUTPUT_DIR}/${name}.mx")
    add_custom_command(OUTPUT "${bytecode}"
      COMMAND "${MASTERX_MXVMC_EXECUTABLE}" "${name}.mxvm"
        --action translate --target bytecode -o "${bytecode}"
      DEPENDS ${ir} "${MASTERX_MXVMC_EXECUTABLE}"
      WORKING_DIRECTORY "${work}" VERBATIM)
    add_custom_target(${target} DEPENDS "${bytecode}")
    install(FILES "${bytecode}" DESTINATION "${destination}" COMPONENT "${name}")
  endif()
  if(GAME_ASSETS)
    add_dependencies(${target} ${GAME_ASSETS})
  endif()
  add_dependencies(MasterXGames ${target})
endfunction()

# mxx takes the units in dependency order, followed by the main program.
function(masterx_pascal_game name source work destination)
  cmake_parse_arguments(GAME "" "ASSETS" "SOURCES;MODULES" ${ARGN})
  file(MAKE_DIRECTORY "${work}")
  set(inputs)
  set(outputs "${work}/${name}.mxvm")
  set(units)
  foreach(file IN LISTS GAME_SOURCES)
    if(NOT source STREQUAL work)
      configure_file("${source}/${file}" "${work}/${file}" COPYONLY)
    endif()
    list(APPEND inputs "${work}/${file}")
    get_filename_component(unit "${file}" NAME_WE)
    list(APPEND units "${unit}")
  endforeach()
  list(POP_BACK units)
  foreach(unit IN LISTS units)
    list(APPEND outputs "${work}/${unit}.mxvm")
  endforeach()
  add_custom_command(OUTPUT ${outputs}
    COMMAND "${MASTERX_MXX_EXECUTABLE}" -c ${GAME_SOURCES}
    DEPENDS ${inputs} "${MASTERX_MXX_EXECUTABLE}"
    WORKING_DIRECTORY "${work}" VERBATIM)
  masterx_game("${name}" "${work}" "${destination}" UNITS ${units}
    MODULES ${GAME_MODULES} ASSETS "${GAME_ASSETS}")
endfunction()
