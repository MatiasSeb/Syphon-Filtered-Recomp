// Tests del importador de partidas (launcher/src/memcard_io). Usa tarjetas y partidas
// sintéticas: no depende de los discos ni de partidas reales.
#include "memcard_io.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// El launcher la define en game_settings.cpp; aquí basta con algo determinista.
std::string sjis_title(const unsigned char* p, size_t n) {
    std::string s;
    for (size_t i = 0; i < n && p[i] >= 0x20 && p[i] < 0x7F; ++i) s += (char)p[i];
    return s;
}

static int failures = 0;
#define CHECK(c)                                                         \
    do {                                                                 \
        if (!(c)) {                                                      \
            std::fprintf(stderr, "FALLO %s:%d: %s\n", __FILE__, __LINE__, #c); \
            ++failures;                                                  \
        }                                                                \
    } while (0)

static const size_t kCard = 0x20000, kBlock = 0x2000, kFrame = 0x80;

static uint8_t xsum(const uint8_t* f) {
    uint8_t x = 0;
    for (size_t i = 0; i < kFrame - 1; ++i) x ^= f[i];
    return x;
}

// Datos de una partida: cabecera "SC" + título ASCII + relleno con un patrón propio.
static std::vector<uint8_t> save_data(int blocks, const char* title, uint8_t seed) {
    std::vector<uint8_t> d(blocks * kBlock);
    for (size_t i = 0; i < d.size(); ++i) d[i] = (uint8_t)(seed + i * 7);
    d[0] = 'S';
    d[1] = 'C';
    std::memset(&d[4], 0, 64);
    std::memcpy(&d[4], title, std::strlen(title));
    return d;
}

static void write(const fs::path& p, const std::vector<uint8_t>& d) {
    std::ofstream(p, std::ios::binary).write((const char*)d.data(), (std::streamsize)d.size());
}

// Partida suelta .mcs: entrada de directorio + bloques.
static std::vector<uint8_t> mcs(const std::string& name, const std::vector<uint8_t>& data) {
    std::vector<uint8_t> f(kFrame, 0);
    f[0] = 0x51;
    const unsigned size = (unsigned)data.size();
    f[4] = size & 0xFF;
    f[5] = (size >> 8) & 0xFF;
    f[6] = (size >> 16) & 0xFF;
    f[8] = f[9] = 0xFF;
    std::memcpy(&f[0x0A], name.data(), name.size());
    f[0x7F] = xsum(f.data());
    f.insert(f.end(), data.begin(), data.end());
    return f;
}

static std::vector<uint8_t> read(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

int main() {
    const fs::path dir = fs::temp_directory_path() / "sfc_test_memcard_io";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);

    CHECK(save_serial("BASCUS-94451WILL LAU") == "SCUS-94451");
    CHECK(save_serial("BESLES-12345X") == "SLES-12345");
    CHECK(save_serial("hola").empty());

    // 1. .mcs de 2 bloques -> tarjeta nueva (se crea formateada).
    const auto d2 = save_data(2, "PARTIDA DOS", 3);
    write(dir / "dos.mcs", mcs("BASCUS-94451DOS", d2));
    std::vector<CardSave> src;
    std::string err, rep;
    CHECK(read_save_source(dir / "dos.mcs", src, err));
    CHECK(src.size() == 1 && src[0].blocks == 2 && src[0].serial == "SCUS-94451");
    CHECK(src[0].title == "PARTIDA DOS");
    const fs::path card = dir / "saves" / "card1.mcd";
    CHECK(import_saves(card, {&src[0]}, false, rep, err));
    std::vector<uint8_t> c = read(card);
    CHECK(c.size() == kCard && c[0] == 'M' && c[1] == 'C');
    for (int i = 0; i < 64; ++i) CHECK(xsum(&c[i * kFrame]) == c[i * kFrame + 0x7F] || (i >= 36 && i <= 62));

    // 2. Releer la tarjeta: la partida sale igual byte a byte.
    std::vector<CardSave> back;
    CHECK(read_save_source(card, back, err));
    CHECK(back.size() == 1 && back[0].data == d2 && back[0].file == "BASCUS-94451DOS");

    // 3. La misma partida otra vez: sin reemplazar se salta; con reemplazar se reemplaza.
    CHECK(!import_saves(card, {&src[0]}, false, rep, err));
    CHECK(import_saves(card, {&src[0]}, true, rep, err));
    CHECK(card_save_names(card).size() == 1);
    CHECK(fs::exists(dir / "saves" / "respaldos"));

    // 4. Tarjeta con cabecera delante (.gme): se encuentra en los últimos 128 KB.
    {
        std::ofstream out(dir / "x.gme", std::ios::binary);
        const std::vector<uint8_t> head(3904, 0x55);
        out.write((const char*)head.data(), (std::streamsize)head.size());
        out.write((const char*)c.data(), (std::streamsize)c.size());
    }
    std::vector<CardSave> g;
    CHECK(read_save_source(dir / "x.gme", g, err) && g.size() == 1 && g[0].data == d2);

    // 5. Llenar la tarjeta: 15 bloques; la que no cabe se informa y no rompe nada.
    std::vector<std::vector<uint8_t>> keep;
    for (int k = 0; k < 7; ++k) {
        keep.push_back(save_data(2, "RELLENO", (uint8_t)(10 + k)));
        CardSave s;
        s.file = "BASCUS-94451R" + std::to_string(k);
        s.blocks = 2;
        s.data = keep.back();
        const bool ok = import_saves(card, {&s}, false, rep, err);
        CHECK(ok == (k < 6));   // 2 + 6*2 = 14 bloques; el séptimo (2 más) no cabe
    }
    std::vector<CardSave> full;
    CHECK(read_save_source(card, full, err) && full.size() == 7);
    for (const CardSave& s : full)
        if (s.file == "BASCUS-94451DOS") CHECK(s.data == d2);

    // 7. Exportar: la tarjeta en cada formato y una partida .mcs se vuelven a leer iguales.
    for (const char* ext : {".mcr", ".srm", ".gme", ".vgs"}) {
        const fs::path out = dir / (std::string("exp") + ext);
        CHECK(export_card(card, out, err));
        std::vector<CardSave> again;
        CHECK(read_save_source(out, again, err) && again.size() == full.size());
    }
    CHECK(read(dir / "exp.gme").size() == 0xF40 + kCard && read(dir / "exp.vgs").size() == 64 + kCard);
    CHECK(export_save(full[0], dir / "una.mcs", err));
    std::vector<CardSave> one;
    CHECK(read_save_source(dir / "una.mcs", one, err) && one.size() == 1 && one[0].data == full[0].data &&
          one[0].file == full[0].file);

    // 6. Archivo que no es tarjeta ni partida.
    write(dir / "malo.bin", std::vector<uint8_t>(100, 1));
    std::vector<CardSave> none;
    CHECK(!read_save_source(dir / "malo.bin", none, err) && !err.empty());

    fs::remove_all(dir, ec);
    if (failures) {
        std::fprintf(stderr, "%d fallo(s)\n", failures);
        return 1;
    }
    std::puts("test_memcard_io: OK");
    return 0;
}
