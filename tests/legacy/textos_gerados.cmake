file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
file(COPY "${LEGACY}/advent1.txt" "${LEGACY}/advent2.txt"
          "${LEGACY}/advent3.txt" "${LEGACY}/advent4.txt" DESTINATION "${WORK}")
execute_process(COMMAND "${ADVENT0}" WORKING_DIRECTORY "${WORK}"
  RESULT_VARIABLE rc OUTPUT_QUIET)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "advent0 falhou: ${rc}")
endif()
foreach(f advent1.h advent2.h advent3.h advent4.h advtext.h)
  execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files
    "${WORK}/${f}" "${LEGACY}/${f}" RESULT_VARIABLE rc)
  if(NOT rc EQUAL 0)
    message(SEND_ERROR "${f} não corresponde aos .txt")
  endif()
endforeach()
