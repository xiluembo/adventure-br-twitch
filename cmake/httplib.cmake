# cpp-httplib, licença MIT: HTTP e WebSocket com TLS. As distribuições ainda trazem versões
# sem WebSocket, então é sempre a oficial, com versão fixa.
include(FetchContent)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
set(HTTPLIB_REQUIRE_OPENSSL ${ADVENT_BUILD_TWITCH}) # o HUD só atende este computador
set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE ${ADVENT_BUILD_TWITCH})
set(HTTPLIB_INSTALL OFF)
set(HTTPLIB_USE_ZLIB_IF_AVAILABLE OFF)
set(HTTPLIB_USE_BROTLI_IF_AVAILABLE OFF)
set(HTTPLIB_USE_ZSTD_IF_AVAILABLE OFF)
FetchContent_Declare(httplib
  URL https://codeload.github.com/yhirose/cpp-httplib/tar.gz/refs/tags/v0.73.0
  URL_HASH SHA256=edb729bc92a6df6ccc803fca25177a051cc3263397a8e234d12ca1520651da69
  DOWNLOAD_NAME cpp-httplib-0.73.0.tar.gz)
FetchContent_MakeAvailable(httplib)
if(WIN32) # o MinGW assume um Windows mais antigo do que a biblioteca aceita
  target_compile_definitions(httplib INTERFACE _WIN32_WINNT=0x0A00)
  if(ADVENT_STATIC AND ADVENT_BUILD_TWITCH)
    target_link_libraries(httplib INTERFACE bcrypt) # o sorteio do OpenSSL
  endif()
endif()
