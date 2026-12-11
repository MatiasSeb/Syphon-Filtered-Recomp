// Importar y exportar partidas de memory card de PS1 (formato estándar de la consola).
//
// Una memory card son 128 KB: 16 bloques de 8 KB. El bloque 0 es el índice (cabecera "MC"
// y 15 entradas de directorio de 128 bytes, una por bloque de datos); los bloques 1-15
// guardan las partidas, que pueden ocupar varios bloques encadenados.
//
// Archivos que se leen:
//   - Tarjeta completa: .mcd/.mcr/.mc/.srm/.ps/.ddf (DuckStation, ePSXe, Mednafen,
//     RetroArch...) y las que traen cabecera delante (.gme de DexDrive, .vgs/.mem):
//     se busca la tarjeta en los últimos 128 KB del archivo.
//   - Partida suelta .mcs (MemcardRex, PSXGameEdit): entrada de directorio de 128 bytes
//     + los bloques de la partida.
//   - Partida suelta .psv (PS3): se acepta solo si la cabecera calza (nombre en 0x64,
//     datos "SC" en 0x84).
// No se leen save states de emuladores: son fotos internas de cada emulador, no partidas.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

struct CardSave {
    std::string file;     // nombre en la tarjeta, p. ej. "BASCUS-94240S1-0"
    std::string title;    // título que muestra la consola
    std::string serial;   // "SCUS-94240" (sacado del nombre), vacío si no sigue la norma
    int blocks = 0;
    std::vector<uint8_t> data;   // blocks * 8192 bytes
};

// Partidas de un archivo de tarjeta o de partida suelta. false + error si no se reconoce.
bool read_save_source(const std::filesystem::path& path, std::vector<CardSave>& out, std::string& error);

// "BASCUS-94240..." -> "SCUS-94240".
std::string save_serial(const std::string& file);

// Copia `saves` a la tarjeta `card` (si no existe, se crea vacía). Antes guarda una copia
// de la tarjeta en <carpeta>/respaldos/. Una partida con el mismo nombre que otra ya
// guardada la reemplaza solo si `replace` es true; si no, se salta. Devuelve false si no
// cupo ninguna o si falló la escritura. `report` dice qué se hizo, para el jugador.
bool import_saves(const std::filesystem::path& card, const std::vector<const CardSave*>& saves, bool replace,
                  std::string& report, std::string& error);

// Exporta la tarjeta según la extensión de `out`: .gme (DexDrive) y .vgs (Connectix) con
// su cabecera; cualquier otra (.mcr, .mcd, .srm...) es la tarjeta tal cual.
bool export_card(const std::filesystem::path& card, const std::filesystem::path& out, std::string& error);

// Partida suelta .mcs (entrada de directorio + bloques), la que leen MemcardRex y otros.
bool export_save(const CardSave& s, const std::filesystem::path& out, std::string& error);

// Nombres de las partidas que ya hay en la tarjeta (vacío si no existe).
std::vector<std::string> card_save_names(const std::filesystem::path& card);

// Título de partida en Shift-JIS de ancho completo -> texto (definido en game_settings.cpp).
std::string sjis_title(const unsigned char* p, size_t n);
