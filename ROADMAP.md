# Roadmap — Syphon Filter Recomped

Revisado el 2026-12-11. La arquitectura está en `docs/ARQUITECTURA.md` y lo que ya funciona en
el README. Formato **Ahora / Después / Más adelante**. Lo hecho queda al final como registro.

Estado: **v0.2.1** (2026-12-11) en
[MatiasSeb/Syphon-Filtered-Recomp](https://github.com/MatiasSeb/Syphon-Filtered-Recomp/releases):
versus local, mando en el jugador 1, exportar partidas, guardar texturas para packs HD y botón
de reportes. Antes, en la v0.2.0: botones del mouse reasignables, saltar videos, guardados
rápidos en el launcher, launcher en inglés y aviso de versión nueva. Releases
automáticos (GitHub Actions) con notas desde `CHANGELOG.md`, igual que Killer Instinct. Las
pruebas en vivo de SF2 y SF3 (cambio de disco, partidas, ~25 niveles, HUD ancho) ya están
hechas. Lo que sigue: la v0.3.0 (versus local, exportar partidas, selector de
misión, texturas HD, PGXP, filtro CRT y 60 FPS reales) y después la v0.4.0 (versus online,
estadísticas y launcher con mando).

---

## Ahora — Pendientes después de la v0.2.0

**Probar jugando** (lo que nunca se ha visto funcionar)

| # | Qué | Por qué importa | Estado |
|---|---|---|---|
| 1 | **SF2: cambio a disco 2** automático. Probado en vivo el 2026-12-10 con una partida importada (`.gme`): al pedir el disco 2 en la misión de escape del laboratorio, el plugin `sf2_disc_swap` lo cambió solo y el juego siguió. | Si falla, SF2 no se puede terminar. | **Hecho** |
| 2 | **SF3: guardar y cargar partida** (2026-12-10): las partidas importadas de un `.gme` cargan, y guardar desde el juego funciona. | Sin esto SF3 no se puede jugar en varias sesiones. | **Hecho** |
| 3 | **SF2 y SF3: recorrer niveles** sin capturas de overlays: probados unos 25 niveles cargando partidas (2026-12-10), sin cuelgues ni caídas. | Un overlay que falle puede colgar un nivel. | **Hecho** |
| 4 | **SF3: HUD en pantalla ancha**: se ve bien, igual que en SF1 y SF2 (2026-12-10). | Se ve mal si está corrido. | **Hecho** |
| 5 | Presets **Fiel** y **Mejorado** vistos en los tres juegos (2026-12-10). La interpolación de cuadros queda como opción en Gráficos, apagada y marcada "no recomendado" (2026-12-11). | Hoy es "experimental" en las notas. | **Hecho** |

**Blindar la instalación**

| # | Qué | Estado |
|---|---|---|
| 6 | Toolchain fijado a `cmake-clang-v1` v1.0.14 con verificación SHA-256 de la descarga. Probado de punta a punta el 2026-12-10 en carpeta nueva con perfil vacío: bajó la 1.0.14 desde la URL fija, pasó el SHA, se instaló en `.../cmake-clang-v1/1.0.14`, SF1 compiló (con toolchain de overlays) y abrió. | **Hecho** |
| 7 | Tests en el workflow: `ctest` corre `mouse_aim` y `memcard_io` (importador de partidas con tarjetas sintéticas) antes de empaquetar; si fallan, no hay zip. | **Hecho** |
| 8 | Descripción y etiquetas del repo (topics: static-recompilation, ps1, psxrecomp, syphon-filter…) puestas en la página del repo (2026-12-10). | **Hecho** |
| 9 | Repo listo para reportes (2026-12-11): plantillas "Reportar un problema" (con opciones cambiadas y casillas de revisión) y "Sugerir una idea", sin issues en blanco, y botón **Reportar en GitHub** en la pantalla de error y en la instalación fallida (copia el reporte y abre el formulario). Falta leer los primeros reportes: la pantalla de error nunca se ha visto con un crash real. | Esperando reportes |

**Riesgos**

- Dependencia externa: el instalador baja el toolchain de RetroPorting-Toolchains. Ya está
  fijado (punto 6); si ese release se borrara, la instalación falla y habría que publicar
  una versión del launcher con otro pack.
- SF2 y SF3 ya se probaron en vivo (cambio de disco, partidas, ~25 niveles, HUD ancho);
  falta solo jugarlos de principio a fin.
- La primera instalación compila en el PC del jugador: un PC con poco espacio o antivirus
  agresivo puede fallar; el `install.log` y la plantilla de issues ayudan a diagnosticarlo.

## Hecho — v0.2.0 (mouse, comodidad e inglés)

Elegido el 2026-12-10: alto valor para quien juega con mouse y teclado, esfuerzo medio y
sin tocar lo difícil (60 FPS, online). **Publicada el 2026-12-10** después de probarla
dentro del juego (botones del mouse, saltar videos, F7 → Partidas e inglés).

| # | Qué | Estado |
|---|---|---|
| 1 | **Botones del mouse reasignables** (Configurar → Mouse): `[controller.mouse_buttons]` en psxrecomp (cambio aprobado, en `patches/psxrecomp`), apunta el botón que tenga L1. Las sensibilidades horizontal/vertical ya existían. | **Hecho** |
| 2 | **Saltar videos**: casilla opcional en Comodidad, apagada por defecto (`[video] auto_skip_fmv` del runtime). Saltar **diálogos** queda para después: no hay soporte en el runtime. | **Hecho** |
| 3 | **Guardados rápidos**: el runtime ya traía 12 ranuras con miniatura (F7). El launcher las muestra en Partidas y permite borrarlas. | **Hecho** |
| 4 | **Launcher en inglés**: sigue a Windows, se cambia arriba a la derecha. `tools/check_i18n.py` revisa que no quede texto sin traducir. | **Hecho** |
| 5 | **Aviso de versión nueva** (GitHub API, anónimo, se puede apagar). | **Hecho** · se verá con el próximo release |

Tests nuevos en CI (6 en total): `memcard_io`, `savestates`, `update_check`,
`mouse_pad_adapter` (runtime con el parche), `i18n_keys` y `mouse_aim`.

Otros pendientes de esta etapa:
- [x] Perfil global probado en los tres juegos: Controles, Mouse y Comodidad (2026-12-11).
- [x] `tools/build_all.sh`: parche + tests + release, y con `--discs` genera y compila los
      tres juegos con el toolchain del instalador (2026-12-11).
- [ ] Capturas del launcher para el README (sin contenido del juego): la biblioteca ya está
      (`docs/img/biblioteca.jpg`, 2026-12-11); faltan Configurar → Mouse y Partidas.
- [ ] Idea, sin prioridad: zip "completo" para instalar sin internet (trae las herramientas
      en una carpeta junto al exe, ~240 MB, con sus avisos de licencia). Hoy el launcher
      busca las herramientas en el PC (compartidas con otros recomps del kit) y solo las
      baja si no están.

## Próxima — v0.3.0 (versus local, contenido y gráficos)

Elegida el 2026-12-11; el 2026-12-11 se sumaron PGXP, filtro CRT y 60 FPS (los 60 FPS
venían de la v0.4.0). El versus local va primero porque el versus online (v0.4.0) depende
de que funcione.

| # | Qué | Notas | Estado |
|---|---|---|---|
| 1 | **Versus local** en SF2 y SF3 con dos mandos, o teclado + mando. | Confirmar que el modo corre bien y que el launcher asigna el jugador 2. | Publicado en v0.2.1 (opción Jugadores en Controles); falta probarlo con dos mandos |
| 2 | ~~Teclas directas de armas (1–9)~~ | Descartada el 2026-12-11: la rueda del mouse ya cambia de arma. | Descartada |
| 3 | **Exportar partidas** (una o la tarjeta entera) para llevarlas a otro emulador o consola. | Formatos: `.mcr`/`.mcd` (tarjeta cruda: DuckStation, ePSXe, PCSX, RetroArch `.srm`), `.gme` (DexDrive), `.vgs`, y `.mcs` para una sola partida. `.psv` (PS3) lleva firma: no se hace. | **Hecho** (v0.2.1) |
| 4 | **Selector de misión** con los códigos de trucos originales de cada juego, para volver a niveles ya jugados. | | Sin empezar |
| 5 | **Texturas en alta resolución** (packs de reemplazo). | El runtime ya trae el lector de packs (`hd_texture_pack`, formato `Hashes.ini` + PNG) y su test, pero **no está conectado al render**: hay que tocarlo en psxrecomp (preguntar antes). Paso 1 hecho y publicado en v0.2.1 (en `patches/psxrecomp`): volcado de texturas a PNG con las claves del lector, opción en Gráficos, probado en SF1. Paso 2: dibujar los packs en OpenGL (el shader lee la VRAM directo; cambio grande). | En curso · riesgo alto |
| 6 | **PGXP completo** (geometría sin temblor, más precisa que `geometry_correction`). | Build variante `-DPSX_PGXP_VARIANT=ON`: duplica el tiempo de compilación en la PC del jugador. Probado en SF1 el 2026-12-11: compila (`Syphon_Filter_Recompiled_pgxp.exe`, +5 MB) pero no arranca, porque los plugins del juego (pantalla ancha) solo existen para el exe normal. Además PSXRecomp lo marca experimental (`docs/ENHANCEMENTS.md` G1.10: falta su prueba A/B antes de ofrecerlo). Hay que hacer que la variante cargue los plugins, en psxrecomp. | Bloqueado |
| 7 | **Filtro CRT mejorado** (curva de pantalla, máscara de fósforo), como Killer Instinct. | Hoy hay `crt_filter` raw/crt/composite/trinitron y scanlines. Hecho el 2026-12-11 en `patches/psxrecomp`: `crt_curvature` y `crt_mask` en el shader de presentación de OpenGL, con barras en Gráficos; probado en SF1. Solo OpenGL; con interpolación de cuadros no hay curvatura. | **Hecho** (sin publicar) |
| 8 | **60 FPS reales** (lógica desbloqueada, no interpolación). | El más difícil: la física y las animaciones van atadas a los cuadros, hay que encontrarlo por juego. Puede quedar fuera de la v0.3.0 si no sale limpio en los tres. | Sin empezar · riesgo alto |

## Después — v0.4.0 (online, estadísticas y mando)

- [ ] Versus online con rollback por IP usando `lib/recomp-net` de psxrecomp (como
      Killer Instinct), una vez probado el versus local de la v0.3.0.
- [ ] Estadísticas por juego (misiones completadas, precisión, tiempo) leídas de la
      memoria del juego.

## Más adelante

- Saltar diálogos con una tecla (necesita investigar cómo los avanza cada juego).

**Mouse y teclado**
- [ ] Curva de aceleración opcional para trackpad.

**Gráficos y audio**
- [ ] Revisar `texture_lod`, `anisotropic_filtering` y `dithering` del runtime.
- [ ] Música en mejor calidad, si los archivos del disco lo permiten: investigar.
- [ ] `CD Speed` (acelerador de cargas más agresivo): evaluar.
- [ ] PGO (`-DPSX_PGO=generate/use`) para el build de juego.

**Launcher**
- [ ] Botón "Recapturar arte" (`tools/capture_art.py`).
- [ ] Overlays: compilar las capturas del jugador al cerrar el juego, si hiciera falta.

**Mando** (al final: el proyecto apunta a jugar con mouse y teclado)
- [ ] Recorrer todas las pantallas del launcher con un mando real.
- [ ] Confirmar en el juego que `input.ini` toma la reasignación de botones.
- [ ] Marcar los botones de mando repetidos (el teclado ya los marca).

## Al final

- [ ] Ofrecer upstream (a PSXRecomp) los cambios de `patches/psxrecomp/`: rueda y botones
      del mouse configurables, y lo que se sume en la v0.3.0.

---

## Hecho

**Juego**
- [x] Rueda del mouse para cambiar de arma (probada 2026-12-10): `[controller.mouse_wheel]`
      en `game.toml`; cambio en el runtime, va en `patches/psxrecomp/`.
- [x] Presets de gráficos **Fiel** (1x, sin filtros, CRT + scanlines) y **Mejorado** (4x,
      suavizado, bilineal, corrección de geometría y texturas con perspectiva).
- [x] Sección **Comodidad** (probada 2026-12-10): carga rápida
      (`psx.enhancement.fast-loading`), rebobinar y lista de teclas del juego.
- [x] Atajos del runtime sin choques (probado): Tab queda para Select (sin turbo
      mantenido) y el medidor pasa de F (Disparar) a F3.

**Launcher**
- [x] **Importar partidas** de memory card de otros emuladores o de consola (tarjetas
      `.mcd/.mcr/.gme/.vgs`, partidas sueltas `.mcs/.psv`) en Configurar → Partidas, con
      respaldo previo (2026-12-10). Probado en una instalación aparte: las partidas de SF2
      quedaron idénticas byte a byte. Sirve para saltar a puntos de prueba (disco 2 de SF2,
      partidas de SF3).
- [x] **Perfil global**: "Igual en los 3 juegos" en Gráficos/Pantalla, Audio, Controles,
      Mouse y Comodidad (activado por defecto). La pantalla ancha siempre es por juego.
- [x] Esquema de teclado + mouse por acción y "Restaurar controles por defecto".
- [x] Tiempo jugado en la tarjeta (probado 2026-12-10), también con el launcher cerrado.
- [x] Pantalla de error cuando un juego se cae: detalle de `psx_crash.txt`, datos del
      reporte, "Copiar reporte" y "Abrir carpeta".
- [x] El estado del launcher guarda discos elegidos, carpeta de discos y "cerrar al jugar".

**Publicación en GitHub (v0.1.0, 2026-12-10)**
- [x] Repo público `MatiasSeb/Syphon-Filtered-Recomp`; sin discos, BIOS, código generado
      ni rutas de esta PC (filtro `nodiscs`, `CLAUDE.md`/`KICKOFF.md` fuera).
- [x] Prueba como PC limpio (perfil vacío, sin MSYS2): toolchain + SF1 en 77 s; arreglo de
      las junctions `games/sfN/psxrecomp` (overlays compilados).
- [x] Controles del launcher en instalaciones nuevas e instalación en fila de todos los
      juegos al elegir la carpeta de discos (probados en carpeta nueva).
- [x] GitHub Actions: `tools/build_release.sh` compila todo desde cero; zip + `.sha256` en
      cada push; al subir el tag publica el release con la sección de `CHANGELOG.md`.
- [x] Licencias (`LICENSE.txt`, `THIRD-PARTY-NOTICES.txt`), `LEEME.txt`, README bilingüe,
      plantilla de issues.

**Empaquetado (fase 8)**
- [x] Asistente: "Carpeta de mis discos..." reconoce los discos por serial; INSTALAR baja
      el toolchain si falta, genera y compila con barra de progreso y log.
- [x] `tools/package_release.sh` → zip de ~36 MB (launcher, proyectos, psxrecomp con el
      parche, recomp-ui, emitters precompilados, OpenBIOS recompilado), con revisión de
      que no vaya nada de Sony ni rutas de esta PC.
- [x] Instalación completa probada desde el zip (carpeta de prueba aparte), los tres juegos.
- [x] Sin ruta del disco en el zip: el launcher la escribe con los discos del jugador.
