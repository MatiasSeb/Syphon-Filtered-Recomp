# games/

Un proyecto PSXRecomp por juego. Se generan con el script de setup de PSXRecomp
(Fase 1 en adelante) y se adaptan a esta estructura.

Cada carpeta `sfN/` tendrá:
- `game.toml` — config de PSXRecomp (incluye `[widescreen]` y `[video]`).
- seeds / símbolos del juego.
- `profile.c` — `sf_game_profile` con las direcciones de mouse aim, cada una comentada con
  serial y cómo se encontró (DuckStation, Ghidra, recomp de SF2…).
- `plugin.c` — plugin `PSX_MOD_CONSTRUCTOR` que conecta `sf_mem_ops` con la RAM del runtime
  y llama a `sf_mouse_aim_frame()` cada frame.
- `NOTES.md` — bitácora de problemas, funciones parchadas y overlays.

| Carpeta | Juego | Disco(s) |
|---|---|---|
| `sf1/` | Syphon Filter (USA) v1.1 | 1 |
| `sf2/` | Syphon Filter 2 (USA) | 2 (cambio de disco) |
| `sf3/` | Syphon Filter 3 (USA) | 1 |

Los `generated/` y `overlay_captures.json` de cada juego quedan fuera de git.
