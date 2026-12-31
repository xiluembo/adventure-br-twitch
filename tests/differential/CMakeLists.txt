# Núcleo novo contra o original, dentro do mesmo processo
add_library(advent_duo STATIC duo.c oracle_state.c scenes.c)
target_link_libraries(advent_duo
  PUBLIC advent_oracle advent_text_en
  PRIVATE advent_legacy_flags)
target_include_directories(advent_duo PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

add_executable(test_differential test_differential.c)
target_link_libraries(test_differential PRIVATE advent_duo advent_legacy_flags)
target_include_directories(test_differential PRIVATE "${PROJECT_SOURCE_DIR}/core/src")

# Cada teste roda em pasta própria: o original grava .adventure na pasta atual.
function(differential_test name)
  set(dir "${CMAKE_CURRENT_BINARY_DIR}/${name}")
  file(MAKE_DIRECTORY "${dir}")
  add_test(NAME diferencial.${name} COMMAND test_differential ${name} ${ARGN}
    WORKING_DIRECTORY "${dir}")
  set_tests_properties(diferencial.${name} PROPERTIES
    LABELS differential TIMEOUT 120)
endfunction()
differential_test(tabelas)
differential_test(roteiros)
differential_test(movimentos)
differential_test(ovos)
differential_test(acoes 25)
differential_test(sessoes 3000)
differential_test(salvar 300)
