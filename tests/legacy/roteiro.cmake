execute_process(COMMAND "${ADVENT}" ${ARGS} INPUT_FILE "${DIR}/roteiro.txt"
  OUTPUT_VARIABLE out RESULT_VARIABLE rc)
# Fim normal: exit(-1), que o Linux informa como 255 e o Windows como -1.
if(NOT rc EQUAL 255 AND NOT rc EQUAL -1 AND NOT rc EQUAL 4294967295)
  message(FATAL_ERROR "código de saída inesperado: ${rc}\n${out}")
endif()
foreach(text
    "Welcome to"
    "The grate is now unlocked."
    "the green snake, and in an"
    "Score:")
  string(FIND "${out}" "${text}" pos)
  if(pos EQUAL -1)
    message(SEND_ERROR "faltou na saída: ${text}\n${out}")
  endif()
endforeach()
