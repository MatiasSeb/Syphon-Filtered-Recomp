# SF1 — bitácora

Syphon Filter (USA) v1.1 · SCUS-94240 · boot `SCUS_942.40` · entry `0x800E3DA4`

## Cómo se generó (2026-12-07)

```bash
# desde la raíz de la colección, en Git Bash
python -I tools/new_game.py --id sf1 --name "Syphon Filter" --year 1999 \
  --cue "<carpeta de tus discos>/Syphon Filter (USA) (v1.1).cue"

# recompilador (una vez para los 3 juegos), con gcc de MSYS2
tools/mingw.sh cmake -S psxrecomp/recompiler -B build-recompiler -G Ninja -DCMAKE_BUILD_TYPE=Release
tools/mingw.sh cmake --build build-recompiler --target psxrecomp-game psxrecomp-bios

# generar C del juego
cd games/sf1
export PSXRECOMP_GAME="<repo>/build-recompiler/psxrecomp-game.exe"
export PSXRECOMP_BIOS="<repo>/build-recompiler/psxrecomp-bios.exe"
../../tools/mingw.sh python -I psxrecomp/psxrecomp_cli.py generate --config game.toml \
  --project-root . --disc "<carpeta de tus discos>/Syphon Filter (USA) (v1.1).cue" --no-toolchain-download

# compilar (cmake directo con gcc; ver problemas abajo)
../../tools/mingw.sh cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DPSX_PGO= \
  -DBPE_FORCE_SETUP_HOST=OFF -DPSXRECOMP_FORCE_SETUP_HOST=OFF -DPSXRECOMP_ALLOW_NO_BIOS=OFF \
  -DPSXRECOMP_REQUIRE_GAME_C=ON -DPSX_DEBUG_TOOLS=OFF
../../tools/mingw.sh cmake --build build-release
```

Resultado de generate: 1757 seeds iniciales (JAL del EXE), 268 shards, ~9,5 M líneas de C,
3075 entradas de dispatch, 350 MB en `generated/`.

## Problemas encontrados

- **MSVC no sirve tal cual:** `recomp-persistence-core` exige zlib y VS no lo trae. Se usa
  gcc de MSYS2 MINGW64 (`tools/mingw.sh`), que es lo que recomienda PSXRecomp.
- **Test `disc_identity_test` del recompilador no compila** (`recomp_mod/sha256.h` no está en
  el include path de ese target). No afecta: solo se compilan `psxrecomp-game` y
  `psxrecomp-bios`. Bug upstream.
- **`psxrecomp_cli.py` asume `<proyecto>/psxrecomp`** (escribe la copia del BIOS ahí).
  Solución: junctions `games/sfN/psxrecomp` y `games/sfN/recomp-ui` a la raíz
  (`tools/new_game.py` los crea).
- **`psxrecomp_cli.py rebuild` descarga su propio clang** (cmake-clang-v1 1.0.14, a
  `%USERPROFILE%\.local\share\retcomm\toolchains`) si no lo encuentra, y con ese clang 22 el
  fmt 9.1 vendorizado falla (`consteval ... is not a constant expression` en
  `ps1_exe_parser.cpp` y `config_loader.cpp`). Se compila con cmake directo + gcc.
- El configure descarga SDL3 3.4.10 y libwebp (versiones fijadas por PSXRecomp).
- Disco de 1 track: el probe advierte que falla los gates de netplay multi-track. Irrelevante
  (1 jugador).

## Primera ejecución (2026-12-07)

- Compila: `build-release/Syphon_Filter_Recompiled.exe` (gcc de MSYS2 MINGW64, 1211 pasos).
- Arranca, carga `game.toml` (SCUS-94240) y queda corriendo (~1 GB de RAM).
- El log avisa `tcc tier active but no bundled toolchain`: los overlays no capturados aún no
  se compilan en caliente con tcc (en dev, PSXRecomp usa `gcc` en el PATH; lanzar con
  `tools/mingw.sh`). Revisar `docs/COMPILING_OVERLAYS.md` si el juego se cuelga al cargar
  una misión.
- Pendiente: confirmar visualmente que llega al menú principal.

## Pantalla negra al apretar PLAY (2026-12-07) — diagnóstico

Build con `-DPSX_DEBUG_TOOLS=ON` en `build-debugtools/` (servidor de debug en 127.0.0.1:4370,
cliente `python psxrecomp/tools/debug_client.py <cmd>`; sin `-I` porque importa módulos vecinos).

- El BIOS termina (`bios phase: end=game_entry frame=403`) y el juego corre y avanza frames.
- GPU: `gp0_draw = 0` — no dibujó ni un polígono; solo fills (6) y copias/subidas a VRAM (652).
- CD (`cdrom_command_history`): bucle infinito cada ~19 frames
  `Setmode 0x80 → Setloc 26:32:14 (LBA 119264) → SeekL`, nunca un ReadN/ReadS después.
  El juego (función en 0x8013DC48, timeout 300000 iteraciones, polling a 0x800F0A54) espera
  la segunda respuesta del SeekL y reintenta. Desde ~frame 3300 deja de mandar comandos y solo
  lee los registros del CD por frame.
- El runtime marca `hard_freeze`. Volcados en `diag/`.
- Hipótesis principal: manejo de SeekL / su INT2 en `psxrecomp/runtime/src/cdrom.c` upstream
  no calza con lo que espera el libcd de este motor. El port de SF2 (mismo motor) funciona sobre
  el fork `Alexbeav/psxrecomp` (pin c3cf19ad), que además trae `cpu_text_overlay_capture` y
  `[controller.mouse_camera]`, inexistentes en upstream.

## Con el fork Alexbeav/psxrecomp c3cf19ad (2026-12-07)

- Regenerado: 5277 funciones, 79 shards (~3 M líneas), 3159 entradas de dispatch.
- `game.toml`: `cpu_text_overlay_capture = true`, `bios_hle = false`, `fast_boot = true`,
  `bios_config = "psxrecomp/bios/OpenBIOS.toml"` (como el port de SF2).
- **Avance:** pasa el SeekL que antes se colgaba. Reproduce los FMV de intro (34:58 y 45:36,
  ReadS en modo 0xC0, video 24 bits) y una escena en tiempo real (~3200 draws).
- **Nuevo cuelgue:** al terminar el segundo FMV (frame ~10377) el juego manda
  `Setmode 0x80 → Setloc 45:36:57 → SeekL` y el SeekL vuelve a no completarse
  (`pending cmd 0x15 phase 1`, sin INT2), pantalla negra en 384×240. Ojo: en esa prueba se
  apretó Start repetidas veces por el servidor de debug para saltar la intro; puede que el
  salto de FMV sea lo que dispara el camino malo. Probar sin saltar nada.
- En `cdrom.c` cualquier comando nuevo cancela el segundo response pendiente (línea ~2500,
  fix para Medal of Honor); candidato a revisar si se confirma.

## Re-prueba sin input falso (2026-12-07)

- Ojo: el override de botones del servidor de debug es activo-bajo (0xFFFF = nada apretado,
  Start = 0xFFF7). Las pruebas anteriores con `press 0x0008` apretaban TODO menos Start.
- Sin tocar nada, el juego se cuelga igual en el **frame 10377**, determinista: al terminar el
  segundo FMV manda `Setmode 0x80 → Setloc 45:36:57 → SeekL` y desde ahí no vuelve a tocar el
  CD. El trace (`cdrom_trace_dump`) termina leyendo la respuesta del Setloc dentro del handler
  de IRQ del juego (pc 0x800EDBDC). No es problema de controles: en esa pantalla negra nada
  responde porque el juego espera al CD.
- Input: `pad_status` refleja el override; el pad del jugador 1 está conectado en modo digital.
  Start del teclado = **Space** (`keybinds.ini`), no Enter.
- Gráficos (settings.toml del launcher, en `build-debugtools/`): estaba en `supersampling = 1`.
  Subido a 4x + PGXP (`geometry_correction`, `perspective_texturing`) + filtro bilinear.
  Backup en `settings.toml.bak`. El fork no tiene sharpen/FSR/post-AA; upstream sí tenía
  post-process AA y bloom.

## Causa real del cuelgue post-intro: memory card + OpenBIOS (2026-12-07)

- El SeekL del frame 10377 **sí completa** (INT2 en frame 10380, el juego lo lee y hace ack).
  El CD no es el problema.
- El CPU queda en `0x8013F57C..0x8013F598`: `while (*(u32*)0x80142A3C != 0);` antes de
  apagar el driver de memory card del juego (`InterruptCallback/VSyncCallbacks(7, NULL)` vía
  la tabla de libetc en `0x800E4248`). SF1 SCUS-94240, hallado desensamblando la RAM viva.
- `0x80142A3C` = estado del driver de card del juego (2 = operación en curso). Pila de jobs en
  `0x801429EC` (índice) / `0x80142A94` (jobs de 16 B) / `0x80142AD4` (handlers). El job activo
  (handler `0x8013F624`, estado 11) llamó a `_card_info(0)` (**A0:AB**, `0x80140E50`) y
  espera que uno de los 4 eventos SwCARD (flags en `0x80142B04..0x80142B10`, eventos
  `0xF1000005..8`) se dispare. Nunca pasa.
- `sio_state`/`sio_trace`: después del `_card_info` no hay ni un byte de memory card por SIO0,
  solo el polling del pad. `bioscall_dump`: A0:AB se llamó 1 vez. Las lecturas de card del
  arranque (B0:4F ×72) funcionaron.
- Conclusión: `_card_info` de OpenBIOS (o su integración con el runtime) no arranca la
  transacción. Prueba decisiva: correr con BIOS retail SCPH-1001 (`--bios <ruta>`; el build
  ya enlaza los dos backends, ver `psxrecomp/docs/BIOS_SELECTION.md`). Si funciona, poner
  `[runtime] openbios = false` en `game.toml`. Si no hay BIOS retail: workaround por juego
  (forzar el evento SwCARD de "listo" al llamar A0:AB) — requiere tocar `psxrecomp/` o un
  plugin.

### Resuelto con BIOS retail SCPH-1001 (2026-12-07)

- Dump del usuario: `scph1001-us.bin` (dump propio, fuera del repo) (512 KB, CRC32 0x37157331).
- Generar el backend retail: `generate ... --bios "<dump>" --bios-stem SCPH1001`.
  **Ojo:** sin `--bios-stem` el CLI toma el stem de `bios_config` (OpenBIOS) y **copia el
  dump retail encima de `psxrecomp/bios/openbios.bin`**. Pasó una vez; se restauró con
  `git -C psxrecomp checkout -- bios/openbios.bin`. Bug del CLI, candidato a reportar upstream.
- El dump queda en `psxrecomp/bios/SCPH1001.BIN` (ignorado por git, nunca commitear).
- Rebuild de `build-debugtools`, `bios.cfg` junto al exe apunta al dump, y `game.toml` lleva
  `[runtime] openbios = false`.
- Resultado: pasa el frame 10377 y sigue; en el frame ~11900 ya está en el juego (demo de
  Georgia Street con HUD, "Press △ to contact Lian Xing").

## Primera partida jugable (2026-12-07)

- Sesión de ~33 100 frames, 60 fps estables, cierre limpio (`exit_origin = sdl_window_close`),
  sin freeze. 7 overlays capturados en `build-debugtools/overlay_captures.json`; todo el código
  de misión corre en el intérprete (`disp_interp` 45 M, `disp_native` 0). Pendiente: copiar
  las capturas y regenerar para compilarlas nativas (Fase 2).
- Mouse provisional: `[controller] mouse_pad = true` (adaptador genérico del fork,
  `runtime/src/mouse_pad_adapter.c`: mouse X = d-pad izq/der, LMB = Cuadrado, RMB = L1,
  mouse Y solo con RMB). No es el mouse 1:1 de la Fase 3.
- Teclas estilo shooter en `build-debugtools/keybinds.ini` (backup `keybinds.ini.bak`):
  W/S adelante/atrás, A/D = L2/R2 (strafe), Espacio = X, C = Círculo, E = Triángulo,
  F = Cuadrado, Q = L1, Shift = R1, Enter = Start, Tab = Select. Mapeo de botones de SF1 por
  confirmar jugando.

## Crashes al cargar / transiciones (2026-12-07)

Dos crashes distintos, mismo patrón (salto a un puntero basura → `FAIL-FAST unknown dispatch`):
1. Frame ~3487, al apretar X en el frontend: el kernel del BIOS (ra `0xE10`, walker de la cola
   de handlers de interrupción) llamó a `0x001279AC`; el struct handler en `0x801279A8` estaba
   pisado con un patrón de ordering table (cada palabra = su dirección − 4). Ese rango es BSS en
   el EXE (ceros en `SCUS_942.40`).
2. Frame 3148, pantalla "Washington DC: Georgia Street" (carga de misión): dispatcher de tipos
   de objeto en `0x800155E0` (`jalr` a `*(0x801028A4 + tipo*4)`) saltó a `0x8C6350F8`.
- No es el mouse (`mouse_pad` solo cambia bits del pad). Ojo: un crash en un run lanzado
  desde la carpeta de los discos deja `psx_crash.txt`/dumps en ESA carpeta (cwd), no junto al exe.
- Sospecha: el código de misión/menú corre 100 % en el intérprete dirty-RAM
  (`disp_native = 0`); el port de SF2 encontró y arregló bugs del intérprete (JALR con
  `rd != ra`, etc.) y corre casi todo nativo. Primer paso: compilar overlays capturados.
- `compile_overlays.py` (gcc, `--cps`) sobre las 6 capturas: 223 shards OK, 0 fallidos →
  `build-debugtools/cache/`.
- "No me tomó la X": con el layout nuevo, X del PS1 = **Espacio**, no la tecla X.
- **Crash 3** (frame 2738, al saltar el video de la misión, ya con cache nativo): salto a
  `0x80000080` (vector de excepción) con un overlay nativo "en progreso" en `0xE10`. La captura
  `load_addr 0x80000000` (28 KB) es **el kernel del BIOS retail en RAM**, y se compiló nativo;
  al llegar una interrupción dentro de ese código el runtime no tenía el vector registrado.
  El crash 1 también fue dentro de ese kernel en RAM (ra `0xE10`). El fork solo está validado
  con OpenBIOS (SF2 usa OpenBIOS; ver `psxrecomp/docs/sf2/CURRENT_OBJECTIVE.md`, que además
  documenta bloqueos de handlers del kernel en RAM). Cache movido a
  `build-debugtools/cache.disabled_retail_kernel`.
- Conclusión: el BIOS retail nos sacó del cuelgue de `_card_info` pero nos metió en un camino
  que el fork no soporta bien. Camino recomendado: volver a OpenBIOS (lo que usa SF2) y arreglar
  `_card_info` de OpenBIOS (fuente no accesible ahora: GitHub API con rate limit).

## Vuelta a OpenBIOS + fix del handler VBlank (2026-12-07) — causa raíz real

- Revertido a OpenBIOS: sin `openbios = false` en `game.toml`, `bios.cfg` vacío y
  `[bios] path = ""` en `build-debugtools/settings.toml` (el launcher lo recordaba ahí).
  Capturas hechas con el BIOS retail apartadas en `overlay_captures.retail.json(.d)`.
- **Causa raíz** (controles muertos + `_card_info` sin respuesta): OpenBIOS tiene su handler
  de pad/card en la cadena de interrupciones de prioridad 2 (verifier `0x371C`, handler
  `0x3E6C`, que llama a `0x3A4C` para los puertos 1/2). El verifier vuelve a leer `I_STAT`
  bit 0. En el frame ~600 SF1 encola su propio handler VBlank de prioridad 2 (nodo
  `0x801279A8`, verifier `0x800FFA28`, handler `0x800FFA90`) que queda ANTES (inserción en la
  cabeza) y el juego hace ack de VBlank (`I_STAT = 0xFFFE` en `0x800E44B0`). Desde ahí el
  verifier de OpenBIOS se llama 256/256 veces y devuelve 0: nunca más se leen los pads ni
  arranca ninguna operación de card (`_card_info` queda con flag busy en `0x4BA4`).
- **Fix (en `psxrecomp/`, genérico, ofrecible upstream):**
  - `runtime/src/interrupts.c`: al despachar la excepción se guarda
    `g_psx_exc_entry_pending = i_stat & i_mask`.
  - `runtime/src/bios_hle.c`: el hook de dispatch responde el verifier `0x371C` de OpenBIOS con
    `I_MASK.0 && (I_STAT.0 || pendiente_al_entrar)`. Solo actúa si la imagen es OPENBIOS y los
    7 primeros words en `0x371C` coinciden exactamente. Se desactiva con
    `PSX_OPENBIOS_VBLANK_COMPAT=0`.
- Resultado: el SIO sigue activo todo el run (tx 13 485 → 78 457), comandos de card 74 → 112,
  pasa el frame 10377 sin cuelgue y entra al demo jugable (frame ~12 000, sin FATAL).

## Fase 3 — mouse aim directo (2026-12-07)

- `psxrecomp/runtime/src/mouse_camera.c`: nuevo **modo simple** cuando `player_pointer_addr`
  no está configurado (SF1 no tiene la cadena global jugador→estado→wrapper de SF2; el objeto
  llega directo en a0/s2). Gate = sitio + palabra esperada + registro controlador apuntando a RAM.
  Sin apuntar: el mouse X gira (solo escribe si hay movimiento, el pad sigue funcionando).
  Apuntando (clic der = L1): el vector de giro se sobrescribe en cada tick (0 si el mouse está
  quieto) → **WASD/D-pad no mueven la mira, solo el mouse**.
- `recompiler/src/config_loader.cpp`: `application_state_addr` / `player_pointer_addr` pasan a ser
  opcionales (solo exige facing_site, facing_expected, controller_reg).
- Test: `runtime/tests/test_mouse_camera.c` ampliado con el modo simple (pasa; ruta SF2 intacta).
- `game.toml` (+ build-debugtools): `mouse_pad = false`, bloque `[controller.mouse_camera]` con
  sitio 0x80037B08 / 0x8E830034, controller_reg 18, vector 0xCC/0xD0/0xD4. C regenerado (hook en
  `generated/SCUS_942.40_full_14.c`). Al arrancar: "direct relative-mouse camera enabled".
- Pendiente: prueba en juego (hook_calls / applied_* vía `mouse_camera_stats`) y ajustar
  sensibilidades (`chase_yaw_sensitivity`, `aim_yaw_sensitivity`, `aim_pitch_sensitivity`,
  `invert_y`). Las unidades del vector (×4096) se tomaron de SF2; si SF1 gira demasiado
  rápido/lento, es ahí.
- Fix (misma fecha): con `mouse_pad = false` los botones del mouse no llegaban al pad (el merge
  vivía dentro del adaptador de D-pad). Nuevo `mouse_pad_merge_buttons()` en
  `runtime/src/mouse_pad_adapter.c`, usado por `main.cpp` cuando solo está mouse_camera:
  clic izq = Cuadrado, clic der = L1, medio = Select, X1 = Círculo, X2 = Triángulo.

## Rendimiento y widescreen (2026-12-07)

- **Overlays nativos:** `psxrecomp/tools/compile_overlays.py` con gcc sobre las capturas de la era
  OpenBIOS, **filtrando load_addr < 0x10000** (RAM del kernel: compilarla causó el crash 3).
  5 regiones (0x80017000, 0x80032000, 0x80091000, 0x800D8000 y el overlay de gameplay
  0x80146000) -> 16 shards en `build-debugtools/cache/SCUS-94240/gcc/win-x64/cg11_..._f0/`.
  Filtro: script en el scratchpad (`sf1_caps_game.json`). Repetir tras jugar más niveles
  (las capturas crecen en `overlay_captures.json`). Verificar en juego con `overlay_loader_status`
  (`registered`, `dispatch_native`).
- **Widescreen:** en el fork es mod-owned (main.cpp fuerza 4:3 lo que venga de game.toml/settings).
  Nuevo paquete `mods/preloaded/packages/sf1.presentation.widescreen` + plugin estático
  `plugins/sf1_widescreen.c` (`psx_mod_set_fixed_display_aspect`, opción 16:9 / 21:9), enlazado
  con `target_sources` en CMakeLists.txt. `[widescreen] hud_sprt_squash/auto_ui_squash` en game.toml.
  Activado en `build-debugtools/mods/state.toml` (backup state.toml.bak). Log al arrancar:
  "widescreen 16:9 (native-wide ...; engages at game entry)". Sin probar aún en gameplay:
  posible pop-in en los bordes (el juego culea para 4:3; se arregla con `[[widescreen.cull.keep]]`).
- Memory cards (`saves/card1.mcd`, `card2.mcd`): formateadas, sin partidas aún.
- Recompilación con el historial `overlay_captures.json.d` (68 archivos, 72 regiones de juego
  únicas, sobre todo 0x8013E000–0x80153000 dentro de la ventana de texto): +264 shards (280 en
  total). Cargados en vivo con `overlay_rescan`: native calls subiendo cada frame (0x80145BEC…).
  Repetible: `bash tools/compile_overlays.sh sf1` (desde la raíz) tras jugar niveles nuevos.
- Audio verificado en vivo (`audio_stats`): SPU + CD-XA audibles, 0 underruns. (El "no se
  escucha" era el volumen del PC.)
- `settings.toml` window_width 960 -> 1440 (16:9 = 1440x810).
- Memory card verificada: `saves/card1.mcd` slot 1 = `BASCUS-94240` (cabecera "SC" válida), escrita
  por el juego al terminar misión. Guardar/cargar OK (falta solo confirmar la carga en juego).

### Pendientes de pulido SF1 (opcionales)
- Compilar overlays de los niveles que se vayan jugando (`bash tools/compile_overlays.sh sf1`).
- Mods de framework disponibles en el launcher: PGXP, Fast Loading / CD Speed (cargas más cortas).
- Build release sin herramientas de debug (`-DPSX_DEBUG_TOOLS=OFF`) para jugar; la debugtools
  se mantiene para diagnóstico.
- Widescreen: si aparece pop-in en bordes, `[[widescreen.cull.keep]]` / `[widescreen.cull]
  auto_screen_x` (el port de SF2 usa `screen_h_imms`), requiere regen.
- Sensibilidad del mouse en el launcher (hoy en game.toml).
