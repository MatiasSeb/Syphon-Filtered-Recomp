#include "memcard_io.h"
#include "i18n.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iterator>
#include <map>

namespace fs = std::filesystem;

namespace {

constexpr size_t kCardSize = 0x20000;   // 128 KB
constexpr size_t kBlock = 0x2000;       // 8 KB
constexpr size_t kFrame = 0x80;         // 128 B

// Estados de una entrada de directorio.
constexpr uint8_t kFirst = 0x51, kMiddle = 0x52, kLast = 0x53, kFree = 0xA0;

bool read_file(const fs::path& p, std::vector<uint8_t>& out) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return false;
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

uint8_t frame_checksum(const uint8_t* f) {
    uint8_t x = 0;
    for (size_t i = 0; i < kFrame - 1; ++i) x ^= f[i];
    return x;
}

unsigned u16(const uint8_t* p) { return p[0] | (p[1] << 8); }
unsigned u32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24); }

std::string name_at(const uint8_t* p) {
    const char* s = reinterpret_cast<const char*>(p);
    return std::string(s, strnlen(s, 20));
}

CardSave make_save(const std::string& file, const uint8_t* data, int blocks) {
    CardSave s;
    s.file = file;
    s.blocks = blocks;
    s.data.assign(data, data + blocks * kBlock);
    s.serial = save_serial(file);
    if (s.data.size() >= 4 + 64 && s.data[0] == 'S' && s.data[1] == 'C') s.title = sjis_title(&s.data[4], 64);
    if (s.title.empty()) s.title = file;
    return s;
}

// Vacía, igual que una tarjeta nueva de la consola (mismo formato que psxrecomp/runtime
// memcard.c, que lo copió de DuckStation).
std::vector<uint8_t> blank_card() {
    std::vector<uint8_t> d(kCardSize, 0xFF);
    std::fill(d.begin(), d.begin() + kFrame, 0);
    d[0] = 'M';
    d[1] = 'C';
    d[0x7F] = frame_checksum(&d[0]);
    for (int s = 1; s <= 15; ++s) {
        uint8_t* f = &d[s * kFrame];
        std::fill(f, f + kFrame, 0);
        f[0] = kFree;
        f[8] = f[9] = 0xFF;
        f[0x7F] = frame_checksum(f);
    }
    for (int s = 16; s <= 35; ++s) {
        uint8_t* f = &d[s * kFrame];
        std::fill(f, f + kFrame, 0);
        f[0] = f[1] = f[2] = f[3] = 0xFF;
        f[8] = f[9] = 0xFF;
        f[0x7F] = frame_checksum(f);
    }
    for (int s = 36; s <= 62; ++s) std::fill(&d[s * kFrame], &d[s * kFrame] + kFrame, 0);
    std::copy(d.begin(), d.begin() + kFrame, d.begin() + 63 * kFrame);
    return d;
}

// Bloques (1-15) de la partida que empieza en `first`, siguiendo la cadena del directorio.
std::vector<int> chain(const uint8_t* card, int first) {
    std::vector<int> out{first};
    unsigned next = u16(card + first * kFrame + 8);
    while (next != 0xFFFF && out.size() < 15) {
        const int b = (int)next + 1;
        if (b < 1 || b > 15 || std::find(out.begin(), out.end(), b) != out.end()) break;
        const uint8_t st = card[b * kFrame];
        if (st != kMiddle && st != kLast) break;
        out.push_back(b);
        next = u16(card + b * kFrame + 8);
    }
    return out;
}

void parse_card(const uint8_t* card, std::vector<CardSave>& out) {
    for (int i = 1; i < 16; ++i) {
        const uint8_t* e = card + i * kFrame;
        if (e[0] != kFirst) continue;
        const std::vector<int> blocks = chain(card, i);
        std::vector<uint8_t> data;
        for (int b : blocks) data.insert(data.end(), card + b * kBlock, card + (b + 1) * kBlock);
        out.push_back(make_save(name_at(e + 0x0A), data.data(), (int)blocks.size()));
    }
}

void free_entry(uint8_t* card, int b) {
    uint8_t* f = card + b * kFrame;
    std::fill(f, f + kFrame, 0);
    f[0] = kFree;
    f[8] = f[9] = 0xFF;
    f[0x7F] = frame_checksum(f);
}

bool write_file(const fs::path& p, const std::vector<uint8_t>& d, std::string& error) {
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(d.data()), (std::streamsize)d.size());
    if (!out) error = T("No se pudo escribir el archivo.");
    return (bool)out;
}

std::string stamp() {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y%m%d-%H%M%S", &tm);
    return buf;
}

}  // namespace

std::string save_serial(const std::string& file) {
    // Norma de Sony: 'B' + región (A=América, E=Europa, I=Japón) + serial de 10 + nombre.
    if (file.size() < 12 || file[0] != 'B') return {};
    std::string s = file.substr(2, 10);
    if (s.size() != 10 || s[4] != '-') return {};
    return s;
}

bool read_save_source(const fs::path& path, std::vector<CardSave>& out, std::string& error) {
    out.clear();
    std::vector<uint8_t> d;
    if (!read_file(path, d)) {
        error = T("No se pudo abrir el archivo.");
        return false;
    }
    // Tarjeta completa, sola o con cabecera delante (.gme, .vgs, .mem...).
    if (d.size() >= kCardSize) {
        const size_t off = d.size() - kCardSize;
        if (d[off] == 'M' && d[off + 1] == 'C') {
            parse_card(&d[off], out);
            if (out.empty()) error = T("La memory card no tiene partidas.");
            return !out.empty();
        }
    }
    // Partida suelta .mcs: entrada de directorio + bloques.
    if (d.size() >= kFrame + kBlock && (d.size() - kFrame) % kBlock == 0 && d[0] == kFirst) {
        const int blocks = (int)((d.size() - kFrame) / kBlock);
        if (blocks <= 15 && d[kFrame] == 'S' && d[kFrame + 1] == 'C') {
            out.push_back(make_save(name_at(&d[0x0A]), &d[kFrame], blocks));
            return true;
        }
    }
    // Partida suelta .psv (PS3).
    constexpr size_t kPsvData = 0x84;
    if (d.size() >= kPsvData + kBlock && std::memcmp(d.data(), "\0VSP", 4) == 0 &&
        (d.size() - kPsvData) % kBlock == 0 && d[kPsvData] == 'S' && d[kPsvData + 1] == 'C') {
        const int blocks = (int)((d.size() - kPsvData) / kBlock);
        const std::string name = name_at(&d[0x64]);
        if (blocks <= 15 && !save_serial(name).empty()) {
            out.push_back(make_save(name, &d[kPsvData], blocks));
            return true;
        }
    }
    error = T("No reconozco este archivo como memory card ni como partida de PS1.");
    return false;
}

std::vector<std::string> card_save_names(const fs::path& card) {
    std::vector<std::string> names;
    std::vector<uint8_t> d;
    if (!read_file(card, d) || d.size() != kCardSize || d[0] != 'M' || d[1] != 'C') return names;
    for (int i = 1; i < 16; ++i)
        if (d[i * kFrame] == kFirst) names.push_back(name_at(&d[i * kFrame + 0x0A]));
    return names;
}

bool import_saves(const fs::path& card, const std::vector<const CardSave*>& saves, bool replace,
                  std::string& report, std::string& error) {
    report.clear();
    std::error_code ec;
    std::vector<uint8_t> d;
    const bool existed = fs::exists(card, ec);
    if (existed) {
        if (!read_file(card, d) || d.size() != kCardSize || d[0] != 'M' || d[1] != 'C') {
            error = T("La memory card del juego no tiene el formato esperado; no la toco.");
            return false;
        }
        // Respaldo antes de cambiar nada.
        const fs::path dir = card.parent_path() / "respaldos";
        fs::create_directories(dir, ec);
        const fs::path bak = dir / (card.stem().string() + "-" + stamp() + ".mcd");
        fs::copy_file(card, bak, fs::copy_options::overwrite_existing, ec);
        if (ec) {
            error = T("No se pudo respaldar la memory card: ") + ec.message();
            return false;
        }
        report += T("Respaldo: respaldos/") + bak.filename().string() + "\n";
    } else {
        d = blank_card();
        fs::create_directories(card.parent_path(), ec);
    }

    int done = 0;
    for (const CardSave* s : saves) {
        // ¿Ya hay una partida con ese nombre?
        int old = -1;
        for (int i = 1; i < 16; ++i)
            if (d[i * kFrame] == kFirst && name_at(&d[i * kFrame + 0x0A]) == s->file) old = i;
        if (old >= 0) {
            if (!replace) {
                report += T("Saltada (ya estaba): ") + s->title + "\n";
                continue;
            }
            for (int b : chain(d.data(), old)) free_entry(d.data(), b);
        }
        std::vector<int> free;
        for (int i = 1; i < 16 && (int)free.size() < s->blocks; ++i) {
            const uint8_t st = d[i * kFrame];
            if (st == kFree || (st >= 0xA1 && st <= 0xA3)) free.push_back(i);
        }
        if ((int)free.size() < s->blocks) {
            report += T("No cabe (") + std::to_string(s->blocks) + T(" bloques): ") + s->title + "\n";
            continue;
        }
        const int n = s->blocks;
        for (int k = 0; k < n; ++k) {
            const int b = free[k];
            uint8_t* f = &d[b * kFrame];
            std::fill(f, f + kFrame, 0);
            f[0] = k == 0 ? kFirst : (k == n - 1 ? kLast : kMiddle);
            if (k == 0) {
                const unsigned size = (unsigned)(n * kBlock);
                f[4] = size & 0xFF;
                f[5] = (size >> 8) & 0xFF;
                f[6] = (size >> 16) & 0xFF;
                std::memcpy(f + 0x0A, s->file.data(), std::min<size_t>(s->file.size(), 20));
            }
            const unsigned next = k < n - 1 ? (unsigned)(free[k + 1] - 1) : 0xFFFF;
            f[8] = next & 0xFF;
            f[9] = (next >> 8) & 0xFF;
            f[0x7F] = frame_checksum(f);
            std::copy(s->data.begin() + k * kBlock, s->data.begin() + (k + 1) * kBlock, d.begin() + b * kBlock);
        }
        report += (old >= 0 ? T("Reemplazada: ") : T("Importada: ")) + s->title + "\n";
        ++done;
    }
    if (done == 0) {
        error = T("No se importó ninguna partida.");
        if (!report.empty()) error += "\n" + report;
        return false;
    }
    // Escritura segura: archivo temporal y después reemplazo.
    const fs::path tmp = card.string() + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(d.data()), (std::streamsize)d.size());
        if (!out) {
            error = T("No se pudo escribir la memory card.");
            return false;
        }
    }
    fs::rename(tmp, card, ec);
    if (ec) {
        fs::remove(tmp, ec);
        error = T("No se pudo reemplazar la memory card: ") + ec.message();
        return false;
    }
    return true;
}

bool export_card(const fs::path& card, const fs::path& out, std::string& error) {
    std::vector<uint8_t> d;
    if (!read_file(card, d) || d.size() != kCardSize || d[0] != 'M' || d[1] != 'C') {
        error = T("La memory card del juego no tiene el formato esperado.");
        return false;
    }
    std::string ext = out.extension().string();
    for (char& c : ext) c = (char)std::tolower((unsigned char)c);
    // shortcut: cabeceras .gme/.vgs según el diseño de MemcardRex, probadas solo con nuestro
    // lector; si algún programa las rechaza, revisar contra su código.
    std::vector<uint8_t> head;
    if (ext == ".gme") {
        head.assign(0xF40, 0);
        std::memcpy(head.data(), "123-456-STD", 11);
        head[18] = 1;
        head[20] = 1;
        head[21] = 'M';
        for (int i = 0; i < 15; ++i) {
            head[22 + i] = d[(i + 1) * kFrame];
            head[38 + i] = d[(i + 1) * kFrame + 8];
        }
    } else if (ext == ".vgs") {
        head.assign(64, 0);
        std::memcpy(head.data(), "VgsM", 4);
        head[4] = head[8] = head[12] = 1;
        head[17] = 2;
    }
    d.insert(d.begin(), head.begin(), head.end());
    return write_file(out, d, error);
}

bool export_save(const CardSave& s, const fs::path& out, std::string& error) {
    std::vector<uint8_t> d(kFrame, 0);
    d[0] = kFirst;
    const unsigned size = (unsigned)(s.blocks * kBlock);
    d[4] = size & 0xFF;
    d[5] = (size >> 8) & 0xFF;
    d[6] = (size >> 16) & 0xFF;
    d[8] = d[9] = 0xFF;
    std::memcpy(&d[0x0A], s.file.data(), std::min<size_t>(s.file.size(), 20));
    d[0x7F] = frame_checksum(d.data());
    d.insert(d.end(), s.data.begin(), s.data.end());
    return write_file(out, d, error);
}
