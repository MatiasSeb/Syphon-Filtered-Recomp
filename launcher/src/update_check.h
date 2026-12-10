// Aviso de versión nueva: al abrir el launcher pregunta a GitHub por el último release
// (api.github.com/repos/<repo>/releases/latest), en un hilo aparte y sin bloquear nada.
// No manda datos del jugador: es un GET anónimo. Se apaga en la biblioteca.
#pragma once

#include <string>

struct UpdateInfo {
    std::string tag;   // "v0.2.1"
    std::string url;   // página del release
};

// true si `latest` ("v1.2.3" o "1.2.3") es mayor que `current`.
bool version_newer(const std::string& latest, const std::string& current);

// Saca tag_name y html_url del JSON de la API; false si no están.
bool parse_latest_release(const std::string& json, UpdateInfo& out);

// Lanza la consulta en segundo plano (una vez).
void start_update_check(const std::string& repo, const std::string& current_version);

// true (una sola vez) cuando la consulta terminó y hay una versión más nueva.
bool poll_update(UpdateInfo& out);
