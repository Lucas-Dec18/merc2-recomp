cmake_minimum_required(VERSION 3.25)
project(merc2_recomp LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Clone local do PS2Recomp (nao faz parte deste repositorio).
set(PS2RECOMP_DIR "" CACHE PATH "Caminho do clone ja compilado do PS2Recomp")

# Codigo gerado pelo recompilador a partir do ELF do jogo.
# Fica em local/ (ignorado pelo git) e so e compilado se existir.
set(MERC2_GENERATED_DIR "${CMAKE_SOURCE_DIR}/local/generated" CACHE PATH "C++ gerado (derivado do jogo, nao commitar)")

add_subdirectory(src)

if(EXISTS "${MERC2_GENERATED_DIR}/CMakeLists.txt")
    message(STATUS "Codigo gerado encontrado em ${MERC2_GENERATED_DIR}")
    add_subdirectory("${MERC2_GENERATED_DIR}" generated)
else()
    message(STATUS "Sem codigo gerado em ${MERC2_GENERATED_DIR}. Rode a Etapa 2 (extracao + recompilacao) antes.")
endif()
