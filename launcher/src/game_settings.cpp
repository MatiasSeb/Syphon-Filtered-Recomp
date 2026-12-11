#include <algorithm>
#include "i18n.h"
#include "game_settings.h"
#include "memcard_io.h"

#include "toml_lite.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace fs = std::filesystem;

// Acciones de Syphon Filter (los tres juegos comparten el esquema de control).
// Nombres confirmados jugando por el usuario el 2026-12-10.
// Teclado por defecto: W/S caminan, A/D son pasos laterales (L2/R2), las flechas giran y
// el mouse apunta/dispara (clic izq = Cuadrado, clic der = L1; mouse_pad_adapter.c).
const PadButton kPadButtons[] = {
    {"up", "Arriba", "Avanzar", "Avanzar", "W", "dpup"},
    {"down", "Abajo", "Retroceder", "Atrás", "S", "dpdown"},
    {"left", "Izquierda", "Girar a la izquierda", "Girar", "Left", "dpleft"},
    {"right", "Derecha", "Girar a la derecha", "Girar", "Right", "dpright"},
    {"cross", "Cruz (X)", "Saltar / trepar", "Saltar", "Space", "a"},
    {"circle", "Círculo", "Agacharse", "Agachar", "C", "b"},
    {"square", "Cuadrado", "Disparar", "Disparar", "F", "x"},
    {"triangle", "Triángulo", "Acción (usar, abrir, recoger)", "Acción", "E", "y"},
    {"l1", "L1", "Apuntar a mano (mantener)", "Apuntar", "Q", "leftshoulder"},
    {"r1", "R1", "Fijar blanco", "Fijar", "Left Shift", "rightshoulder"},
    {"l2", "L2", "Paso lateral izquierda", "Lateral", "A", "lefttrigger"},
    {"r2", "R2", "Paso lateral derecha", "Lateral", "D", "righttrigger"},
    {"l3", "L3", "Sin uso en el juego", "", "None", "leftstick"},
    {"r3", "R3", "Sin uso en el juego", "", "None", "rightstick"},
    {"start", "Start", "Pausa / menú", "Pausa", "Return", "start"},
    {"select", "Select", "Cambiar arma", "Arma", "Tab", "back"},
};
const int kPadButtonCount = (int)(sizeof kPadButtons / sizeof kPadButtons[0]);

namespace {

const char* const kRenderers[] = {"software", "opengl", "vulkan"};
const char* const kFmvFilters[] = {"nearest", "bilinear", "sharp", "bicubic"};
const char* const kCrtFilters[] = {"raw", "crt", "composite", "trinitron"};

template <size_t N>
int index_of(const char* const (&names)[N], const std::string& v, int fallback) {
    for (size_t i = 0; i < N; ++i)
        if (v == names[i]) return (int)i;
    return fallback;
}

std::string b(bool v) { return v ? "true" : "false"; }
std::string f2(float v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.2f", v);
    return buf;
}

std::string widescreen_package(const GameEntry& g) {
    return g.id + ".presentation.widescreen";
}

// Escribe en el archivo `name` de cada build que exista.
template <typename Fn>
bool for_each_build_file(const GameEntry& g, const char* name, std::string& error, Fn&& fn) {
    const auto builds = game_build_dirs(g);
    if (builds.empty()) {
        error = g.title + T(" no está compilado todavía.");
        return false;
    }
    for (const auto& dir : builds) {
        const fs::path f = dir / name;
        if (!fn(f)) {
            error = T("No se pudo escribir ") + path_to_utf8(f);
            return false;
        }
    }
    return true;
}

// ---- mods/state.toml: el feature "widescreen" del paquete del juego -----------
struct WsLines {
    int enabled = -1;   // línea de `enabled =` del [[feature]] del paquete
    int aspect = -1;    // línea de `aspect =` en su [feature.values]
    int values = -1;    // línea del encabezado [feature.values]
    int block_end = -1; // primera línea después del bloque
};

WsLines find_widescreen(const std::vector<std::string>& lines, const std::string& pkg) {
    WsLines w;
    bool in_feature = false, ours = false;
    for (int i = 0; i < (int)lines.size(); ++i) {
        const std::string t = tl::trim(tl::strip_comment(lines[i]));
        if (t.rfind("[[", 0) == 0 || (t.size() > 1 && t[0] == '[' && t != "[feature.values]")) {
            if (ours) { w.block_end = i; return w; }
            in_feature = (t == "[[feature]]");
            continue;
        }
        if (t == "[feature.values]") {
            if (ours) w.values = i;
            continue;
        }
        if (!in_feature) continue;
        const auto eq = t.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = tl::trim(t.substr(0, eq));
        const std::string val = tl::toml_string(tl::trim(t.substr(eq + 1)));
        if (key == "package_id") ours = (val == pkg);
        else if (ours && key == "enabled") w.enabled = i;
        else if (ours && key == "aspect") w.aspect = i;
    }
    if (ours) w.block_end = (int)lines.size();
    return w;
}

// ---- mods/state.toml: una [[feature]] de un paquete (un feature por paquete) ----------
struct ModLines {
    int enabled = -1, values = -1, block_end = -1;
    std::vector<std::pair<std::string, int>> value_lines;   // clave -> línea
};

ModLines find_mod_feature(const std::vector<std::string>& lines, const std::string& pkg) {
    ModLines m;
    bool in_feature = false, ours = false, in_values = false;
    for (int i = 0; i < (int)lines.size(); ++i) {
        const std::string t = tl::trim(tl::strip_comment(lines[i]));
        if (t == "[feature.values]") {
            in_values = true;
            if (ours) m.values = i;
            continue;
        }
        if (!t.empty() && t[0] == '[') {
            if (ours) { m.block_end = i; return m; }
            in_feature = (t == "[[feature]]");
            in_values = false;
            continue;
        }
        if (!in_feature) continue;
        const auto eq = t.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = tl::trim(t.substr(0, eq));
        const std::string val = tl::toml_string(tl::trim(t.substr(eq + 1)));
        if (!in_values && key == "package_id") ours = (val == pkg);
        else if (ours && !in_values && key == "enabled") m.enabled = i;
        else if (ours && in_values) m.value_lines.emplace_back(key, i);
    }
    if (ours) m.block_end = (int)lines.size();
    return m;
}

bool read_mod_feature(const fs::path& file, const std::string& pkg, bool& enabled,
                      std::vector<std::pair<std::string, std::string>>& values) {
    std::vector<std::string> lines;
    if (!tl::read_lines(file, lines)) return false;
    const ModLines m = find_mod_feature(lines, pkg);
    if (m.enabled < 0) return false;
    auto value_of = [&](int i) {
        const std::string t = tl::trim(tl::strip_comment(lines[i]));
        return tl::toml_string(tl::trim(t.substr(t.find('=') + 1)));
    };
    enabled = value_of(m.enabled) == "true";
    for (const auto& kv : m.value_lines) values.emplace_back(kv.first, value_of(kv.second));
    return true;
}

bool write_mod_feature(const fs::path& file, const std::string& pkg, const std::string& feature,
                       bool enabled, const std::vector<std::pair<std::string, std::string>>& values) {
    std::vector<std::string> lines;
    if (!tl::read_lines(file, lines)) lines = {"format_version = 2"};
    ModLines m = find_mod_feature(lines, pkg);
    if (m.enabled < 0) {
        if (!lines.empty() && !tl::trim(lines.back()).empty()) lines.push_back("");
        std::vector<std::string> add = {"[[package]]", "id = " + tl::quote(pkg), "version = \"1.0.0\"", "",
                                        "[[feature]]", "package_id = " + tl::quote(pkg),
                                        "id = " + tl::quote(feature), "enabled = " + b(enabled)};
        if (!values.empty()) add.push_back("[feature.values]");
        for (const auto& kv : values) add.push_back(kv.first + " = " + kv.second);
        lines.insert(lines.end(), add.begin(), add.end());
        return tl::write_lines(file, lines);
    }
    lines[m.enabled] = "enabled = " + b(enabled);
    for (const auto& kv : values) {
        bool done = false;
        for (const auto& vl : m.value_lines)
            if (vl.first == kv.first) { lines[vl.second] = kv.first + " = " + kv.second; done = true; }
        if (done) continue;
        if (m.values < 0) {
            lines.insert(lines.begin() + m.block_end, "[feature.values]");
            m.values = m.block_end++;
        }
        lines.insert(lines.begin() + m.values + 1, kv.first + " = " + kv.second);
        ++m.block_end;
        m = find_mod_feature(lines, pkg);
    }
    return tl::write_lines(file, lines);
}

const char* const kFastLoadingPkg = "psx.enhancement.fast-loading";
const char* const kPgxpPkg = "psx.enhancement.pgxp";

bool write_widescreen_state(const fs::path& file, const std::string& pkg,
                            const WidescreenSettings& ws) {
    std::vector<std::string> lines;
    if (!tl::read_lines(file, lines)) lines = {"format_version = 2"};
    const std::string aspect = tl::quote(ws.ultrawide ? "21:9" : "16:9");
    WsLines w = find_widescreen(lines, pkg);
    if (w.enabled < 0) {
        if (!lines.empty() && !tl::trim(lines.back()).empty()) lines.push_back("");
        for (const std::string& l : std::vector<std::string>{
                 "[[package]]", "id = " + tl::quote(pkg), "version = \"1.0.0\"", "",
                 "[[feature]]", "package_id = " + tl::quote(pkg), "id = \"widescreen\"",
                 "enabled = " + b(ws.enabled), "[feature.values]", "aspect = " + aspect})
            lines.push_back(l);
        return tl::write_lines(file, lines);
    }
    lines[w.enabled] = "enabled = " + b(ws.enabled);
    if (w.aspect >= 0) {
        lines[w.aspect] = "aspect = " + aspect;
    } else if (w.values >= 0) {
        lines.insert(lines.begin() + w.values + 1, "aspect = " + aspect);
    } else {
        lines.insert(lines.begin() + w.block_end, "aspect = " + aspect);
        lines.insert(lines.begin() + w.block_end, "[feature.values]");
    }
    return tl::write_lines(file, lines);
}

// ---- memory cards (.mcd, 128 KiB: 16 bloques de 8 KiB, el 0 es el directorio) --------
// Título de la partida: Shift-JIS de ancho completo -> ASCII (lo que usan los juegos USA).
}  // namespace

std::string sjis_title(const unsigned char* p, size_t n) {
    std::string out;
    for (size_t i = 0; i + 1 < n; i += 2) {
        const unsigned c = (p[i] << 8) | p[i + 1];
        if (c == 0) break;
        if (c == 0x8140) out += ' ';
        else if (c >= 0x824F && c <= 0x8258) out += (char)('0' + c - 0x824F);
        else if (c >= 0x8260 && c <= 0x8279) out += (char)('A' + c - 0x8260);
        else if (c >= 0x8281 && c <= 0x829A) out += (char)('a' + c - 0x8281);
        else if (c == 0x8146) out += ':';
        else if (c == 0x815E) out += '/';
        else if (c == 0x817C || c == 0x815D) out += '-';
        else if (c == 0x8144) out += '.';
        else if (c == 0x8169) out += '(';
        else if (c == 0x816A) out += ')';
        else if (p[i] >= 0x20 && p[i] < 0x7F) { out += (char)p[i]; --i; }
    }
    return tl::trim(out);
}

namespace {

MemoryCard read_card(const fs::path& path) {
    MemoryCard card;
    card.path = path;
    std::error_code ec;
    card.exists = fs::exists(path, ec);
    if (!card.exists) return card;
    const auto ft = fs::last_write_time(path, ec);
    if (!ec) {
        // file_clock -> system_clock sin clock_cast (portable entre libstdc++/MSVC).
        const auto sys = std::chrono::system_clock::now() +
                         std::chrono::duration_cast<std::chrono::system_clock::duration>(
                             ft - fs::file_time_type::clock::now());
        card.modified = std::chrono::duration_cast<std::chrono::seconds>(
                            sys.time_since_epoch()).count();
    }
    std::ifstream in(path, std::ios::binary);
    std::vector<unsigned char> d((std::istreambuf_iterator<char>(in)),
                                 std::istreambuf_iterator<char>());
    if (d.size() < 0x20000) return card;
    int used = 0;
    for (int i = 1; i < 16; ++i) {
        const unsigned char* e = &d[i * 0x80];
        const unsigned state = e[0];
        if (state >= 0x51 && state <= 0x53) ++used;
        if (state != 0x51) continue;     // primer bloque de una partida
        SaveEntry s;
        const char* name = reinterpret_cast<const char*>(e + 0x0A);
        s.file.assign(name, strnlen(name, 20));
        const unsigned size = e[4] | (e[5] << 8) | (e[6] << 16);
        s.blocks = (int)((size + 0x1FFF) / 0x2000);
        s.title = sjis_title(&d[i * 0x2000 + 4], 64);
        if (s.title.empty()) s.title = s.file;
        card.saves.push_back(std::move(s));
    }
    card.free_blocks = 15 - used;
    return card;
}

}  // namespace

std::vector<fs::path> game_build_dirs(const GameEntry& g) {
    std::vector<fs::path> out;
    std::error_code ec;
    for (const char* b : {"build-release", "build-debugtools"}) {
        const fs::path dir = g.project / b;
        if (fs::exists(dir / "psxrecomp_exe_name-psx-runtime.txt", ec)) out.push_back(dir);
    }
    return out;
}

GameSettings load_game_settings(const GameEntry& g) {
    GameSettings s;
    const fs::path build = g.build_dir.empty() ? g.project / "build-release" : g.build_dir;

    const tl::Toml st = tl::read_toml(build / "settings.toml");
    VideoSettings& v = s.video;
    v.renderer = index_of(kRenderers, tl::get_str(st, "video", "renderer", "opengl"), 1);
    v.supersampling = tl::get_int(st, "video", "supersampling", v.supersampling);
    v.window_width = tl::get_int(st, "video", "window_width", v.window_width);
    v.fullscreen = tl::get_int(st, "video", "fullscreen", 0);
    if (tl::get(st, "video", "fullscreen") == "true") v.fullscreen = 1;
    v.antialiasing = tl::get_bool(st, "video", "antialiasing", v.antialiasing);
    v.texture_bilinear = tl::get_str(st, "video", "texture_filtering", "bilinear") == "bilinear";
    v.fmv_filter = index_of(kFmvFilters, tl::get_str(st, "video", "fmv_filter", "bilinear"), 1);
    v.geometry_correction = tl::get_bool(st, "video", "geometry_correction", v.geometry_correction);
    v.perspective_texturing =
        tl::get_bool(st, "video", "perspective_texturing", v.perspective_texturing);
    v.crt_filter = index_of(kCrtFilters, tl::get_str(st, "video", "crt_filter", "raw"), 0);
    v.scanlines = tl::get_bool(st, "video", "scanlines", v.scanlines);
    v.scanline_strength = tl::get_float(st, "video", "scanline_strength", v.scanline_strength);
    v.crt_curvature = tl::get_float(st, "video", "crt_curvature", v.crt_curvature);
    v.crt_mask = tl::get_float(st, "video", "crt_mask", v.crt_mask);
    {
        std::vector<std::pair<std::string, std::string>> vals;
        read_mod_feature(build / "mods" / "state.toml", kPgxpPkg, v.pgxp, vals);
    }
    v.frame_interpolation = tl::get_bool(st, "video", "frame_interpolation", false);
    s.audio.volume = tl::get_int(st, "audio", "volume", 100);
    s.audio.spu_hq = tl::get_bool(st, "audio", "spu_hq", false);

    // Pantalla ancha: el mod del juego (mods/preloaded) y su estado en el build.
    std::error_code ec;
    s.widescreen.available = fs::exists(
        g.project / "mods" / "preloaded" / "packages" / widescreen_package(g), ec);
    std::vector<std::string> lines;
    if (tl::read_lines(build / "mods" / "state.toml", lines)) {
        const WsLines w = find_widescreen(lines, widescreen_package(g));
        if (w.enabled >= 0) s.widescreen.enabled = lines[w.enabled].find("true") != std::string::npos;
        if (w.aspect >= 0) s.widescreen.ultrawide = lines[w.aspect].find("21:9") != std::string::npos;
    }

    const tl::Toml gt = tl::read_toml(g.project / "game.toml");
    const char* mc = "controller.mouse_camera";
    s.mouse.available = gt.count(mc) && tl::get_bool(gt, mc, "enabled", true);
    s.mouse.turn = tl::get_float(gt, mc, "chase_yaw_sensitivity", 0.75f);
    s.mouse.aim_yaw = tl::get_float(gt, mc, "aim_yaw_sensitivity", 1.0f);
    s.mouse.aim_pitch = tl::get_float(gt, mc, "aim_pitch_sensitivity", 1.0f);
    s.mouse.invert_y = tl::get_bool(gt, mc, "invert_y", false);
    for (int i = 0; i < kMouseButtonCount; ++i) {
        const std::string v = tl::get_str(gt, "controller.mouse_buttons", kMouseButtonKeys[i], "");
        for (int t = 0; t < kMouseTargetCount; ++t)
            if (v == kMouseTargetKeys[t]) s.mouse.buttons[i] = v;
    }

    s.comfort.rewind = tl::get_bool(st, "video", "rewind", false);
    s.comfort.skip_fmv = tl::get_bool(st, "video", "auto_skip_fmv", false);

    {
        const std::string p1 = tl::get_str(st, "controller", "p1_device", "keyboard");
        const std::string p2 = tl::get_str(st, "controller", "p2_device", "none");
        s.controls.players = p2 == "none" ? 0 : p1 == "keyboard" ? 1 : 2;
    }

    const tl::Toml kb = tl::read_toml(build / "keybinds.ini");
    const tl::Toml pad = tl::read_toml(build / "input.ini");
    for (int i = 0; i < kPadButtonCount; ++i) {
        // Sin keybinds.ini (juego recién instalado, todavía sin abrir) se muestran los
        // valores por defecto, no "sin asignar": guardar no debe dejar el juego sin Start.
        s.controls.keyboard.push_back(
            tl::get_str(kb, "player1", kPadButtons[i].key, kPadButtons[i].def_key));
        s.controls.gamepad.push_back(
            tl::get_str(pad, "mapping", kPadButtons[i].key, kPadButtons[i].def_pad));
    }
    return s;
}

bool save_video(const GameEntry& g, const VideoSettings& v, std::string& error) {
    const std::vector<std::pair<std::string, std::string>> kv = {
        {"renderer", tl::quote(kRenderers[v.renderer])},
        {"supersampling", std::to_string(v.supersampling)},
        {"window_width", std::to_string(v.window_width)},
        {"fullscreen", std::to_string(v.fullscreen)},
        {"antialiasing", b(v.antialiasing)},
        {"texture_filtering", tl::quote(v.texture_bilinear ? "bilinear" : "nearest")},
        {"fmv_filter", tl::quote(kFmvFilters[v.fmv_filter])},
        {"geometry_correction", b(v.geometry_correction)},
        {"perspective_texturing", b(v.perspective_texturing)},
        {"crt_filter", tl::quote(kCrtFilters[v.crt_filter])},
        {"scanlines", b(v.scanlines)},
        {"scanline_strength", f2(v.scanline_strength)},
        {"crt_curvature", f2(v.crt_curvature)},
        {"crt_mask", f2(v.crt_mask)},
        {"frame_interpolation", b(v.frame_interpolation)},
    };
    if (!for_each_build_file(g, "settings.toml", error,
                             [&](const fs::path& f) { return tl::set_keys(f, "video", kv); }))
        return false;
    return for_each_build_file(g, "mods/state.toml", error, [&](const fs::path& f) {
        std::error_code ec;
        fs::create_directories(f.parent_path(), ec);
        return write_mod_feature(f, kPgxpPkg, "pgxp", v.pgxp, {{"cpu_mode", "false"}});
    });
}

bool save_audio(const GameEntry& g, const AudioSettings& a, std::string& error) {
    const std::vector<std::pair<std::string, std::string>> kv = {
        {"volume", std::to_string(a.volume)},
        {"spu_hq", b(a.spu_hq)},
    };
    return for_each_build_file(g, "settings.toml", error,
                               [&](const fs::path& f) { return tl::set_keys(f, "audio", kv); });
}

bool save_widescreen(const GameEntry& g, const WidescreenSettings& w, std::string& error) {
    const std::string pkg = widescreen_package(g);
    return for_each_build_file(g, "mods/state.toml", error, [&](const fs::path& f) {
        std::error_code ec;
        fs::create_directories(f.parent_path(), ec);
        return write_widescreen_state(f, pkg, w);
    });
}

const char* const kMouseButtonKeys[kMouseButtonCount] = {"left", "right", "middle", "x1", "x2"};
const char* const kMouseTargetKeys[kMouseTargetCount] = {
    "none", "square", "cross", "circle", "triangle", "l1", "r1", "l2", "r2", "select", "start",
};

bool save_mouse(const GameEntry& g, const MouseSettings& m, std::string& error) {
    const std::vector<std::pair<std::string, std::string>> kv = {
        {"chase_yaw_sensitivity", f2(m.turn)},
        {"aim_yaw_sensitivity", f2(m.aim_yaw)},
        {"aim_pitch_sensitivity", f2(m.aim_pitch)},
        {"invert_y", b(m.invert_y)},
    };
    std::vector<std::pair<std::string, std::string>> mb;
    for (int i = 0; i < kMouseButtonCount; ++i)
        mb.emplace_back(kMouseButtonKeys[i], tl::quote(m.buttons[i]));
    const char* mc = "controller.mouse_camera";
    const char* mbs = "controller.mouse_buttons";
    // El del proyecto primero: cada build lo vuelve a copiar al compilar.
    if (!tl::set_keys(g.project / "game.toml", mc, kv) ||
        !tl::set_keys(g.project / "game.toml", mbs, mb)) {
        error = T("No se pudo escribir ") + path_to_utf8(g.project / "game.toml");
        return false;
    }
    return for_each_build_file(g, "game.toml", error, [&](const fs::path& f) {
        return tl::set_keys(f, mc, kv) && tl::set_keys(f, mbs, mb);
    });
}

bool save_controls(const GameEntry& g, const ControlSettings& c, std::string& error) {
    std::vector<std::pair<std::string, std::string>> kb, pad;
    for (int i = 0; i < kPadButtonCount && i < (int)c.keyboard.size(); ++i)
        kb.emplace_back(kPadButtons[i].key, c.keyboard[i].empty() ? "None" : c.keyboard[i]);
    for (int i = 0; i < kPadButtonCount && i < (int)c.gamepad.size(); ++i)
        if (!c.gamepad[i].empty()) pad.emplace_back(kPadButtons[i].key, c.gamepad[i]);
    if (!for_each_build_file(g, "keybinds.ini", error, [&](const fs::path& f) {
            return tl::set_keys(f, "player1", kb);
        }))
        return false;
    if (!save_players(g, c.players, error)) return false;
    return for_each_build_file(g, "input.ini", error,
                               [&](const fs::path& f) { return tl::set_keys(f, "mapping", pad); });
}

bool save_players(const GameEntry& g, int players, std::string& error) {
    // "gamepad" = el primer mando libre (el runtime no le da el mismo a los dos). Digital
    // como el teclado: el stick izquierdo hace de cruceta, igual que en un mando de PS1.
    const std::string pad = tl::quote("gamepad"), dig = tl::quote("digital");
    const std::vector<std::pair<std::string, std::string>> kv = {
        {"p1_device", players == 1 ? tl::quote("keyboard") : pad},
        {"p1_mode", dig},
        {"p2_device", players == 0 ? tl::quote("none") : pad},
        {"p2_mode", dig},
    };
    return for_each_build_file(g, "settings.toml", error,
                               [&](const fs::path& f) { return tl::set_keys(f, "controller", kv); });
}

bool save_comfort(const GameEntry& g, const ComfortSettings& c, std::string& error) {
    if (!for_each_build_file(g, "settings.toml", error, [&](const fs::path& f) {
            return tl::set_keys(f, "video", {{"rewind", b(c.rewind)},
                                             {"auto_skip_fmv", b(c.skip_fmv)}});
        }))
        return false;
    return for_each_build_file(g, "mods/state.toml", error, [&](const fs::path& f) {
        std::error_code ec;
        fs::create_directories(f.parent_path(), ec);
        // Carga rápida siempre apagada: Syphon Filter lee el disco jugando y el mod lo
        // aceleraba en plena partida (tirones y audio cortado).
        return write_mod_feature(f, kFastLoadingPkg, "fast-loading", false, {{"multiplier", "4"}});
    });
}

bool ensure_host_keymap(const fs::path& build_dir) {
    const fs::path f = build_dir / "config.ini";
    const tl::Toml t = tl::read_toml(f);
    auto has = [&](const char* k) {
        const auto it = t.find("KeyMap");
        return it != t.end() && it->second.count(k) > 0;
    };
    std::vector<std::pair<std::string, std::string>> kv;
    // Turbo mantenido (Tab por defecto) chocaba con Select; queda solo el turbo F9.
    if (!has("Turbo")) kv.emplace_back("Turbo", "None");
    // Medidor de rendimiento (F por defecto) chocaba con Disparar.
    if (!has("DisplayPerf")) kv.emplace_back("DisplayPerf", "F3");
    if (kv.empty()) return true;
    return tl::set_keys(f, "KeyMap", kv);
}

std::vector<MemoryCard> read_memory_cards(const GameEntry& g) {
    return {read_card(g.saves_dir / "card1.mcd"), read_card(g.saves_dir / "card2.mcd")};
}

ControlSettings default_controls() {
    ControlSettings c;
    for (int i = 0; i < kPadButtonCount; ++i) {
        c.keyboard.push_back(kPadButtons[i].def_key);
        c.gamepad.push_back(kPadButtons[i].def_pad);
    }
    return c;
}

namespace {
const char* kControlsMarker = "launcher_controls.txt";

bool has_marker(const GameEntry& g) {
    std::error_code ec;
    return !g.build_dir.empty() && fs::exists(g.build_dir / kControlsMarker, ec);
}
}  // namespace

const GameEntry* shared_source(const Collection& c, const GameEntry& g) {
    for (const auto& o : c.games)
        if (o.id != g.id && o.installed() && has_marker(o)) return &o;
    return nullptr;
}

bool ensure_launcher_controls(const GameEntry& g, const GameEntry* source) {
    if (g.build_dir.empty() || has_marker(g)) return true;
    const tl::Toml kb = tl::read_toml(g.build_dir / "keybinds.ini");
    auto key = [&](const char* k) { return tl::get_str(kb, "player1", k, ""); };
    // keybinds.ini de fábrica del runtime: flechas + X/S/Z/A en los botones de la cara.
    const bool factory = key("cross").empty() ||
                         (key("cross") == "X" && key("circle") == "S" && key("square") == "Z" &&
                          key("triangle") == "A");
    if (factory) {
        const ControlSettings c = source ? load_game_settings(*source).controls : default_controls();
        std::string err;
        if (!save_controls(g, c, err)) return false;
    }
    std::ofstream(g.build_dir / kControlsMarker)
        << "Controles escritos por el launcher. Si borras este archivo, el launcher vuelve a\n"
           "aplicar sus controles solo si keybinds.ini es el de fábrica del runtime.\n";
    return true;
}

void apply_shared_sections(const Collection& c, const GameEntry& g, const GameEntry& source) {
    const GameSettings src = load_game_settings(source);
    std::string err;
    if (c.share[kShareVideo]) save_video(g, src.video, err);
    if (c.share[kShareAudio]) save_audio(g, src.audio, err);
    if (c.share[kShareComfort]) save_comfort(g, src.comfort, err);
    if (c.share[kShareMouse] && src.mouse.available && load_game_settings(g).mouse.available)
        save_mouse(g, src.mouse, err);
}
