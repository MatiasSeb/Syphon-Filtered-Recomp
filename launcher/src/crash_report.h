#pragma once
// Reporte de un juego que se cerró por un error: lo que dejó el runtime en su carpeta
// de build (psx_crash.txt y psx_last_run_report.json).
#include "collection.h"

#include <string>

struct CrashInfo {
    bool found = false;
    long long when = 0;        // epoch (s) del psx_crash.txt, o 0 si no hay
    long long exit_code = 0;   // código de salida del proceso (si el launcher lo vio)
    std::string crash_text;    // contenido de psx_crash.txt
    std::string reason, exit_origin, frame, last_func, build;   // del reporte JSON
    std::string folder;        // carpeta del build (UTF-8)

    std::string summary() const;   // texto para copiar y pegar al pedir ayuda
};

// since: hora (epoch) en que se abrió el juego; un psx_crash.txt más viejo es de otra
// sesión. exit_code: el del proceso, o 0 si no se conoce (el launcher estaba cerrado).
CrashInfo read_crash(const GameEntry& g, long long since, long long exit_code);
