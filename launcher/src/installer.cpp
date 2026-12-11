#include "installer.h"
#include "i18n.h"

#include "game_settings.h"
#include "toml_lite.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <bcrypt.h>
#endif

namespace fs = std::filesystem;

namespace {

// Toolchain portable fijado a una versión probada (no "latest": si RetroPorting-Toolchains
// publica otra, la instalación de los jugadores no cambia). El SHA-256 es el que GitHub
// muestra para el asset del release. Para subir de versión: cambiar las tres constantes y
// probar una instalación desde cero (docs/ARQUITECTURA.md).
const char* const kToolchainVersion = "1.0.14";
const char* const kToolchainUrl =
    "https://github.com/RetroPortingToolKit/RetroPorting-Toolchains/releases/download/v1.0.14/"
    "cmake-clang-v1-windows-x64.zip";
const char* const kToolchainSha256 = "28da9742385e7ff875b3d9311e8ed89dbdc84f27b6ecba2bc0d0acc11f6d2b4d";

#ifdef _WIN32
std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), n);
    return w;
}
std::wstring q(const fs::path& p) { return L"\"" + p.wstring() + L"\""; }
std::wstring q(const std::string& s) { return L"\"" + widen(s) + L"\""; }

fs::path env_path(const wchar_t* name) {
    wchar_t buf[MAX_PATH * 2];
    const DWORD n = GetEnvironmentVariableW(name, buf, (DWORD)std::size(buf));
    return (n > 0 && n < std::size(buf)) ? fs::path(buf) : fs::path();
}
#endif

// Valor de un campo de una línea JSON plana ("key":"texto" o "key":número).
bool json_str(const std::string& line, const char* key, std::string& out) {
    const std::string k = std::string("\"") + key + "\":\"";
    auto p = line.find(k);
    if (p == std::string::npos) return false;
    p += k.size();
    out.clear();
    for (; p < line.size() && line[p] != '"'; ++p) {
        if (line[p] == '\\' && p + 1 < line.size()) {
            const char n = line[++p];
            if (n == 'u' && p + 4 < line.size()) {   // … y similares: un punto basta
                out += '.';
                p += 4;
            } else {
                out += (n == 'n') ? ' ' : n;
            }
        } else {
            out += line[p];
        }
    }
    return true;
}
bool json_num(const std::string& line, const char* key, double& out) {
    const std::string k = std::string("\"") + key + "\":";
    const auto p = line.find(k);
    if (p == std::string::npos) return false;
    try { out = std::stod(line.substr(p + k.size())); } catch (...) { return false; }
    return true;
}

// Pack portable: <raíz>/python/python.exe y <raíz>/bin/cmake.exe.
// Versión del pack (retcomm-toolchain.json, "version": "1.0.14") como tupla; vacía si no hay.
std::vector<int> pack_version(const fs::path& root) {
    std::ifstream f(root / "retcomm-toolchain.json");
    std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::vector<int> v;
    const size_t k = text.find("\"version\"");
    if (k == std::string::npos) return v;
    size_t i = text.find('"', text.find(':', k) + 1);
    if (i == std::string::npos) return v;
    int cur = 0;
    bool any = false;
    for (++i; i < text.size() && text[i] != '"'; ++i) {
        if (text[i] >= '0' && text[i] <= '9') { cur = cur * 10 + (text[i] - '0'); any = true; }
        else if (text[i] == '.') { v.push_back(cur); cur = 0; }
        else break;
    }
    if (any) v.push_back(cur);
    return v;
}

std::vector<int> parse_version(const char* s) {
    std::vector<int> v;
    int cur = 0;
    for (; *s; ++s) {
        if (*s == '.') { v.push_back(cur); cur = 0; }
        else cur = cur * 10 + (*s - '0');
    }
    v.push_back(cur);
    return v;
}

#ifdef _WIN32
// SHA-256 de un archivo en hex minúsculas (BCrypt de Windows); vacío si falla.
std::string sha256_file(const fs::path& p) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE h = nullptr;
    std::string out;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return out;
    if (BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) == 0) {
        std::ifstream f(p, std::ios::binary);
        std::vector<char> buf(1 << 20);
        bool ok = (bool)f;
        while (ok && f) {
            f.read(buf.data(), (std::streamsize)buf.size());
            const auto n = f.gcount();
            if (n > 0 && BCryptHashData(h, (PUCHAR)buf.data(), (ULONG)n, 0) != 0) ok = false;
        }
        unsigned char d[32];
        if (ok && BCryptFinishHash(h, d, sizeof d, 0) == 0) {
            static const char* hex = "0123456789abcdef";
            for (unsigned char c : d) { out += hex[c >> 4]; out += hex[c & 15]; }
        }
        BCryptDestroyHash(h);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return out;
}
#endif

// Un pack sirve si tiene python/ y bin/cmake.exe y es de la versión fijada o más nueva
// (psxrecomp exige >= 1.0.14). Los más viejos se ignoran y se baja el fijado.
fs::path find_pack(const fs::path& base) {
    std::error_code ec;
    if (base.empty() || !fs::exists(base, ec)) return {};
    auto it = fs::recursive_directory_iterator(base, fs::directory_options::skip_permission_denied, ec);
    for (; !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (it.depth() > 3) { it.disable_recursion_pending(); continue; }
        if (it->path().filename() != "python.exe") continue;
        const fs::path pyroot = it->path().parent_path();
        if (pyroot.filename() != "python") continue;
        const fs::path root = pyroot.parent_path();
        if (fs::exists(root / "bin" / "cmake.exe", ec) &&
            pack_version(root) >= parse_version(kToolchainVersion))
            return root;
    }
    return {};
}

// Fracción de cada paso en la barra total.
const float kStepStart[] = {0.0f, 0.10f, 0.50f, 1.0f};

}  // namespace

Installer::~Installer() {
    cancel();
    if (th_.joinable()) th_.join();
}

bool Installer::start(const Collection& c, int game_index) {
    {
        std::lock_guard<std::mutex> lk(m_);
        if (s_.running) return false;
    }
    if (th_.joinable()) th_.join();
    cancel_ = false;
    {
        std::lock_guard<std::mutex> lk(m_);
        s_ = State{};
        s_.running = true;
        s_.game = game_index;
        s_.message = "Preparando...";
    }
    th_ = std::thread(&Installer::run, this, c, game_index);
    return true;
}

void Installer::cancel() {
    cancel_ = true;
#ifdef _WIN32
    std::lock_guard<std::mutex> lk(m_);
    if (child_) TerminateProcess((HANDLE)child_, 1);
#endif
}

Installer::State Installer::snapshot() {
    std::lock_guard<std::mutex> lk(m_);
    return s_;
}

void Installer::clear() {
    std::lock_guard<std::mutex> lk(m_);
    if (!s_.running) s_ = State{};
}

void Installer::set_phase(int step, float step_pct, const std::string& msg) {
    std::lock_guard<std::mutex> lk(m_);
    s_.step = step;
    if (step_pct < 0) step_pct = 0;
    if (step_pct > 1) step_pct = 1;
    const float total = kStepStart[step] + (kStepStart[step + 1] - kStepStart[step]) * step_pct;
    if (total > s_.pct) s_.pct = total;
    if (!msg.empty()) s_.message = msg;
}

void Installer::log(const std::string& line) {
    std::lock_guard<std::mutex> lk(m_);
    if (!s_.log_file.empty()) {
        std::ofstream f(utf8_to_path(s_.log_file), std::ios::app | std::ios::binary);
        f << line << "\n";
    }
    if (line.empty()) return;
    s_.log_tail.push_back(line.size() > 160 ? line.substr(0, 157) + "..." : line);
    if (s_.log_tail.size() > 10) s_.log_tail.erase(s_.log_tail.begin());
}

#ifdef _WIN32
int Installer::run_process(const std::wstring& cmd, const std::wstring& cwd, int step) {
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    HANDLE rd = nullptr, wr = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return -1;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                             OPEN_EXISTING, 0, nullptr);
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = nul;
    si.hStdOutput = wr;
    si.hStdError = wr;
    PROCESS_INFORMATION pi{};
    std::wstring mutable_cmd = cmd;
    const BOOL okp = CreateProcessW(nullptr, mutable_cmd.data(), nullptr, nullptr, TRUE,
                                    CREATE_NO_WINDOW, nullptr, cwd.empty() ? nullptr : cwd.c_str(),
                                    &si, &pi);
    CloseHandle(wr);
    if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
    if (!okp) {
        CloseHandle(rd);
        log(T("No se pudo iniciar el proceso (error ") + std::to_string(GetLastError()) + ")");
        return -1;
    }
    CloseHandle(pi.hThread);
    {
        std::lock_guard<std::mutex> lk(m_);
        child_ = pi.hProcess;
    }
    std::string pending;
    char buf[4096];
    DWORD n = 0;
    while (ReadFile(rd, buf, sizeof buf, &n, nullptr) && n > 0) {
        pending.append(buf, n);
        size_t nl;
        while ((nl = pending.find('\n')) != std::string::npos) {
            std::string line = pending.substr(0, nl);
            pending.erase(0, nl + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty() && line.front() == '{') {   // --json-progress
                std::string ev, msg, phase;
                double pct = -1;
                json_str(line, "event", ev);
                json_str(line, "message", msg);
                json_str(line, "phase", phase);
                json_num(line, "pct", pct);
                if (ev == "phase") {
                    set_phase(step, pct >= 0 ? (float)pct : 0.0f, msg.empty() ? phase : msg);
                    log("[" + phase + "] " + msg);
                } else if (!msg.empty()) {
                    log(msg);
                } else {
                    log(line);
                }
            } else {
                log(line);
            }
        }
    }
    CloseHandle(rd);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    {
        std::lock_guard<std::mutex> lk(m_);
        child_ = nullptr;
    }
    CloseHandle(pi.hProcess);
    return (int)code;
}

bool Installer::ensure_toolchain() {
    const fs::path local = env_path(L"LOCALAPPDATA");
    const fs::path cache = local / "retcomm" / "toolchains" / "cmake-clang-v1";
    fs::path pack = find_pack(env_path(L"RETCOMM_TOOLCHAIN_DIR"));
    if (pack.empty()) pack = find_pack(cache);
    if (pack.empty()) pack = find_pack(local / "psxrecomp" / "toolchains" / "cmake-clang-v1");
    // Mismas rutas que psxrecomp/tools/toolchain_pack.py (install.sh usa ~/.local/share).
    const fs::path share = env_path(L"USERPROFILE") / ".local" / "share";
    if (pack.empty()) pack = find_pack(share / "retcomm" / "toolchains" / "cmake-clang-v1");
    if (pack.empty()) pack = find_pack(share / "psxrecomp" / "toolchains" / "cmake-clang-v1");
    if (pack.empty()) {
        set_phase(kToolchain, 0, T("Descargando herramientas de compilación (~200 MB, una sola vez)..."));
        log(std::string("Toolchain fijado: cmake-clang-v1 ") + kToolchainVersion);
        std::error_code ec;
        fs::create_directories(cache, ec);
        const fs::path zip = cache / "cmake-clang-v1-windows-x64.zip.part";
        fs::remove(zip, ec);
        const fs::path sys = env_path(L"SystemRoot") / "System32";
        log(std::string("Descargando ") + kToolchainUrl);
        // El tamaño se sigue desde otro hilo mientras curl descarga.
        std::atomic<bool> dl_done{false};
        std::thread watch([&] {
            while (!dl_done && !cancel_) {
                std::error_code e2;
                const auto sz = fs::exists(zip, e2) ? fs::file_size(zip, e2) : 0;
                const float mb = (float)sz / (1024 * 1024);
                char msg[128];
                std::snprintf(msg, sizeof msg, T("Descargando herramientas de compilación: %.0f MB"), mb);
                set_phase(kToolchain, std::min(0.8f, mb / 200.0f * 0.8f), msg);
                std::this_thread::sleep_for(std::chrono::milliseconds(300));
            }
        });
        const int rc = run_process(q(sys / "curl.exe") + L" -L --fail --retry 3 -sS -o " + q(zip) + L" " +
                                       q(std::string(kToolchainUrl)),
                                   L"", kToolchain);
        dl_done = true;
        watch.join();
        if (rc != 0 || cancel_) {
            std::lock_guard<std::mutex> lk(m_);
            s_.error = T("No se pudo descargar el toolchain (sin internet?). Código ") + std::to_string(rc) + ".";
            return false;
        }
        set_phase(kToolchain, 0.82f, T("Verificando la descarga..."));
        const std::string got = sha256_file(zip);
        if (got != kToolchainSha256) {
            fs::remove(zip, ec);
            log("SHA-256 esperado " + std::string(kToolchainSha256) + ", recibido " + got);
            std::lock_guard<std::mutex> lk(m_);
            s_.error = T("La descarga de las herramientas llegó dañada o no es la esperada. Vuelve a intentarlo.");
            return false;
        }
        set_phase(kToolchain, 0.85f, T("Descomprimiendo herramientas..."));
        const fs::path dest = cache / kToolchainVersion;
        fs::create_directories(dest, ec);
        const int tr = run_process(q(sys / "tar.exe") + L" -xf " + q(zip) + L" -C " + q(dest), L"", kToolchain);
        fs::remove(zip, ec);
        if (tr != 0) {
            std::lock_guard<std::mutex> lk(m_);
            s_.error = T("No se pudo descomprimir el toolchain.");
            return false;
        }
        pack = find_pack(cache);
        if (pack.empty()) {
            std::lock_guard<std::mutex> lk(m_);
            s_.error = T("El toolchain descargado no tiene la forma esperada (python/ y bin/).");
            return false;
        }
    }
    log("Toolchain: " + path_to_utf8(pack));
    python_ = (pack / "python" / "python.exe").wstring();
    tc_root_ = pack.wstring();
    // Los hijos (CLI, cmake, clang) usan el toolchain portable antes que cualquier otro.
    wchar_t old[32768];
    const DWORD n = GetEnvironmentVariableW(L"PATH", old, (DWORD)std::size(old));
    std::wstring path = (pack / "bin").wstring() + L";" + (pack / "python").wstring() + L";";
    if (n > 0 && n < std::size(old)) path += old;
    SetEnvironmentVariableW(L"PATH", path.c_str());
    SetEnvironmentVariableW(L"RETCOMM_TOOLCHAIN_DIR", tc_root_.c_str());
    SetEnvironmentVariableW(L"PYTHONUTF8", L"1");
    set_phase(kToolchain, 1.0f, T("Herramientas listas"));
    return true;
}
#else
int Installer::run_process(const std::wstring&, const std::wstring&, int) { return -1; }
bool Installer::ensure_toolchain() { return false; }
#endif

#ifdef _WIN32
// Igual que en desarrollo (tools/new_game.py): games/sfN/psxrecomp y games/sfN/recomp-ui son
// junctions a las carpetas de la raíz. Sin ellas el CLI crea un psxrecomp/ a medias dentro
// del juego, lo toma como framework y no encuentra tools/compile_overlays.py: los overlays
// quedan interpretados. Una carpeta real que dejó una instalación anterior se aparta.
bool Installer::link_framework(const Collection& c, const GameEntry& g) {
    for (const char* sub : {"psxrecomp", "recomp-ui"}) {
        const fs::path link = g.project / sub;
        const fs::path target = c.root / sub;
        const DWORD attr = GetFileAttributesW(link.wstring().c_str());
        if (attr != INVALID_FILE_ATTRIBUTES) {
            if (attr & FILE_ATTRIBUTE_REPARSE_POINT) continue;   // ya es junction
            fs::path old = link;
            old += ".viejo";
            std::error_code ec;
            fs::remove_all(old, ec);
            fs::rename(link, old, ec);
            if (ec) {
                log("No se pudo apartar " + path_to_utf8(link) + ": " + ec.message());
                return false;
            }
            log("Carpeta anterior apartada: " + path_to_utf8(old));
        }
        const fs::path sys = env_path(L"SystemRoot") / "System32";
        const int rc = run_process(q(sys / "cmd.exe") + L" /c mklink /J " + q(link) + L" " + q(target), L"",
                                   kGenerate);
        if (rc != 0) return false;
    }
    return true;
}
#else
bool Installer::link_framework(const Collection&, const GameEntry&) { return true; }
#endif

void Installer::run(Collection c, int gi) {
    GameEntry& g = c.games[gi];
    const fs::path log_path = g.project / "install.log";
    {
        std::lock_guard<std::mutex> lk(m_);
        s_.log_file = path_to_utf8(log_path);
    }
    std::error_code ec;
    fs::remove(log_path, ec);
    auto fail = [&](const std::string& why) {
        std::lock_guard<std::mutex> lk(m_);
        if (s_.error.empty()) s_.error = why;
        if (cancel_) s_.error = T("Instalación cancelada.");
        s_.running = false;
        s_.done = true;
        s_.ok = false;
    };
#ifdef _WIN32
    std::vector<std::string> discs;
    for (const auto& d : g.discs) discs.push_back(d.path);
    if (discs.empty() || !g.discs_ok()) return fail(T("Faltan los discos del juego o no son los correctos."));
    if (!write_game_discs(g.project / "game.toml", discs))
        return fail(T("No se pudo escribir game.toml en ") + path_to_utf8(g.project));

    if (!link_framework(c, g)) return fail(T("No se pudo enlazar psxrecomp/ y recomp-ui/ al proyecto del juego."));
    if (!ensure_toolchain()) return fail("");
    if (cancel_) return fail("");

    const fs::path cli = c.root / "psxrecomp" / "psxrecomp_cli.py";
    set_phase(kGenerate, 0, T("Generando el código del juego desde tu disco..."));
    int rc = run_process(q(fs::path(python_)) + L" " + q(cli) + L" generate --project-root " +
                             q(g.project) + L" --config " + q(g.project / "game.toml") + L" --disc " + q(discs[0]) + L" --json-progress",
                         c.root.wstring(), kGenerate);
    if (rc != 0 || cancel_) return fail(T("Falló la generación (código ") + std::to_string(rc) + T("). Revisa el log."));

    std::string exe_base = g.title + " Recompiled";
    for (char& ch : exe_base)
        if (ch == ' ') ch = '_';
    set_phase(kBuild, 0, T("Compilando (puede tardar varios minutos)..."));
    rc = run_process(q(fs::path(python_)) + L" " + q(cli) + L" rebuild --project-root " + q(g.project) +
                         L" --config " + q(g.project / "game.toml") +
                         L" --build-dir " + q(g.project / "build-release") +
                         L" --target psx-runtime --exe-basename " + q(exe_base) + L" --disc " +
                         q(discs[0]) + L" --no-pgo --cmake-extra=-DPSX_PGXP_VARIANT=ON --json-progress",
                     c.root.wstring(), kBuild);
    if (rc != 0 || cancel_) return fail(T("Falló la compilación (código ") + std::to_string(rc) + T("). Revisa el log."));
    // Versión con PGXP (opción de Gráficos). Si falla, el juego igual queda jugable sin ella.
    set_phase(kBuild, 0.9f, T("Compilando la versión con PGXP..."));
    run_process(q(fs::path(python_)) + L" " + q(cli) + L" rebuild --project-root " + q(g.project) +
                    L" --config " + q(g.project / "game.toml") +
                    L" --build-dir " + q(g.project / "build-release") +
                    L" --target psx-runtime-pgxp --exe-basename " + q(exe_base) + L" --disc " +
                    q(discs[0]) + L" --no-pgo --cmake-extra=-DPSX_PGXP_VARIANT=ON --json-progress",
                c.root.wstring(), kBuild);
    if (cancel_) return fail(T("Instalación cancelada."));

    refresh_game(c, g);
    if (!g.installed()) return fail(T("La compilación terminó pero no encontré el ejecutable."));
    // Juego nuevo: parte con los controles del launcher y, si hay otro juego instalado,
    // con las secciones que el jugador tiene "Igual en los 3 juegos".
    {
        const GameEntry* src = shared_source(c, g);
        if (src) apply_shared_sections(c, g, *src);
        ensure_launcher_controls(g, c.share[kShareControls] ? src : nullptr);
    }
    prepare_play(g);
    set_phase(kBuild, 1.0f, T("Listo para jugar"));
    std::lock_guard<std::mutex> lk(m_);
    s_.pct = 1.0f;
    s_.running = false;
    s_.done = true;
    s_.ok = true;
#else
    (void)g;
    fail(T("La instalación solo está implementada en Windows."));
#endif
}

bool write_game_discs(const fs::path& file, const std::vector<std::string>& discs) {
    std::vector<std::string> lines;
    if (!tl::read_lines(file, lines)) return false;
    std::vector<std::string> out;
    bool in_game = false, skipping = false, inserted = false;
    auto norm = [](std::string p) {
        for (char& ch : p)
            if (ch == '\\') ch = '/';
        return p;
    };
    std::string entry;
    if (discs.size() == 1) {
        entry = "disc = " + tl::quote(norm(discs[0]));
    } else {
        entry = "discs = [";
        for (size_t i = 0; i < discs.size(); ++i)
            entry += (i ? ", " : "") + tl::quote(norm(discs[i]));
        entry += "]";
    }
    for (const auto& l : lines) {
        const std::string t = tl::trim(tl::strip_comment(l));
        if (skipping) {   // continuación de un discs = [ ... ] multilínea
            if (t.find(']') != std::string::npos) skipping = false;
            continue;
        }
        if (!t.empty() && t.front() == '[') {
            if (in_game && !inserted) { out.push_back(entry); inserted = true; }
            in_game = (t == "[game]");
            out.push_back(l);
            continue;
        }
        if (in_game) {
            const auto eq = t.find('=');
            const std::string key = eq == std::string::npos ? "" : tl::trim(t.substr(0, eq));
            if (key == "disc" || key == "discs") {
                if (!inserted) { out.push_back(entry); inserted = true; }
                const std::string v = tl::trim(t.substr(eq + 1));
                if (!v.empty() && v.front() == '[' && v.find(']') == std::string::npos) skipping = true;
                continue;
            }
        }
        out.push_back(l);
    }
    if (in_game && !inserted) out.push_back(entry);
    return tl::write_lines(file, out);
}

bool prepare_play(const GameEntry& g) {
    if (g.build_dir.empty() || g.discs.empty()) return false;
    auto fwd = [](const fs::path& p) {
        std::string s = path_to_utf8(p);
        for (char& ch : s)
            if (ch == '\\') ch = '/';
        return s;
    };
    std::error_code ec;
    fs::create_directories(g.saves_dir, ec);
    std::string disc = g.discs[0].path;
    for (char& ch : disc)
        if (ch == '\\') ch = '/';
    const fs::path st = g.build_dir / "settings.toml";
    ensure_host_keymap(g.build_dir);   // atajos del runtime sin choques con los controles
    // Instalación nueva: el settings.toml no trae [video] y el runtime partiría con sus
    // valores mínimos (se ve pixeleado). Se aplica la configuración recomendada una sola
    // vez; si el jugador ya eligió algo, no se toca.
    if (tl::get_str(tl::read_toml(st), "video", "renderer", "").empty())
        tl::set_keys(st, "video", {{"renderer", tl::quote("opengl")},
                                   {"supersampling", "4"},
                                   {"antialiasing", "true"},
                                   {"texture_filtering", tl::quote("bilinear")},
                                   {"fmv_filter", tl::quote("bilinear")},
                                   {"geometry_correction", "true"},
                                   {"perspective_texturing", "true"}});
    bool ok = tl::set_keys(st, "disc", {{"path", tl::quote(disc)}});
    ok &= tl::set_keys(st, "memcard", {{"dir", tl::quote(fwd(g.saves_dir))},
                                       {"card1", tl::quote(fwd(g.saves_dir / "card1.mcd"))},
                                       {"card2", tl::quote(fwd(g.saves_dir / "card2.mcd"))}});
    // Multidisco: el roster del runtime sale de [game] discs del game.toml del build.
    if (g.discs.size() > 1) {
        std::vector<std::string> discs;
        for (const auto& d : g.discs) discs.push_back(d.path);
        ok &= write_game_discs(g.build_dir / "game.toml", discs);
    }
    return ok;
}
