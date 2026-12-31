# O que se distribui: um .zip para Windows (cmake --build --preset pacote --target package) e as
# fontes. O pacote Debian está em debian/, e o contêiner, no Dockerfile.

if(MINGW)
  enable_language(RC)
endif()

# Nomes e opções com acento, no Windows
function(advent_program target)
  if(MSVC)
    target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/packaging/windows/utf8.manifest")
  elseif(MINGW)
    target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/packaging/windows/programa.rc")
  endif()
endfunction()

install(DIRECTORY packaging/licencas DESTINATION "${CMAKE_INSTALL_DOCDIR}"
  PATTERN "openssl.txt" EXCLUDE PATTERN "winpthreads.txt" EXCLUDE PATTERN "mingw-w64.txt" EXCLUDE)
if(ADVENT_STATIC) # só então elas vão dentro dos programas
  install(FILES packaging/licencas/openssl.txt DESTINATION "${CMAKE_INSTALL_DOCDIR}/licencas")
  if(MINGW)
    install(FILES packaging/licencas/winpthreads.txt packaging/licencas/mingw-w64.txt
      DESTINATION "${CMAKE_INSTALL_DOCDIR}/licencas")
  endif()
endif()
if(ADVENT_BUILD_TWITCH OR ADVENT_BUILD_HUD OR ADVENT_BUILD_HOST)
  install(FILES docs/STREAMER.md docs/SESSAO.md docs/HUD.md docs/TWITCH.md docs/CONQUISTAS.md
    DESTINATION "${CMAKE_INSTALL_DOCDIR}")
endif()

set(CPACK_PACKAGE_VENDOR "Adventure BR")
set(CPACK_SOURCE_GENERATOR "TGZ")
set(CPACK_SOURCE_PACKAGE_FILE_NAME "advent-${PROJECT_VERSION}")
set(CPACK_SOURCE_IGNORE_FILES "/\\\\.git/" "/build[^/]*/")
if(WIN32)
  # O Bloco de Notas e o cmd.exe antigos querem o fim de linha do Windows
  file(GLOB shortcuts CONFIGURE_DEPENDS packaging/windows/*.cmd packaging/windows/*.txt)
  foreach(file ${shortcuts})
    get_filename_component(name "${file}" NAME)
    configure_file("${file}" "${CMAKE_CURRENT_BINARY_DIR}/atalhos/${name}" @ONLY NEWLINE_STYLE DOS)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/atalhos/${name}" DESTINATION .)
  endforeach()
  set(CPACK_GENERATOR "ZIP")
  set(CPACK_PACKAGE_FILE_NAME "adventure-br-${PROJECT_VERSION}-windows-x64")
  set(CPACK_STRIP_FILES ON)
endif()
include(CPack)
