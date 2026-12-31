# O jogo no terminal

add_executable(advent main.c console.c record.c)
target_link_libraries(advent PRIVATE advent_core)
if(MSVC)
  target_compile_options(advent PRIVATE /W3 /utf-8)
else()
  target_compile_options(advent PRIVATE -Wall -Wextra)
endif()
advent_program(advent)
set_target_properties(advent PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")

if(ADVENT_BUILTIN)
  target_link_libraries(advent PRIVATE advent_text_en advent_text_pt_BR)
else()
  target_compile_definitions(advent PRIVATE
    ADVENT_TEXT_DIR="${CMAKE_INSTALL_FULL_DATADIR}/advent")
  install(DIRECTORY "${PROJECT_SOURCE_DIR}/data/lang/"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/advent"
    FILES_MATCHING PATTERN "textos.txt" PATTERN "lexico.txt")
endif()
if(NOT ADVENT_SAVEDIR STREQUAL "")
  target_compile_definitions(advent PRIVATE ADVENT_SAVEDIR="${ADVENT_SAVEDIR}")
endif()

if(ADVENT_PROGRAM_SUFFIX STREQUAL "")
  install(TARGETS advent RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
else()
  install(PROGRAMS "$<TARGET_FILE:advent>"
    DESTINATION "${CMAKE_INSTALL_BINDIR}"
    RENAME "advent${ADVENT_PROGRAM_SUFFIX}${CMAKE_EXECUTABLE_SUFFIX}")
endif()
