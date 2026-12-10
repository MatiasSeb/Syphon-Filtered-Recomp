#include "toml_lite.h"

#include <algorithm>
#include <fstream>

namespace fs = std::filesystem;

namespace tl {

std::string trim(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    const auto b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::string toml_string(const std::string& v) {
    if (v.size() >= 2 && v.front() == '\'' && v.back() == '\'')
        return v.substr(1, v.size() - 2);
    if (v.size() < 2 || v.front() != '"') return v;
    std::string out;
    for (size_t i = 1; i + 1 < v.size(); ++i) {
        if (v[i] == '\\' && i + 2 < v.size()) {
            const char n = v[++i];
            out += (n == 'n') ? '\n' : (n == 't') ? '\t' : n;
        } else {
            out += v[i];
        }
    }
    return out;
}

std::string quote(const std::string& s) {
    std::string out = "\"";
    for (char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out + "\"";
}

std::string strip_comment(const std::string& line) {
    bool in_str = false;
    char q = 0;
    for (size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (in_str) {
            if (c == '\\' && q == '"') { ++i; continue; }
            if (c == q) in_str = false;
        } else if (c == '"' || c == '\'') {
            in_str = true; q = c;
        } else if (c == '#') {
            return line.substr(0, i);
        }
    }
    return line;
}

std::vector<std::string> toml_array(const std::string& v) {
    std::vector<std::string> out;
    std::string cur;
    bool in_str = false;
    char q = 0;
    for (size_t i = 0; i < v.size(); ++i) {
        const char c = v[i];
        if (in_str) {
            cur += c;
            if (c == '\\' && q == '"' && i + 1 < v.size()) { cur += v[++i]; continue; }
            if (c == q) { in_str = false; out.push_back(toml_string(cur)); cur.clear(); }
        } else if (c == '"' || c == '\'') {
            in_str = true; q = c; cur = c;
        }
    }
    return out;
}

Toml read_toml(const fs::path& file) {
    Toml t;
    std::ifstream in(file);
    if (!in) return t;
    std::string line, table, pending_key, pending;
    std::map<std::string, int> array_counts;
    while (std::getline(in, line)) {
        line = trim(strip_comment(line));
        if (!pending_key.empty()) {
            pending += " " + line;
            if (line.find(']') != std::string::npos) {
                t[table][pending_key] = pending;
                pending_key.clear();
            }
            continue;
        }
        if (line.empty()) continue;
        if (line.rfind("[[", 0) == 0) {
            const std::string name = trim(line.substr(2, line.find("]]") - 2));
            table = name + "#" + std::to_string(array_counts[name]++);
            continue;
        }
        if (line.front() == '[') {
            table = trim(line.substr(1, line.find(']') - 1));
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = trim(line.substr(0, eq));
        const std::string val = trim(line.substr(eq + 1));
        if (!val.empty() && val.front() == '[' &&
            std::count(val.begin(), val.end(), '[') > std::count(val.begin(), val.end(), ']')) {
            pending_key = key;
            pending = val;
            continue;
        }
        t[table][key] = val;
    }
    return t;
}

std::string get(const Toml& t, const std::string& table, const std::string& key) {
    const auto it = t.find(table);
    if (it == t.end()) return {};
    const auto kv = it->second.find(key);
    return kv == it->second.end() ? std::string() : kv->second;
}

bool get_bool(const Toml& t, const std::string& table, const std::string& key, bool fallback) {
    const std::string v = get(t, table, key);
    if (v == "true") return true;
    if (v == "false") return false;
    return fallback;
}

int get_int(const Toml& t, const std::string& table, const std::string& key, int fallback) {
    const std::string v = get(t, table, key);
    try { return v.empty() ? fallback : std::stoi(v, nullptr, 0); } catch (...) { return fallback; }
}

float get_float(const Toml& t, const std::string& table, const std::string& key, float fallback) {
    const std::string v = get(t, table, key);
    try { return v.empty() ? fallback : std::stof(v); } catch (...) { return fallback; }
}

std::string get_str(const Toml& t, const std::string& table, const std::string& key,
                    const std::string& fallback) {
    const std::string v = get(t, table, key);
    return v.empty() ? fallback : toml_string(v);
}

std::string read_first_line(const fs::path& file) {
    std::ifstream in(file);
    std::string s;
    std::getline(in, s);
    return trim(s);
}

bool read_lines(const fs::path& file, std::vector<std::string>& lines) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return false;
    lines.clear();
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
    }
    return true;
}

bool write_lines(const fs::path& file, const std::vector<std::string>& lines) {
    // Conserva el fin de línea que ya tenía el archivo (CRLF o LF).
    const char* eol = "\n";
    {
        std::ifstream old(file, std::ios::binary);
        std::string first;
        if (old && std::getline(old, first) && !first.empty() && first.back() == '\r') eol = "\r\n";
    }
    const fs::path tmp = file.string() + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        for (const auto& l : lines) out << l << eol;
        if (!out) return false;
    }
    std::error_code ec;
    fs::rename(tmp, file, ec);
    return !ec;
}

bool set_keys(const fs::path& file, const std::string& section,
              const std::vector<std::pair<std::string, std::string>>& kv) {
    std::vector<std::string> lines;
    if (!read_lines(file, lines)) {   // archivo nuevo (p. ej. settings.toml de un build recién hecho)
        std::error_code ec;
        if (fs::exists(file, ec) || !fs::exists(file.parent_path(), ec)) return false;
        lines.clear();
    }

    size_t start = lines.size(), end = lines.size();
    for (size_t i = 0; i < lines.size(); ++i) {
        const std::string t = trim(strip_comment(lines[i]));
        if (start == lines.size()) {
            if (t == "[" + section + "]") start = i;
        } else if (!t.empty() && t.front() == '[') {
            end = i;
            break;
        }
    }
    if (start == lines.size()) {   // sección nueva al final
        if (!lines.empty() && !trim(lines.back()).empty()) lines.push_back("");
        lines.push_back("[" + section + "]");
        start = lines.size() - 1;
        end = lines.size();
    }
    size_t insert_at = end;
    while (insert_at > start + 1 && trim(lines[insert_at - 1]).empty()) --insert_at;

    for (const auto& [key, value] : kv) {
        bool done = false;
        for (size_t i = start + 1; i < end; ++i) {
            const std::string t = trim(strip_comment(lines[i]));
            const auto eq = t.find('=');
            if (eq != std::string::npos && trim(t.substr(0, eq)) == key) {
                // Conserva la alineación del archivo ("key   = value").
                const auto raw_eq = lines[i].find('=');
                lines[i] = lines[i].substr(0, raw_eq) + "= " + value;
                done = true;
                break;
            }
        }
        if (!done) {
            lines.insert(lines.begin() + (std::ptrdiff_t)insert_at, key + " = " + value);
            ++insert_at;
            ++end;
        }
    }
    return write_lines(file, lines);
}

}  // namespace tl
