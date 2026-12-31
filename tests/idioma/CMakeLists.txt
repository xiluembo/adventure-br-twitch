# O português: vocabulário, textos e equivalência com o inglês
add_executable(test_idioma test_idioma.c)
target_link_libraries(test_idioma
  PRIVATE advent_duo advent_text_pt_BR advent_legacy_flags)
target_compile_definitions(test_idioma PRIVATE
  LEXICON_FILE="${PROJECT_SOURCE_DIR}/data/lang/pt_BR/lexico.txt")

function(language_test name)
  set(dir "${CMAKE_CURRENT_BINARY_DIR}/${name}") # o original grava .adventure
  file(MAKE_DIRECTORY "${dir}")
  add_test(NAME idioma.${name} COMMAND test_idioma ${name} ${ARGN}
    WORKING_DIRECTORY "${dir}")
  set_tests_properties(idioma.${name} PROPERTIES LABELS idioma TIMEOUT 300)
endfunction()
language_test(vocabulario)
language_test(incompletas)
language_test(lexico)
language_test(classes)
language_test(textos)
language_test(frases)
language_test(partidas 2000)
language_test(lixo 100000)

# docs/VOCABULARIO.md corresponde ao lexico.txt?
add_test(NAME idioma.documentado
  COMMAND "${CMAKE_COMMAND}"
    -DADVTEXTC=$<TARGET_FILE:advtextc>
    -DSOURCE=${PROJECT_SOURCE_DIR}
    -DWORK=${CMAKE_CURRENT_BINARY_DIR}
    -P "${CMAKE_CURRENT_SOURCE_DIR}/documentado.cmake")
set_tests_properties(idioma.documentado PROPERTIES LABELS idioma)

if(ADVENT_BUILTIN)
  add_test(NAME idioma.terminal
    COMMAND "${CMAKE_COMMAND}"
      -DADVENT=$<TARGET_FILE:advent>
      -DDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -DWORK=${CMAKE_CURRENT_BINARY_DIR}
      -P "${CMAKE_CURRENT_SOURCE_DIR}/terminal.cmake")
  set_tests_properties(idioma.terminal PROPERTIES LABELS idioma)
endif()
