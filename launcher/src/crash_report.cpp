#include "crash_report.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace {

long long file_epoch(const fs::path& p) {
    std::error_code ec;
    const auto ft = fs::last_write_time(p, ec);
    if (ec) return 0;
    const auto sys = std::chrono::system_clock::now() +
                     std::chrono::duration_cast<std::chrono::system_clock::duration>(
                         ft - fs::file_time_type::clock::now());
    return std::chrono::duration_cast<std::chrono::seconds>(sys.time_since_epoch()).count();
}

std::string read_head(const fs::path& p, size_t n) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return {};
    std::string s(n, '\0');
    in.read(s.data(), (std::streamsize)n);
    s.resize((size_t)in.gcount());
    return s;
}

// Valor de "key": "texto" o "key": número en el principio del JSON (campos planos).
std::string json_field(const std::string& j, const char* key) {
    const std::string k = std::string("\"") + key + "\":";
    auto p = j.find(k);
    if (p == std::string::npos) return {};
    p += k.size();
    while (p < j.size() && j[p] == ' ') ++p;
    if (p < j.size() && j[p] == '"') {
        const auto e = j.find('"', p + 1);
        return e == std::string::npos ? std::string() : j.substr(p + 1, e - p - 1);
    }
    const auto e = j.find_first_of(",}\n", p);
    return j.substr(p, e == std::string::npos ? std::string::npos : e - p);
}

}  // namespace

std::string CrashInfo::summary() const {
    std::ostringstream o;
    o << "Syphon Filter Recomped - reporte de error\n";
    if (exit_code != 0) {
        char hex[32];
        std::snprintf(hex, sizeof hex, "0x%08llX", (unsigned long long)exit_code & 0xFFFFFFFFull);
        o << "Código de salida: " << hex << "\n";
    }
    if (!reason.empty()) o << "Motivo: " << reason << "\n";
    if (!exit_origin.empty()) o << "Origen: " << exit_origin << "\n";
    if (!frame.empty()) o << "Cuadro: " << frame << "\n";
    if (!last_func.empty()) o << "Última función: " << last_func << "\n";
    if (!build.empty()) o << "Build: " << build << "\n";
    if (!crash_text.empty()) o << "\npsx_crash.txt:\n" << crash_text << "\n";
    o << "\nCarpeta: " << folder << "\n";
    return o.str();
}

CrashInfo read_crash(const GameEntry& g, long long since, long long exit_code) {
    CrashInfo c;
    if (g.build_dir.empty()) return c;
    c.folder = path_to_utf8(g.build_dir);
    c.exit_code = exit_code;
    const fs::path crash = g.build_dir / "psx_crash.txt";
    const long long t = file_epoch(crash);
    // Margen de unos segundos: el reloj del archivo y el del launcher pueden diferir.
    const bool fresh_crash = t > 0 && since > 0 && t + 5 >= since;
    if (fresh_crash) {
        c.when = t;
        c.crash_text = read_head(crash, 16 * 1024);
        while (!c.crash_text.empty() && (c.crash_text.back() == '\n' || c.crash_text.back() == '\r'))
            c.crash_text.pop_back();
    }
    c.found = fresh_crash || exit_code != 0;
    if (!c.found) return c;
    const fs::path rep = g.build_dir / "psx_last_run_report.json";
    if (file_epoch(rep) + 5 >= since) {   // el reporte también tiene que ser de esta sesión
        const std::string j = read_head(rep, 4096);
        c.reason = json_field(j, "reason");
        c.exit_origin = json_field(j, "exit_origin");
        c.frame = json_field(j, "frame");
        c.last_func = json_field(j, "last_func_addr");
        c.build = json_field(j, "build");
    }
    return c;
}
