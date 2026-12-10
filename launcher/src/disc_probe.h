// Lectura del serial de un disco PS1 (cue/bin) desde SYSTEM.CNF.
// Misma lógica que tools/verify_discs.py: ISO9660 -> SYSTEM.CNF -> línea BOOT.
#pragma once

#include <string>

struct DiscProbe {
    bool file_found = false;   // el .cue (y su .bin) existen
    bool readable = false;     // se pudo leer el ISO9660 y SYSTEM.CNF
    std::string serial;        // p. ej. "SCUS-94240" (vacío si no se pudo leer)
    std::string error;         // motivo legible si algo falló
};

DiscProbe probe_disc(const std::string& cue_path_utf8);
