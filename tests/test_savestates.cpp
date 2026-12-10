// Tests de la lista de guardados rápidos (launcher/src/savestates), con archivos sintéticos.
#include "savestates.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

namespace fs = std::filesystem;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FALLO %s:%d: %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

static void put(const fs::path& p, const std::vector<unsigned char>& d) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary).write((const char*)d.data(), (std::streamsize)d.size());
}

int main() {
    const fs::path dir = fs::temp_directory_path() / "sfc_test_savestates";
    std::error_code ec;
    fs::remove_all(dir, ec);
    const fs::path bios = dir / "openbios";
    put(bios / "state_800F8598_disc2_slot03.pst", {1, 2, 3});
    put(bios / "state_800F8598_disc1_slot10.pst", {1});
    put(bios / "state_800F8598_slot00.pst", {1});
    put(bios / "state_800F8598_slot01.pst", {});          // vacío: no cuenta
    put(bios / "card1.mcd", {1});                         // no es guardado
    put(bios / "state_800F8598_slotXX.pst", {1});         // nombre raro

    // Miniatura 2x1: un píxel rojo y uno azul (ARGB).
    std::vector<unsigned char> th = {'P', 'S', 'T', 'H', 2, 0, 0, 0, 1, 0, 0, 0};
    const uint32_t px[2] = {0xFFFF0000u, 0xFF0000FFu};
    th.resize(12 + 8);
    std::memcpy(th.data() + 12, px, 8);
    put(bios / "state_800F8598_slot00.thumb", th);

    const auto s = list_save_states(dir);
    CHECK(s.size() == 3);
    if (s.size() == 3) {
        CHECK(s[0].disc == 0 && s[0].slot == 0);
        CHECK(s[1].disc == 1 && s[1].slot == 10);
        CHECK(s[2].disc == 2 && s[2].slot == 3);
        CHECK(s[0].when > 0);

        std::vector<unsigned char> rgba;
        int w = 0, h = 0;
        CHECK(load_state_thumb(s[0].thumb, rgba, w, h) && w == 2 && h == 1);
        CHECK(rgba.size() == 8 && rgba[0] == 255 && rgba[1] == 0 && rgba[2] == 0);
        CHECK(rgba[4] == 0 && rgba[5] == 0 && rgba[6] == 255);
        CHECK(!load_state_thumb(s[1].thumb, rgba, w, h));   // sin miniatura

        CHECK(delete_save_state(s[0]));
        CHECK(!fs::exists(s[0].file) && !fs::exists(s[0].thumb));
        CHECK(list_save_states(dir).size() == 2);
    }
    CHECK(list_save_states(dir / "no-existe").empty());

    fs::remove_all(dir, ec);
    if (failures) { std::fprintf(stderr, "%d fallo(s)\n", failures); return 1; }
    std::puts("test_savestates: OK");
    return 0;
}
