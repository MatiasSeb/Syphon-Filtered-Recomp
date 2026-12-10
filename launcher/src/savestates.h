// Guardados rápidos del runtime (menú F7 del juego): psxrecomp los escribe en
// <saves>/<bios>/state_<entry>[_disc<N>]_slot<NN>.pst, con una miniatura .thumb al lado
// (cabecera "PSTH" + ancho + alto, luego píxeles ARGB de 32 bits). El launcher solo los
// lista, muestra y borra; cargarlos sigue siendo cosa del juego (F7).
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

struct SaveState {
    std::filesystem::path file;    // .pst
    std::filesystem::path thumb;   // .thumb (puede no existir)
    int slot = 0;                  // 0-based, como en el runtime
    int disc = 0;                  // 0 = juego de un disco; 1, 2... = disco
    long long when = 0;            // fecha de modificación (unix)
};

// Todos los .pst bajo `saves_dir` (en cualquier subcarpeta de BIOS), ordenados por
// disco y ranura.
std::vector<SaveState> list_save_states(const std::filesystem::path& saves_dir);

// Miniatura en RGBA 8 bits; false si no hay o está dañada.
bool load_state_thumb(const std::filesystem::path& thumb, std::vector<unsigned char>& rgba,
                      int& w, int& h);

// Borra el .pst y su .thumb.
bool delete_save_state(const SaveState& s);
