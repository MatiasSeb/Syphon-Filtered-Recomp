# Cambios / Changelog

Cada versión tiene su sección `## vX.Y.Z`. Al subir el tag, el texto de esa sección se usa como notas del Release (`tools/release_notes.py`). Sin sección, el Release no se publica. Lo que aún no sale se anota en `## Sin publicar`.

Each version has its own `## vX.Y.Z` section, used as the Release notes when the tag is pushed.

## Sin publicar

## v0.1.1 — 2026-12-10

### Añadido
- **Importar partidas** (Configurar → Partidas → Importar partidas...): trae partidas de memory card de otros emuladores (DuckStation, ePSXe, RetroArch...) o de una consola: tarjetas `.mcd`/`.mcr`/`.gme`/`.vgs` y partidas sueltas `.mcs`/`.psv`. Marca solas las del juego, avisa las de otro juego, y respalda tu memory card antes de cambiarla (`saves\respaldos`). Los save states de emuladores no sirven.

### Cambiado
- Las herramientas de compilación que baja el launcher quedan fijadas a una versión probada (cmake-clang-v1 1.0.14) y la descarga se verifica antes de usarla: una versión nueva publicada por otros ya no puede romper la instalación.

### Added (English)
- **Import saves** (Configure → Saves → Import saves...): memory card saves from other emulators or a console (`.mcd`/`.mcr`/`.gme`/`.vgs` cards, `.mcs`/`.psv` single saves). Your card is backed up first. Emulator save states are not supported.

### Changed (English)
- The build tools the launcher downloads are pinned to a tested version (cmake-clang-v1 1.0.14) and verified by SHA-256 before use.

## v0.1.0 — 2026-12-10

Primera versión pública. / First public release.

### Añadido
- **Syphon Filter 1, 2 y 3** (PS1, USA) recompilados a nativo para Windows, con un launcher para los tres.
- **Mouse 1:1:** el mouse gira la cámara y apunta directo; clic derecho apunta, clic izquierdo dispara y la rueda cambia de arma.
- **Pantalla ancha** 16:9 / 21:9, hasta 4× de resolución interna y presets de gráficos **Fiel** (como la PS1) y **Mejorado**.
- **Carga rápida**, rebobinar (F8) y guardado rápido (F7).
- SF2 cambia solo al disco 2.
- **Controles** de teclado y mando configurables, iguales en los tres juegos (**Igual en los 3 juegos**) o por juego.
- **Instalación desde tus discos:** eliges la carpeta y el launcher genera y compila en tu PC todos los juegos que encuentra (la primera vez baja ~200 MB de herramientas).
- Tiempo jugado por juego y pantalla de error con **Copiar reporte** si un juego se cae.

### Added (English)
- **Syphon Filter 1, 2 and 3** (PS1, USA) statically recompiled to native Windows, with one launcher for all three.
- **True 1:1 mouse aim** (right click aims, left click fires, wheel switches weapons).
- **Widescreen** 16:9 / 21:9, up to 4× internal resolution, **Faithful** and **Enhanced** graphics presets.
- Fast loading, rewind (F8) and quick save (F7). SF2 swaps to disc 2 on its own.
- Remappable keyboard and gamepad, shared across the three games or per game.
- Install from your own discs: pick the folder and the launcher generates and builds every game it finds on your PC (first time downloads ~200 MB of tools).
- Play time per game and a crash screen with **Copy report**.
