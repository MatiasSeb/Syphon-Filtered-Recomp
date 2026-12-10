#include "disc_probe.h"
#include "i18n.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace fs = std::filesystem;

namespace {

fs::path utf8_path(const std::string& s) {
    return fs::path(std::u8string(s.begin(), s.end()));
}

struct Track {
    fs::path bin;
    int sector_size = 2352;   // bytes por sector en el .bin
    int data_offset = 24;     // MODE2/2352 (form 1): 12 sync + 4 header + 8 subheader
};

bool parse_cue(const fs::path& cue, Track& out, std::string& err) {
    std::ifstream in(cue);
    if (!in) { err = T("no se puede abrir el .cue"); return false; }
    std::string line, bin_name;
    bool have_track = false;
    while (std::getline(in, line)) {
        std::string up = line;
        std::transform(up.begin(), up.end(), up.begin(),
                       [](unsigned char c) { return (char)std::toupper(c); });
        const auto first = up.find_first_not_of(" \t");
        if (first == std::string::npos) continue;
        if (up.compare(first, 5, "FILE ") == 0 && bin_name.empty()) {
            const auto q1 = line.find('"');
            const auto q2 = line.rfind('"');
            if (q1 != std::string::npos && q2 > q1)
                bin_name = line.substr(q1 + 1, q2 - q1 - 1);
        } else if (up.compare(first, 6, "TRACK ") == 0 && !have_track) {
            have_track = true;
            if (up.find("MODE1/2048") != std::string::npos) {
                out.sector_size = 2048; out.data_offset = 0;
            } else if (up.find("MODE1/2352") != std::string::npos) {
                out.sector_size = 2352; out.data_offset = 16;
            } else {
                out.sector_size = 2352; out.data_offset = 24;
            }
        }
    }
    if (bin_name.empty()) { err = T("el .cue no nombra un .bin"); return false; }
    out.bin = cue.parent_path() / utf8_path(bin_name);
    return true;
}

bool read_sector(std::ifstream& bin, const Track& t, uint32_t lba,
                 std::vector<uint8_t>& out) {
    out.assign(2048, 0);
    bin.clear();
    bin.seekg((std::streamoff)lba * t.sector_size + t.data_offset);
    bin.read(reinterpret_cast<char*>(out.data()), 2048);
    return (size_t)bin.gcount() == 2048;
}

uint32_t le32(const uint8_t* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

// "cdrom:\SCUS_942.40;1" -> "SCUS-94240"
std::string serial_from_boot(const std::string& cnf) {
    std::istringstream ss(cnf);
    std::string line;
    while (std::getline(ss, line)) {
        std::string up = line;
        std::transform(up.begin(), up.end(), up.begin(),
                       [](unsigned char c) { return (char)std::toupper(c); });
        if (up.rfind("BOOT", 0) != 0) continue;
        auto start = up.find_last_of("\\:/");
        if (start == std::string::npos) continue;
        std::string name = up.substr(start + 1);
        name = name.substr(0, name.find_first_of(";\r\n \t"));
        std::string serial;
        for (char c : name) {
            if (c == '_') serial += '-';
            else if (c != '.') serial += c;
        }
        return serial;
    }
    return {};
}

}  // namespace

DiscProbe probe_disc(const std::string& cue_path_utf8) {
    DiscProbe r;
    if (cue_path_utf8.empty()) { r.error = T("sin ruta de disco"); return r; }
    const fs::path cue = utf8_path(cue_path_utf8);
    std::error_code ec;
    if (!fs::exists(cue, ec)) { r.error = T("no se encuentra el .cue"); return r; }

    Track t;
    if (!parse_cue(cue, t, r.error)) return r;
    if (!fs::exists(t.bin, ec)) { r.error = T("no se encuentra el .bin"); return r; }
    r.file_found = true;

    std::ifstream bin(t.bin, std::ios::binary);
    if (!bin) { r.error = T("no se puede abrir el .bin"); return r; }
    std::vector<uint8_t> s;
    if (!read_sector(bin, t, 16, s) || std::string((char*)&s[1], 5) != "CD001") {
        r.error = T("no es un disco ISO9660 de PS1"); return r;
    }
    const uint32_t root_lba = le32(&s[156 + 2]);
    const uint32_t root_size = le32(&s[156 + 10]);

    std::string cnf;
    const uint32_t sectors = std::min<uint32_t>((root_size + 2047) / 2048, 16);
    for (uint32_t i = 0; i < sectors && cnf.empty(); ++i) {
        std::vector<uint8_t> dir;
        if (!read_sector(bin, t, root_lba + i, dir)) break;
        size_t off = 0;
        while (off < 2048) {
            const uint8_t len = dir[off];
            if (len == 0) break;  // resto del sector vacío
            if (off + len > 2048) break;
            const uint8_t name_len = dir[off + 32];
            std::string name((char*)&dir[off + 33], name_len);
            std::transform(name.begin(), name.end(), name.begin(),
                           [](unsigned char c) { return (char)std::toupper(c); });
            if (name.rfind("SYSTEM.CNF", 0) == 0) {
                const uint32_t lba = le32(&dir[off + 2]);
                const uint32_t size = std::min<uint32_t>(le32(&dir[off + 10]), 2048);
                std::vector<uint8_t> f;
                if (read_sector(bin, t, lba, f))
                    cnf.assign((char*)f.data(), size);
                break;
            }
            off += len;
        }
    }
    if (cnf.empty()) { r.error = T("el disco no tiene SYSTEM.CNF"); return r; }
    r.serial = serial_from_boot(cnf);
    r.readable = !r.serial.empty();
    if (!r.readable) r.error = T("SYSTEM.CNF sin línea BOOT");
    return r;
}
