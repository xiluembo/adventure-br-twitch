# Núcleo do jogo, sem entrada, saída nem variáveis globais, e pacotes de textos.
# Veja docs/ARQUITETURA.md.

add_library(advent_core STATIC
  src/dwarves.c src/end.c src/event.c src/game.c src/iverbs.c src/lexicon.c src/map.c src/parse.c
  src/rng.c src/rules.c src/save.c src/say.c src/text.c src/travel.c src/verbs.c
  src/vocab_en.c src/world.c)
target_include_directories(advent_core PUBLIC include)
if(MSVC)
  target_compile_options(advent_core PRIVATE /W3 /utf-8)
  target_compile_definitions(advent_core PUBLIC _CRT_SECURE_NO_WARNINGS)
else()
  target_compile_options(advent_core PRIVATE -Wall -Wextra)
endif()

# Textos embutidos: confere os arquivos de data/lang/<idioma>/ e gera um .c de cada
add_executable(advtextc "${PROJECT_SOURCE_DIR}/tools/advtextc.c")
target_link_libraries(advtextc PRIVATE advent_core)
if(MSVC)
  target_compile_options(advtextc PRIVATE /utf-8)
endif()

function(advent_text lang symbol)
  set(dir "${PROJECT_SOURCE_DIR}/data/lang/${lang}")
  set(out "${CMAKE_CURRENT_BINARY_DIR}/text_${lang}.c")
  add_custom_command(OUTPUT "${out}"
    COMMAND advtextc "${dir}/textos.txt" "${out}" adv_text_${symbol}
    DEPENDS "${dir}/textos.txt" advtextc
    COMMENT "Conferindo e embutindo os textos: ${lang}")
  set(sources "${out}")
  if(EXISTS "${dir}/lexico.txt")
    set(out "${CMAKE_CURRENT_BINARY_DIR}/lexicon_${lang}.c")
    add_custom_command(OUTPUT "${out}"
      COMMAND advtextc --lexico "${dir}/lexico.txt" "${out}" adv_lexicon_${symbol}
      DEPENDS "${dir}/lexico.txt" advtextc
      COMMENT "Conferindo e embutindo o vocabulário: ${lang}")
    list(APPEND sources "${out}")
  endif()
  add_library(advent_text_${symbol} STATIC ${sources})
  target_link_libraries(advent_text_${symbol} PUBLIC advent_core)
endfunction()
advent_text(en en)
advent_text(pt_BR pt_BR)

# Depois de mudar o lexico.txt: cmake --build build/dev --target vocabulario
add_custom_target(vocabulario
  COMMAND advtextc --vocabulario "${PROJECT_SOURCE_DIR}/data/lang/pt_BR/lexico.txt"
    "${PROJECT_SOURCE_DIR}/docs/VOCABULARIO.md"
  COMMENT "Gerando docs/VOCABULARIO.md")
