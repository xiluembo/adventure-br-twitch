# Refaz uma gravação a partir das entradas dela, e estraga uma cópia.
file(STRINGS "${RECORDING}" lines REGEX "^> ")
list(TRANSFORM lines REPLACE "^> " "")
list(JOIN lines "\n" input)
file(WRITE "${WORK}/${RULES}-entrada.txt" "${input}\n")

execute_process(
  COMMAND "${ADVENT}" --lang en --rules ${RULES} --seed ${SEED}
    --record "${WORK}/${RULES}-nova.txt"
  INPUT_FILE "${WORK}/${RULES}-entrada.txt"
  OUTPUT_VARIABLE out)
if(NOT out MATCHES "Score: +${SCORE}[^0-9]")
  message(FATAL_ERROR "A partida não fez ${SCORE} pontos")
endif()
execute_process(
  COMMAND "${CMAKE_COMMAND}" -E compare_files --ignore-eol
    "${RECORDING}" "${WORK}/${RULES}-nova.txt"
  RESULT_VARIABLE different)
if(different)
  message(FATAL_ERROR "A gravação refeita ficou diferente")
endif()

file(READ "${RECORDING}" text)
string(REPLACE "\n> get lamp\n" "\n> get keys\n" changed "${text}")
if(changed STREQUAL text)
  message(FATAL_ERROR "Nada para estragar")
endif()
file(WRITE "${WORK}/${RULES}-mexida.txt" "${changed}")
execute_process(COMMAND "${ADVENT}" --replay "${WORK}/${RULES}-mexida.txt"
  RESULT_VARIABLE result OUTPUT_QUIET ERROR_VARIABLE err)
if(NOT result EQUAL 1 OR NOT err MATCHES "diferente da gravada")
  message(FATAL_ERROR "A gravação mexida foi aceita: ${result} ${err}")
endif()
