# Syphon Filter 3 (SCUS-94640) — notas del recomp

## Arranque (2026-12-07)
- `python tools/new_game.py --id sf3 --name "Syphon Filter 3" --year 2001 --cue "<SF3>.cue"`.
  Boot SCUS_946.40, entry 0x800FB368, text_size 0x1CC000.
- Config igual que SF2 (mismo motor): OpenBIOS, `cpu_text_overlay_capture`, `bios_hle=false`,
  `fast_boot`, `[widescreen]` native_wide + cull, mod `sf3.presentation.widescreen`.

## Mouse (sin port previo: hallado por comparación con SF2)
Script ad hoc (scratchpad) sobre los EXE de disco:
1. **facing_site**: firma (opcode, funct) de ±96 instrucciones alrededor del sitio de SF2
   0x80053464, deslizada sobre los EXE. Control: en SF1 da 0x80037B08 (el sitio validado).
   SF3 -> **0x800549C4** (190/192), palabra 0x8EA30034 (`lw v1,0x34(s5)`), igual que SF2.
2. **Globales**: cada referencia lui+lw/addiu de SF2 a 0x8011EE90 (estado de aplicación, 38 refs)
   y 0x8012A574 (puntero al jugador, 399 refs) se empareja por ventana ±40 instr. con SF3 y se
   vota la dirección formada: **0x80121B88** (30/30) y **0x8012D79C** (39/39).
3. **Offsets**: 0x20, 0xA4, 0x8E8, 0x918, 0xCC/0xD0/0xD4 iguales (votación). En la propia
   función de facing, los campos 0xDC/0xE0 de SF2 aparecen como **0xF4/0xF8** (struct de actor
   +0x18); en otras partes del EXE conviven ambas formas (otros structs). Se usan 0xF4/0xF8.
   Validar en juego: `mouse_camera_stats` -> si `rejected_owner` sube y `applied_*` no, probar
   owner_offset 0xDC / wrapper_offset 0xE0 (solo runtime, sin regenerar).

### Validado en vivo (2026-12-08)
Con 0xF8/0xF4 el hook rechazaba todo (`rejected_owner`; el apuntado funcionaba solo porque
es el del juego con los botones del mouse). Lectura de RAM en juego: jugador 0x801B0608,
player+0x20 -> +0xF8 = wrapper 0x801FD2BC (correcto), wrapper+0xA4 = base 0x8012B7D0
(correcto), y el puntero al jugador está en **wrapper+0xDC** (no 0xF4). En SF3 el wrapper
se corrió +0x18 respecto de SF2 pero el campo owner no. Pitch base+0x8E8/0x918 = 38/34
(ángulos chicos, plausibles). Config final: wrapper_offset 0xF8, owner_offset 0xDC.

## Partidas (2026-12-10)
Partidas de memory card importadas desde un `.gme` (DexDrive) con el importador del launcher
(Configurar → Partidas): GABRIEL, LOGAN y "SF3 Settings and Cheats". El juego las ve en la
memory card 1, cargan y se juega bien. Guardar desde el juego también funciona. Con las
partidas se probaron unos 25 niveles entre SF2 y SF3 sin cuelgues, y el HUD en pantalla ancha
se ve bien.
