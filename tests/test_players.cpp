// Versus local: la opción Jugadores se guarda en settings.toml [controller] y se vuelve a
// leer igual (save_players / load_game_settings).
#include "game_settings.h"
#include "toml_lite.h"

#include <cstdio>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FALLO %s:%d: %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

int main() {
    const fs::path root = fs::temp_directory_path() / "sfc_test_players";
    fs::remove_all(root);
    GameEntry g;
    g.project = root;
    g.build_dir = root / "build-release";
    fs::create_directories(g.build_dir);
    std::ofstream(g.build_dir / "psxrecomp_exe_name-psx-runtime.txt") << "x";   // marca de build
    // settings.toml de fábrica del runtime: jugador 1 teclado, jugador 2 nada.
    std::ofstream(g.build_dir / "settings.toml")
        << "[controller]\np1_device = \"keyboard\"\np1_mode   = \"analog\"\np2_device = \"none\"\n";
    CHECK(load_game_settings(g).controls.players == 0);

    for (int players = 0; players < 3; ++players) {
        std::string err;
        CHECK(save_players(g, players, err));
        CHECK(load_game_settings(g).controls.players == players);
        const tl::Toml st = tl::read_toml(g.build_dir / "settings.toml");
        CHECK(tl::get_str(st, "controller", "p1_device", "") == (players == 1 ? "keyboard" : "gamepad"));
        CHECK(tl::get_str(st, "controller", "p2_device", "") == (players == 0 ? "none" : "gamepad"));
        CHECK(tl::get_str(st, "controller", "p1_mode", "") == "digital");
    }
    fs::remove_all(root);
    if (failures) return 1;
    std::puts("test_players OK");
    return 0;
}
