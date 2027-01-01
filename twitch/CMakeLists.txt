# O chat da Twitch: login, eventos e envio. Quem joga é a sessão, em host/.

add_library(advent_twitch STATIC
  src/api.cpp src/auth.cpp src/bot.cpp src/check.cpp src/events.cpp src/http.cpp src/link.cpp
  src/outbox.cpp src/socket.cpp)
target_include_directories(advent_twitch PUBLIC include)
target_link_libraries(advent_twitch
  PUBLIC advent_host
  PRIVATE httplib::httplib $<BUILD_INTERFACE:advent_cxx_flags>)
