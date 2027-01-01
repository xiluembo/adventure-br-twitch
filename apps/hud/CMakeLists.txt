# Uma pessoa jogando com o HUD, ou a reprodução de uma expedição gravada

find_package(Threads REQUIRED)
add_executable(advent-hud main.cpp ../cli/console.c)
target_link_libraries(advent-hud PRIVATE advent_hud advent_cxx_flags Threads::Threads)
target_include_directories(advent-hud PRIVATE ../cli)
target_compile_definitions(advent-hud PRIVATE ADVENT_HAS_HUD)
advent_program(advent-hud)
set_target_properties(advent-hud PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
install(TARGETS advent-hud RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
