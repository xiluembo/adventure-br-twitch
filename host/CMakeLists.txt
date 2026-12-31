# A sessão: o chat jogando, com votação e registro em disco. Sem rede.

add_library(advent_host STATIC
  src/aids.cpp src/ballot.cpp src/chart.cpp src/charting.cpp src/expedition.cpp src/file.cpp
  src/intent.cpp src/map.cpp src/names.cpp src/orders.cpp src/scene.cpp src/session.cpp
  src/settings.cpp src/voting.cpp)
target_include_directories(advent_host PUBLIC include)
target_link_libraries(advent_host
  PUBLIC advent_core nlohmann_json::nlohmann_json
  PRIVATE advent_text_pt_BR)

add_library(advent_cxx_flags INTERFACE)
if(MSVC)
  target_compile_options(advent_cxx_flags INTERFACE /W3 /utf-8)
else()
  target_compile_options(advent_cxx_flags INTERFACE -Wall -Wextra)
endif()
target_link_libraries(advent_host PRIVATE $<BUILD_INTERFACE:advent_cxx_flags>)
