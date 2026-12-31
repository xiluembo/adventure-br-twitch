# O jogo no chat da Twitch

find_package(Threads REQUIRED)
add_executable(advent-twitch main.cpp ../cli/console.c)
target_link_libraries(advent-twitch PRIVATE advent_twitch advent_cxx_flags Threads::Threads)
target_include_directories(advent-twitch PRIVATE ../cli)
if(TARGET advent_hud)
  target_link_libraries(advent-twitch PRIVATE advent_hud)
  target_compile_definitions(advent-twitch PRIVATE ADVENT_HAS_HUD)
endif()
set_target_properties(advent-twitch PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
install(TARGETS advent-twitch RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
