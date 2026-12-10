// Valores visuales del launcher en un solo lugar (colores, medidas base). Las medidas
// están en píxeles lógicos: multiplicar por la escala de pantalla (`ui`) al usarlas.
#pragma once

#include "imgui.h"

#include <cstddef>

namespace theme {

// Fondo y superficies
inline constexpr ImU32 kBackground = IM_COL32(6, 8, 8, 255);
inline constexpr ImU32 kSurface = IM_COL32(10, 13, 13, 236);        // tarjetas y paneles
inline constexpr ImU32 kSurfaceRaised = IM_COL32(16, 20, 20, 245);  // barra lateral
inline constexpr ImU32 kBorder = IM_COL32(44, 50, 50, 255);
inline constexpr ImU32 kBorderHover = IM_COL32(90, 100, 100, 255);

// Texto
inline const ImVec4 kTextTitle(0.92f, 0.96f, 0.93f, 1.0f);
inline const ImVec4 kTextMeta(0.75f, 0.80f, 0.78f, 1.0f);
inline const ImVec4 kOk(0.45f, 0.90f, 0.50f, 1.0f);
inline const ImVec4 kWarn(0.95f, 0.55f, 0.35f, 1.0f);
inline const ImVec4 kBrand(0.45f, 0.90f, 0.55f, 1.0f);

// Medidas base
inline constexpr float kPad = 18.0f;
inline constexpr float kGap = 10.0f;
inline constexpr float kRadius = 8.0f;
inline constexpr float kButtonH = 44.0f;
inline constexpr float kSidebarW = 230.0f;
inline constexpr float kLabelW = 260.0f;      // columna de etiquetas en ajustes
inline constexpr float kControlW = 340.0f;    // ancho de cada control en ajustes

// Colores propios por juego (sin arte de terceros).
struct Palette {
    ImU32 band_top, band_bottom, accent;
};
inline Palette palette_for(size_t i) {
    static const Palette p[] = {
        {IM_COL32(18, 64, 40, 255), IM_COL32(6, 20, 14, 255), IM_COL32(90, 220, 120, 255)},
        {IM_COL32(16, 52, 70, 255), IM_COL32(6, 16, 24, 255), IM_COL32(80, 190, 235, 255)},
        {IM_COL32(72, 24, 20, 255), IM_COL32(22, 8, 8, 255), IM_COL32(240, 110, 80, 255)},
    };
    return p[i % 3];
}

inline ImU32 with_alpha(ImU32 c, float a) {
    return (c & 0x00FFFFFF) | ((ImU32)(a * 255.0f) << 24);
}

}  // namespace theme
