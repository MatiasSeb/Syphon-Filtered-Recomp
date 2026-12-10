/* Syphon Filter (SCUS-94240) widescreen activation plugin.
 *
 * Widescreen is mod-owned in the pinned PSXRecomp fork (Alexbeav c3cf19ad):
 * runtime/src/main.cpp clamps any game.toml/settings.toml aspect to 4:3, and a
 * trusted activation plugin selects the display aspect instead. This plugin is
 * selected by mods/preloaded/packages/sf1.presentation.widescreen; the HUD /
 * UI handling comes from the [widescreen] block in game.toml. */
#include "mod_plugins.h"

#include <string.h>

#define SF1_WS_PACKAGE "sf1.presentation.widescreen"

static void sf1_widescreen_activate(void) {
    char aspect[16] = "";
    if (psx_mod_option_value(SF1_WS_PACKAGE, "widescreen", "aspect",
                             aspect, sizeof aspect) &&
        strcmp(aspect, "21:9") == 0) {
        (void)psx_mod_set_fixed_display_aspect(21u, 9u);
        return;
    }
    (void)psx_mod_set_fixed_display_aspect(16u, 9u);
}

PSX_MOD_CONSTRUCTOR(sf1_register_widescreen_plugin) {
    (void)psx_mod_register_activation_plugin("sf1.widescreen",
                                             sf1_widescreen_activate);
}
