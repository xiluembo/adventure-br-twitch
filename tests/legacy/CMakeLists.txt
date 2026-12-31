add_executable(test_auditoria test_auditoria.c)
target_link_libraries(test_auditoria PRIVATE advent_oracle advent_legacy_flags)

# Um teste do CTest por item: o nome é o ID usado em docs/AUDITORIA.md.
set(AUDIT_IDS
  A01 A02 A03 A04 A05 A06 A07 A08
  B01 B02 B03 B04 B05 B06 B07 B08 B09 B10 B11 B12 B13 B14 B15
  P01 P02 P03 P04 P05 P06 P07 P08 P09 P10 P11 P12 P13 P14
  D01 D02 D03 GERADOR)
foreach(id ${AUDIT_IDS})
  add_test(NAME auditoria.${id} COMMAND test_auditoria ${id}
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
  set_tests_properties(auditoria.${id} PROPERTIES
    LABELS auditoria RUN_SERIAL ON)
endforeach()

# Os .h de texto versionados correspondem aos .txt?
if(TARGET advent0)
  add_test(NAME legacy.textos_gerados
    COMMAND "${CMAKE_COMMAND}"
      -DADVENT0=$<TARGET_FILE:advent0>
      -DLEGACY=${PROJECT_SOURCE_DIR}/legacy
      -DWORK=${CMAKE_CURRENT_BINARY_DIR}/textos
      -P "${CMAKE_CURRENT_SOURCE_DIR}/textos_gerados.cmake")
  set_target_properties(advent0 PROPERTIES EXCLUDE_FROM_ALL OFF)
endif()

# O executável completo, pelo roteiro de doc/cheat.txt.
add_test(NAME legacy.roteiro
  COMMAND "${CMAKE_COMMAND}"
    -DADVENT=$<TARGET_FILE:advent-legado>
    -DDIR=${CMAKE_CURRENT_SOURCE_DIR}
    -P "${CMAKE_CURRENT_SOURCE_DIR}/roteiro.cmake")

# Sessões aleatórias no oráculo: com o preset "sanitize", acusa memória inválida
# que os ajustes do oráculo não cubram.
add_executable(test_sessoes test_sessoes.c)
target_link_libraries(test_sessoes PRIVATE advent_oracle advent_legacy_flags)
add_test(NAME oraculo.sessoes_aleatorias COMMAND test_sessoes 2000
  WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(oraculo.sessoes_aleatorias PROPERTIES
  TIMEOUT 60 RUN_SERIAL ON)

# O terminal novo, pelo mesmo roteiro, nos dois perfis. Também roda no Windows.
foreach(rules legado corrigido)
  add_test(NAME terminal.roteiro.${rules}
    COMMAND "${CMAKE_COMMAND}"
      -DADVENT=$<TARGET_FILE:advent>
      "-DARGS=--lang;en;--rules;${rules};--seed;511"
      -DDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -P "${CMAKE_CURRENT_SOURCE_DIR}/roteiro.cmake")
endforeach()
