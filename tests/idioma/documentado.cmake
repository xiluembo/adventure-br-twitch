execute_process(COMMAND "${ADVTEXTC}" --vocabulario
    "${SOURCE}/data/lang/pt_BR/lexico.txt" "${WORK}/VOCABULARIO.md"
  RESULT_VARIABLE result)
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files --ignore-eol
    "${WORK}/VOCABULARIO.md" "${SOURCE}/docs/VOCABULARIO.md"
  RESULT_VARIABLE different)
if(result OR different)
  message(FATAL_ERROR "docs/VOCABULARIO.md está desatualizado. "
    "Gere de novo com o alvo \"vocabulario\"")
endif()
