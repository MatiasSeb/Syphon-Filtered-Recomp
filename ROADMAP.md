# Roadmap — Syphon Filter Recomped

Revisado el 2026-12-11. La arquitectura está en `docs/ARQUITECTURA.md` y lo que ya funciona en
el README. Formato **Ahora / Después / Más adelante**. Lo hecho queda al final como registro.

Estado: **v0.3.0** (2026-12-11) en
[MatiasSeb/Syphon-Filtered-Recomp](https://github.com/MatiasSeb/Syphon-Filtered-Recomp/releases):
packs de texturas HD, PGXP (experimental), filtro CRT con curvatura y máscara de fósforo, y
sin la carga rápida que daba tirones. Antes, en la v0.2.1: versus local, mando en el jugador 1,
exportar partidas, guardar texturas y botón de reportes. Releases automáticos (GitHub Actions)
con notas desde `CHANGELOG.md`. Lo que sigue: probar el versus local con dos mandos reales y la
v0.4.0 (versus online, estadísticas y launcher con mando).

## Publicada — v0.3.0 (versus local, contenido y gráficos)

Elegida el 2026-12-11 y **publicada el 2026-12-11**. Se sumaron PGXP y filtro CRT; los 60 FPS
reales y el selector de misión se descartaron. El versus local va primero porque el versus online (v0.4.0) depende
de que funcione.

| # | Qué | Notas | Estado |
|---|---|---|---|
| 1 | **Versus local** en SF2 y SF3 con dos mandos, o teclado + mando. | Confirmar que el modo corre bien y que el launcher asigna el jugador 2. | Publicado en v0.2.1 (opción Jugadores en Controles); falta probarlo con dos mandos |
| 2 | ~~Teclas directas de armas (1–9)~~ | Descartada el 2026-12-11: la rueda del mouse ya cambia de arma. | Descartada |
| 3 | **Exportar partidas** (una o la tarjeta entera) para llevarlas a otro emulador o consola. | Formatos: `.mcr`/`.mcd` (tarjeta cruda: DuckStation, ePSXe, PCSX, RetroArch `.srm`), `.gme` (DexDrive), `.vgs`, y `.mcs` para una sola partida. `.psv` (PS3) lleva firma: no se hace. | **Hecho** (v0.2.1) |
| 4 | ~~Selector de misión~~ | Descartada el 2026-12-11: el juego ya trae selector de misión al terminarlo. | Descartada |
| 5 | **Texturas en alta resolución** (packs de reemplazo). | Paso 1 (volcado) publicado en v0.2.1. Paso 2 hecho el 2026-12-11 en `patches/psxrecomp`: el renderer OpenGL dibuja los PNG de `texture-pack/` (botón «Abrir carpeta del pack» en Gráficos). Probado en SF1 con un pack de prueba teñido: los botones del menú salen con la textura del pack. Falta un pack real hecho por alguien. | **Hecho** (v0.3.0) |
| 6 | **PGXP completo** (geometría sin temblor, más precisa que `geometry_correction`). | Hecho el 2026-12-11 en `games/` y el launcher: la variante `_pgxp` lleva los plugins del juego, la instalación la compila en una segunda pasada (~1 min más; si falla, el juego queda jugable) y Gráficos trae la casilla «PGXP (experimental)», que activa el mod y lanza el exe `_pgxp`. Probado en SF1: arranca sin errores; falta comparar la imagen. | **Hecho** (v0.3.0) |
| 7 | **Filtro CRT mejorado** (curva de pantalla, máscara de fósforo), como Killer Instinct. | Hoy hay `crt_filter` raw/crt/composite/trinitron y scanlines. Hecho el 2026-12-11 en `patches/psxrecomp`: `crt_curvature` y `crt_mask` en el shader de presentación de OpenGL, con barras en Gráficos; probado en SF1. Solo OpenGL; con interpolación de cuadros no hay curvatura. | **Hecho** (v0.3.0) |
| 8 | ~~60 FPS reales~~ | Descartada el 2026-12-11 a pedido del autor. | Descartada |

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
