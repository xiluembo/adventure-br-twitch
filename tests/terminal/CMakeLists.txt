# Só onde rand() é o da glibc: em outros sistemas o original sorteia diferente.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  return()
endif()
include(CheckCSourceCompiles)
check_c_source_compiles("#include <features.h>
  #ifndef __GLIBC__
  #error
  #endif
  int main(void) { return 0; }" HAVE_GLIBC)
if(NOT HAVE_GLIBC OR NOT ADVENT_SAVEDIR STREQUAL "" OR NOT ADVENT_BUILTIN)
  return()
endif()

add_executable(test_terminal test_terminal.c)
target_link_libraries(test_terminal PRIVATE advent_core advent_legacy_flags)
set_target_properties(test_terminal PROPERTIES C_EXTENSIONS ON)
set(dir "${CMAKE_CURRENT_BINARY_DIR}/run")
file(MAKE_DIRECTORY "${dir}")
add_test(NAME terminal.igual_ao_original
  COMMAND test_terminal $<TARGET_FILE:advent> $<TARGET_FILE:advent-legado> 300
  WORKING_DIRECTORY "${dir}")
set_tests_properties(terminal.igual_ao_original PROPERTIES
  LABELS terminal TIMEOUT 120)
