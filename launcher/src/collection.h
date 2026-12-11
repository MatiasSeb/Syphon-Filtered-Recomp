// Registro de la colección (collection.toml) + estado de cada juego en disco.
#pragma once

#include "disc_probe.h"

#include <filesystem>
#include <string>
#include <vector>

struct DiscStatus {
    std::string expected_serial;   // de collection.toml
    std::string path;              // .cue configurado (game.toml / settings.toml del build)
    DiscProbe probe;
    bool ok() const { return probe.readable && probe.serial == expected_serial; }
};

struct GameEntry {
    // collection.toml
    std::string id, title, region, revision;
    int year = 0;
    std::vector<std::string> serials;
    std::string project_dir;

    // estado detectado
    std::filesystem::path build_dir;   // games/<id>/build-*
    std::filesystem::path exe;         // vacío si no está compilado
    std::filesystem::path saves_dir;
    std::filesystem::path project;     // games/<id>
    std::vector<DiscStatus> discs;
    std::vector<std::string> user_discs;  // rutas elegidas por el jugador (estado local)
    long long last_played = 0;         // epoch (s), 0 = nunca
    long long play_seconds = 0;        // tiempo jugado acumulado
    long long session_start = 0;       // epoch (s) de una sesión sin cerrar, 0 = ninguna
    long long crash_seen = 0;          // epoch del último psx_crash.txt ya mostrado

    bool installed() const { return !exe.empty(); }
    bool discs_ok() const;
};

// Secciones de ajustes que pueden ser iguales en los tres juegos (perfil global).
enum ShareKind { kShareVideo, kShareAudio, kShareControls, kShareMouse, kShareComfort, kShareCount };
inline constexpr const char* kShareKeys[kShareCount] = {"video", "audio", "controls", "mouse", "comfort"};

struct Collection {
    std::filesystem::path root;        // carpeta que contiene collection.toml
    std::string name = "Syphon Filter Recomped";
    std::vector<GameEntry> games;
    std::string lang = "auto";         // idioma del launcher: auto (Windows), es, en
    bool check_updates = true;         // avisar si hay una versión nueva en GitHub
    bool texture_dump = false;         // guardar las texturas del juego como PNG (para packs HD)
    bool close_on_play = false;        // cerrar el launcher al abrir un juego (si no, se oculta)
    std::string discs_dir;             // última carpeta de discos elegida
    bool share[kShareCount] = {true, true, true, true, true};   // sección igual en los 3 juegos
};

// Busca collection.toml subiendo desde `start`. Devuelve false si no existe.
bool load_collection(const std::filesystem::path& start, Collection& out,
                     std::string& error);
// Re-detecta builds y discos (después de compilar o cambiar un disco).
void refresh_game(const Collection& c, GameEntry& g);

// Estado del launcher (último jugado), en un .ini junto al ejecutable.
void load_state(const std::filesystem::path& file, Collection& c);
// Suma al tiempo jugado las sesiones que quedaron abiertas (el launcher se cerró al abrir
// el juego): la hora de salida sale de psx_last_run_report.json del build.
void settle_sessions(Collection& c);
void save_state(const std::filesystem::path& file, const Collection& c);

// Busca .cue en `dir` (y subcarpetas), lee su serial y asigna a cada juego los discos que
// calzan con los seriales esperados. Devuelve cuántos discos asignó.
int assign_discs_from_folder(Collection& c, const std::filesystem::path& dir);

std::filesystem::path utf8_to_path(const std::string& s);
std::string path_to_utf8(const std::filesystem::path& p);
