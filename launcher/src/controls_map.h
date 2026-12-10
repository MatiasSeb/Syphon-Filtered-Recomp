#pragma once
// Esquema dibujado de teclado + mouse con la acción del juego sobre cada tecla.
#include "game_settings.h"
#include "theme.h"

#include <imgui.h>

struct ControlsMapResult {
    int hovered = -1;   // acción bajo el puntero (índice de kPadButtons), -1 ninguna
    int clicked = -1;   // acción cuya tecla se clicó (para reasignarla), -1 ninguna
};

// highlight: acción a resaltar (p. ej. la fila de la tabla bajo el puntero).
// capturing: acción esperando tecla nueva.
// mouse_buttons: botón de PS1 de cada botón del mouse (MouseSettings::buttons, 5 entradas).
ControlsMapResult draw_controls_map(const ControlSettings& c, const MouseSettings& mouse,
                                    const theme::Palette& pal, float ui, ImFont* font_bold,
                                    int highlight, int capturing);
