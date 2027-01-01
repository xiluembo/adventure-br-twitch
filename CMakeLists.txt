cmake_minimum_required(VERSION 3.21)

project(advent
  VERSION 5.0
  DESCRIPTION "Colossal Cave Adventure"
  HOMEPAGE_URL "https://github.com/xiluembo/adventure-br-twitch"
  LANGUAGES C)

include(GNUInstallDirs)
include(CTest)
include(CheckIncludeFile)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Tipo de build" FORCE)
endif()

# Equivalentes de --disable-builtin, --with-savedir e --program-suffix.
option(ADVENT_BUILTIN "Embute os textos no executável; OFF instala textos.txt" ON)
set(ADVENT_SAVEDIR "" CACHE STRING
  "Diretório global de partidas salvas; vazio usa $HOME/.adventure")
set(ADVENT_PROGRAM_SUFFIX "" CACHE STRING
  "Sufixo do executável e do manual instalados (o pacote Debian usa 4)")
option(ADVENT_BUILD_HOST "Compila o simulador de chat (C++20)" OFF)
option(ADVENT_BUILD_TWITCH "Compila o jogo pelo chat da Twitch (C++20 e OpenSSL)" OFF)
option(ADVENT_BUILD_HUD "Compila o HUD e o painel (C++20)" OFF)
option(ADVENT_SANITIZE "Compila com AddressSanitizer e UBSan" OFF)
option(ADVENT_STATIC "Programas sem bibliotecas à parte, para distribuir" OFF)

# A biblioteca de C++ confere o próprio uso: um optional vazio, um índice fora do vetor.
# O gcc 15 já faz isso sem otimização; os anteriores, só se pedirem.
add_compile_definitions("$<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CONFIG:Debug>>:_GLIBCXX_ASSERTIONS>")

if(ADVENT_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

if(ADVENT_STATIC)
  set(OPENSSL_USE_STATIC_LIBS ON)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  if(NOT MSVC)
    add_link_options(-static)
  endif()
endif()

include(cmake/pacotes.cmake)
add_subdirectory(core)
add_subdirectory(apps/cli)
if(ADVENT_BUILD_HOST OR ADVENT_BUILD_TWITCH OR ADVENT_BUILD_HUD)
  enable_language(CXX)
  set(CMAKE_CXX_STANDARD 20)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_CXX_EXTENSIONS OFF)
  include(cmake/json.cmake)
  add_subdirectory(host)
  if(ADVENT_BUILD_TWITCH OR ADVENT_BUILD_HUD)
    include(cmake/httplib.cmake)
  endif()
  if(ADVENT_BUILD_HUD)
    add_subdirectory(hud)
    add_subdirectory(apps/hud)
  endif()
  add_subdirectory(apps/chatsim)
endif()
if(ADVENT_BUILD_TWITCH)
  add_subdirectory(twitch)
  add_subdirectory(apps/twitch)
endif()
if(BUILD_TESTING)
  add_subdirectory(legacy) # só como referência dos testes
  add_subdirectory(tests)
endif()

# Documentação e atalhos
set(SUFFIX "${ADVENT_PROGRAM_SUFFIX}")
install(FILES README.md LICENSE doc/advent.txt doc/cheat.txt doc/map.jpg doc/READ.ME
  DESTINATION "${CMAKE_INSTALL_DOCDIR}")
if(NOT WIN32)
  configure_file(cmake/advent.desktop.in advent.desktop @ONLY)
  install(FILES "${CMAKE_CURRENT_BINARY_DIR}/advent.desktop"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
  if(ADVENT_BUILD_TWITCH AND ADVENT_BUILD_HUD)
    install(FILES cmake/adventure-br.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
  endif()
  install(FILES doc/advent.6
    DESTINATION "${CMAKE_INSTALL_MANDIR}/man6"
    RENAME "advent${ADVENT_PROGRAM_SUFFIX}.6")
  install(FILES doc/pt_BR/advent.6
    DESTINATION "${CMAKE_INSTALL_MANDIR}/pt_BR/man6"
    RENAME "advent${ADVENT_PROGRAM_SUFFIX}.6")
endif()
