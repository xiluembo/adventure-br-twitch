# O chat sem a Twitch

find_package(Threads REQUIRED)
add_executable(advent-chatsim main.cpp script.cpp crowd.cpp ../cli/console.c)
target_link_libraries(advent-chatsim PRIVATE advent_host advent_cxx_flags Threads::Threads)
target_include_directories(advent-chatsim PRIVATE ../cli)
if(TARGET advent_hud)
  target_link_libraries(advent-chatsim PRIVATE advent_hud)
  target_compile_definitions(advent-chatsim PRIVATE ADVENT_HAS_HUD)
endif()
advent_program(advent-chatsim)
set_target_properties(advent-chatsim PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
install(TARGETS advent-chatsim RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
