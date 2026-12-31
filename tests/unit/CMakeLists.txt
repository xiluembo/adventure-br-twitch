add_executable(test_core test_core.c)
target_link_libraries(test_core PRIVATE advent_text_en advent_text_pt_BR advent_legacy_flags)
target_compile_definitions(test_core PRIVATE
  TEXT_FILE="${PROJECT_SOURCE_DIR}/data/lang/en/textos.txt")
foreach(t independencia instantaneo uso laco corrompidas textos linear)
  add_test(NAME nucleo.${t} COMMAND test_core ${t})
  set_tests_properties(nucleo.${t} PROPERTIES LABELS nucleo TIMEOUT 120)
endforeach()
