# Oráculo: o jogo original como biblioteca de teste. Veja LEIAME.md.

set(ORACLE_SRC "${CMAKE_CURRENT_BINARY_DIR}/src")
set(LEGACY_DIR "${PROJECT_SOURCE_DIR}/legacy")

# Copia um arquivo do original, com substituições opcionais (de, para). Falha se
# o trecho esperado não existir, para que um ajuste nunca deixe de valer calado.
function(oracle_copy name)
  file(READ "${LEGACY_DIR}/${name}" content)
  set(pairs ${ARGN})
  while(pairs)
    list(POP_FRONT pairs from to)
    string(FIND "${content}" "${from}" pos)
    if(pos EQUAL -1)
      message(FATAL_ERROR "Oráculo: '${from}' não encontrado em ${name}")
    endif()
    string(REPLACE "${from}" "${to}" content "${content}")
  endwhile()
  file(CONFIGURE OUTPUT "${ORACLE_SRC}/${name}" CONTENT "${content}" @ONLY)
  set_property(DIRECTORY APPEND PROPERTY
    CMAKE_CONFIGURE_DEPENDS "${LEGACY_DIR}/${name}")
endfunction()

foreach(f advent.c english.c itverb.c turn.c verb.c
          advcave.h advdec.h advword.h proto.h
          advent1.h advent2.h advent3.h advent4.h)
  configure_file("${LEGACY_DIR}/${f}" "${ORACLE_SRC}/${f}" COPYONLY)
endforeach()
oracle_copy(advent.h "#define MAXLOC      140" "#define MAXLOC      141")
oracle_copy(advdef.h "travel[MAXTRAV]" "travel[256]")
oracle_copy(database.c
  "fputs(adventtxt1[loc - 1], stdout)" "fputs(loc > 0 ? adventtxt1[loc - 1] : \"\", stdout)"
  "fputs(adventtxt2[loc - 1], stdout)" "fputs(loc > 0 ? adventtxt2[loc - 1] : \"\", stdout)")
file(WRITE "${ORACLE_SRC}/config.h" "#define BUILTIN 1\n")

set(ORACLE_GAME
  "${ORACLE_SRC}/advent.c" "${ORACLE_SRC}/database.c" "${ORACLE_SRC}/english.c"
  "${ORACLE_SRC}/itverb.c" "${ORACLE_SRC}/turn.c" "${ORACLE_SRC}/verb.c")
set(shim "${CMAKE_CURRENT_SOURCE_DIR}/shim.h")
if(MSVC)
  set_source_files_properties(${ORACLE_GAME} PROPERTIES
    COMPILE_OPTIONS "/FI${shim}" OBJECT_DEPENDS "${shim}")
else()
  set_source_files_properties(${ORACLE_GAME} PROPERTIES
    COMPILE_OPTIONS "-include;${shim}" OBJECT_DEPENDS "${shim}")
endif()

add_library(advent_oracle STATIC ${ORACLE_GAME} oracle.c)
target_link_libraries(advent_oracle
  PUBLIC advent_core # gerador de números; GERADOR o compara com a glibc
  PRIVATE advent_legacy_flags)
target_include_directories(advent_oracle PUBLIC
  "${ORACLE_SRC}" "${CMAKE_CURRENT_SOURCE_DIR}")
