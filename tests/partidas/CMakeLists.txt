# Partidas gravadas: a mesma sequência de estados em qualquer sistema e compilador
file(GLOB recordings CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.txt")
list(FILTER recordings EXCLUDE REGEX "CMakeLists.txt$")
foreach(recording ${recordings})
  get_filename_component(name "${recording}" NAME_WE)
  add_test(NAME partidas.${name} COMMAND advent --replay "${recording}")
endforeach()

# Partidas completas: a pontuação, a regravação e a recusa do que foi mexido
foreach(which "legado;511;326" "corrigido;3;350")
  list(GET which 0 rules)
  list(GET which 1 seed)
  list(GET which 2 score)
  add_test(NAME partidas.regravar.${rules}
    COMMAND "${CMAKE_COMMAND}"
      -DADVENT=$<TARGET_FILE:advent>
      -DRECORDING=${CMAKE_CURRENT_SOURCE_DIR}/${rules}-${score}-pontos.txt
      -DRULES=${rules} -DSEED=${seed} -DSCORE=${score}
      -DWORK=${CMAKE_CURRENT_BINARY_DIR}
      -P "${CMAKE_CURRENT_SOURCE_DIR}/regravar.cmake")
endforeach()
