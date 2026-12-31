# Joga um pouco com o HUD ligado, retoma e reproduz a gravação
file(REMOVE_RECURSE "${DIR}")
file(MAKE_DIRECTORY "${DIR}")

function(run input expected)
  file(WRITE "${DIR}/entrada.txt" "${input}")
  execute_process(COMMAND ${ARGN} INPUT_FILE "${DIR}/entrada.txt"
    OUTPUT_VARIABLE out ERROR_VARIABLE err RESULT_VARIABLE result TIMEOUT 60)
  string(FIND "${out}${err}" "${expected}" at)
  if(at EQUAL -1)
    message(FATAL_ERROR "não achei \"${expected}\" (código ${result}) em:\n${out}${err}")
  endif()
  set(result "${result}" PARENT_SCOPE)
endfunction()

set(game "${HUD}" --porta 0 --pasta "${DIR}/jogo")
run("não\ncasa\npegar lâmpada\n@sair\n" "Há uma lâmpada de latão" ${game})
run("inventário\n" "Lâmpada de latão" ${game}) # o fim da entrada também encerra
file(READ "${DIR}/jogo/expedicao-0001.jsonl" before)
run("" "Fim da gravação" "${HUD}" --porta 0 --pasta "${DIR}/outra" --ritmo 0
  --reproduzir "${DIR}/jogo/expedicao-0001.jsonl")
if(NOT result EQUAL 0)
  message(FATAL_ERROR "a reprodução saiu com ${result}")
endif()
file(READ "${DIR}/jogo/expedicao-0001.jsonl" after)
if(NOT before STREQUAL after)
  message(FATAL_ERROR "reproduzir mudou o registro")
endif()
run("@sair\n" "/painel#" "${SIM}" --hud --porta 0 --pasta "${DIR}/sim")
run("" "não achei as páginas" "${SIM}" --hud --porta 0 --web "${DIR}" --pasta "${DIR}/sim")
run("" "--porta" "${HUD}" --porta 70000)
if(result EQUAL 0)
  message(FATAL_ERROR "aceitou a porta 70000")
endif()
