# Codigo ORIGINAL do projeto: shims de BIOS/IOP, overrides do jogo, configuracao.
# Nada aqui pode conter dados ou codigo derivado do jogo.
add_library(merc2_host STATIC host/config.cpp)
target_include_directories(merc2_host PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
