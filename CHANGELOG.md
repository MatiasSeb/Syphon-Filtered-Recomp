# Cambios / Changelog

Cada versión tiene su sección `## vX.Y.Z`. Al subir el tag, el texto de esa sección se usa como notas del Release (`tools/release_notes.py`). Sin sección, el Release no se publica. Lo que aún no sale se anota en `## Sin publicar`.

Each version has its own `## vX.Y.Z` section, used as the Release notes when the tag is pushed.

## Sin publicar

## v0.3.0 — 2026-12-11

### Quitado
- **Carga rápida**: aceleraba el juego en plena partida (Syphon Filter lee el disco mientras juegas), lo que daba tirones y cortes de audio. El launcher la apaga sola al jugar.

### Añadido
- **Packs de texturas HD** (Configurar → Gráficos → Pack de texturas HD): copia los PNG de un pack en la carpeta que abre el botón y el juego los usa (solo OpenGL). Sirven los PNG que guarda «Guardar texturas», retocados.
- **PGXP (experimental)** en Configurar → Gráficos → Precisión 3D: polígonos y texturas 3D más precisos. Se nota con supersampling 2x o más. La instalación compila una versión extra del juego para esto (~1 minuto más).
- **Filtro CRT mejorado** (Configurar → Gráficos → Estilo de TV): curvatura de pantalla y máscara de fósforo, cada una de 0 a 1. El preset Fiel las enciende suaves. Los juegos instalados antes necesitan reinstalarse para tenerlo.

### Removed (English)
- **Fast loading**: it sped the game up mid-play (Syphon Filter reads the disc while you play), causing stutter and audio dropouts. The launcher turns it off when you play.

### Added (English)
- **HD texture packs** (Configure → Graphics → HD texture pack): copy a pack's PNGs into the folder the button opens and the game uses them (OpenGL only). The PNGs saved by «Save textures», edited, work as a pack.
- **PGXP (experimental)** in Configure → Graphics → 3D precision: more precise 3D polygons and textures. Visible with 2x supersampling or more. Installing builds an extra version of the game for it (~1 more minute).
- **Better CRT filter** (Configure → Graphics → TV style): screen curvature and phosphor mask, 0 to 1 each. The Faithful preset turns them on lightly. Games installed earlier need a reinstall.

## v0.2.1 — 2026-12-11

### Añadido
- **Guardar texturas para packs HD** (Configurar → Gráficos): cada textura que dibuja el juego se guarda una vez como PNG, para que alguien pueda hacer un pack en alta resolución. Apagado por defecto. Los juegos instalados antes necesitan reinstalarse para tenerlo. Todavía no se cargan packs.
- **Exportar partidas** (Configurar → Partidas): la memory card entera como `.mcr`/`.mcd` (DuckStation, ePSXe, PCSX), `.srm` (RetroArch), `.gme` o `.vgs`, o una sola partida como `.mcs`.
- **Versus local** (Configurar → Controles → Jugadores): un jugador, teclado y mouse contra mando, o dos mandos, para el modo de 2 jugadores de SF2 y SF3. Todavía no se ha probado con dos mandos de verdad: si algo falla, usa **Reportar en GitHub**.
- **Reportar en GitHub** en la pantalla de error de un juego y en la instalación fallida: copia el reporte y abre el formulario de problemas.
- Plantilla "Sugerir una idea" para los issues.

### Cambiado
- El mando ahora funciona como jugador 1 sin dejar de lado el teclado y el mouse (antes el jugador 1 era solo teclado y la columna Mando no se usaba).
- La interpolación de cuadros (Gráficos) ahora dice "No recomendado".

### Added (English)
- **Save textures for HD packs** (Configure → Graphics): every texture the game draws is saved once as PNG, so HD packs can be made. Off by default; games installed earlier need a reinstall. Packs are not loaded yet.
- **Export saves** (Configure → Saves): the whole memory card as `.mcr`/`.mcd`, `.srm`, `.gme` or `.vgs`, or a single save as `.mcs`.
- **Local versus** (Configure → Controls → Players): single player, keyboard and mouse vs controller, or two controllers, for the 2-player mode of SF2 and SF3. Not yet tested with two real controllers: please report any problem.
- A controller now drives player 1 alongside keyboard and mouse.
- **Report on GitHub** button on the crash screen and on a failed install: copies the report and opens the issue form.

## v0.2.0 — 2026-12-10

### Añadido
- **Botones del mouse reasignables** (Configurar → Mouse): cada botón (izquierdo, derecho, central y los dos laterales) puede apretar cualquier botón de PS1, o nada. El que tenga L1 es el que apunta. El dibujo de Controles muestra lo que elegiste.
- **Saltar videos** (Configurar → Comodidad): casilla opcional, apagada por defecto, que salta las intros y escenas en video apenas empiezan.
- **Guardados rápidos en el launcher** (Configurar → Partidas): las ranuras del menú F7 del juego con su miniatura y fecha, y un botón para borrar las que no uses (pide confirmación).
- **Launcher en inglés**: sigue el idioma de Windows y se cambia arriba a la derecha de la biblioteca (Automático / Español / English).
- **Aviso de versión nueva**: al abrir, el launcher revisa en GitHub si hay un release más nuevo y muestra un botón para descargarlo. Se apaga en la biblioteca.

### Added (English)
- **Remappable mouse buttons** (Configure → Mouse): each button (left, right, middle and both side buttons) can press any PS1 button, or nothing. The one with L1 aims.
- **Skip videos** (Configure → Comfort): optional checkbox, off by default, that skips intros and video cutscenes.
- **Quick saves in the launcher** (Configure → Saves): the in-game F7 slots with thumbnail and date, and a button to delete them.
- **English launcher**: follows the Windows language; switch it at the top right of the library.
- **New version notice**: the launcher checks GitHub for a newer release on start. It can be turned off.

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
