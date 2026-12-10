#include "controls_map.h"
#include "i18n.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace {

struct Key {
    const char* sdl;   // nombre SDL (SDL_GetKeyName), como en keybinds.ini
    const char* cap;   // lo que se imprime en la tecla
    float w;           // ancho en unidades de tecla
};

// Teclado simplificado: solo la zona que se usa para jugar.
const std::vector<std::vector<Key>> kRows = {
    {{"Tab", "Tab", 1.5f}, {"Q", "Q", 1}, {"W", "W", 1}, {"E", "E", 1}, {"R", "R", 1},
     {"T", "T", 1}, {"Y", "Y", 1}, {"U", "U", 1}, {"I", "I", 1}, {"O", "O", 1}, {"P", "P", 1},
     {"Backspace", "Retroceso", 2.0f}},
    {{"CapsLock", "Bloq", 1.75f}, {"A", "A", 1}, {"S", "S", 1}, {"D", "D", 1}, {"F", "F", 1},
     {"G", "G", 1}, {"H", "H", 1}, {"J", "J", 1}, {"K", "K", 1}, {"L", "L", 1},
     {"Return", "Enter", 2.75f}},
    {{"Left Shift", "Shift", 2.25f}, {"Z", "Z", 1}, {"X", "X", 1}, {"C", "C", 1}, {"V", "V", 1},
     {"B", "B", 1}, {"N", "N", 1}, {"M", "M", 1}, {",", ",", 1}, {".", ".", 1},
     {"Right Shift", "Shift", 2.25f}},
    {{"Left Ctrl", "Ctrl", 1.5f}, {"Left Alt", "Alt", 1.25f}, {"Space", "Espacio", 6.25f},
     {"Right Alt", "Alt", 1.25f}, {"Right Ctrl", "Ctrl", 1.5f}},
};
const float kRowWidth = 13.5f;   // ancho de la fila más larga, en unidades

bool same_key(const std::string& a, const char* b) {
    if (a.size() != std::char_traits<char>::length(b)) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::tolower((unsigned char)a[i]) != std::tolower((unsigned char)b[i])) return false;
    return true;
}

// Acciones asignadas a una tecla (puede haber más de una: se marca como conflicto).
std::vector<int> actions_for(const ControlSettings& c, const char* sdl) {
    std::vector<int> out;
    for (int i = 0; i < kPadButtonCount && i < (int)c.keyboard.size(); ++i)
        if (c.keyboard[i] != "None" && same_key(c.keyboard[i], sdl)) out.push_back(i);
    return out;
}

void centered(ImDrawList* dl, ImFont* f, float size, ImVec2 a, ImVec2 b, float y, ImU32 col,
              const char* text) {
    const ImVec2 ts = f->CalcTextSizeA(size, FLT_MAX, 0, text);
    dl->AddText(f, size, ImVec2(a.x + (b.x - a.x - ts.x) * 0.5f, y), col, text);
}

}  // namespace

ControlsMapResult draw_controls_map(const ControlSettings& c, const MouseSettings& mouse,
                                    const theme::Palette& pal, float ui,
                                    ImFont* font_bold, int highlight, int capturing) {
    ControlsMapResult r;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImFont* font = ImGui::GetFont();
    const float base = ImGui::GetFontSize();
    const float avail = ImGui::GetContentRegionAvail().x;
    const float mouse_block = 330 * ui;   // mouse + etiquetas
    const bool side = avail >= 13.5f * 40 * ui + mouse_block;   // mouse al lado o debajo
    const float u = std::min(48 * ui, (side ? avail - mouse_block : avail) / (kRowWidth + 4.2f));
    const float gap = 4 * ui;
    const ImVec2 o = ImGui::GetCursorScreenPos();

    auto key_box = [&](ImVec2 a, ImVec2 b, const char* sdl, const char* cap) {
        const std::vector<int> acts = actions_for(c, sdl);
        const bool bound = !acts.empty();
        const bool conflict = acts.size() > 1;
        bool hot = false, wait = false;
        for (int i : acts) {
            hot |= i == highlight;
            wait |= i == capturing;
        }
        const bool hov = ImGui::IsMouseHoveringRect(a, b) && ImGui::IsWindowHovered();
        if (hov && bound) r.hovered = acts[0];
        hot |= hov && bound;
        ImU32 fill = theme::kSurfaceRaised;
        if (bound) fill = theme::with_alpha(pal.accent, hot ? 0.55f : 0.22f);
        if (wait) fill = pal.band_top;
        dl->AddRectFilled(a, b, fill, 5 * ui);
        dl->AddRect(a, b, conflict ? ImGui::GetColorU32(theme::kWarn)
                          : bound  ? pal.accent
                                   : theme::kBorder,
                    5 * ui, 0, (bound ? 1.5f : 1.0f) * ui);
        dl->AddText(font, base * 0.78f, ImVec2(a.x + 5 * ui, a.y + 3 * ui),
                    bound ? ImGui::GetColorU32(theme::kTextTitle) : ImGui::GetColorU32(theme::kTextMeta),
                    T(cap));
        if (bound) {
            const char* act = conflict ? T("2 usos") : T(kPadButtons[acts[0]].short_action);
            dl->PushClipRect(a, b, true);
            centered(dl, font_bold, base * 0.72f, a, b, b.y - base * 0.72f - 5 * ui,
                     conflict ? ImGui::GetColorU32(theme::kWarn) : IM_COL32(255, 255, 255, 235), act);
            dl->PopClipRect();
        }
        if (hov) {
            ImGui::BeginTooltip();
            if (!bound) {
                ImGui::TextDisabled(T("%s: libre"), T(cap));
            } else {
                for (int i : acts)
                    ImGui::Text("%s  ->  %s  (%s)", T(cap), T(kPadButtons[i].action), T(kPadButtons[i].label));
                ImGui::TextDisabled("%s", T("Clic para cambiar la tecla"));
            }
            ImGui::EndTooltip();
            if (bound && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) r.clicked = acts[0];
        }
    };

    // --- Teclado ---
    float y = o.y;
    for (const auto& row : kRows) {
        float x = o.x;
        for (const Key& k : row) {
            const ImVec2 a(x, y), b(x + k.w * u - gap, y + u - gap);
            key_box(a, b, k.sdl, k.cap);
            x += k.w * u;
        }
        y += u;
    }
    // Flechas, a la derecha del bloque principal.
    const float ax = o.x + (kRowWidth + 0.7f) * u;
    key_box(ImVec2(ax + u, o.y + 2 * u), ImVec2(ax + 2 * u - gap, o.y + 3 * u - gap), "Up", "Arriba");
    key_box(ImVec2(ax, o.y + 3 * u), ImVec2(ax + u - gap, o.y + 4 * u - gap), "Left", "Izq");
    key_box(ImVec2(ax + u, o.y + 3 * u), ImVec2(ax + 2 * u - gap, o.y + 4 * u - gap), "Down", "Abajo");
    key_box(ImVec2(ax + 2 * u, o.y + 3 * u), ImVec2(ax + 3 * u - gap, o.y + 4 * u - gap), "Right", "Der");
    const float kb_w = (kRowWidth + 3.7f) * u;
    const float kb_h = 4 * u;

    // --- Mouse: botones según [controller.mouse_buttons] (pestaña Mouse) ---
    const float mw = 96 * ui, mh = 170 * ui;
    const ImVec2 m0 = side ? ImVec2(o.x + kb_w + 28 * ui, o.y + (kb_h - mh) * 0.5f)
                           : ImVec2(o.x + 10 * ui, o.y + kb_h + 24 * ui);
    const ImVec2 m1(m0.x + mw, m0.y + mh);
    const float split = m0.y + mh * 0.42f;
    const float mx = m0.x + mw * 0.5f;
    const ImU32 body = theme::kSurfaceRaised, edge = theme::kBorderHover;
    dl->AddRectFilled(m0, m1, body, mw * 0.48f);
    dl->AddRect(m0, m1, edge, mw * 0.48f, 0, 1.5f * ui);
    // Botones: izquierdo, derecho, rueda y laterales.
    struct MouseBtn {
        ImVec2 a, b;
        int action;      // índice en kPadButtons
        const char* name;
        const char* text = nullptr;   // si no es null, reemplaza el nombre de la acción
    };
    auto idx = [](const char* key) {
        for (int i = 0; i < kPadButtonCount; ++i)
            if (std::string(kPadButtons[i].key) == key) return i;
        return -1;
    };
    const MouseBtn btns[] = {
        {ImVec2(m0.x + 3 * ui, m0.y + 3 * ui), ImVec2(mx - 2 * ui, split), idx(mouse.buttons[0].c_str()), "Clic izquierdo"},
        {ImVec2(mx + 2 * ui, m0.y + 3 * ui), ImVec2(m1.x - 3 * ui, split), idx(mouse.buttons[1].c_str()), "Clic derecho"},
        {ImVec2(mx - 7 * ui, m0.y + 18 * ui), ImVec2(mx + 7 * ui, m0.y + 48 * ui), idx(mouse.buttons[2].c_str()), "Clic rueda"},
        // [controller.mouse_wheel] de game.toml: Select mantenido + L2 / R2 por cada paso.
        {ImVec2(mx - 7 * ui, m0.y + 18 * ui), ImVec2(mx + 7 * ui, m0.y + 48 * ui), idx("select"),
         "Girar rueda", "Arma anterior / siguiente"},
        {ImVec2(m0.x - 6 * ui, split + 14 * ui), ImVec2(m0.x + 2 * ui, split + 36 * ui), idx(mouse.buttons[3].c_str()), "Lateral atrás"},
        {ImVec2(m0.x - 6 * ui, split + 42 * ui), ImVec2(m0.x + 2 * ui, split + 64 * ui), idx(mouse.buttons[4].c_str()), "Lateral adelante"},
    };
    dl->AddLine(ImVec2(mx, m0.y + 3 * ui), ImVec2(mx, split), edge, 1.0f * ui);
    dl->AddLine(ImVec2(m0.x + 6 * ui, split), ImVec2(m1.x - 6 * ui, split), edge, 1.0f * ui);
    // Etiquetas a la derecha del mouse, una por botón, con línea guía.
    const float lx = m1.x + 26 * ui;
    float ly = m0.y - 4 * ui;
    const float lstep = (mh + 8 * ui) / 6.0f;
    for (const MouseBtn& mb : btns) {
        const bool hot = mb.action == highlight ||
                         (ImGui::IsMouseHoveringRect(mb.a, mb.b) && ImGui::IsWindowHovered());
        if (ImGui::IsMouseHoveringRect(mb.a, mb.b) && ImGui::IsWindowHovered()) r.hovered = mb.action;
        dl->AddRectFilled(mb.a, mb.b, theme::with_alpha(pal.accent, hot ? 0.75f : 0.35f), 4 * ui);
        const ImVec2 to(lx - 6 * ui, ly + base * 0.55f);
        dl->AddLine(ImVec2(m1.x + 4 * ui, to.y), to, theme::with_alpha(pal.accent, hot ? 0.9f : 0.45f), 1.0f * ui);
        dl->AddCircleFilled(ImVec2(m1.x + 4 * ui, to.y), 2.5f * ui, theme::with_alpha(pal.accent, 0.8f));
        dl->AddText(font, base * 0.8f, ImVec2(lx, ly), ImGui::GetColorU32(theme::kTextMeta), T(mb.name));
        dl->AddText(font_bold, base * 0.9f, ImVec2(lx, ly + base * 0.8f),
                    hot ? pal.accent : ImGui::GetColorU32(theme::kTextTitle),
                    mb.text ? T(mb.text) : mb.action >= 0 ? T(kPadButtons[mb.action].action) : T("Nada"));
        ly += lstep;
    }

    const float total_h = side ? std::max(kb_h, mh) + 10 * ui : kb_h + 24 * ui + mh + 16 * ui;
    ImGui::Dummy(ImVec2(side ? kb_w + mouse_block : std::max(kb_w, mw + 260 * ui), total_h));
    return r;
}
