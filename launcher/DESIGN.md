# Launcher de colección — diseño

## Objetivo
Una sola app para elegir entre SF1, SF2 y SF3, configurar controles, gráficos y mouse, y
lanzar el juego. Debe sentirse igual o más completo que el launcher de cualquier recomp
individual hecho con recomp-ui.

## Qué reutilizamos de recomp-ui (confirmar contra su README)
- Ventana, tema, arte de control PS1, pantallas de controles (por jugador, deadzone,
  remapeo), gráficos (escala, renderer, aspecto, widescreen, filtrado, AA), memory cards,
  hotkeys, frontend de mods.
- Verificación de disco por serial/región mediante callback del host.
- Integración: submódulo + `recomp_target_launcher_ui()` en CMake; en `main()`
  `launcher_profile_apply()` → llenar game-info y settings → `recomp_launcher_run_window()`
  que devuelve LAUNCH / QUIT / UNAVAILABLE.

## Qué agregamos
1. **Pantalla de biblioteca** (antes de las pantallas de recomp-ui): 3 tarjetas con portada,
   año, estado del disco (✔ verificado / ✖ falta / ⚠ revisión incorrecta) y "último jugado".
2. **Registro de juegos**: se lee de `collection.toml`.
3. **Rutas de disco**: el usuario las elige una vez por juego (SF2 pide Disc 1 y Disc 2);
   se guardan en la config local, nunca en el repo. Verificación con la misma lógica que
   `tools/verify_discs.py` (SYSTEM.CNF → serial).
4. **Pestaña "Mouse"** (nuestra): sensibilidad, invert Y, free look, desactivar autoaim al
   mover, botón de apuntado manual y de disparo. Unidades estilo CS2 (0.022 °/cuenta) para que
   la sensibilidad se pueda copiar de otros juegos.
5. **Settings en dos capas**: `profiles/global.toml` + `profiles/<id>.toml` (override).
   La UI muestra "usar global" / "personalizar para este juego".
6. **Lanzamiento**: `CreateProcess` del ejecutable `sfN.exe` con `--config <ruta>`
   (y `--disc1/--disc2` para SF2). El launcher se oculta y vuelve al cerrar el juego.
   Si el juego sale con error, mostrar el log.

## Integración con recomp-ui: dos opciones
- **A (preferida)**: llamar a `recomp_launcher_run_window()` una vez por juego seleccionado,
  después de nuestra pantalla de biblioteca, pasándole el game-info de ese juego. Si devuelve
  LAUNCH, lanzamos el proceso. No requiere tocar recomp-ui.
- **B**: si A no permite volver a la biblioteca sin reiniciar la ventana, proponer upstream un
  "modo biblioteca" genérico en recomp-ui (lista de juegos del host). No forkear sin necesidad.

Decidir A o B en la Fase 7 tras leer el código de recomp-ui.

## Estado (2026-12-07) — v1 implementada (opción C)
Se eligió una tercera vía, más simple que A/B y sin tocar recomp-ui: **el launcher de la
colección es una app propia (SDL3 + Dear ImGui de recomp-ui) que solo hace la biblioteca**;
la configuración por juego la sigue haciendo el launcher recomp-ui de cada ejecutable.
- `launcher/src/collection.cpp`: lee `collection.toml`; por juego detecta el build
  (`games/<id>/build-release` o `build-debugtools`, nombre del exe en
  `psxrecomp_exe_name-psx-runtime.txt`) y los discos (`[game] discs` de game.toml o
  `[disc] path` del settings.toml del build).
- `launcher/src/disc_probe.cpp`: serial real del disco (cue -> bin -> ISO9660 -> SYSTEM.CNF ->
  BOOT), comparado con `discs` de collection.toml (✔ / ✖ con motivo).
- Botones: **JUGAR** (`<exe> --no-launcher`, arranca directo con la config guardada),
  **Configurar** (abre el launcher recomp-ui del juego: controles, gráficos, mods, memory
  cards, disco), **Partidas** (abre `games/<id>/saves`). Enter/flechas/mando navegan.
- El launcher se oculta mientras el juego corre (proceso aparte, cwd = carpeta del build) y
  vuelve al cerrarse, mostrando el código de salida y dónde está el reporte si fue un crash.
- Último jugado en `launcher/build/collection_state.ini` (local).
- Build: `tools/mingw.sh cmake -S launcher -B launcher/build -G Ninja -DCMAKE_BUILD_TYPE=Release`
  + `tools/mingw.sh cmake --build launcher/build`. SDL3 sale del `_deps/sdl3-src` de un juego.
- Probado: detecta SF1/SF2 compilados y los 3 discos con su serial; JUGAR abre SF1, el
  launcher se oculta y vuelve al cerrarlo (bug de Enter "pegado" corregido con ClearInputKeys).

### Pendiente (v2)
- Pestaña Mouse global (sensibilidad / invert Y) que escriba la config de cada juego.
- Perfiles global + por juego; portadas (arte propio, nada de terceros); ícono del exe.
- SF3 cuando exista `games/sf3`.
