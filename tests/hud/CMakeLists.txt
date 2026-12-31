add_executable(test_hud test_hud.cpp)
target_include_directories(test_hud PRIVATE "${PROJECT_SOURCE_DIR}/hud/src")
target_link_libraries(test_hud PRIVATE
  advent_hud httplib::httplib advent_text_pt_BR advent_cxx_flags)

foreach(from 0 20 40)
  math(EXPR to "${from} + 20")
  add_test(NAME hud.segredo-${from} COMMAND test_hud segredo ${from} ${to})
  list(APPEND all segredo-${from})
endforeach()
foreach(t mapa historia aparencia)
  add_test(NAME hud.${t} COMMAND test_hud ${t})
endforeach()
foreach(t nomes servidor trafego)
  add_test(NAME hud.${t} COMMAND test_hud ${t} "${PROJECT_SOURCE_DIR}/web")
endforeach()
add_test(NAME hud.cena COMMAND test_hud cena 0 40)
list(APPEND all mapa historia aparencia nomes servidor trafego cena)
foreach(t ${all})
  set_tests_properties(hud.${t} PROPERTIES LABELS hud TIMEOUT 120)
endforeach()

# Os programas, sem navegador
add_test(NAME hud.programa
  COMMAND "${CMAKE_COMMAND}" -DHUD=$<TARGET_FILE:advent-hud> -DSIM=$<TARGET_FILE:advent-chatsim>
    "-DDIR=${CMAKE_CURRENT_BINARY_DIR}/programa" -P "${CMAKE_CURRENT_SOURCE_DIR}/programa.cmake")
set_tests_properties(hud.programa PROPERTIES LABELS hud TIMEOUT 120)

# As páginas de verdade, se houver Node.js com Playwright; se não, o teste é pulado
find_program(NODE_PROGRAM node)
if(NODE_PROGRAM)
  add_test(NAME hud.navegador
    COMMAND "${NODE_PROGRAM}" "${CMAKE_CURRENT_SOURCE_DIR}/navegador.js"
      $<TARGET_FILE:advent-chatsim> "${CMAKE_CURRENT_BINARY_DIR}/navegador")
  set_tests_properties(hud.navegador PROPERTIES LABELS hud TIMEOUT 180 SKIP_RETURN_CODE 77)
endif()
