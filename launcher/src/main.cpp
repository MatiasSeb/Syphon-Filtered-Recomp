// Syphon Filter Recomped — launcher.
//
// Dos pantallas en la misma ventana:
//   * Biblioteca: los juegos de collection.toml con el estado de su build y de sus discos.
//   * Juego: la configuración de ese juego por secciones (gráficos, pantalla, audio,
//     controles, mouse, partidas), con botón para volver. Cada cambio se guarda al momento
//     en los archivos que lee el juego (ver game_settings.h).
// "Jugar" arranca el ejecutable del juego (--no-launcher). Cada juego es un proceso aparte
// (docs/ARQUITECTURA.md, decisión 1): el launcher se oculta mientras se juega y vuelve al cerrar el
// juego, o se cierra si el usuario lo eligió.
#include "collection.h"
#include "game_settings.h"
#include "controls_map.h"
#include "crash_report.h"
#include "installer.h"
#include "memcard_io.h"
#include "i18n.h"
#include "savestates.h"
#include "update_check.h"
#include "toml_lite.h"
#include "theme.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_opengl.h>

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl3.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string>
#include <vector>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace fs = std::filesystem;
using theme::Palette;
using theme::palette_for;

namespace {

std::string date_text(long long t, const char* fmt) {
    const std::time_t tt = (std::time_t)t;
    std::tm tmv{};
#ifdef _WIN32
    localtime_s(&tmv, &tt);
#else
    localtime_r(&tt, &tmv);
#endif
    char buf[64];
    std::strftime(buf, sizeof buf, fmt, &tmv);
    return buf;
}

std::string last_played_text(long long t) {
    return t <= 0 ? T("Nunca jugado") : date_text(t, T("Último: %d-%m-%Y %H:%M"));
}

std::string play_time_text(long long secs) {
    if (secs < 60) return secs > 0 ? T("Jugado: menos de 1 min") : "";
    const long long h = secs / 3600, m = (secs % 3600) / 60;
    if (h == 0) return T("Jugado: ") + std::to_string(m) + T(" min");
    return T("Jugado: ") + std::to_string(h) + " h " + std::to_string(m) + T(" min");
}

#ifdef _WIN32
// Lanza el juego en su carpeta de build; devuelve el handle del proceso (o nullptr).
// Carpeta del volcado de texturas (Gráficos → Guardar texturas) de un juego.
fs::path texture_dump_dir(const GameEntry& g) { return g.build_dir / "texture-dump"; }
// Pack HD: el jugador deja aquí los PNG del pack; si la carpeta tiene algo, el juego lo usa.
fs::path texture_pack_dir(const GameEntry& g) { return g.build_dir / "texture-pack"; }

HANDLE launch_game(const GameEntry& g, bool texture_dump, std::string& error) {
    // Con PGXP se usa el exe compilado con los ganchos de PGXP, si la instalación lo trae.
    fs::path exe = g.exe;
    const fs::path pgxp_exe = g.exe.parent_path() / (g.exe.stem().wstring() + L"_pgxp.exe");
    std::error_code ec;
    if (load_game_settings(g).video.pgxp && fs::exists(pgxp_exe, ec)) exe = pgxp_exe;
    std::wstring cmd = L"\"" + exe.wstring() + L"\" --no-launcher";
    // El runtime lee PSXRECOMP_HD_TEXTURE_DUMP al arrancar; el hijo hereda el entorno.
    SetEnvironmentVariableW(L"PSXRECOMP_HD_TEXTURE_DUMP",
                            texture_dump ? texture_dump_dir(g).wstring().c_str() : nullptr);
    std::error_code pack_ec;
    const bool has_pack = fs::is_directory(texture_pack_dir(g), pack_ec) &&
                          !fs::is_empty(texture_pack_dir(g), pack_ec);
    SetEnvironmentVariableW(L"PSXRECOMP_HD_TEXTURE_ROOT",
                            has_pack ? texture_pack_dir(g).wstring().c_str() : nullptr);
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.wstring().c_str(), cmd.data(), nullptr, nullptr, FALSE,
                        0, nullptr, g.build_dir.wstring().c_str(), &si, &pi)) {
        error = T("No se pudo iniciar ") + path_to_utf8(exe.filename()) +
                T(" (error ") + std::to_string(GetLastError()) + ")";
        return nullptr;
    }
    CloseHandle(pi.hThread);
    return pi.hProcess;
}

void open_folder(const fs::path& dir) {
    std::error_code ec;
    fs::create_directories(dir, ec);
    ShellExecuteW(nullptr, L"open", dir.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

// Abre la plantilla "Reportar un problema" del repo en el navegador.
void open_bug_report() {
    ShellExecuteW(nullptr, L"open",
                  L"https://github.com/MatiasSeb/Syphon-Filtered-Recomp/issues/new?template=bug_report.yml",
                  nullptr, nullptr, SW_SHOWNORMAL);
}
#endif

// ---- Imágenes (PNG -> textura GL) ----------------------------------------------
struct Image {
    std::vector<unsigned char> rgba;
    int w = 0, h = 0;
};

bool load_png(const fs::path& file, Image& out) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return false;
    const std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)),
                                           std::istreambuf_iterator<char>());
    int n = 0;
    unsigned char* px = stbi_load_from_memory(bytes.data(), (int)bytes.size(), &out.w, &out.h, &n, 4);
    if (!px) return false;
    out.rgba.assign(px, px + (size_t)out.w * out.h * 4);
    stbi_image_free(px);
    return true;
}

struct Texture {
    GLuint id = 0;
    int w = 0, h = 0;
    explicit operator bool() const { return id != 0; }
    ImTextureID im() const { return (ImTextureID)(intptr_t)id; }
};

Texture make_texture(const Image& img) {
    Texture t;
    if (img.rgba.empty()) return t;
    glGenTextures(1, &t.id);
    glBindTexture(GL_TEXTURE_2D, t.id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, img.w, img.h, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 img.rgba.data());
    t.w = img.w;
    t.h = img.h;
    return t;
}

// Dibuja `t` llenando [p0,p1] sin deformar (recorta lo que sobra, como object-fit: cover).
void draw_cover(ImDrawList* dl, const Texture& t, ImVec2 p0, ImVec2 p1, ImU32 tint) {
    const float rw = p1.x - p0.x, rh = p1.y - p0.y;
    if (!t || rw <= 0 || rh <= 0) return;
    const float ra = rw / rh, ia = (float)t.w / (float)t.h;
    ImVec2 uv0(0, 0), uv1(1, 1);
    if (ia > ra) {
        const float u = ra / ia;
        uv0.x = (1 - u) / 2; uv1.x = uv0.x + u;
    } else {
        const float v = ia / ra;
        uv0.y = (1 - v) / 2; uv1.y = uv0.y + v;
    }
    dl->AddImage(t.im(), p0, p1, uv0, uv1, tint);
}

void status_line(bool ok, const char* text) {
    ImGui::TextColored(ok ? theme::kOk : theme::kWarn, "%s %s", ok ? "[OK]" : "[!]", text);
}

// ---- Filas de ajustes: etiqueta a la izquierda, control a la derecha, ayuda debajo ----
float g_ui = 1.0f;

void row_label(const char* label) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(theme::kLabelW * g_ui);
    ImGui::SetNextItemWidth(theme::kControlW * g_ui);
}

void row_help(const char* help) {
    if (!help || !*help) return;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + theme::kLabelW * g_ui);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + theme::kControlW * g_ui + 120 * g_ui);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", help);
    ImGui::PopStyleColor();
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
}

// Cada helper devuelve true cuando hay que guardar (al soltar un slider, al elegir en
// un combo o al marcar una casilla), nunca en cada frame de un arrastre.
bool set_combo(const char* label, const char* help, int* v, const char* const* items, int n) {
    row_label(label);
    ImGui::PushID(label);
    const bool r = ImGui::Combo("##c", v, items, n);
    ImGui::PopID();
    row_help(help);
    return r;
}

bool set_check(const char* label, const char* help, bool* v) {
    row_label(label);
    ImGui::PushID(label);
    const bool r = ImGui::Checkbox(*v ? T("Activado##k") : T("Desactivado##k"), v);
    ImGui::PopID();
    row_help(help);
    return r;
}

bool set_slider_int(const char* label, const char* help, int* v, int lo, int hi, const char* fmt) {
    row_label(label);
    ImGui::PushID(label);
    ImGui::SliderInt("##s", v, lo, hi, fmt, ImGuiSliderFlags_AlwaysClamp);
    const bool r = ImGui::IsItemDeactivatedAfterEdit();
    ImGui::PopID();
    row_help(help);
    return r;
}

bool set_slider_float(const char* label, const char* help, float* v, float lo, float hi,
                      const char* fmt) {
    row_label(label);
    ImGui::PushID(label);
    ImGui::SliderFloat("##s", v, lo, hi, fmt, ImGuiSliderFlags_AlwaysClamp);
    const bool r = ImGui::IsItemDeactivatedAfterEdit();
    ImGui::PopID();
    row_help(help);
    return r;
}

void section_heading(ImFont* font, const char* text, ImU32 accent) {
    ImGui::PushFont(font);
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(accent), "%s", text);
    ImGui::PopFont();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddLine(p, ImVec2(p.x + ImGui::GetContentRegionAvail().x, p.y),
                                        theme::kBorder, 1.0f);
    ImGui::Dummy(ImVec2(0, 8 * g_ui));
}

void group_heading(const char* text) {
    ImGui::Dummy(ImVec2(0, 4 * g_ui));
    ImGui::TextColored(theme::kTextMeta, "%s", text);
    ImGui::Spacing();
}

enum Section { kVideo, kDisplay, kAudio, kControls, kMouse, kComfort, kSaves, kSectionCount };
const char* const kSectionNames[kSectionCount] = {
    "Gráficos", "Pantalla", "Audio", "Controles", "Mouse", "Comodidad", "Partidas",
};

// Captura de una tecla / botón para reasignar un control.
struct Capture {
    int kind = 0;      // 0 ninguna, 1 teclado, 2 mando
    int button = -1;   // índice en kPadButtons
};

std::string pad_source_label(const std::string& s) {
    static const struct { const char *k, *v; } names[] = {
        {"a", "A"}, {"b", "B"}, {"x", "X"}, {"y", "Y"}, {"back", "Back/View"},
        {"start", "Start/Menu"}, {"leftshoulder", "LB"}, {"rightshoulder", "RB"},
        {"lefttrigger", "LT"}, {"righttrigger", "RT"}, {"leftstick", "L3 (stick izq.)"},
        {"rightstick", "R3 (stick der.)"}, {"dpup", "Cruceta arriba"},
        {"dpdown", "Cruceta abajo"}, {"dpleft", "Cruceta izquierda"},
        {"dpright", "Cruceta derecha"},
    };
    if (s.empty()) return T("Sin asignar");
    for (const auto& n : names)
        if (s == n.k) return T(n.v);
    return s;
}

}  // namespace

int main(int, char**) {
    const char* base = SDL_GetBasePath();
    const fs::path exe_dir = utf8_to_path(base ? base : ".");

    Collection collection;
    std::string load_error;
    const bool loaded = load_collection(exe_dir, collection, load_error);
    const fs::path state_file = exe_dir / "collection_state.ini";
    CrashInfo crash;               // último error de un juego, para la pantalla de error
    int crash_game = -1;           // juego del error en pantalla, -1 = ninguna
    if (loaded) {
        load_state(state_file, collection);
        set_lang(lang_from_setting(collection.lang));
        if (collection.check_updates) {
            const std::string ver = tl::read_first_line(collection.root / "VERSION");
            start_update_check("MatiasSeb/Syphon-Filtered-Recomp", tl::trim(ver));
        }
        for (auto& g : collection.games) refresh_game(collection, g);   // discos del jugador
        settle_sessions(collection);
        for (size_t i = 0; i < collection.games.size() && crash_game < 0; ++i) {
            GameEntry& g = collection.games[i];
            CrashInfo ci = read_crash(g, g.last_played, 0);
            if (ci.found && ci.when > g.crash_seen) {
                crash = ci;
                crash_game = (int)i;
                g.crash_seen = ci.when;
            }
        }
        save_state(state_file, collection);
    }

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    const float scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    const float ui = scale > 0 ? scale : 1.0f;
    g_ui = ui;
    SDL_Window* window = SDL_CreateWindow(
        collection.name.c_str(), (int)(1180 * ui), (int)(700 * ui),
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetWindowMinimumSize(window, (int)(960 * ui), (int)(600 * ui));
    SDL_GLContext gl = SDL_GL_CreateContext(window);
    SDL_GL_MakeCurrent(window, gl);
    SDL_GL_SetSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 0;
    style.ChildRounding = theme::kRadius;
    style.FrameRounding = 6;
    style.PopupRounding = 6;
    style.GrabRounding = 4;
    style.GrabMinSize = 14;
    style.FramePadding = ImVec2(14, 8);
    style.ItemSpacing = ImVec2(theme::kGap, theme::kGap);
    style.ScrollbarSize = 12;
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.04f, 0.05f, 0.05f, 1);
    style.Colors[ImGuiCol_PopupBg] = ImVec4(0.06f, 0.08f, 0.08f, 0.98f);
    style.Colors[ImGuiCol_Button] = ImVec4(0.14f, 0.18f, 0.17f, 1);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.22f, 0.34f, 0.28f, 1);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.28f, 0.48f, 0.36f, 1);
    style.Colors[ImGuiCol_FrameBg] = ImVec4(0.11f, 0.14f, 0.14f, 1);
    style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.16f, 0.22f, 0.20f, 1);
    style.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.20f, 0.30f, 0.26f, 1);
    style.Colors[ImGuiCol_CheckMark] = theme::kBrand;
    style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.35f, 0.75f, 0.45f, 1);
    style.Colors[ImGuiCol_SliderGrabActive] = theme::kBrand;
    style.Colors[ImGuiCol_Header] = ImVec4(0.16f, 0.24f, 0.20f, 1);
    style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.20f, 0.32f, 0.26f, 1);
    style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.24f, 0.40f, 0.30f, 1);
    style.Colors[ImGuiCol_NavHighlight] = theme::kBrand;
    style.ScaleAllSizes(ui);

    const fs::path fonts = exe_dir / "fonts";
    ImFont* font_body = nullptr;
    ImFont* font_title = nullptr;
    ImFont* font_card = nullptr;
    ImFont* font_side = nullptr;
    std::error_code ec;
    if (fs::exists(fonts / "LatoLatin-Regular.ttf", ec)) {
        const std::string reg = path_to_utf8(fonts / "LatoLatin-Regular.ttf");
        const std::string bold = path_to_utf8(fonts / "LatoLatin-Bold.ttf");
        font_body = io.Fonts->AddFontFromFileTTF(reg.c_str(), 17 * ui);
        font_card = io.Fonts->AddFontFromFileTTF(bold.c_str(), 26 * ui);
        font_title = io.Fonts->AddFontFromFileTTF(bold.c_str(), 38 * ui);
        font_side = io.Fonts->AddFontFromFileTTF(bold.c_str(), 19 * ui);
    }
    if (!font_body) font_body = io.Fonts->AddFontDefault();
    if (!font_card) font_card = font_body;
    if (!font_title) font_title = font_body;
    if (!font_side) font_side = font_body;

    ImGui_ImplSDL3_InitForOpenGL(window, gl);
    ImGui_ImplOpenGL3_Init("#version 330");

    // Emblema propio (res/, junto al exe) como ícono de ventana y logo del encabezado.
    Texture emblem;
    {
        Image img;
        if (load_png(exe_dir / "res" / "emblem.png", img)) {
            emblem = make_texture(img);
            if (SDL_Surface* s = SDL_CreateSurfaceFrom(img.w, img.h, SDL_PIXELFORMAT_RGBA32,
                                                       img.rgba.data(), img.w * 4)) {
                SDL_SetWindowIcon(window, s);
                SDL_DestroySurface(s);
            }
        }
    }
    // Arte de cada juego: capturas del disco del propio usuario (tools/capture_art.py),
    // en launcher/art/<id>.png. Sin arte se usa el degradado de color del juego.
    std::vector<Texture> art(collection.games.size());
    std::vector<float> fade(collection.games.size(), 0.0f);
    for (size_t i = 0; i < collection.games.size(); ++i) {
        Image img;
        const fs::path png = collection.root / "launcher" / "art" / (collection.games[i].id + ".png");
        if (load_png(png, img)) art[i] = make_texture(img);
    }

    int selected = 0;
    if (loaded) {
        long long best = 0;
        for (size_t i = 0; i < collection.games.size(); ++i)
            if (collection.games[i].last_played > best) {
                best = collection.games[i].last_played;
                selected = (int)i;
            }
    }

    // Estado de las pantallas.
    bool in_game_screen = false;   // false: biblioteca; true: configuración del juego
    Installer installer;           // instalación (generar + compilar) en segundo plano
    bool install_screen = false;   // mostrando el progreso de una instalación
    std::vector<int> install_queue;   // juegos por instalar en fila (al elegir la carpeta de discos)
    int install_total = 0;            // tamaño de la fila al empezar, para "juego 2 de 3"
    // Carpeta de discos elegida en el diálogo del sistema (llega por callback).
    static std::mutex folder_mutex;
    static std::string folder_pick;
    // Importar partidas (Configurar → Partidas): archivo elegido en el diálogo y lo leído.
    static std::mutex import_mutex;
    static std::string import_pick;
    // Exportar (Configurar → Partidas): tarjeta y partida pedidas, y la ruta del diálogo.
    static int export_card_idx = 0;        // 0 = Memory card 1
    static std::string export_save_file;   // vacío = la tarjeta entera
    static std::string export_pick;        // ruta elegida (con import_mutex)
    std::vector<CardSave> import_list;
    std::vector<char> import_sel;      // marcadas para importar
    std::string import_file;           // nombre del archivo leído, para el título
    std::string import_report;         // resultado de la última importación
    int import_card = 0;               // 0 = Memory card 1
    bool import_replace = false;
    int section = kVideo;
    GameSettings settings;         // del juego abierto en la pantalla de juego
    std::vector<MemoryCard> cards;
    std::vector<SaveState> states;          // guardados rápidos (F7) del juego abierto
    std::vector<Texture> state_tex;         // su miniatura, mismo índice
    auto reload_states = [&](const GameEntry& gg) {
        for (Texture& t : state_tex)
            if (t) glDeleteTextures(1, &t.id);
        state_tex.clear();
        states = list_save_states(gg.saves_dir);
        for (const SaveState& s : states) {
            Image img;
            Texture t;
            if (load_state_thumb(s.thumb, img.rgba, img.w, img.h)) t = make_texture(img);
            state_tex.push_back(t);
        }
    };
    Capture capture;
    std::string message;           // aviso de la biblioteca (último resultado)
    std::string toast;             // aviso breve ("Guardado")
    float toast_time = 0;
    bool running = true;
    int input_cooldown = 0;        // frames sin aceptar Enter/A tras volver de un juego

    auto notify = [&](const std::string& text) {
        toast = text;
        toast_time = 2.5f;
    };
    auto saved = [&](bool ok, const std::string& err) {
        notify(ok ? T("Guardado · se aplica la próxima vez que abras el juego") : err);
    };
    // Guarda una sección en el juego abierto y, si esa sección es "igual en los 3 juegos",
    // también en los otros juegos instalados (el mouse, solo en los que tienen mouse 1:1).
    auto save_shared = [&](int kind, auto fn, std::string& err) -> bool {
        GameEntry& cur = collection.games[selected];
        if (!fn(cur, err)) return false;
        if (!collection.share[kind]) return true;
        for (auto& o : collection.games) {
            if (&o == &cur || !o.installed()) continue;
            if (kind == kShareMouse && !load_game_settings(o).mouse.available) continue;
            std::string e;
            if (!fn(o, e)) { err = o.title + ": " + e; return false; }
        }
        return true;
    };
    auto open_game_screen = [&](int i, int sec) {
        selected = i;
        settings = load_game_settings(collection.games[i]);
        cards = read_memory_cards(collection.games[i]);
        reload_states(collection.games[i]);
        section = sec;
        capture = {};
        in_game_screen = true;
    };

    auto play = [&](GameEntry& g) {
#ifdef _WIN32
        std::string err;
        // Instalaciones anteriores a este arreglo: si el juego tiene el keybinds.ini de
        // fábrica, se le ponen los controles del launcher (o los del perfil compartido).
        ensure_launcher_controls(g, collection.share[kShareControls] ? shared_source(collection, g) : nullptr);
        save_players(g, load_game_settings(g).controls.players, err);
        save_comfort(g, load_game_settings(g).comfort, err);   // apaga la carga rápida en instalaciones viejas
        prepare_play(g);   // disco y memory cards del jugador en el settings.toml del juego
        HANDLE proc = launch_game(g, collection.texture_dump, err);
        if (!proc) { message = err; return; }
        g.last_played = (long long)std::time(nullptr);
        g.session_start = g.last_played;   // si el launcher se cierra, se cuenta al volver
        save_state(state_file, collection);
        if (collection.close_on_play) {   // el juego sigue solo; el launcher se cierra
            CloseHandle(proc);
            running = false;
            return;
        }
        SDL_HideWindow(window);
        // Esperar al juego sin congelar la ventana oculta.
        while (WaitForSingleObject(proc, 50) == WAIT_TIMEOUT) {
            SDL_Event ev;
            while (SDL_PollEvent(&ev)) {}
        }
        const long long started = g.session_start;
        g.play_seconds += std::max(0LL, (long long)std::time(nullptr) - g.session_start);
        g.session_start = 0;
        DWORD code = 0;
        GetExitCodeProcess(proc, &code);
        {
            CrashInfo ci = read_crash(g, started, (long long)code);
            if (ci.found) {
                crash = ci;
                crash_game = (int)(&g - collection.games.data());
                if (ci.when > 0) g.crash_seen = ci.when;
            }
        }
        save_state(state_file, collection);
        CloseHandle(proc);
        refresh_game(collection, g);
        if (in_game_screen) {
            cards = read_memory_cards(g);
            reload_states(g);
        }
        message = (code == 0)
            ? g.title + T(" se cerró.")
            : g.title + T(" terminó con código ") + std::to_string(code) +
              T(". Si fue un crash, el reporte queda en ") + path_to_utf8(g.build_dir) +
              " (psx_crash.txt / psx_last_run_report.json).";
        SDL_ShowWindow(window);
        SDL_RaiseWindow(window);
        // Las teclas soltadas mientras la ventana estaba oculta no llegaron a ImGui:
        // sin esto, el Enter que lanzó el juego seguiría "apretado" y lo relanzaría.
        ImGui::GetIO().ClearInputKeys();
        ImGui::GetIO().ClearEventsQueue();
        input_cooldown = 15;
#else
        (void)g;
        message = T("Lanzar juegos solo está implementado en Windows.");
#endif
    };

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_GAMEPAD_ADDED) SDL_OpenGamepad(ev.gdevice.which);
            // Reasignación: la siguiente tecla / botón va al control elegido, no a la UI.
            if (capture.kind == 1 && ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat) {
                if (ev.key.key != SDLK_ESCAPE) {
                    std::string name = ev.key.key == SDLK_BACKSPACE || ev.key.key == SDLK_DELETE
                                           ? "None"
                                           : SDL_GetKeyName(ev.key.key);
                    if (name.empty()) name = "None";
                    settings.controls.keyboard[capture.button] = name;
                    std::string err;
                    saved(save_shared(kShareControls, [&](const GameEntry& t_, std::string& e_) { return save_controls(t_, settings.controls, e_); }, err), err);
                }
                capture = {};
                input_cooldown = 6;
                continue;
            }
            if (capture.kind == 2 && (ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
                                      ev.type == SDL_EVENT_GAMEPAD_AXIS_MOTION ||
                                      (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_ESCAPE))) {
                std::string src;
                if (ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
                    if (const char* s = SDL_GetGamepadStringForButton((SDL_GamepadButton)ev.gbutton.button))
                        src = s;
                } else if (ev.type == SDL_EVENT_GAMEPAD_AXIS_MOTION) {
                    const auto axis = (SDL_GamepadAxis)ev.gaxis.axis;
                    if (ev.gaxis.value > -24000 && ev.gaxis.value < 24000) continue;
                    if (const char* s = SDL_GetGamepadStringForAxis(axis)) {
                        src = s;
                        if (axis != SDL_GAMEPAD_AXIS_LEFT_TRIGGER && axis != SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)
                            src += ev.gaxis.value > 0 ? "+" : "-";
                    }
                }
                if (!src.empty()) {
                    settings.controls.gamepad[capture.button] = src;
                    std::string err;
                    saved(save_shared(kShareControls, [&](const GameEntry& t_, std::string& e_) { return save_controls(t_, settings.controls, e_); }, err), err);
                }
                capture = {};
                input_cooldown = 6;
                continue;
            }
            ImGui_ImplSDL3_ProcessEvent(&ev);
            if (ev.type == SDL_EVENT_QUIT) running = false;
            if (ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
                ev.window.windowID == SDL_GetWindowID(window))
                running = false;
        }
        if (!running) break;
        if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) {
            SDL_Delay(30);
            continue;
        }

        if (input_cooldown > 0) --input_cooldown;
        {
            std::string pick;
            {
                std::lock_guard<std::mutex> lk(import_mutex);
                pick.swap(export_pick);
            }
            if (!pick.empty() && loaded && in_game_screen) {
                const GameEntry& gi = collection.games[selected];
                const fs::path card = gi.saves_dir / (export_card_idx == 0 ? "card1.mcd" : "card2.mcd");
                fs::path out = utf8_to_path(pick);
                std::string err;
                bool ok = false;
                if (export_save_file.empty()) {
                    if (!out.has_extension()) out += ".mcr";
                    ok = export_card(card, out, err);
                } else {
                    if (!out.has_extension()) out += ".mcs";
                    std::vector<CardSave> all;
                    if (read_save_source(card, all, err))
                        for (const CardSave& cs : all)
                            if (cs.file == export_save_file) ok = export_save(cs, out, err);
                    if (!ok && err.empty()) err = T("La partida ya no está en la memory card.");
                }
                notify(ok ? T("Exportada: ") + path_to_utf8(out.filename()) : err);
            }
        }
        {
            std::string pick;
            {
                std::lock_guard<std::mutex> lk(import_mutex);
                pick.swap(import_pick);
            }
            if (!pick.empty() && loaded && in_game_screen) {
                const GameEntry& gi = collection.games[selected];
                std::string err;
                import_report.clear();
                if (read_save_source(utf8_to_path(pick), import_list, err)) {
                    import_file = path_to_utf8(utf8_to_path(pick).filename());
                    // Se marcan solas las partidas de este juego (por el serial del nombre).
                    import_sel.assign(import_list.size(), 0);
                    for (size_t k = 0; k < import_list.size(); ++k)
                        for (const auto& ser : gi.serials)
                            if (import_list[k].serial == ser) import_sel[k] = 1;
                } else {
                    import_list.clear();
                    import_sel.clear();
                    notify(err);
                }
            }
        }
        {
            std::string pick;
            {
                std::lock_guard<std::mutex> lk(folder_mutex);
                pick.swap(folder_pick);
            }
            if (!pick.empty() && loaded) {
                const int n = assign_discs_from_folder(collection, utf8_to_path(pick));
                save_state(state_file, collection);
                notify(n > 0 ? T("Encontré ") + std::to_string(n) + T(" disco(s) de la colección")
                             : T("No encontré discos de Syphon Filter en esa carpeta"));
                // Instalar solo los juegos que quedaron con sus discos y aún no están instalados.
                if (!install_screen) {
                    install_queue.clear();
                    for (int i = 0; i < (int)collection.games.size(); ++i) {
                        refresh_game(collection, collection.games[i]);
                        const GameEntry& gi = collection.games[i];
                        if (gi.discs_ok() && !gi.installed()) install_queue.push_back(i);
                    }
                    install_total = (int)install_queue.size();
                    if (!install_queue.empty()) {
                        selected = install_queue.front();
                        install_queue.erase(install_queue.begin());
                        installer.start(collection, selected);
                        install_screen = true;
                        in_game_screen = false;
                    }
                }
            }
        }
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        const float dt = ImGui::GetIO().DeltaTime;
        if (toast_time > 0) toast_time -= dt;

        const ImGuiViewport* vp = ImGui::GetMainViewport();
        const ImVec2 vp0 = vp->WorkPos;
        const ImVec2 vp1(vp0.x + vp->WorkSize.x, vp0.y + vp->WorkSize.y);

        // Fondo: arte del juego elegido a pantalla completa, oscurecido, con fundido
        // cruzado al cambiar de juego. En la pantalla de juego, más oscuro.
        {
            ImDrawList* bg = ImGui::GetBackgroundDrawList();
            bg->AddRectFilled(vp0, vp1, theme::kBackground);
            for (size_t i = 0; i < fade.size(); ++i) {
                const float target = ((int)i == selected) ? 1.0f : 0.0f;
                fade[i] += (target - fade[i]) * std::min(1.0f, dt * 6.0f);
                if (fade[i] < 0.01f) continue;
                if (art[i]) {
                    draw_cover(bg, art[i], vp0, vp1, IM_COL32(255, 255, 255, (int)(255 * fade[i])));
                } else {
                    const Palette pal = palette_for(i);
                    const ImU32 a = theme::with_alpha(pal.band_top, fade[i]);
                    const ImU32 b = theme::with_alpha(pal.band_bottom, fade[i]);
                    bg->AddRectFilledMultiColor(vp0, vp1, a, a, b, b);
                }
            }
            const int top = in_game_screen ? 225 : 200;
            bg->AddRectFilledMultiColor(vp0, vp1, IM_COL32(4, 6, 6, top), IM_COL32(4, 6, 6, top),
                                        IM_COL32(2, 3, 3, 248), IM_COL32(2, 3, 3, 248));
            for (float y = vp0.y; y < vp1.y; y += 3 * ui)   // líneas de escaneo sutiles
                bg->AddLine(ImVec2(vp0.x, y), ImVec2(vp1.x, y), IM_COL32(0, 0, 0, 40));
        }

        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(28 * ui, 22 * ui));
        ImGui::Begin("##root", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                         ImGuiWindowFlags_NoSavedSettings |
                         ImGuiWindowFlags_NoBringToFrontOnFocus);
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();

        const float btn_h = theme::kButtonH * ui;
        const float pad = theme::kPad * ui;
        const bool accept_keys = input_cooldown == 0 && capture.kind == 0 &&
                                 !ImGui::GetIO().WantTextInput &&
                                 !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);

        // Encabezado: emblema + nombre. En la pantalla de juego, con botón para volver.
        {
            const float logo = 64 * ui;
            const ImVec2 c0 = ImGui::GetCursorScreenPos();
            if (emblem)
                ImGui::GetWindowDrawList()->AddImage(emblem.im(), c0, ImVec2(c0.x + logo, c0.y + logo));
            ImGui::SetCursorScreenPos(ImVec2(c0.x + (emblem ? logo + 16 * ui : 0), c0.y - 2 * ui));
            ImGui::BeginGroup();
            ImGui::PushFont(font_title);
            ImGui::TextColored(theme::kTextTitle, "SYPHON FILTER");
            ImGui::PopFont();
            ImGui::TextColored(theme::kBrand,
                               T("R E C O M P E D     ·     SF1 · SF2 · SF3 nativos para PC · mouse 1:1"));
            ImGui::EndGroup();
            if (!in_game_screen && loaded) {
                // Biblioteca: idioma y aviso de versión nueva, arriba a la derecha.
                static UpdateInfo update;
                static bool has_update = false;
                if (!has_update && poll_update(update)) has_update = true;
                const float cw = 230 * ui;
                const float rx = vp1.x - 28 * ui - cw;
                ImGui::SetCursorScreenPos(ImVec2(rx, c0.y));
                ImGui::SetNextItemWidth(cw);
                const char* langs[] = {T("Automático (Windows)"), "Español", "English"};
                int cur = collection.lang == "es" ? 1 : collection.lang == "en" ? 2 : 0;
                if (ImGui::Combo("##lang", &cur, langs, 3)) {
                    collection.lang = cur == 1 ? "es" : cur == 2 ? "en" : "auto";
                    set_lang(lang_from_setting(collection.lang));
                    save_state(state_file, collection);
                }
                ImGui::SetItemTooltip("%s", T("Idioma"));
                ImGui::SetCursorScreenPos(ImVec2(rx, c0.y + btn_h * 0.9f + 4 * ui));
                bool cu = collection.check_updates;
                if (ImGui::Checkbox(T("Avisar de versiones nuevas"), &cu)) {
                    collection.check_updates = cu;
                    save_state(state_file, collection);
                }
                if (has_update && collection.check_updates) {
                    const std::string msg = std::string(T("Hay una versión nueva: ")) + update.tag;
                    const float bw = 130 * ui;
                    const float tw = ImGui::CalcTextSize(msg.c_str()).x;
                    const float x0 = rx - 24 * ui - bw - theme::kGap * ui - tw - 40 * ui;
                    ImGui::SetCursorScreenPos(ImVec2(x0, c0.y + 6 * ui));
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextColored(theme::kBrand, "%s", msg.c_str());
                    ImGui::SameLine();
                    if (ImGui::Button(T("Descargar"), ImVec2(bw, 0))) {
#ifdef _WIN32
                        const std::wstring w(update.url.begin(), update.url.end());
                        ShellExecuteW(nullptr, L"open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#endif
                    }
                    ImGui::SameLine();
                    if (ImGui::SmallButton("x")) has_update = false;
                    ImGui::SetItemTooltip("%s", T("Cerrar"));
                }
            }
            if (in_game_screen && loaded) {
                const float bw = 200 * ui;
                ImGui::SetCursorScreenPos(ImVec2(vp1.x - 28 * ui - bw, c0.y + (logo - btn_h) / 2));
                if (ImGui::Button(T("<  Biblioteca"), ImVec2(bw, btn_h)) ||
                    (accept_keys && (ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
                                     ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)))) {
                    in_game_screen = false;
                    refresh_game(collection, collection.games[selected]);
                }
            }
            ImGui::SetCursorScreenPos(ImVec2(c0.x, c0.y + logo + 18 * ui));
        }

        if (!loaded) {
            ImGui::TextColored(theme::kWarn, "%s", load_error.c_str());
        } else if (crash_game >= 0) {
            // ================= ERROR DE UN JUEGO =================
            GameEntry& g = collection.games[crash_game];
            const Palette pal = palette_for((size_t)crash_game);
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(theme::kSurface));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(30 * ui, 26 * ui));
            ImGui::BeginChild("crash", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding);
            ImGui::PopStyleVar();
            section_heading(font_card, (g.title + T(" se cerró por un error")).c_str(), pal.accent);
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TextWrapped(T("Tus partidas de la memory card están a salvo. Puedes volver a jugar; si el "
                               "error se repite en el mismo lugar, copia el reporte y compártelo para "
                               "que se pueda corregir."));
            ImGui::PopStyleColor();
            ImGui::Spacing();
            auto row = [&](const char* label, const std::string& val) {
                if (val.empty()) return;
                ImGui::TextColored(theme::kTextMeta, "%s", label);
                ImGui::SameLine(170 * ui);
                ImGui::TextUnformatted(val.c_str());
            };
            if (crash.exit_code != 0) {
                char hex[32];
                std::snprintf(hex, sizeof hex, "0x%08llX", (unsigned long long)crash.exit_code & 0xFFFFFFFFull);
                row(T("Código de salida"), hex);
            }
            row(T("Motivo"), crash.reason);
            row(T("Origen"), crash.exit_origin);
            row(T("Cuadro"), crash.frame);
            row(T("Última función"), crash.last_func);
            row("Build", crash.build);
            ImGui::Spacing();
            ImGui::TextColored(theme::kTextMeta, T("Detalle del runtime (psx_crash.txt)"));
            ImGui::BeginChild("crash_text", ImVec2(0, -btn_h - 20 * ui), ImGuiChildFlags_Borders);
            if (crash.crash_text.empty())
                ImGui::TextDisabled(T("El juego no dejó detalle: terminó con un código de error."));
            else
                ImGui::TextWrapped("%s", crash.crash_text.c_str());
            ImGui::EndChild();
            if (ImGui::Button(T("Copiar reporte"), ImVec2(220 * ui, btn_h))) {
                SDL_SetClipboardText(crash.summary().c_str());
                notify(T("Reporte copiado: pégalo donde pidas ayuda"));
            }
            ImGui::SameLine();
#ifdef _WIN32
            if (ImGui::Button(T("Reportar en GitHub"), ImVec2(240 * ui, btn_h))) {
                SDL_SetClipboardText(crash.summary().c_str());
                notify(T("Reporte copiado: pégalo en el formulario que se abrió"));
                open_bug_report();
            }
            ImGui::SameLine();
            if (ImGui::Button(T("Abrir carpeta"), ImVec2(200 * ui, btn_h)))
                ShellExecuteW(nullptr, L"open", utf8_to_path(crash.folder).wstring().c_str(), nullptr,
                              nullptr, SW_SHOWNORMAL);
            ImGui::SameLine();
#endif
            if (ImGui::Button(T("Volver a la biblioteca"), ImVec2(260 * ui, btn_h)) ||
                (accept_keys && (ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
                                 ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)))) {
                crash_game = -1;
                message.clear();
            }
            ImGui::EndChild();
            ImGui::PopStyleColor();
        } else if (install_screen) {
            // ================= INSTALACIÓN =================
            Installer::State st = installer.snapshot();
            if (st.done && st.ok && !install_queue.empty()) {   // sigue con el próximo de la fila
                refresh_game(collection, collection.games[st.game >= 0 ? st.game : selected]);
                installer.clear();
                selected = install_queue.front();
                install_queue.erase(install_queue.begin());
                installer.start(collection, selected);
                st = installer.snapshot();
            }
            if (st.done && !st.ok) install_queue.clear();   // si uno falla, la fila se detiene
            GameEntry& g = collection.games[st.game >= 0 ? st.game : selected];
            const Palette pal = palette_for((size_t)(st.game >= 0 ? st.game : selected));
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(theme::kSurface));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(30 * ui, 26 * ui));
            ImGui::BeginChild("install", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding);
            ImGui::PopStyleVar();
            {
                std::string head = T("Instalando ") + g.title;
                if (install_total > 1)
                    head += "  (" + std::to_string(install_total - (int)install_queue.size()) + T(" de ") +
                            std::to_string(install_total) + ")";
                section_heading(font_card, head.c_str(), pal.accent);
            }
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TextWrapped(T("El juego se genera desde tu propio disco y se compila en tu PC (nada del "
                               "juego viene en la descarga). Se hace una sola vez."));
            ImGui::PopStyleColor();
            ImGui::Spacing();
            const char* const kSteps[] = {T("Herramientas de compilación"), T("Generar desde tu disco"),
                                                 T("Compilar el juego")};
            for (int k = 0; k < Installer::kStepCount; ++k) {
                const bool done_k = st.ok || k < st.step;
                const bool cur = !st.done && k == st.step;
                const bool failed = st.done && !st.ok && k == st.step;
                ImGui::TextColored(failed ? theme::kWarn : done_k ? theme::kOk : cur ? theme::kTextTitle
                                                                                   : theme::kTextMeta,
                                   "%s  %s", failed ? "[x]" : done_k ? "[OK]" : cur ? "[..]" : "[  ]", kSteps[k]);
            }
            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImGui::ColorConvertU32ToFloat4(pal.accent));
            char pct[16];
            std::snprintf(pct, sizeof pct, "%d %%", (int)(st.pct * 100));
            ImGui::ProgressBar(st.pct, ImVec2(-1, 28 * ui), pct);
            ImGui::PopStyleColor();
            ImGui::TextWrapped("%s", st.done && !st.ok ? st.error.c_str() : st.message.c_str());
            ImGui::Spacing();
            ImGui::BeginChild("log", ImVec2(0, -btn_h - 20 * ui), ImGuiChildFlags_Borders);
            for (const auto& l : st.log_tail) ImGui::TextDisabled("%s", l.c_str());
            ImGui::EndChild();
            if (!st.done) {
                if (ImGui::Button(T("Cancelar"), ImVec2(200 * ui, btn_h))) installer.cancel();
                ImGui::SameLine();
                ImGui::TextDisabled(T("Puedes dejarlo corriendo: tarda varios minutos."));
            } else {
                if (st.ok) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::ColorConvertU32ToFloat4(pal.band_top));
                    if (ImGui::Button(T("JUGAR"), ImVec2(240 * ui, btn_h))) {
                        refresh_game(collection, g);
                        install_screen = false;
                        installer.clear();
                        play(g);
                    }
                    ImGui::PopStyleColor();
                    ImGui::SameLine();
                }
#ifdef _WIN32
                if (!st.ok && ImGui::Button(T("Ver log"), ImVec2(160 * ui, btn_h)))
                    ShellExecuteW(nullptr, L"open", utf8_to_path(st.log_file).wstring().c_str(), nullptr,
                                  nullptr, SW_SHOWNORMAL);
                if (!st.ok) ImGui::SameLine();
                if (!st.ok && ImGui::Button(T("Reportar en GitHub"), ImVec2(240 * ui, btn_h)))
                    open_bug_report();
                if (!st.ok) ImGui::SameLine();
#endif
                if (ImGui::Button(T("Volver a la biblioteca"), ImVec2(260 * ui, btn_h))) {
                    refresh_game(collection, g);
                    install_screen = false;
                    installer.clear();
                }
            }
            ImGui::EndChild();
            ImGui::PopStyleColor();
        } else if (!in_game_screen) {
            // ================= BIBLIOTECA =================
            const int n = (int)collection.games.size();
            if (accept_keys && (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false) ||
                                ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft, false)))
                selected = (selected + n - 1) % n;
            if (accept_keys && (ImGui::IsKeyPressed(ImGuiKey_RightArrow, false) ||
                                ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight, false)))
                selected = (selected + 1) % n;

            const float spacing = 18 * ui;
            const float avail_w = ImGui::GetContentRegionAvail().x;
            const float card_w = (avail_w - spacing * (n - 1)) / n;
            const float card_h = ImGui::GetContentRegionAvail().y - 84 * ui;

            for (int i = 0; i < n; ++i) {
                GameEntry& g = collection.games[i];
                const Palette pal = palette_for((size_t)i);
                if (i > 0) ImGui::SameLine(0, spacing);
                ImGui::PushID(i);
                ImGui::BeginChild("card", ImVec2(card_w, card_h), ImGuiChildFlags_None,
                                  ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground);
                ImDrawList* dl = ImGui::GetWindowDrawList();
                const ImVec2 p0 = ImGui::GetWindowPos();
                const ImVec2 p1(p0.x + card_w, p0.y + card_h);
                const bool is_sel = (i == selected);
                const bool hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
                const float band = std::min(card_w * 9.0f / 16.0f, card_h * 0.48f);
                const ImVec2 band1(p1.x, p0.y + band);
                const float round = theme::kRadius * ui;

                // Resplandor del elegido.
                if (is_sel) {
                    ImDrawList* glow = ImGui::GetBackgroundDrawList();
                    for (int k = 1; k <= 4; ++k) {
                        const float o = k * 3.0f * ui;
                        glow->AddRect(ImVec2(p0.x - o, p0.y - o), ImVec2(p1.x + o, p1.y + o),
                                      theme::with_alpha(pal.accent, (60.0f / k) / 255.0f),
                                      round + o, 0, 3.0f * ui);
                    }
                }
                dl->AddRectFilled(p0, p1, theme::kSurface, round);
                // Arte (o degradado del juego si todavía no hay captura), con las esquinas
                // de arriba redondeadas como la tarjeta.
                if (art[i]) {
                    const int lum = is_sel ? 255 : hovered ? 215 : 150;
                    dl->PushClipRect(p0, band1, true);
                    draw_cover(dl, art[i], p0, band1, IM_COL32(lum, lum, lum, 255));
                    dl->PopClipRect();
                } else {
                    dl->AddRectFilledMultiColor(p0, band1, pal.band_top, pal.band_top,
                                                pal.band_bottom, pal.band_bottom);
                }
                // Fundido del arte hacia la tarjeta, para que el título se lea.
                dl->AddRectFilledMultiColor(ImVec2(p0.x, p0.y + band * 0.45f), band1,
                                            IM_COL32(10, 13, 13, 0), IM_COL32(10, 13, 13, 0),
                                            IM_COL32(10, 13, 13, 245), IM_COL32(10, 13, 13, 245));
                dl->AddLine(ImVec2(p0.x, band1.y), band1, theme::with_alpha(pal.accent, 0.56f),
                            2.0f * ui);
                dl->AddRect(p0, p1, is_sel ? pal.accent : hovered ? theme::kBorderHover : theme::kBorder,
                            round, 0, is_sel ? 2.5f * ui : 1.0f);
                if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                    selected = i;

                ImGui::SetCursorPos(ImVec2(pad, band - 62 * ui));
                ImGui::PushFont(font_card);
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(pal.accent));
                ImGui::TextUnformatted(g.title.c_str());
                ImGui::PopStyleColor();
                ImGui::PopFont();
                ImGui::SetCursorPosX(pad);
                std::string meta = std::to_string(g.year) + " · " + g.region;
                if (!g.revision.empty()) meta += " " + g.revision;
                if (g.discs.size() > 1) meta += " · " + std::to_string(g.discs.size()) + T(" discos");
                ImGui::TextColored(theme::kTextMeta, "%s", meta.c_str());

                ImGui::SetCursorPos(ImVec2(pad, band + 14 * ui));
                ImGui::BeginGroup();
                status_line(g.installed(), !g.installed() ? T("No instalado")
                                : g.build_dir.filename() == "build-release" ? T("Listo para jugar")
                                                                             : T("Listo (build de diagnóstico)"));
                for (size_t d = 0; d < g.discs.size(); ++d) {
                    const DiscStatus& ds = g.discs[d];
                    std::string label = (g.discs.size() > 1 ? T("Disco ") + std::to_string(d + 1) + ": " : T("Disco: "));
                    if (ds.ok())
                        label += ds.probe.serial;
                    else if (ds.probe.readable)
                        label += T("serial ") + ds.probe.serial + T(" (esperado ") + ds.expected_serial + ")";
                    else
                        label += ds.probe.error.empty() ? T("no verificado") : ds.probe.error;
                    status_line(ds.ok(), label.c_str());
                }
                {
                    std::string when = last_played_text(g.last_played);
                    const std::string played = play_time_text(g.play_seconds);
                    if (!played.empty()) when += " · " + played;
                    ImGui::TextDisabled("%s", when.c_str());
                }
                ImGui::EndGroup();

                const float bottom = card_h - pad - btn_h * 2 - theme::kGap * ui;
                ImGui::SetCursorPos(ImVec2(pad, bottom));
                const float bw = card_w - pad * 2;
                ImGui::BeginDisabled(!g.discs_ok());
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::ColorConvertU32ToFloat4(pal.band_top));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                                      ImGui::ColorConvertU32ToFloat4(theme::with_alpha(pal.accent, 0.55f)));
                if (ImGui::Button(g.installed() ? T("JUGAR") : T("INSTALAR"), ImVec2(bw, btn_h)) ||
                    (is_sel && accept_keys && g.discs_ok() &&   // el atajo respeta el botón deshabilitado
                     (ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
                      ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown, false)))) {
                    if (g.installed()) {
                        play(g);
                    } else {
                        selected = i;
                        install_queue.clear();
                        install_total = 1;
                        installer.start(collection, i);
                        install_screen = true;
                    }
                }
                ImGui::PopStyleColor(2);
                ImGui::EndDisabled();
                ImGui::SetCursorPosX(pad);
                ImGui::BeginDisabled(!g.installed());
                const float half = (bw - theme::kGap * ui) / 2;
                if (ImGui::Button(T("Configurar"), ImVec2(half, btn_h)) ||
                    (is_sel && accept_keys && g.installed() &&
                     ImGui::IsKeyPressed(ImGuiKey_GamepadFaceUp, false)))
                    open_game_screen(i, kVideo);
                ImGui::SameLine(0, theme::kGap * ui);
                if (ImGui::Button(T("Partidas"), ImVec2(half, btn_h))) open_game_screen(i, kSaves);
                ImGui::EndDisabled();
                ImGui::EndChild();
                ImGui::PopID();
            }

            // Pie: carpeta de discos, opción del launcher + ayuda / último aviso.
            ImGui::Dummy(ImVec2(0, 4 * ui));
            bool any_missing = false;
            for (const auto& g : collection.games) any_missing |= !g.discs_ok();
            if (any_missing) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.35f, 0.22f, 0.10f, 1));
            if (ImGui::Button(T("Carpeta de mis discos..."))) {
                const std::string def = collection.discs_dir;
                SDL_ShowOpenFolderDialog(
                    [](void*, const char* const* list, int) {
                        if (list && list[0]) {
                            std::lock_guard<std::mutex> lk(folder_mutex);
                            folder_pick = list[0];
                        }
                    },
                    nullptr, window, def.empty() ? nullptr : def.c_str(), false);
            }
            if (any_missing) ImGui::PopStyleColor();
            ImGui::SetItemTooltip(T("Elige la carpeta donde tienes tus .cue/.bin: el launcher reconoce "
                                  "cada disco por su serial."));
            ImGui::SameLine(0, 18 * ui);
            if (ImGui::Checkbox(T("Cerrar el launcher al abrir un juego"), &collection.close_on_play))
                save_state(state_file, collection);
            ImGui::SameLine(0, 24 * ui);
            if (!message.empty())
                ImGui::TextColored(theme::kTextMeta, "%s", message.c_str());
            else if (any_missing)
                ImGui::TextColored(theme::kWarn, T("Elige la carpeta donde tienes tus discos para empezar."));
            else
                ImGui::TextDisabled(T("Flechas o clic: elegir · Enter / A: jugar · Y: configurar"));
        } else {
            // ================= JUEGO: CONFIGURACIÓN =================
            GameEntry& g = collection.games[selected];
            const Palette pal = palette_for((size_t)selected);
            const float side_w = theme::kSidebarW * ui;
            const float body_h = ImGui::GetContentRegionAvail().y;

            // LB / RB cambian de sección.
            if (accept_keys && ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false))
                section = (section + kSectionCount - 1) % kSectionCount;
            if (accept_keys && ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false))
                section = (section + 1) % kSectionCount;

            // Barra lateral: juego + secciones + JUGAR.
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(theme::kSurfaceRaised));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, pad));
            ImGui::BeginChild("side", ImVec2(side_w, body_h), ImGuiChildFlags_AlwaysUseWindowPadding,
                              ImGuiWindowFlags_NoScrollbar);
            {
                ImDrawList* dl = ImGui::GetWindowDrawList();
                const ImVec2 s0 = ImGui::GetWindowPos();
                const float art_h = (side_w) * 9.0f / 16.0f;
                if (art[selected]) {
                    dl->PushClipRect(s0, ImVec2(s0.x + side_w, s0.y + art_h), true);
                    draw_cover(dl, art[selected], s0, ImVec2(s0.x + side_w, s0.y + art_h),
                               IM_COL32(255, 255, 255, 255));
                    dl->PopClipRect();
                    dl->AddRectFilledMultiColor(ImVec2(s0.x, s0.y + art_h * 0.3f),
                                                ImVec2(s0.x + side_w, s0.y + art_h),
                                                IM_COL32(16, 20, 20, 0), IM_COL32(16, 20, 20, 0),
                                                IM_COL32(16, 20, 20, 255), IM_COL32(16, 20, 20, 255));
                }
                ImGui::SetCursorPosY(art_h - 44 * ui);
                ImGui::PushFont(font_side);
                ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(pal.accent), "%s", g.title.c_str());
                ImGui::PopFont();
                ImGui::TextDisabled("%d · %s", g.year, g.region.c_str());
                ImGui::Dummy(ImVec2(0, 6 * ui));

                // Alto de cada sección: 40 px si cabe; en ventanas bajas se achica para no
                // pisar la ayuda y el botón JUGAR del fondo.
                const float hint_y = ImGui::GetWindowHeight() - pad - btn_h - 26 * ui;
                const float room = hint_y - ImGui::GetCursorPosY() - 6 * ui;
                const float item_h = std::max(26 * ui, std::min(40 * ui, room / (float)kSectionCount));
                for (int s = 0; s < kSectionCount; ++s) {
                    const bool cur = (s == section);
                    const ImVec2 r0 = ImGui::GetCursorScreenPos();
                    ImGui::PushID(s);
                    ImGui::PushFont(font_side);
                    if (cur) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(pal.accent));
                    ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.0f, 0.5f));
                    if (ImGui::Selectable((std::string("     ") + T(kSectionNames[s])).c_str(), cur,
                                          0, ImVec2(0, item_h))) {
                        section = s;
                        capture = {};
                    }
                    ImGui::PopStyleVar();
                    if (cur) ImGui::PopStyleColor();
                    ImGui::PopFont();
                    ImGui::PopID();
                    if (cur)
                        ImGui::GetWindowDrawList()->AddRectFilled(
                            ImVec2(r0.x, r0.y + 8 * ui), ImVec2(r0.x + 4 * ui, r0.y + item_h - 8 * ui),
                            pal.accent, 2 * ui);
                }

                if (ImGui::GetCursorPosY() <= hint_y) {   // si aun así no cabe, la ayuda se omite
                    ImGui::SetCursorPosY(hint_y);
                    ImGui::TextDisabled(T("LB / RB: cambiar sección"));
                }
                ImGui::BeginDisabled(!g.installed() || !g.discs_ok());
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::ColorConvertU32ToFloat4(pal.band_top));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                                      ImGui::ColorConvertU32ToFloat4(theme::with_alpha(pal.accent, 0.55f)));
                if (ImGui::Button(T("JUGAR"), ImVec2(-1, btn_h))) play(g);
                ImGui::PopStyleColor(2);
                ImGui::EndDisabled();
            }
            ImGui::EndChild();
            ImGui::PopStyleVar();
            ImGui::PopStyleColor();

            ImGui::SameLine(0, 18 * ui);

            // Contenido de la sección.
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(theme::kSurface));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(26 * ui, 22 * ui));
            ImGui::BeginChild("content", ImVec2(0, body_h), ImGuiChildFlags_AlwaysUseWindowPadding);
            ImGui::PopStyleVar();
            ImGui::PushID(section);
            std::string err;
            switch (section) {
            case kVideo: {
                VideoSettings& v = settings.video;
                section_heading(font_card, T("Gráficos"), pal.accent);
                {
                    bool sh = collection.share[kShareVideo];
                    if (set_check(T("Igual en los 3 juegos"), T("Si está activado, lo que cambies aquí se guarda en los tres juegos."
                                   " Desactívalo para que este juego tenga lo suyo."), &sh)) {
                        collection.share[kShareVideo] = sh;
                        save_state(state_file, collection);
                        if (sh) {   // al activarla, los otros juegos quedan como este
                            std::string err;
                            saved(save_shared(kShareVideo, [&](const GameEntry& t_, std::string& e_) { return save_video(t_, settings.video, e_); }, err), err);
                        }
                    }
                }
                bool ch = false;
                // Presets: cambian todo lo de esta sección de una vez (no tocan pantalla ancha,
                // ventana ni pantalla completa, que están en Pantalla).
                auto fiel = [](VideoSettings& x) {
                    x.supersampling = 1; x.antialiasing = false; x.texture_bilinear = false;
                    x.fmv_filter = 0; x.geometry_correction = false; x.perspective_texturing = false;
                    x.crt_filter = 1; x.scanlines = true; x.scanline_strength = 0.5f;
                    x.crt_curvature = 0.4f; x.crt_mask = 0.3f;
                    x.frame_interpolation = false;
                };
                auto mejorado = [](VideoSettings& x) {
                    x.renderer = 1; x.supersampling = 4; x.antialiasing = true; x.texture_bilinear = true;
                    x.fmv_filter = 1; x.geometry_correction = true; x.perspective_texturing = true;
                    x.crt_filter = 0; x.scanlines = false; x.frame_interpolation = false;
                    x.crt_curvature = 0.0f; x.crt_mask = 0.0f;
                };
                auto same = [](const VideoSettings& a, const VideoSettings& b2) {
                    return a.supersampling == b2.supersampling && a.antialiasing == b2.antialiasing &&
                           a.texture_bilinear == b2.texture_bilinear && a.fmv_filter == b2.fmv_filter &&
                           a.geometry_correction == b2.geometry_correction &&
                           a.perspective_texturing == b2.perspective_texturing &&
                           a.crt_filter == b2.crt_filter && a.scanlines == b2.scanlines &&
                           a.frame_interpolation == b2.frame_interpolation;
                };
                VideoSettings pf = v, pm = v;
                fiel(pf);
                mejorado(pm);
                const int cur_preset = same(v, pm) ? 2 : same(v, pf) ? 1 : 0;
                group_heading(T("Estilo"));
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(T("Preset"));
                ImGui::SameLine(theme::kLabelW * ui);
                const float pw = (theme::kControlW * ui - theme::kGap * ui) / 2;
                auto preset_btn = [&](const char* label, int id) {
                    const bool on = cur_preset == id;
                    if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::ColorConvertU32ToFloat4(pal.band_top));
                    const bool hit = ImGui::Button(label, ImVec2(pw, 0));
                    if (on) ImGui::PopStyleColor();
                    return hit;
                };
                if (preset_btn(T("Fiel (como la PS1)"), 1)) { fiel(v); ch = true; }
                ImGui::SetItemTooltip(T("Resolución original, sin filtros y con efecto de TV de tubo."));
                ImGui::SameLine(0, theme::kGap * ui);
                if (preset_btn(T("Mejorado"), 2)) { mejorado(v); ch = true; }
                ImGui::SetItemTooltip(T("4x, bordes y texturas suaves, polígonos sin temblor."));
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + theme::kLabelW * ui);
                ImGui::TextDisabled("%s", cur_preset == 0 ? T("Personalizado: ajustaste opciones a mano.")
                                    : T("Puedes ajustar cada opción abajo."));
                group_heading(T("Imagen"));
                const char* const kSs[] = {T("1x (nativa, 240p)"), "2x (480p)", "3x (720p)", "4x (960p)"};
                int ss = std::clamp(v.supersampling, 1, 4) - 1;
                if (set_combo(T("Resolución interna"), T("Cuántas veces la resolución original de la PS1 se "
                              "dibuja el 3D. 4x es lo más nítido."), &ss, kSs, 4)) {
                    v.supersampling = ss + 1;
                    ch = true;
                }
                ch |= set_check(T("Suavizado de bordes"), T("Antialiasing de la imagen final."), &v.antialiasing);
                const char* const kTex[] = {T("Nítido (como en la consola)"), T("Suave (bilineal)")};
                int tex = v.texture_bilinear ? 1 : 0;
                if (set_combo(T("Filtro de texturas"), nullptr, &tex, kTex, 2)) {
                    v.texture_bilinear = tex == 1;
                    ch = true;
                }
                const char* const kFmv[] = {T("Nítido"), T("Suave (bilineal)"), T("Afilado"), T("Bicúbico")};
                ch |= set_combo(T("Filtro de videos (FMV)"), T("Cómo se escalan los videos del juego."),
                                &v.fmv_filter, kFmv, 4);
                group_heading(T("Precisión 3D"));
                ch |= set_check(T("Corrección de geometría"), T("Quita el temblor de los polígonos típico "
                                "de la PS1."), &v.geometry_correction);
                ch |= set_check(T("Texturas con perspectiva"), T("Las texturas dejan de deformarse al "
                                "acercarse a la cámara."), &v.perspective_texturing);
                ch |= set_check(T("PGXP (experimental)"), T("Más precisión en los polígonos y texturas 3D. "
                                "Se nota con supersampling 2x o más. Si ves algo raro, apágalo."), &v.pgxp);
                group_heading(T("Avanzado"));
                const char* const kRen[] = {"Software", "OpenGL", "Vulkan"};
                ch |= set_combo(T("Renderizador"), T("OpenGL es el probado con los tres juegos."),
                                &v.renderer, kRen, 3);
                ch |= set_check(T("Interpolación de cuadros"), T("No recomendado: más fluidez creando "
                                "cuadros intermedios. Puede causar artefactos y lag."), &v.frame_interpolation);
                if (set_check(T("Guardar texturas (packs HD)"), T("Para crear packs de texturas en alta "
                              "resolución: cada textura que dibuja el juego se guarda una vez como PNG. "
                              "Vale para los 3 juegos y baja un poco el rendimiento; déjalo apagado para jugar."),
                              &collection.texture_dump))
                    save_state(state_file, collection);
#ifdef _WIN32
                if (collection.texture_dump) {
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + theme::kLabelW * ui);
                    if (ImGui::Button(T("Abrir carpeta de texturas"))) {
                        std::error_code ec_;
                        fs::create_directories(texture_dump_dir(g), ec_);
                        open_folder(texture_dump_dir(g));
                    }
                }
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(T("Pack de texturas HD"));
                ImGui::SameLine(theme::kLabelW * ui);
                if (ImGui::Button(T("Abrir carpeta del pack"))) open_folder(texture_pack_dir(g));
                ImGui::SetItemTooltip(T("Copia aquí los PNG de un pack de texturas para este juego. "
                                        "Si la carpeta tiene archivos, el juego los usa al jugar (solo OpenGL)."));
#endif
                if (ch) saved(save_shared(kShareVideo, [&](const GameEntry& t_, std::string& e_) { return save_video(t_, v, e_); }, err), err);
                break;
            }
            case kDisplay: {
                VideoSettings& v = settings.video;
                WidescreenSettings& w = settings.widescreen;
                section_heading(font_card, T("Pantalla"), pal.accent);
                {
                    bool sh = collection.share[kShareVideo];
                    if (set_check(T("Igual en los 3 juegos"), T("Ventana y filtros iguales en los tres (va junto con Gráficos)."
                                   " La pantalla ancha es aparte para cada juego."), &sh)) {
                        collection.share[kShareVideo] = sh;
                        save_state(state_file, collection);
                        if (sh) {   // al activarla, los otros juegos quedan como este
                            std::string err;
                            saved(save_shared(kShareVideo, [&](const GameEntry& t_, std::string& e_) { return save_video(t_, settings.video, e_); }, err), err);
                        }
                    }
                }
                group_heading(T("Ventana"));
                const char* const kFs[] = {T("Ventana"), T("Pantalla completa"), T("Pantalla completa exclusiva")};
                bool chv = set_combo(T("Modo"), T("Alt+Enter también alterna dentro del juego."),
                                     &v.fullscreen, kFs, 3);
                chv |= set_slider_int(T("Ancho de la ventana"), T("Solo en modo ventana. El alto sigue "
                                      "la proporción de la imagen."), &v.window_width, 640, 3840, "%d px");
                group_heading(T("Pantalla ancha"));
                if (!w.available) {
                    row_label(T("Pantalla ancha"));
                    ImGui::TextDisabled(T("Este juego no trae el mod de pantalla ancha."));
                } else {
                    bool chw = set_check(T("Pantalla ancha"), T("Muestra más escenario a los lados en vez "
                                         "de estirar la imagen."), &w.enabled);
                    const char* const kAr[] = {"16:9", "21:9 (ultrawide)"};
                    int ar = w.ultrawide ? 1 : 0;
                    ImGui::BeginDisabled(!w.enabled);
                    if (set_combo(T("Proporción"), nullptr, &ar, kAr, 2)) {
                        w.ultrawide = ar == 1;
                        chw = true;
                    }
                    ImGui::EndDisabled();
                    if (chw) saved(save_widescreen(g, w, err), err);
                }
                group_heading(T("Estilo de TV"));
                const char* const kCrt[] = {T("Ninguno (imagen limpia)"), "CRT", T("Compuesto"), "Trinitron"};
                chv |= set_combo(T("Filtro de pantalla"), T("Simula un televisor de la época."),
                                 &v.crt_filter, kCrt, 4);
                chv |= set_check(T("Líneas de escaneo"), nullptr, &v.scanlines);
                ImGui::BeginDisabled(!v.scanlines);
                chv |= set_slider_float(T("Intensidad de las líneas"), nullptr, &v.scanline_strength,
                                        0.0f, 1.0f, "%.2f");
                ImGui::EndDisabled();
                chv |= set_slider_float(T("Curvatura de pantalla"), T("Curva la imagen como un televisor de "
                                        "tubo. 0 = plana."), &v.crt_curvature, 0.0f, 1.0f, "%.2f");
                chv |= set_slider_float(T("Máscara de fósforo"), T("Franjas de color rojo, verde y azul "
                                        "como en la pantalla de un tubo. 0 = apagada. Se ve mejor en "
                                        "pantalla completa."), &v.crt_mask, 0.0f, 1.0f, "%.2f");
                if (chv) saved(save_shared(kShareVideo, [&](const GameEntry& t_, std::string& e_) { return save_video(t_, v, e_); }, err), err);
                break;
            }
            case kAudio: {
                AudioSettings& a = settings.audio;
                section_heading(font_card, T("Audio"), pal.accent);
                {
                    bool sh = collection.share[kShareAudio];
                    if (set_check(T("Igual en los 3 juegos"), T("Si está activado, lo que cambies aquí se guarda en los tres juegos."
                                   " Desactívalo para que este juego tenga lo suyo."), &sh)) {
                        collection.share[kShareAudio] = sh;
                        save_state(state_file, collection);
                        if (sh) {   // al activarla, los otros juegos quedan como este
                            std::string err;
                            saved(save_shared(kShareAudio, [&](const GameEntry& t_, std::string& e_) { return save_audio(t_, settings.audio, e_); }, err), err);
                        }
                    }
                }
                bool ch = set_slider_int(T("Volumen"), nullptr, &a.volume, 0, 100, "%d %%");
                ch |= set_check(T("Audio de alta calidad"), T("Interpolación más fina del chip de sonido "
                                "(SPU). Usa un poco más de CPU."), &a.spu_hq);
                if (ch) saved(save_shared(kShareAudio, [&](const GameEntry& t_, std::string& e_) { return save_audio(t_, a, e_); }, err), err);
                break;
            }
            case kControls: {
                ControlSettings& c = settings.controls;
                static int table_hover = -1;   // fila de la tabla bajo el puntero (frame anterior)
                section_heading(font_card, T("Controles"), pal.accent);
                {
                    bool sh = collection.share[kShareControls];
                    if (set_check(T("Igual en los 3 juegos"), T("Si está activado, lo que cambies aquí se guarda en los tres juegos."
                                   " Desactívalo para que este juego tenga lo suyo."), &sh)) {
                        collection.share[kShareControls] = sh;
                        save_state(state_file, collection);
                        if (sh) {   // al activarla, los otros juegos quedan como este
                            std::string err;
                            saved(save_shared(kShareControls, [&](const GameEntry& t_, std::string& e_) { return save_controls(t_, settings.controls, e_); }, err), err);
                        }
                    }
                }
                {
                    static const char* kPlayers[3];
                    kPlayers[0] = T("Un jugador");
                    kPlayers[1] = T("Versus: teclado y mouse contra mando");
                    kPlayers[2] = T("Versus: dos mandos");
                    if (set_combo(T("Jugadores"), T("Versus local de 2 jugadores (SF2 y SF3). El mando del "
                                  "jugador 2 usa los botones de la columna Mando. El teclado y el mouse "
                                  "siempre son del jugador 1."), &c.players, kPlayers, 3)) {
                        std::string err;
                        saved(save_shared(kShareControls, [&](const GameEntry& t_, std::string& e_) { return save_controls(t_, c, e_); }, err), err);
                    }
                }
                ImGui::Spacing();
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                ImGui::TextWrapped(T("Así se juega con teclado y mouse. Clic en una tecla del esquema (o en "
                                   "la tabla) y aprieta la tecla nueva. Esc cancela; Retroceso la deja libre."));
                ImGui::PopStyleColor();
                ImGui::Spacing();
                const ControlsMapResult map = draw_controls_map(
                    c, settings.mouse, pal, ui, font_side, table_hover, capture.kind == 1 ? capture.button : -1);
                if (map.clicked >= 0 && capture.kind == 0) capture = {1, map.clicked};
                ImGui::Spacing();
                ImGui::TextDisabled(T("Los botones del mouse se asignan en la sección Mouse; la rueda cambia de arma."));
                ImGui::Spacing();

                int hover_now = -1;
                const float col = 200 * ui;
                if (ImGui::BeginTable("binds", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_PadOuterX)) {
                    ImGui::TableSetupColumn(T("Acción en el juego"), ImGuiTableColumnFlags_WidthStretch);
                    ImGui::TableSetupColumn("PS1", ImGuiTableColumnFlags_WidthFixed, 90 * ui);
                    ImGui::TableSetupColumn(T("Teclado"), ImGuiTableColumnFlags_WidthFixed, col);
                    ImGui::TableSetupColumn(T("Mando"), ImGuiTableColumnFlags_WidthFixed, col);
                    ImGui::TableHeadersRow();
                    for (int b = 0; b < kPadButtonCount; ++b) {
                        ImGui::PushID(b);
                        ImGui::TableNextRow();
                        if (b == map.hovered)
                            ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, theme::with_alpha(pal.accent, 0.18f));
                        ImGui::TableNextColumn();
                        ImGui::AlignTextToFramePadding();
                        const bool unused = kPadButtons[b].short_action[0] == 0;
                        if (unused) ImGui::TextDisabled("%s", T(kPadButtons[b].action));
                        else ImGui::TextUnformatted(T(kPadButtons[b].action));
                        ImGui::TableNextColumn();
                        ImGui::AlignTextToFramePadding();
                        ImGui::TextDisabled("%s", T(kPadButtons[b].label));
                        for (int kind = 1; kind <= 2; ++kind) {
                            ImGui::TableNextColumn();
                            const std::string& val = kind == 1 ? c.keyboard[b] : c.gamepad[b];
                            const bool waiting = capture.kind == kind && capture.button == b;
                            int dup = 0;   // otra acción con la misma tecla
                            if (kind == 1 && val != "None")
                                for (int o = 0; o < kPadButtonCount; ++o)
                                    if (o != b && c.keyboard[o] == val) dup = 1;
                            std::string text = waiting ? (kind == 1 ? T("Aprieta una tecla...") : T("Aprieta un botón..."))
                                             : kind == 1 ? (val == "None" ? T("Sin asignar") : val)
                                                         : pad_source_label(val);
                            if (waiting) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::ColorConvertU32ToFloat4(pal.band_top));
                            if (dup) ImGui::PushStyleColor(ImGuiCol_Text, theme::kWarn);
                            ImGui::PushID(kind);
                            if (ImGui::Button(text.c_str(), ImVec2(col - 8 * ui, 0)) && capture.kind == 0)
                                capture = {kind, b};
                            if (ImGui::IsItemHovered()) hover_now = b;
                            ImGui::PopID();
                            if (dup) {
                                ImGui::PopStyleColor();
                                ImGui::SetItemTooltip(T("Esta tecla también está asignada a otra acción."));
                            }
                            if (waiting) ImGui::PopStyleColor();
                        }
                        ImGui::PopID();
                    }
                    ImGui::EndTable();
                }
                table_hover = hover_now;
                ImGui::Spacing();
                if (ImGui::Button(T("Restaurar controles por defecto"))) {
                    for (int b = 0; b < kPadButtonCount; ++b) {
                        c.keyboard[b] = kPadButtons[b].def_key;
                        c.gamepad[b] = kPadButtons[b].def_pad;
                    }
                    std::string err;
                    saved(save_shared(kShareControls, [&](const GameEntry& t_, std::string& e_) { return save_controls(t_, c, e_); }, err), err);
                }
                ImGui::SetItemTooltip(T("Teclado y mando vuelven a la configuración recomendada."));
                break;
            }
            case kComfort: {
                ComfortSettings& cf = settings.comfort;
                section_heading(font_card, T("Comodidad"), pal.accent);
                {
                    bool sh = collection.share[kShareComfort];
                    if (set_check(T("Igual en los 3 juegos"), T("Si está activado, lo que cambies aquí se guarda en los tres juegos."
                                   " Desactívalo para que este juego tenga lo suyo."), &sh)) {
                        collection.share[kShareComfort] = sh;
                        save_state(state_file, collection);
                        if (sh) {   // al activarla, los otros juegos quedan como este
                            std::string err;
                            saved(save_shared(kShareComfort, [&](const GameEntry& t_, std::string& e_) { return save_comfort(t_, settings.comfort, e_); }, err), err);
                        }
                    }
                }
                ImGui::TextColored(theme::kTextMeta, T("Rebobinar"));
                bool ch = set_check(T("Rebobinar"), T("Guarda los últimos segundos para volver atrás con F8 si "
                                "te matan. Usa algo más de memoria."), &cf.rewind);
                ImGui::Spacing();
                ImGui::TextColored(theme::kTextMeta, T("Videos"));
                ch |= set_check(T("Saltar videos"), T("Salta solos los videos (intros y escenas en video) "
                                "apenas empiezan. Apagado por defecto: actívalo si ya los viste."),
                                &cf.skip_fmv);
                if (ch) {
                    std::string err;
                    saved(save_shared(kShareComfort, [&](const GameEntry& t_, std::string& e_) { return save_comfort(t_, cf, e_); }, err), err);
                }
                ImGui::Spacing();
                ImGui::Spacing();
                ImGui::TextColored(theme::kTextMeta, T("Teclas dentro del juego"));
                if (ImGui::BeginTable("hotkeys", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_PadOuterX)) {
                    ImGui::TableSetupColumn("tecla", ImGuiTableColumnFlags_WidthFixed, 160 * ui);
                    ImGui::TableSetupColumn("accion", ImGuiTableColumnFlags_WidthStretch);
                    const char* const kHot[][2] = {
                        {"F7", T("Guardado rápido: guardar o cargar en cualquier momento")},
                        {"F8", T("Rebobinar (si está activado arriba)")},
                        {"F1", T("Menú del juego (opciones del runtime)")},
                        {"F9", T("Avance rápido: activar / desactivar")},
                        {"Alt+Enter", T("Pantalla completa")},
                        {"F6", T("Líneas de TV (scanlines)")},
                        {"F3", T("Medidor de rendimiento (FPS)")},
                        {T("+ / - (teclado numérico)"), T("Volumen")},
                    };
                    for (const auto& h : kHot) {
                        ImGui::TableNextRow();
                        ImGui::TableNextColumn();
                        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(pal.accent), "%s", h[0]);
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(h[1]);
                    }
                    ImGui::EndTable();
                }
                ImGui::TextDisabled(T("Las partidas de la memory card siguen funcionando igual; el guardado "
                                    "rápido es aparte."));
                break;
            }
            case kMouse: {
                MouseSettings& m = settings.mouse;
                section_heading(font_card, T("Mouse"), pal.accent);
                if (!m.available) {
                    ImGui::TextWrapped(T("Este juego no tiene mouse 1:1 configurado."));
                    break;
                }
                {
                    bool sh = collection.share[kShareMouse];
                    if (set_check(T("Igual en los 3 juegos"), T("Si está activado, lo que cambies aquí se guarda en los tres juegos."
                                   " Desactívalo para que este juego tenga lo suyo."), &sh)) {
                        collection.share[kShareMouse] = sh;
                        save_state(state_file, collection);
                        if (sh) {   // al activarla, los otros juegos quedan como este
                            std::string err;
                            saved(save_shared(kShareMouse, [&](const GameEntry& t_, std::string& e_) { return save_mouse(t_, settings.mouse, e_); }, err), err);
                        }
                    }
                }
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                ImGui::TextWrapped(T("El mouse mueve la cámara y la mira directamente (1:1, sin pasar por "
                                   "el stick). El botón asignado a L1 mantiene el modo apuntar."));
                ImGui::PopStyleColor();
                ImGui::Spacing();
                bool ch = set_slider_float(T("Girar caminando"), T("Sensibilidad del giro del personaje "
                                           "fuera del modo apuntar."), &m.turn, 0.10f, 3.0f, "%.2f");
                ch |= set_slider_float(T("Apuntar (horizontal)"), nullptr, &m.aim_yaw, 0.10f, 3.0f, "%.2f");
                ch |= set_slider_float(T("Apuntar (vertical)"), nullptr, &m.aim_pitch, 0.10f, 3.0f, "%.2f");
                ch |= set_check(T("Invertir eje Y"), T("Al apuntar, mover el mouse hacia arriba mira "
                                "hacia abajo."), &m.invert_y);
                group_heading(T("Botones del mouse"));
                {
                    const char* const kTargetLabels[kMouseTargetCount] = {
                        T("Nada"), T("Cuadrado (disparar)"), T("Equis"), T("Círculo"), T("Triángulo"),
                        T("L1 (apuntar)"), "R1", T("L2 (paso izq.)"), T("R2 (paso der.)"),
                        T("Select (inventario)"), T("Start (pausa)"),
                    };
                    const char* const kButtonLabels[kMouseButtonCount] = {
                        T("Clic izquierdo"), T("Clic derecho"), T("Clic central (rueda)"),
                        T("Botón lateral atrás"), T("Botón lateral adelante"),
                    };
                    for (int i = 0; i < kMouseButtonCount; ++i) {
                        int cur = 0;
                        for (int t = 0; t < kMouseTargetCount; ++t)
                            if (m.buttons[i] == kMouseTargetKeys[t]) cur = t;
                        if (set_combo(kButtonLabels[i], nullptr, &cur, kTargetLabels, kMouseTargetCount)) {
                            m.buttons[i] = kMouseTargetKeys[cur];
                            ch = true;
                        }
                    }
                    bool any_aim = false;
                    for (const std::string& b_ : m.buttons) any_aim |= b_ == "l1";
                    if (!any_aim)
                        ImGui::TextColored(theme::kWarn, T("Ningún botón tiene L1: el mouse no podrá apuntar."));
                    ImGui::TextDisabled(T("Los cambios de botones se aplican al abrir el juego."));
                }
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + theme::kLabelW * ui);
                if (ImGui::Button(T("Valores por defecto"))) {
                    const bool avail = m.available;
                    m = MouseSettings{};
                    m.available = avail;
                    ch = true;
                }
                ImGui::TextDisabled(T("Ctrl+clic en una barra para escribir el valor exacto."));
                if (ch) saved(save_shared(kShareMouse, [&](const GameEntry& t_, std::string& e_) { return save_mouse(t_, m, e_); }, err), err);
                break;
            }
            case kSaves: {
                section_heading(font_card, T("Partidas"), pal.accent);
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                ImGui::TextWrapped(T("Las memory cards de este juego. Se guardan en %s"),
                                   path_to_utf8(g.saves_dir).c_str());
                ImGui::PopStyleColor();
                ImGui::Spacing();
                for (size_t k = 0; k < cards.size(); ++k) {
                    const MemoryCard& mc = cards[k];
                    group_heading(("Memory card " + std::to_string(k + 1)).c_str());
                    if (!mc.exists) {
                        ImGui::TextDisabled(T("Vacía (se crea al guardar por primera vez)."));
                        continue;
                    }
                    ImGui::TextDisabled(T("%d de 15 bloques libres · modificada %s"), mc.free_blocks,
                                        date_text(mc.modified, "%d-%m-%Y %H:%M").c_str());
                    // Diálogo de guardar del sistema; la exportación se hace en el bucle al volver.
                    auto ask_export = [&](const std::string& file, const std::string& name) {
                        static const SDL_DialogFileFilter kCard[] = {
                            {T("Memory card (DuckStation, ePSXe, PCSX)"), "mcr;mcd"},
                            {T("Memory card de RetroArch"), "srm"},
                            {T("DexDrive"), "gme"},
                            {T("Connectix VGS"), "vgs"},
                        };
                        static const SDL_DialogFileFilter kSave[] = {{T("Partida suelta"), "mcs"}};
                        export_card_idx = (int)k;
                        export_save_file = file;
                        const std::string def = path_to_utf8(g.saves_dir / name);
                        SDL_ShowSaveFileDialog(
                            [](void*, const char* const* list, int filter) {
                                if (!list || !list[0]) return;
                                static const char* kExt[] = {".mcr", ".srm", ".gme", ".vgs"};
                                std::string p = list[0];
                                // Windows no siempre agrega la extensión del filtro elegido.
                                if (export_save_file.empty() && filter >= 0 && filter < 4 &&
                                    !utf8_to_path(p).has_extension())
                                    p += kExt[filter];
                                std::lock_guard<std::mutex> lk(import_mutex);
                                export_pick = p;
                            },
                            nullptr, window, file.empty() ? kCard : kSave, file.empty() ? 4 : 1, def.c_str());
                    };
                    ImGui::PushID((int)k);
                    if (ImGui::SmallButton(T("Exportar tarjeta...")))
                        ask_export("", g.id + "-card" + std::to_string(k + 1) + ".mcr");
                    ImGui::SetItemTooltip(T("Para usarla en otro emulador o en una consola: .mcr/.mcd "
                                          "(DuckStation, ePSXe, PCSX), .srm (RetroArch), .gme o .vgs."));
                    if (mc.saves.empty()) ImGui::TextDisabled(T("Sin partidas guardadas."));
                    for (size_t si = 0; si < mc.saves.size(); ++si) {
                        const SaveEntry& s = mc.saves[si];
                        ImGui::PushID((int)si);
                        ImGui::Bullet();
                        ImGui::TextUnformatted(s.title.c_str());
                        ImGui::SameLine();
                        ImGui::TextDisabled(T("(%d bloque%s)"), s.blocks, s.blocks == 1 ? "" : "s");
                        ImGui::SameLine();
                        if (ImGui::SmallButton(T("Exportar")))
                            ask_export(s.file, s.file + ".mcs");
                        ImGui::SetItemTooltip(T("Guarda solo esta partida como .mcs."));
                        ImGui::PopID();
                    }
                    ImGui::PopID();
                }
                ImGui::Dummy(ImVec2(0, 8 * ui));
#ifdef _WIN32
                if (ImGui::Button(T("Abrir carpeta de partidas"))) open_folder(g.saves_dir);
                ImGui::SameLine();
#endif
                if (ImGui::Button(T("Actualizar"))) cards = read_memory_cards(g);
                ImGui::SameLine();
                if (ImGui::Button(T("Importar partidas..."))) {
                    static const SDL_DialogFileFilter kFilters[] = {
                        {T("Memory cards y partidas de PS1"), "mcd;mcr;mc;srm;ps;ddf;gme;vgs;mem;mcs;psv;bin"},
                        {T("Todos los archivos"), "*"},
                    };
                    SDL_ShowOpenFileDialog(
                        [](void*, const char* const* list, int) {
                            if (list && list[0]) {
                                std::lock_guard<std::mutex> lk(import_mutex);
                                import_pick = list[0];
                            }
                        },
                        nullptr, window, kFilters, 2, nullptr, false);
                }
                ImGui::SetItemTooltip(T("Trae partidas de una memory card de otro emulador (DuckStation, ePSXe, "
                                      "RetroArch...) o de una consola: .mcd, .mcr, .gme, .mcs, .psv...\n"
                                      "Los save states de emuladores no sirven: solo partidas de memory card."));

                if (!import_list.empty()) {
                    ImGui::Dummy(ImVec2(0, 8 * ui));
                    group_heading((T("Importar desde ") + import_file).c_str());
                    for (size_t k = 0; k < import_list.size(); ++k) {
                        const CardSave& cs = import_list[k];
                        bool mine = false;
                        for (const auto& ser : g.serials) mine |= cs.serial == ser;
                        ImGui::PushID((int)k);
                        bool on = import_sel[k] != 0;
                        if (ImGui::Checkbox("##sel", &on)) import_sel[k] = on ? 1 : 0;
                        ImGui::SameLine();
                        ImGui::TextUnformatted(cs.title.c_str());
                        ImGui::SameLine();
                        ImGui::TextDisabled(T("(%d bloque%s · %s)"), cs.blocks, cs.blocks == 1 ? "" : "s",
                                            cs.file.c_str());
                        if (!mine) {
                            ImGui::SameLine();
                            ImGui::TextColored(theme::kWarn, cs.serial.empty() ? T("de otro juego?") : T("de otro juego"));
                        }
                        ImGui::PopID();
                    }
                    ImGui::Spacing();
                    ImGui::TextUnformatted(T("Copiar a:"));
                    ImGui::SameLine();
                    ImGui::RadioButton("Memory card 1", &import_card, 0);
                    ImGui::SameLine();
                    ImGui::RadioButton("Memory card 2", &import_card, 1);
                    ImGui::Checkbox(T("Reemplazar partidas con el mismo nombre"), &import_replace);
                    ImGui::SetItemTooltip(T("Si no, las que ya están en tu memory card se dejan como están."));
                    int n_sel = 0;
                    for (char c : import_sel) n_sel += c ? 1 : 0;
                    ImGui::BeginDisabled(n_sel == 0);
                    if (ImGui::Button(T("Importar marcadas"))) {
                        std::vector<const CardSave*> pick;
                        for (size_t k = 0; k < import_list.size(); ++k)
                            if (import_sel[k]) pick.push_back(&import_list[k]);
                        const fs::path card = g.saves_dir / (import_card == 0 ? "card1.mcd" : "card2.mcd");
                        std::string rep, err;
                        const bool ok = import_saves(card, pick, import_replace, rep, err);
                        import_report = ok ? rep : err;
                        notify(ok ? T("Partidas importadas") : T("No se importó ninguna partida"));
                        if (ok) {
                            import_list.clear();
                            import_sel.clear();
                        }
                        cards = read_memory_cards(g);
                    }
                    ImGui::EndDisabled();
                    ImGui::SameLine();
                    if (ImGui::Button(T("Cancelar"))) {
                        import_list.clear();
                        import_sel.clear();
                        import_report.clear();
                    }
                    ImGui::TextDisabled(T("Antes de cambiar tu memory card se guarda una copia en "
                                        "saves\\respaldos."));
                }
                if (!import_report.empty()) {
                    ImGui::Spacing();
                    ImGui::TextWrapped("%s", import_report.c_str());
                }

                ImGui::Spacing();
                group_heading(T("Guardados rápidos (F7)"));
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                ImGui::TextWrapped(T("Dentro del juego, F7 abre el menú de guardado rápido: %d ranuras "
                                   "con miniatura para guardar y cargar en cualquier momento. Aquí "
                                   "puedes verlas y borrar las que no uses. Son de esta versión del "
                                   "juego: no sirven en emuladores."), 12);
                ImGui::PopStyleColor();
                if (states.empty()) {
                    ImGui::TextDisabled(T("No hay guardados rápidos todavía."));
                } else {
                    const float tw = 160 * ui, th = 120 * ui;
                    const float avail = ImGui::GetContentRegionAvail().x;
                    const int per_row = std::max(1, (int)(avail / (tw + theme::kGap * ui)));
                    static int confirm_del = -1;   // primer clic arma, segundo borra
                    int del = -1;
                    for (size_t k = 0; k < states.size(); ++k) {
                        const SaveState& s = states[k];
                        if (k % per_row) ImGui::SameLine();
                        ImGui::BeginGroup();
                        ImGui::PushID((int)k);
                        if (k < state_tex.size() && state_tex[k])
                            ImGui::Image(state_tex[k].im(), ImVec2(tw, th));
                        else
                            ImGui::Dummy(ImVec2(tw, th));
                        std::string label = T("Ranura ") + std::to_string(s.slot + 1);
                        if (s.disc > 0) label += T(" · disco ") + std::to_string(s.disc);
                        ImGui::TextUnformatted(label.c_str());
                        ImGui::TextDisabled("%s", date_text(s.when, "%d-%m-%Y %H:%M").c_str());
                        if (confirm_del == (int)k) {
                            ImGui::PushStyleColor(ImGuiCol_Text, theme::kWarn);
                            if (ImGui::SmallButton(T("¿Seguro? Borrar"))) del = (int)k;
                            ImGui::PopStyleColor();
                        } else if (ImGui::SmallButton(T("Borrar"))) {
                            confirm_del = (int)k;
                        }
                        ImGui::PopID();
                        ImGui::EndGroup();
                    }
                    if (del >= 0) {
                        confirm_del = -1;
                        notify(delete_save_state(states[del]) ? T("Guardado rápido borrado")
                                                              : T("No se pudo borrar"));
                        reload_states(g);
                    }
                }
                break;
            }
            }
            ImGui::PopID();
            ImGui::EndChild();
            ImGui::PopStyleColor();
        }

        // Aviso breve abajo a la derecha.
        if (toast_time > 0 && !toast.empty()) {
            const float a = std::min(1.0f, toast_time * 2.0f);
            const ImVec2 ts = ImGui::CalcTextSize(toast.c_str());
            const ImVec2 b1(vp1.x - 40 * ui, vp1.y - 34 * ui);
            const ImVec2 b0(b1.x - ts.x - 32 * ui, b1.y - ts.y - 20 * ui);
            ImDrawList* fg = ImGui::GetForegroundDrawList();
            fg->AddRectFilled(b0, b1, IM_COL32(14, 30, 20, (int)(235 * a)), 6 * ui);
            fg->AddRect(b0, b1, theme::with_alpha(IM_COL32(90, 220, 120, 255), 0.6f * a), 6 * ui);
            fg->AddText(ImVec2(b0.x + 16 * ui, b0.y + 10 * ui), IM_COL32(220, 240, 225, (int)(255 * a)),
                        toast.c_str());
        }
        ImGui::End();

        ImGui::Render();
        int w = 0, h = 0;
        SDL_GetWindowSizeInPixels(window, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(0.04f, 0.05f, 0.05f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(window);
    }

    installer.cancel();
    if (loaded) save_state(state_file, collection);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_GL_DestroyContext(gl);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
