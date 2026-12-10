// Lector/editor mínimo de TOML para los archivos de configuración de los juegos
// (game.toml, settings.toml, mods/state.toml). No es un parser completo: alcanza para
// tablas, [[tablas de array]], cadenas, números, booleanos y arrays de cadenas, y edita
// claves en su lugar conservando comentarios y el resto del archivo.
#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace tl {

// tabla -> clave -> valor crudo. Las [[tablas de array]] se numeran "x#0", "x#1", ...
using Toml = std::map<std::string, std::map<std::string, std::string>>;

std::string trim(const std::string& s);
std::string strip_comment(const std::string& line);
std::string toml_string(const std::string& raw);            // "a" / 'a' -> a
std::vector<std::string> toml_array(const std::string& raw); // ["a","b"] -> {a,b}
std::string quote(const std::string& s);                     // a -> "a"

Toml read_toml(const std::filesystem::path& file);
std::string get(const Toml& t, const std::string& table, const std::string& key);
bool get_bool(const Toml& t, const std::string& table, const std::string& key, bool fallback);
int get_int(const Toml& t, const std::string& table, const std::string& key, int fallback);
float get_float(const Toml& t, const std::string& table, const std::string& key, float fallback);
std::string get_str(const Toml& t, const std::string& table, const std::string& key,
                    const std::string& fallback);
std::string read_first_line(const std::filesystem::path& file);

// Reemplaza `key = value` dentro de [section] (o lo agrega al final de la sección; si la
// sección no existe, la agrega al final del archivo). `value` va tal cual (ya citado si
// es cadena). Escribe a un temporal y renombra.
bool set_keys(const std::filesystem::path& file, const std::string& section,
              const std::vector<std::pair<std::string, std::string>>& kv);

// Lee/escribe un archivo de líneas completo (para formatos tipo INI).
bool read_lines(const std::filesystem::path& file, std::vector<std::string>& lines);
bool write_lines(const std::filesystem::path& file, const std::vector<std::string>& lines);

}  // namespace tl
