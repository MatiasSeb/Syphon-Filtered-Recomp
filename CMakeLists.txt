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
    add_executable(test_memcard_io tests/test_memcard_io.cpp launcher/src/memcard_io.cpp
                   launcher/src/i18n.cpp)
    target_include_directories(test_memcard_io PRIVATE launcher/src)
    add_test(NAME memcard_io COMMAND test_memcard_io)

    # Guardados rápidos del runtime (lista, miniatura, borrar), con archivos sintéticos.
    add_executable(test_savestates tests/test_savestates.cpp launcher/src/savestates.cpp)
    target_include_directories(test_savestates PRIVATE launcher/src)
    add_test(NAME savestates COMMAND test_savestates)

    # Versus local: opción Jugadores <-> [controller] p1_device/p2_device de settings.toml.
    add_executable(test_players tests/test_players.cpp launcher/src/game_settings.cpp
                   launcher/src/memcard_io.cpp launcher/src/toml_lite.cpp launcher/src/i18n.cpp
                   launcher/src/collection.cpp launcher/src/disc_probe.cpp)
    target_include_directories(test_players PRIVATE launcher/src)
    target_compile_features(test_players PRIVATE cxx_std_20)   # como el launcher (u8string)
    add_test(NAME players COMMAND test_players)

    # Aviso de versión nueva: comparar versiones y leer la respuesta de GitHub (sin red).
    add_executable(test_update_check tests/test_update_check.cpp launcher/src/update_check.cpp)
    target_include_directories(test_update_check PRIVATE launcher/src)
    if(WIN32)
        target_link_libraries(test_update_check PRIVATE winhttp)
    endif()
    add_test(NAME update_check COMMAND test_update_check)

    # Adaptador de mouse del runtime (psxrecomp con patches/psxrecomp aplicado):
    # botones reasignables, apuntar con el botón que tenga L1.
    set(_mpa psxrecomp/runtime/src/mouse_pad_adapter.c)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${_mpa})
        file(READ ${CMAKE_CURRENT_SOURCE_DIR}/${_mpa} _mpa_src)
        if(_mpa_src MATCHES "mouse_buttons_configure")
            add_executable(test_mouse_pad_adapter psxrecomp/runtime/tests/test_mouse_pad_adapter.c ${_mpa})
            target_include_directories(test_mouse_pad_adapter PRIVATE psxrecomp/runtime/include)
            add_test(NAME mouse_pad_adapter COMMAND test_mouse_pad_adapter)
        else()
            message(STATUS "psxrecomp sin el parche: falta tools/apply_psxrecomp_patch.sh (test de mouse omitido)")
        endif()
    endif()

    # Cada T("...") del launcher tiene su traducción al inglés.
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_FOUND)
        add_test(NAME i18n_keys COMMAND Python3::Interpreter -I
                 ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_i18n.py)
    endif()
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
