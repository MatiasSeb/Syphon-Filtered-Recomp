cmake_minimum_required(VERSION 3.20)
project(SyphonFilterCollection C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

option(SFC_BUILD_TESTS "Compilar tests del código común" ON)
option(SFC_BUILD_GAMES "Compilar los juegos (requiere psxrecomp y código generado)" OFF)
option(SFC_BUILD_LAUNCHER "Compilar el launcher de colección (requiere recomp-ui)" OFF)

# ---------------------------------------------------------------------------
# Código común a los 3 juegos (no depende de PSXRecomp ni de los discos)
# ---------------------------------------------------------------------------
add_library(sf_engine_common STATIC
    common/eidetic-engine/src/sf_mouse_aim.c
)
target_include_directories(sf_engine_common PUBLIC common/eidetic-engine/include)
if(NOT MSVC)
    target_link_libraries(sf_engine_common PUBLIC m)
endif()

if(SFC_BUILD_TESTS)
    enable_testing()
    add_executable(test_mouse_aim tests/test_mouse_aim.c)
    target_link_libraries(test_mouse_aim PRIVATE sf_engine_common)
    add_test(NAME mouse_aim COMMAND test_mouse_aim)

    # Importador de partidas del launcher (tarjetas sintéticas, sin discos).
    add_executable(test_memcard_io tests/test_memcard_io.cpp launcher/src/memcard_io.cpp)
    target_include_directories(test_memcard_io PRIVATE launcher/src)
    add_test(NAME memcard_io COMMAND test_memcard_io)
endif()

# ---------------------------------------------------------------------------
# Juegos: un ejecutable por juego, todos contra la MISMA revisión de psxrecomp.
# TODO(Fase 1): cablear según la New Project Layout de PSXRecomp (ver su README y un
# recomp hermano). Cada games/sfN/CMakeLists.txt define el target `sfN` y enlaza
# sf_engine_common para el plugin de mouse.
# ---------------------------------------------------------------------------
if(SFC_BUILD_GAMES)
    # add_subdirectory(psxrecomp)   # o el mecanismo que indique su README
    foreach(game sf1 sf2 sf3)
        if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/games/${game}/CMakeLists.txt)
            add_subdirectory(games/${game})
        endif()
    endforeach()
endif()

# ---------------------------------------------------------------------------
# Launcher de colección (ver launcher/DESIGN.md)
# ---------------------------------------------------------------------------
if(SFC_BUILD_LAUNCHER)
    # TODO(Fase 7): add_subdirectory(recomp-ui) + recomp_target_launcher_ui(...) según su README
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/launcher/CMakeLists.txt)
        add_subdirectory(launcher)
    endif()
endif()
