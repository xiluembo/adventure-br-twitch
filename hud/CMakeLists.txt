# O HUD: o que o público pode ver, o mapa automático e o servidor das páginas de web/.

add_library(advent_hud STATIC
  src/hud.cpp src/look.cpp src/map.cpp src/names.cpp src/scene.cpp src/server.cpp src/web.cpp)
target_include_directories(advent_hud PUBLIC include)
target_link_libraries(advent_hud
  PUBLIC advent_host
  PRIVATE advent_text_pt_BR httplib::httplib $<BUILD_INTERFACE:advent_cxx_flags>)
set(web "${CMAKE_INSTALL_DATADIR}/advent${ADVENT_PROGRAM_SUFFIX}/web")
set_property(SOURCE src/web.cpp PROPERTY COMPILE_DEFINITIONS
  "ADVENT_WEB_RELATIVE=\"${web}\""
  "ADVENT_WEB_INSTALLED=\"${CMAKE_INSTALL_FULL_DATADIR}/advent${ADVENT_PROGRAM_SUFFIX}/web\""
  "ADVENT_WEB_SOURCE=\"${PROJECT_SOURCE_DIR}/web\"")
install(DIRECTORY "${PROJECT_SOURCE_DIR}/web/" DESTINATION "${web}")
