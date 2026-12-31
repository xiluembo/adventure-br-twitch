# Núcleo do jogo, sem entrada, saída nem variáveis globais, e pacotes de textos.
# Veja docs/ARQUITETURA.md.

add_library(advent_core STATIC
  src/dwarves.c src/end.c src/event.c src/game.c src/iverbs.c src/map.c src/parse.c
  src/rng.c src/rules.c src/save.c src/say.c src/text.c src/travel.c src/verbs.c
  src/vocab_en.c src/world.c)
target_include_directories(advent_core PUBLIC include)
if(MSVC)
  target_compile_options(advent_core PRIVATE /W3 /utf-8)
  target_compile_definitions(advent_core PUBLIC _CRT_SECURE_NO_WARNINGS)
else()
  target_compile_options(advent_core PRIVATE -Wall -Wextra)
endif()

# Textos embutidos: confere data/lang/<idioma>/textos.txt e gera um .c
add_executable(advtextc "${PROJECT_SOURCE_DIR}/tools/advtextc.c")
target_link_libraries(advtextc PRIVATE advent_core)
if(MSVC)
  target_compile_options(advtextc PRIVATE /utf-8)
endif()

set(text_src "${PROJECT_SOURCE_DIR}/data/lang/en/textos.txt")
set(text_out "${CMAKE_CURRENT_BINARY_DIR}/text_en.c")
add_custom_command(OUTPUT "${text_out}"
  COMMAND advtextc "${text_src}" "${text_out}" adv_text_en
  DEPENDS "${text_src}" advtextc
  COMMENT "Conferindo e embutindo os textos em inglês")
add_library(advent_text_en STATIC "${text_out}")
target_link_libraries(advent_text_en PUBLIC advent_core)
