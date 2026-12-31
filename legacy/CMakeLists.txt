# Jogo original (troglobit/adventure v4.2), congelado.
#
# Os .c, .h e .txt desta pasta não são editados: servem de referência para os
# testes de equivalência. Veja legacy/LEIAME.md.

set(LEGACY_SOURCES
  advent.c database.c english.c itverb.c turn.c verb.c)

# Opções de compilação de que o código original depende.
add_library(advent_legacy_flags INTERFACE)
if(MSVC)
  # /J: char sem sinal. Sem isso, mensagens acima de 127 falham (A08).
  target_compile_options(advent_legacy_flags INTERFACE /J /utf-8)
  target_compile_definitions(advent_legacy_flags INTERFACE _CRT_SECURE_NO_WARNINGS)
else()
  target_compile_options(advent_legacy_flags INTERFACE -Wall -Wextra -funsigned-char)
endif()

check_include_file(err.h HAVE_ERR_H)
if(NOT HAVE_ERR_H)
  target_include_directories(advent_legacy_flags INTERFACE
    "${PROJECT_SOURCE_DIR}/cmake/compat")
endif()

# config.h: BUILTIN e SAVEDIR eram definidos pelo configure.
set(BUILTIN ${ADVENT_BUILTIN})
set(SAVEDIR "${ADVENT_SAVEDIR}")
configure_file("${PROJECT_SOURCE_DIR}/cmake/config.h.in"
  "${CMAKE_CURRENT_BINARY_DIR}/config.h")

set(ADVENT_GAMEDATADIR "${CMAKE_INSTALL_FULL_DATADIR}/advent")

add_executable(advent ${LEGACY_SOURCES})
target_link_libraries(advent PRIVATE advent_legacy_flags)
target_include_directories(advent PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(advent PRIVATE DATADIR="${ADVENT_GAMEDATADIR}")
set_target_properties(advent PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")

if(ADVENT_PROGRAM_SUFFIX STREQUAL "")
  install(TARGETS advent RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
else()
  install(PROGRAMS "$<TARGET_FILE:advent>"
    DESTINATION "${CMAKE_INSTALL_BINDIR}"
    RENAME "advent${ADVENT_PROGRAM_SUFFIX}${CMAKE_EXECUTABLE_SUFFIX}")
endif()

if(NOT ADVENT_BUILTIN)
  install(FILES advent1.txt advent2.txt advent3.txt advent4.txt
    DESTINATION "${CMAKE_INSTALL_DATADIR}/advent")
endif()

# advent0 regenera advent[1-4].h e advtext.h a partir dos .txt. Usa %n, que a
# biblioteca C da Microsoft desativa.
if(NOT WIN32)
  add_executable(advent0 EXCLUDE_FROM_ALL advent0.c)
  target_link_libraries(advent0 PRIVATE advent_legacy_flags)
  target_include_directories(advent0 PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
endif()
