// Configuración de un juego, leída y escrita en los mismos archivos que usa el runtime
// (y la ventana de recomp-ui): settings.toml, mods/state.toml, game.toml, keybinds.ini e
// input.ini. Se escribe en todos los builds del juego (build-release y build-debugtools)
// para que ambos queden iguales; el mouse también en el game.toml del proyecto, porque
// cada build lo vuelve a copiar al compilar.
#pragma once

#include "collection.h"

#include <string>
#include <vector>

struct VideoSettings {
    int renderer = 1;             // 0 software, 1 opengl, 2 vulkan
    int supersampling = 4;        // 1..4
    int window_width = 1440;      // 640..3840
    int fullscreen = 0;           // 0 ventana, 1 pantalla completa (borderless), 2 exclusiva
    bool antialiasing = true;
    bool texture_bilinear = true; // texture_filtering: nearest / bilinear
    int fmv_filter = 1;           // nearest, bilinear, sharp, bicubic
    bool geometry_correction = true;
    bool perspective_texturing = true;
    int crt_filter = 0;           // raw, crt, composite, trinitron
    bool scanlines = false;
    float scanline_strength = 0.5f;
    float crt_curvature = 0.0f;   // 0..1, curvatura de pantalla de tubo
    bool pgxp = false;            // mod psx.enhancement.pgxp + exe _pgxp si existe
    float crt_mask = 0.0f;        // 0..1, máscara de fósforo (franjas RGB)
    bool frame_interpolation = false;
};

struct AudioSettings {
    int volume = 100;             // 0..100
    bool spu_hq = false;
};

struct WidescreenSettings {
    bool available = false;       // el juego trae el mod de pantalla ancha
    bool enabled = false;
    bool ultrawide = false;       // 21:9 en vez de 16:9
};

struct MouseSettings {
    bool available = false;       // el juego tiene [controller.mouse_camera]
    float turn = 0.75f;           // chase_yaw_sensitivity
    float aim_yaw = 1.0f;         // aim_yaw_sensitivity
    float aim_pitch = 1.0f;       // aim_pitch_sensitivity
    bool invert_y = false;
    // Botón de PS1 de cada botón del mouse ([controller.mouse_buttons] en game.toml),
    // en el orden de kMouseButtonNames. El que tenga "l1" es el que apunta.
    std::string buttons[5] = {"square", "l1", "select", "circle", "triangle"};
};

constexpr int kMouseButtonCount = 5;
extern const char* const kMouseButtonKeys[kMouseButtonCount];    // left, right, middle, x1, x2
// Botones de PS1 que se pueden asignar a un botón del mouse ("none" = nada).
constexpr int kMouseTargetCount = 11;
extern const char* const kMouseTargetKeys[kMouseTargetCount];

// Botones del mando de PS1 en el orden en que se muestran; `key` es la clave en
// keybinds.ini [player1] y en input.ini [mapping].
struct PadButton {
    const char* key;       // nombre en keybinds.ini / input.ini
    const char* label;     // botón de PS1
    const char* action;    // qué hace en Syphon Filter (mismo motor en los 3)
    const char* short_action;   // versión corta para dibujar sobre la tecla
    const char* def_key;   // tecla por defecto (nombre SDL), "None" = sin asignar
    const char* def_pad;   // botón del mando por defecto (input.ini)
};
extern const PadButton kPadButtons[];
extern const int kPadButtonCount;

struct ControlSettings {
    std::vector<std::string> keyboard;   // nombre de tecla SDL por botón ("None" = sin asignar)
    std::vector<std::string> gamepad;    // fuente SDL por botón ("a", "dpup", "lefttrigger"...)
    // Quién juega ([controller] p1_device/p2_device en settings.toml). El teclado y el
    // mouse siempre mandan en el jugador 1, aunque tenga un mando.
    int players = 0;   // 0 un jugador (mando + teclado), 1 versus teclado vs mando, 2 versus dos mandos
};

// Comodidad: carga rápida (mod psx.enhancement.fast-loading del runtime, el seguro:
// acelera las cargas sin cambiar lo que ve el juego) y rebobinar ([video] rewind).
struct ComfortSettings {
    bool rewind = false;
    bool skip_fmv = false;         // [video] auto_skip_fmv: saltar los videos (opcional)
};

struct GameSettings {
    ComfortSettings comfort;
    VideoSettings video;
    AudioSettings audio;
    WidescreenSettings widescreen;
    MouseSettings mouse;
    ControlSettings controls;
};

struct SaveEntry {
    std::string file;    // nombre en la memory card (p. ej. BASCUS-94240...)
    std::string title;   // título que muestra la consola
    int blocks = 0;
};
struct MemoryCard {
    std::filesystem::path path;
    bool exists = false;
    long long modified = 0;          // epoch (s)
    std::vector<SaveEntry> saves;
    int free_blocks = 15;
};

GameSettings load_game_settings(const GameEntry& g);

// Cada save_* escribe solo su parte. Devuelven false y llenan `error` si falla.
bool save_video(const GameEntry& g, const VideoSettings& v, std::string& error);
bool save_audio(const GameEntry& g, const AudioSettings& a, std::string& error);
bool save_widescreen(const GameEntry& g, const WidescreenSettings& w, std::string& error);
bool save_mouse(const GameEntry& g, const MouseSettings& m, std::string& error);
bool save_controls(const GameEntry& g, const ControlSettings& c, std::string& error);
bool save_comfort(const GameEntry& g, const ComfortSettings& c, std::string& error);
// Solo los dispositivos de los jugadores (también lo hace save_controls). Se llama al jugar
// para que las instalaciones anteriores, con p1_device = "keyboard", usen el mando.
bool save_players(const GameEntry& g, int players, std::string& error);
// Atajos del runtime (config.ini [KeyMap] junto al juego) sin choques con los controles
// por defecto: Tab (Select) y F (Disparar) los usa el runtime para turbo y el medidor.
// Solo escribe las claves que falten.
bool ensure_host_keymap(const std::filesystem::path& build_dir);

// Controles recomendados (los de kPadButtons: teclado def_key, mando def_pad).
ControlSettings default_controls();

// Otro juego instalado del que copiar las secciones "Igual en los 3 juegos", o nullptr.
const GameEntry* shared_source(const Collection& c, const GameEntry& g);

// Primera vez que el launcher prepara un juego: el runtime escribe al compilar su propio
// keybinds.ini (flechas, X/S/Z/A...), distinto del esquema del launcher. Si el archivo no
// existe o es ese de fábrica, se escriben los controles de `source` (perfil compartido) o
// los recomendados. Una marca (launcher_controls.txt) evita repetirlo: después manda lo
// que el jugador elija.
bool ensure_launcher_controls(const GameEntry& g, const GameEntry* source);

// Instalación nueva: copia de `source` las secciones marcadas como "Igual en los 3 juegos"
// (gráficos, audio, comodidad, mouse) para que el juego nuevo parta igual que los otros.
void apply_shared_sections(const Collection& c, const GameEntry& g, const GameEntry& source);

std::vector<MemoryCard> read_memory_cards(const GameEntry& g);

// Builds existentes del juego (build-release, build-debugtools).
std::vector<std::filesystem::path> game_build_dirs(const GameEntry& g);
