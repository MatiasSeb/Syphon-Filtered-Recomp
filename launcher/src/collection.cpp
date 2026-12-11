#include <ctime>
#include "i18n.h"
#include "collection.h"
#include "toml_lite.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>

namespace fs = std::filesystem;

fs::path utf8_to_path(const std::string& s) {
    return fs::path(std::u8string(s.begin(), s.end()));
}

std::string path_to_utf8(const fs::path& p) {
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

bool GameEntry::discs_ok() const {
    if (discs.empty()) return false;
    return std::all_of(discs.begin(), discs.end(),
                       [](const DiscStatus& d) { return d.ok(); });
}

using namespace tl;

bool load_collection(const fs::path& start, Collection& out, std::string& error) {
    std::error_code ec;
    fs::path dir = fs::absolute(start, ec);
    for (int i = 0; i < 8 && !dir.empty(); ++i) {
        if (fs::exists(dir / "collection.toml", ec)) break;
        const fs::path parent = dir.parent_path();
        if (parent == dir) { dir.clear(); break; }
        dir = parent;
    }
    if (dir.empty() || !fs::exists(dir / "collection.toml", ec)) {
        error = "No se encontró collection.toml (el launcher debe estar dentro del repo).";
        return false;
    }
    out.root = dir;
    const Toml t = read_toml(dir / "collection.toml");
    const std::string name = toml_string(get(t, "collection", "name"));
    if (!name.empty()) out.name = name;
    for (int i = 0;; ++i) {
        const std::string tab = "game#" + std::to_string(i);
        if (!t.count(tab)) break;
        GameEntry g;
        g.id = toml_string(get(t, tab, "id"));
        g.title = toml_string(get(t, tab, "title"));
        g.region = toml_string(get(t, tab, "region"));
        g.revision = toml_string(get(t, tab, "revision"));
        g.project_dir = toml_string(get(t, tab, "project_dir"));
        g.serials = toml_array(get(t, tab, "discs"));
        try { g.year = std::stoi(get(t, tab, "year")); } catch (...) {}
        refresh_game(out, g);
        out.games.push_back(std::move(g));
    }
    if (out.games.empty()) {
        error = "collection.toml no tiene juegos ([[game]]).";
        return false;
    }
    return true;
}

void refresh_game(const Collection& c, GameEntry& g) {
    std::error_code ec;
    const fs::path project = (c.root / utf8_to_path(g.project_dir)).make_preferred();
    g.build_dir.clear();
    g.exe.clear();
    g.project = project;
    g.saves_dir = project / "saves";
    // Preferir el build de juego (release) si existe; si no, el de diagnóstico.
    for (const char* b : {"build-release", "build-debugtools"}) {
        const fs::path dir = project / b;
        const std::string exe_name =
            read_first_line(dir / "psxrecomp_exe_name-psx-runtime.txt");
        if (exe_name.empty()) continue;
        const fs::path exe = dir / (exe_name + ".exe");
        if (fs::exists(exe, ec)) {
            g.build_dir = dir;
            g.exe = exe;
            break;
        }
    }

    // Discos: los que eligió el jugador en el launcher; si no hay, los de game.toml
    // ([game] discs / disc) o el [disc] path del settings.toml del build.
    std::vector<std::string> paths = g.user_discs;
    const Toml game_toml = read_toml(project / "game.toml");
    if (paths.empty()) paths = toml_array(get(game_toml, "game", "discs"));
    if (paths.empty() && !g.build_dir.empty()) {
        const Toml settings = read_toml(g.build_dir / "settings.toml");
        const std::string p = toml_string(get(settings, "disc", "path"));
        if (!p.empty()) paths.push_back(p);
    }
    if (paths.empty()) {
        const std::string p = toml_string(get(game_toml, "game", "disc"));
        if (!p.empty()) paths.push_back(p);
    }
    g.discs.clear();
    for (size_t i = 0; i < g.serials.size(); ++i) {
        DiscStatus d;
        d.expected_serial = g.serials[i];
        if (i < paths.size()) {
            d.path = paths[i];
            d.probe = probe_disc(d.path);
        } else {
            d.probe.error = T("disco no configurado");
        }
        g.discs.push_back(std::move(d));
    }
}

void load_state(const fs::path& file, Collection& c) {
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line)) {
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = trim(line.substr(0, eq));
        const std::string val = trim(line.substr(eq + 1));
        if (key == "launcher.close_on_play") c.close_on_play = (val == "1");
        if (key == "launcher.texture_dump") c.texture_dump = (val == "1");
        if (key == "launcher.lang" && (val == "auto" || val == "es" || val == "en")) c.lang = val;
        if (key == "launcher.check_updates") c.check_updates = (val != "0");
        if (key == "launcher.discs_dir") c.discs_dir = val;
        for (int k = 0; k < kShareCount; ++k)
            if (key == std::string("share.") + kShareKeys[k]) c.share[k] = (val == "1");
        for (auto& g : c.games) {
            if (key == g.id + ".play_seconds") {
                try { g.play_seconds = std::stoll(val); } catch (...) {}
            }
            if (key == g.id + ".crash_seen") {
                try { g.crash_seen = std::stoll(val); } catch (...) {}
            }
            if (key == g.id + ".session_start") {
                try { g.session_start = std::stoll(val); } catch (...) {}
            }
            if (key == g.id + ".last_played") {
                try { g.last_played = std::stoll(val); } catch (...) {}
            }
            const std::string pre = g.id + ".disc";
            if (key.rfind(pre, 0) == 0 && key.size() > pre.size()) {
                const int n = std::atoi(key.c_str() + pre.size());
                if (n >= 1 && n <= 8) {
                    if ((int)g.user_discs.size() < n) g.user_discs.resize(n);
                    g.user_discs[n - 1] = val;
                }
            }
        }
    }
}

void save_state(const fs::path& file, const Collection& c) {
    std::ofstream out(file, std::ios::trunc | std::ios::binary);
    out << "# Estado del launcher de la colección (local, no va al repo)\n";
    out << "launcher.close_on_play = " << (c.close_on_play ? 1 : 0) << "\n";
    out << "launcher.texture_dump = " << (c.texture_dump ? 1 : 0) << "\n";
    out << "launcher.lang = " << c.lang << "\n";
    out << "launcher.check_updates = " << (c.check_updates ? 1 : 0) << "\n";
    if (!c.discs_dir.empty()) out << "launcher.discs_dir = " << c.discs_dir << "\n";
    for (int k = 0; k < kShareCount; ++k) out << "share." << kShareKeys[k] << " = " << (c.share[k] ? 1 : 0) << "\n";
    for (const auto& g : c.games) {
        out << g.id << ".last_played = " << g.last_played << "\n";
        out << g.id << ".play_seconds = " << g.play_seconds << "\n";
        if (g.session_start > 0) out << g.id << ".session_start = " << g.session_start << "\n";
        if (g.crash_seen > 0) out << g.id << ".crash_seen = " << g.crash_seen << "\n";
        for (size_t i = 0; i < g.user_discs.size(); ++i)
            if (!g.user_discs[i].empty())
                out << g.id << ".disc" << (i + 1) << " = " << g.user_discs[i] << "\n";
    }
}

namespace {
// "2026-12-10T03:47:43Z" -> epoch UTC; 0 si no se entiende.
long long parse_utc(const std::string& s) {
    int Y, M, D, h, m, sec;
    if (std::sscanf(s.c_str(), "%d-%d-%dT%d:%d:%d", &Y, &M, &D, &h, &m, &sec) != 6) return 0;
    // Días desde 1970 (algoritmo de Howard Hinnant, sin depender de la zona horaria).
    Y -= M <= 2;
    const long long era = (Y >= 0 ? Y : Y - 399) / 400;
    const unsigned yoe = (unsigned)(Y - era * 400);
    const unsigned doy = (153 * (M + (M > 2 ? -3 : 9)) + 2) / 5 + D - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    const long long days = era * 146097 + (long long)doe - 719468;
    return days * 86400 + h * 3600 + m * 60 + sec;
}

long long report_exit_time(const fs::path& build_dir) {
    std::ifstream in(build_dir / "psx_last_run_report.json", std::ios::binary);
    if (!in) return 0;
    std::string head(4096, '\0');
    in.read(head.data(), (std::streamsize)head.size());
    head.resize((size_t)in.gcount());
    const std::string key = "\"timestamp\": \"";
    const auto p = head.find(key);
    if (p == std::string::npos) return 0;
    return parse_utc(head.substr(p + key.size(), 20));
}
}  // namespace

void settle_sessions(Collection& c) {
    const long long now = (long long)std::time(nullptr);
    for (auto& g : c.games) {
        if (g.session_start <= 0) continue;
        const long long end = g.build_dir.empty() ? 0 : report_exit_time(g.build_dir);
        if (end >= g.session_start && end - g.session_start < 24 * 3600) {
            g.play_seconds += end - g.session_start;
            g.session_start = 0;
        } else if (now - g.session_start > 2 * 24 * 3600) {
            g.session_start = 0;   // sin reporte (¿crash?): se descarta
        }
        // Si no, el juego quizá sigue abierto: se intenta de nuevo la próxima vez.
    }
}

int assign_discs_from_folder(Collection& c, const fs::path& dir) {
    std::error_code ec;
    std::vector<std::pair<std::string, std::string>> found;   // serial, ruta
    auto it = fs::recursive_directory_iterator(dir, fs::directory_options::skip_permission_denied, ec);
    for (; !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (it.depth() > 3) { it.disable_recursion_pending(); continue; }
        if (!it->is_regular_file(ec)) continue;
        std::string ext = path_to_utf8(it->path().extension());
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
        if (ext != ".cue") continue;
        const std::string p = path_to_utf8(it->path());
        const DiscProbe probe = probe_disc(p);
        if (probe.readable && !probe.serial.empty()) found.emplace_back(probe.serial, p);
    }
    int assigned = 0;
    for (auto& g : c.games) {
        std::vector<std::string> discs(g.serials.size());
        bool all = !g.serials.empty();
        for (size_t i = 0; i < g.serials.size(); ++i) {
            for (const auto& [serial, path] : found)
                if (serial == g.serials[i]) { discs[i] = path; break; }
            if (discs[i].empty()) all = false;
        }
        if (all) {   // solo si están todos los discos del juego
            g.user_discs = discs;
            assigned += (int)discs.size();
            refresh_game(c, g);
        }
    }
    c.discs_dir = path_to_utf8(dir);
    return assigned;
}
