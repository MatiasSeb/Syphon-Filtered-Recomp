/* Syphon Filter 2 (SCUS-94451 / SCUS-94492): automatic disc swap.
 *
 * When SF2 needs the other disc it draws "Please insert Syphon Filter 2 DISC N."
 * (message 0x1C/0x1D of its in-game text block, ~0x801BB255 in RAM) and waits for
 * the lid to open and close. This plugin watches the game's text-drawing routines
 * and, on seeing that prompt, asks the runtime for the next disc of the roster
 * (psx_debug_request_next_disc: 2-second lid cycle, same path as the
 * "Disc > Next disc (swap)" menu item). With two discs, "next" is always the one
 * the prompt asks for, since the prompt only appears when the wrong one is in.
 *
 * How the hook sites were found (2026-12-08, live RAM of SCUS-94451 in game):
 * the loaded text file keeps a pointer table by message id at 0x80138554
 * (0x0F "No Target Available" -> +0x3C, 0x1C/0x1D "Please insert Syphon Filter 2
 * DISC 1./2." -> 0x801385C4/C8). The only code that loads 0x1C/0x1D is the disc
 * check routine 0x800A41AC, which draws the chosen prompt with
 * jal 0x800A6B7C (a1 = string). The HUD notices ("No Target Available") go through
 * jal 0x800613D4 (a1 = string). Both are listed in game.toml
 * [recompiler] mod_function_entry_funcs.
 *
 * Env:
 *   SF2_AUTO_DISC=0         disable the automatic swap.
 *   SF2_AUTO_DISC_TEST=1    also trigger on "No Target Available" (HUD text seen
 *                           in normal play), to test the hook + swap end to end.
 */
#include "cpu_state.h"
#include "mod_plugins.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

extern void psx_debug_request_next_disc(void);

static const char kPrompt[] = "Please insert Syphon Filter 2 DISC ";
static const char kTest[] = "No Target Available";

static int s_enabled = -1;
static int s_test = 0;
static ULONGLONG s_last_swap_ms = 0;

/* Main RAM through KUSEG/KSEG0/KSEG1, outside the kernel area. */
static int sf2_is_ram(uint32_t p) {
    const uint32_t seg = p >> 29, phys = p & 0x1FFFFFFFu;
    return (seg == 0 || seg == 4 || seg == 5) && phys >= 0x10000u && phys < 0x200000u;
}

static int sf2_matches(uint32_t p, const char* text) {
    for (size_t i = 0; text[i]; ++i)
        if (psx_mod_read_byte(p + (uint32_t)i) != (uint8_t)text[i]) return 0;
    return 1;
}

static void sf2_text_entry(struct CPUState* cpu, uint32_t address) {
    (void)address;
    if (s_enabled < 0) {
        const char* off = getenv("SF2_AUTO_DISC");
        const char* test = getenv("SF2_AUTO_DISC_TEST");
        s_enabled = !(off && off[0] == '0');
        s_test = test && test[0] == '1';
    }
    if (!s_enabled || !cpu) return;
    for (int r = 4; r <= 7; ++r) {   /* a0..a3 */
        const uint32_t p = cpu->gpr[r];
        if (!sf2_is_ram(p)) continue;
        int hit = 0;
        if (sf2_matches(p, kPrompt)) {
            const uint8_t d = psx_mod_read_byte(p + (uint32_t)(sizeof kPrompt - 1));
            hit = (d == '1' || d == '2');
        } else if (s_test && sf2_matches(p, kTest)) {
            hit = 1;
        }
        if (!hit) continue;
        /* The prompt is redrawn every frame while the lid cycles (2 s) and the
         * game re-checks the disc: one request per 10 s is enough. */
        const ULONGLONG now = GetTickCount64();
        if (s_last_swap_ms && now - s_last_swap_ms < 10000) return;
        s_last_swap_ms = now;
        psx_debug_request_next_disc();
        return;
    }
}

PSX_MOD_CONSTRUCTOR(sf2_register_disc_swap_plugin) {
    static const uint32_t kTextFuncs[] = {
        0x800A6B7Cu,   /* disc-check text (the real trigger) */
        0x800613D4u,   /* HUD notices (SF2_AUTO_DISC_TEST only) */
    };
    for (size_t i = 0; i < sizeof kTextFuncs / sizeof kTextFuncs[0]; ++i)
        (void)psx_mod_register_function_entry_plugin("sf2.auto_disc", kTextFuncs[i],
                                                     sf2_text_entry);
}
