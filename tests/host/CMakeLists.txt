add_executable(test_host test_host.cpp)
target_link_libraries(test_host PRIVATE advent_host advent_text_pt_BR advent_cxx_flags)
foreach(t intencoes efeito urna queda registro disco morte visao relogio configuracao mapa)
  add_test(NAME sessao.${t} COMMAND test_host ${t})
  set_tests_properties(sessao.${t} PROPERTIES LABELS sessao TIMEOUT 300)
endforeach()
add_test(NAME sessao.isolamento COMMAND test_host isolamento 0 60)
set_tests_properties(sessao.isolamento PROPERTIES LABELS sessao TIMEOUT 300)
add_test(NAME sessao.documentado
  COMMAND test_host documentado "${PROJECT_SOURCE_DIR}/docs/SESSAO.md")
add_test(NAME sessao.vitoria
  COMMAND test_host vitoria "${PROJECT_SOURCE_DIR}/tests/idioma/partida-350.txt")
set_tests_properties(sessao.vitoria sessao.documentado PROPERTIES LABELS sessao)

file(GLOB scripts CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/roteiros/*.txt")
foreach(script ${scripts})
  get_filename_component(name "${script}" NAME_WE)
  add_test(NAME roteiro.${name}
    COMMAND "${CMAKE_COMMAND}" -DSIM=$<TARGET_FILE:advent-chatsim> "-DSCRIPT=${script}"
      "-DDIR=${CMAKE_CURRENT_BINARY_DIR}/roteiro-${name}"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/roteiro.cmake")
  set_tests_properties(roteiro.${name} PROPERTIES LABELS sessao TIMEOUT 120)
endforeach()

add_executable(test_conquistas test_conquistas.cpp)
target_link_libraries(test_conquistas PRIVATE advent_host advent_text_pt_BR advent_cxx_flags)
add_test(NAME conquistas.regras COMMAND test_conquistas regras)
add_test(NAME conquistas.arquivo COMMAND test_conquistas arquivo)
add_test(NAME conquistas.vitoria
  COMMAND test_conquistas vitoria "${PROJECT_SOURCE_DIR}/tests/idioma/partida-350.txt")
add_test(NAME conquistas.documentado
  COMMAND test_conquistas documentado "${PROJECT_SOURCE_DIR}/docs/CONQUISTAS.md")
set_tests_properties(conquistas.regras conquistas.arquivo conquistas.vitoria conquistas.documentado
  PROPERTIES LABELS sessao TIMEOUT 120)

add_executable(test_memoria test_memoria.cpp)
target_link_libraries(test_memoria PRIVATE advent_host advent_cxx_flags)
foreach(t vestigios campanhas esquecer nomes anuncios registro dicas)
  add_test(NAME memoria.${t} COMMAND test_memoria ${t})
  set_tests_properties(memoria.${t} PROPERTIES LABELS sessao TIMEOUT 120)
endforeach()
