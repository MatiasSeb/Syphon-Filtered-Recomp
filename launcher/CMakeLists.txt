# Launcher de Syphon Filter Recomped (SF1, SF2 y SF3 recompilados).
# SDL3 + Dear ImGui (OpenGL3). Reutiliza la copia de ImGui de recomp-ui y el código
# fuente de SDL3 que ya bajó el build de un juego (sin descargas nuevas).
#
#   tools/mingw.sh cmake -S launcher -B launcher/build -G Ninja -DCMAKE_BUILD_TYPE=Release
#   tools/mingw.sh cmake --build launcher/build
cmake_minimum_required(VERSION 3.20)
project(SyphonFilterRecomped C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(SFC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(SFC_IMGUI_DIR "${SFC_ROOT}/recomp-ui/src/third_party/imgui" CACHE PATH "Dear ImGui (de recomp-ui)")

# SDL3: usar el árbol fuente ya extraído por el build de un juego (PSXRecomp lo fija
# en third_party/deps.manifest). Se puede apuntar a otro con -DSFC_SDL3_SOURCE_DIR=...
set(SFC_SDL3_SOURCE_DIR "" CACHE PATH "Árbol fuente de SDL3")
if(NOT SFC_SDL3_SOURCE_DIR)
    foreach(_g sf1 sf2 sf3)
        foreach(_b build-debugtools build-release)
            if(NOT SFC_SDL3_SOURCE_DIR AND EXISTS "${SFC_ROOT}/games/${_g}/${_b}/_deps/sdl3-src/CMakeLists.txt")
                set(SFC_SDL3_SOURCE_DIR "${SFC_ROOT}/games/${_g}/${_b}/_deps/sdl3-src")
            endif()
        endforeach()
    endforeach()
endif()
if(NOT EXISTS "${SFC_SDL3_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "No encontré el fuente de SDL3: compila primero un juego "
                        "o pasa -DSFC_SDL3_SOURCE_DIR=<sdl3-src>.")
endif()
message(STATUS "SDL3 desde ${SFC_SDL3_SOURCE_DIR}")
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory("${SFC_SDL3_SOURCE_DIR}" sdl3 EXCLUDE_FROM_ALL)

add_executable(SyphonFilterRecomped WIN32
    src/main.cpp
    src/collection.cpp
    src/game_settings.cpp
    src/toml_lite.cpp
    src/installer.cpp
    src/controls_map.cpp
    src/crash_report.cpp
    src/memcard_io.cpp
    src/savestates.cpp
    src/i18n.cpp
    src/update_check.cpp
    src/disc_probe.cpp
    "${SFC_IMGUI_DIR}/imgui.cpp"
    "${SFC_IMGUI_DIR}/imgui_draw.cpp"
    "${SFC_IMGUI_DIR}/imgui_tables.cpp"
    "${SFC_IMGUI_DIR}/imgui_widgets.cpp"
    "${SFC_IMGUI_DIR}/backends/imgui_impl_sdl3.cpp"
    "${SFC_IMGUI_DIR}/backends/imgui_impl_opengl3.cpp")
if(WIN32)
    enable_language(RC)
    target_sources(SyphonFilterRecomped PRIVATE res/app.rc)   # ícono propio
endif()
target_include_directories(SyphonFilterRecomped PRIVATE
    "${SFC_IMGUI_DIR}" "${SFC_IMGUI_DIR}/backends"
    "${SFC_ROOT}/recomp-ui/src/third_party")                     # stb_image.h
target_link_libraries(SyphonFilterRecomped PRIVATE SDL3::SDL3-static)
if(WIN32)
    target_link_libraries(SyphonFilterRecomped PRIVATE opengl32 bcrypt winhttp)
    if(MINGW)
        target_link_options(SyphonFilterRecomped PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
endif()

# Fuentes de recomp-ui junto al exe.
add_custom_command(TARGET SyphonFilterRecomped POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:SyphonFilterRecomped>/fonts"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${SFC_ROOT}/recomp-ui/assets/common/fonts/LatoLatin-Regular.ttf"
        "${SFC_ROOT}/recomp-ui/assets/common/fonts/LatoLatin-Bold.ttf"
        "$<TARGET_FILE_DIR:SyphonFilterRecomped>/fonts"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:SyphonFilterRecomped>/res"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/res/emblem.png"
        "$<TARGET_FILE_DIR:SyphonFilterRecomped>/res"
    VERBATIM)
