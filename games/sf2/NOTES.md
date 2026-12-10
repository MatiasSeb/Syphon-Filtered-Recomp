# Syphon Filter 2 (SCUS-94451 / SCUS-94492) — notas del recomp

## Arranque (2026-12-07)
- Proyecto creado con `python tools/new_game.py --id sf2 --name "Syphon Filter 2" --year 2000 --cue <Disc 1> --extra-disc <Disc 2>`.
- Config tomada del port existente github.com/alexbeavs-ps1-ports/syphon-filter-2-recomp
  (mismo disco: md5/sha1/disc_fp idénticos; mismo pin del fork psxrecomp c3cf19ad):
  OpenBIOS, `cpu_text_overlay_capture`, `bios_hle=false`, `fast_boot`, `text_size=0x1DD000`,
  `[controller.mouse_camera]` (sitio 0x80053464 / 0x8EA30034, cadena 0x8012A574 ...),
  `[widescreen]` native_wide + `[widescreen.cull] auto_screen_x`.
- Mouse: `mouse_pad=false`, mouse_camera enabled (botones vía `mouse_pad_merge_buttons`, ver sf1/NOTES.md).
- Widescreen: mod propio `mods/preloaded/packages/sf2.presentation.widescreen` + `plugins/sf2_widescreen.c`;
  activado en `build-debugtools/mods/state.toml`.
- keybinds.ini copiado de SF1 (layout WASD).
- generate: 8654 entradas de dispatch, hook de mouse en `generated/SCUS_944.51_full_24.c`.
- Build: mismos flags que SF1 (`build-debugtools`, PSX_DEBUG_TOOLS=ON). Arranca: llega a la
  intro in-engine (frame 1800, render nativo ancho 512x240), log "direct relative-mouse camera
  enabled" y "widescreen 16:9 (native-wide ...)".

## Pendiente
- Prueba de juego del usuario (controles, mouse, audio, guardado).
- Cambio de disco a mitad de partida: no implementado en el motor (MULTI_DISC.md P3); el disco
  se elige en el launcher antes de arrancar.
- Compilar overlays capturados (script como sf1/tools/compile_overlays_sf1.sh).

## Lanzar
```
cd games/sf2/build-debugtools
./Syphon_Filter_2_Recompiled.exe --disc "<carpeta de tus discos>/Syphon Filter 2 (USA) (Disc 1).cue"
```

## Gráficos (2026-12-07)
- El settings.toml nuevo venía con supersampling 1 / nearest / sin PGXP (se veía pixelado).
  Copiados los valores de SF1: supersampling 4, bilinear (texturas y FMV), geometry_correction +
  perspective_texturing, ventana 1440. Backup en settings.toml.bak.

## Cambio de disco — investigación
- El runtime YA soporta cambio en caliente: menú in-game "Change disc..." (selector de archivo,
  `cdrom_replace_disc` -> `debug_force_cd_reinsert`, simula abrir/cerrar la tapa 2 s) y
  "Reinsert current disc". Falta una opción sin selector (siguiente disco del roster `[game] discs`).
- SF2 tiene su propio aviso: tabla de mensajes con IDs u16 en 0x801BB255..: 0x1C "insert DISC 1",
  0x1D "insert DISC 2", 0x1E "Checking DISC...", 0x1F "Wrong DISC Inserted". No hay xrefs directas
  en el EXE (probablemente id = 0x1B + n calculado, o el código está en un overlay). Para el cambio
  100% automático hay que ubicar el estado de esa pantalla en vivo (debug server) cuando aparezca.

## Cambio de disco: "Next disc (swap)" (2026-12-07)
- `psxrecomp/runtime/src/main.cpp`: acción del menú in-game **Disc -> Next disc (swap)**: monta el
  siguiente disco de `[game] discs` (sin selector), con el mismo ciclo de tapa que "Change disc"
  (`cdrom_replace_disc`), actualiza `savestate_set_disc_scope` y `g_disc_mounted_index`.
  Refactor: `runtime_mount_disc(path, roster_index)` compartido con "Change disc...".
- Debug server: `disc_next` (se aplica en el hilo principal en el siguiente pump de eventos).
- Verificado en vivo: en el menú principal, `disc_next` -> stat 0x11 (ERROR|SHELL = tapa abierta),
  reemplazo de imagen, el juego sigue corriendo. Uso: cuando SF2 pida el disco 2, abrir el menú
  in-game y elegir Next disc.

## Estado tras la prueba del usuario (2026-12-07)
- Usuario: mouse en misión, overlays, guardado y cambio de disco (Next disc) OK.
- Saves: `saves/card1.mcd` slot 1 `BASCUS-94451S` (partida, 2 bloques) + slot 3 `BASCUS-94451settings`.
- **BIOS:** el launcher había quedado apuntando al dump retail (`psxrecomp/bios/SCPH1001.BIN`;
  `bios.cfg` + `[bios] path`), porque ese archivo existe en psxrecomp/bios y el generate enlazó
  también el backend SCPH1001. Es la ruta no validada que crasheó SF1. Vuelto a OpenBIOS
  (bios.cfg vacío, `[bios] path = ""`; backups `bios.cfg.retail`, `settings.toml.pre-openbios`).
  Verificado: "bios_backend=LLE ... image=OPENBIOS".
- Overlays: `bash tools/compile_overlays.sh sf2` -> 80 regiones, 565 shards OK, 5 fragmentos
  rechazados por la auditoría (siguen en intérprete). Con OpenBIOS: 170 funciones registradas y
  ~12k llamadas nativas ya en el menú.

## Cambio de disco automático (2026-12-08)
`plugins/sf2_disc_swap.c` + `[recompiler] mod_function_entry_funcs` en game.toml.
El texto del juego se carga en RAM con una tabla de punteros por id en 0x80138554
(0x1C/0x1D = "Please insert Syphon Filter 2 DISC 1./2.", en 0x801385C4/C8). Solo la
rutina de chequeo de disco 0x800A41AC los usa, y los dibuja con jal 0x800A6B7C
(a1 = cadena). El plugin engancha la entrada de 0x800A6B7C y, si a1 apunta al aviso,
pide el siguiente disco (ciclo de tapa de 2 s, mismo camino que el menú "Next disc").
Una petición cada 10 s como máximo. `SF2_AUTO_DISC=0` lo desactiva.
Prueba: `SF2_AUTO_DISC_TEST=1` también dispara con "No Target Available" (0x800613D4);
en la primera misión, al apretar R1 sin blanco, el estado del CD pasó a 0x12 (tapa
abierta: ciclo de cambio en curso).

**Probado en vivo (2026-12-10):** partida de memory card importada desde un `.gme` (DexDrive)
con el importador del launcher (Configurar → Partidas). Al llegar al aviso de disco 2 en la
misión de escape del laboratorio, el plugin pidió el disco, el ciclo de tapa cambió al disco 2
y el juego siguió sin "Wrong DISC Inserted". El cambio en caliente de los emuladores falla en
este juego porque no simula la tapa; nuestro ciclo de 2 s sí.
