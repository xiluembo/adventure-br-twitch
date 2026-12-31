# A sessão: o chat jogando, com votação e registro em disco. Sem rede.

# As conquistas de fábrica vão dentro do programa: ele não depende de achar o arquivo
set(rules "${PROJECT_SOURCE_DIR}/data/conquistas.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${rules}")
file(READ "${rules}" bytes HEX)
string(REGEX REPLACE "(..)" "0x\\1," bytes "${bytes}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/standard_achievements.cpp" @ONLY CONTENT
"// Gerado de data/conquistas.json
#include <cstddef>
namespace advent {
extern const unsigned char standard_achievements[] = { @bytes@ };
extern const std::size_t standard_achievements_size = sizeof(standard_achievements);
}
")

add_library(advent_host STATIC
  src/achievements.cpp src/aids.cpp src/ballot.cpp src/chart.cpp src/charting.cpp
  src/expedition.cpp src/facts.cpp src/file.cpp src/folders.cpp src/hints.cpp src/intent.cpp src/map.cpp src/memory.cpp
  src/names.cpp src/orders.cpp src/privacy.cpp src/remembering.cpp src/scene.cpp src/session.cpp
  src/settings.cpp src/voting.cpp "${CMAKE_CURRENT_BINARY_DIR}/standard_achievements.cpp")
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
