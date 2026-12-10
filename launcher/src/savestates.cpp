#include "savestates.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <fstream>

namespace fs = std::filesystem;

namespace {

// "state_8001E5B8_disc2_slot03.pst" -> slot 3, disc 2. false si no es un guardado.
bool parse_name(const std::string& name, int& slot, int& disc) {
    if (name.rfind("state_", 0) != 0 || name.size() < 16) return false;
    if (name.compare(name.size() - 4, 4, ".pst") != 0) return false;
    const size_t s = name.rfind("_slot");
    if (s == std::string::npos || s + 5 >= name.size() - 4) return false;
    const std::string num = name.substr(s + 5, name.size() - 4 - (s + 5));
    if (num.empty() || num.size() > 3 ||
        !std::all_of(num.begin(), num.end(), [](char c) { return c >= '0' && c <= '9'; }))
        return false;
    slot = std::stoi(num);
    disc = 0;
    const size_t d = name.find("_disc");
    if (d != std::string::npos && d < s) {
        const std::string dn = name.substr(d + 5, s - (d + 5));
        if (!dn.empty() && dn.size() <= 2 &&
            std::all_of(dn.begin(), dn.end(), [](char c) { return c >= '0' && c <= '9'; }))
            disc = std::stoi(dn);
    }
    return true;
}

long long unix_time(const fs::file_time_type& t) {
    using namespace std::chrono;
    const auto sys = time_point_cast<seconds>(t - fs::file_time_type::clock::now() +
                                              system_clock::now());
    return (long long)sys.time_since_epoch().count();
}

}  // namespace

std::vector<SaveState> list_save_states(const fs::path& saves_dir) {
    std::vector<SaveState> out;
    std::error_code ec;
    if (!fs::is_directory(saves_dir, ec)) return out;
    for (fs::recursive_directory_iterator it(saves_dir, ec), end; !ec && it != end;
         it.increment(ec)) {
        if (it.depth() > 2) { it.disable_recursion_pending(); continue; }
        if (!it->is_regular_file(ec)) continue;
        SaveState s;
        if (!parse_name(it->path().filename().string(), s.slot, s.disc)) continue;
        if (it->file_size(ec) == 0) continue;
        s.file = it->path();
        s.thumb = it->path();
        s.thumb.replace_extension(".thumb");
        s.when = unix_time(it->last_write_time(ec));
        out.push_back(s);
    }
    std::sort(out.begin(), out.end(), [](const SaveState& a, const SaveState& b) {
        return a.disc != b.disc ? a.disc < b.disc : a.slot < b.slot;
    });
    return out;
}

bool load_state_thumb(const fs::path& thumb, std::vector<unsigned char>& rgba, int& w, int& h) {
    std::ifstream in(thumb, std::ios::binary);
    if (!in) return false;
    unsigned char hdr[12];
    if (!in.read((char*)hdr, sizeof hdr) || std::memcmp(hdr, "PSTH", 4) != 0) return false;
    uint32_t tw, th;
    std::memcpy(&tw, hdr + 4, 4);
    std::memcpy(&th, hdr + 8, 4);
    if (tw == 0 || th == 0 || tw > 1024 || th > 1024) return false;
    std::vector<unsigned char> argb((size_t)tw * th * 4);
    if (!in.read((char*)argb.data(), (std::streamsize)argb.size())) return false;
    rgba.resize(argb.size());
    for (size_t i = 0; i < argb.size(); i += 4) {   // u32 ARGB little-endian = B,G,R,A
        rgba[i + 0] = argb[i + 2];
        rgba[i + 1] = argb[i + 1];
        rgba[i + 2] = argb[i + 0];
        rgba[i + 3] = 255;
    }
    w = (int)tw;
    h = (int)th;
    return true;
}

bool delete_save_state(const SaveState& s) {
    std::error_code ec;
    fs::remove(s.thumb, ec);
    return fs::remove(s.file, ec) && !ec;
}
