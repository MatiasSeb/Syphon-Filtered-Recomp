// Tests del aviso de versión nueva (launcher/src/update_check): comparar versiones y leer
// la respuesta de la API de GitHub. Sin red.
#include "update_check.h"

#include <cstdio>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FALLO %s:%d: %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

int main() {
    CHECK(version_newer("v0.2.0", "0.1.1"));
    CHECK(version_newer("v0.1.10", "0.1.9"));
    CHECK(version_newer("1.0", "0.9.9"));
    CHECK(!version_newer("v0.1.1", "0.1.1"));
    CHECK(!version_newer("v0.1.0", "0.1.1"));
    CHECK(!version_newer("v0.2", "0.2.0"));
    CHECK(!version_newer("latest", "0.1.1"));
    CHECK(!version_newer("v0.2.0", ""));

    UpdateInfo u;
    const char* json =
        "{\"url\":\"https://api.github.com/x\",\"html_url\":\"https://github.com/MatiasSeb/"
        "Syphon-Filtered-Recomp/releases/tag/v0.2.0\",\"id\":1,\"tag_name\":\"v0.2.0\"}";
    CHECK(parse_latest_release(json, u));
    CHECK(u.tag == "v0.2.0");
    CHECK(u.url == "https://github.com/MatiasSeb/Syphon-Filtered-Recomp/releases/tag/v0.2.0");
    CHECK(!parse_latest_release("{\"message\":\"Not Found\"}", u));

    if (failures) { std::fprintf(stderr, "%d fallo(s)\n", failures); return 1; }
    std::puts("test_update_check: OK");
    return 0;
}
