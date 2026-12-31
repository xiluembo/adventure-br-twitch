# Executa um roteiro em uma pasta vazia
file(REMOVE_RECURSE "${DIR}")
execute_process(COMMAND "${SIM}" --roteiro "${SCRIPT}" --pasta "${DIR}" RESULT_VARIABLE result)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "código de saída ${result}")
endif()
