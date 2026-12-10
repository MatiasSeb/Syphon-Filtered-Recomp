# Syphon Filter Recomped

Recompilación estática no oficial de **Syphon Filter 1, 2 y 3** (PlayStation, USA) a nativo
para Windows, con un launcher propio y **mira con mouse 1:1** (raw input, no un stick emulado).

Basado en [PSXRecomp](https://github.com/mstan/psxrecomp) (fork
[Alexbeav/psxrecomp](https://github.com/Alexbeav/psxrecomp)) y
[recomp-ui](https://github.com/RetroPortingToolKit/recomp-ui).

> **Este repo no incluye ningún dato de los juegos**: ni discos, ni BIOS, ni código
> generado a partir de ellos. Necesitas tus propios discos; el juego se genera y compila en
> tu PC a partir de tu copia.
>
> Proyecto gratuito y **no comercial** (lo exige la licencia de PSXRecomp). Syphon Filter es
> marca de Sony Interactive Entertainment; este proyecto no está afiliado a Sony ni a Bend
> Studio.

**English:** Unofficial native Windows ports of Syphon Filter 1, 2 and 3 (PS1, USA), made by
static recompilation, with true 1:1 mouse aiming, widescreen and up to 4× internal
resolution. **No game data is included: you need your own discs.** Download the zip from
[Releases](../../releases), run `SyphonFilterRecomped.exe`, pick the folder with your `.cue`
files, click INSTALAR (install) on each game and then JUGAR (play). The game is generated and
compiled on your PC from your own disc. Free and non-commercial.

## Qué tiene

| | SF1 | SF2 | SF3 |
|---|---|---|---|
| Juego completo a nativo (OpenBIOS, sin BIOS de Sony) | ✅ | ✅ | ✅ |
| Mouse: girar caminando + apuntar 1:1 + clic para disparar | ✅ | ✅ | ✅ |
| Pantalla ancha 16:9 / 21:9 | ✅ | ✅ | ✅ |
| Hasta 4× resolución interna, corrección de geometría y texturas | ✅ | ✅ | ✅ |
| Memory cards | ✅ | ✅ | ⏳ sin probar guardar |
| Cambio de disco automático | — | ✅ | — |

**Launcher** (`launcher/`): biblioteca de los tres juegos, que verifica tus discos por
serial. Cada juego tiene su pantalla de configuración (gráficos, pantalla, audio, controles
de teclado y mando, sensibilidad del mouse, partidas guardadas), y todo se guarda al
momento. "Jugar" abre el juego; el launcher se oculta o se cierra, según lo elijas.

## Cómo jugar (release)

Discos (USA, `.cue/.bin`): Syphon Filter v1.1 `SCUS-94240` · Syphon Filter 2 discos 1 y 2
`SCUS-94451` / `SCUS-94492` · Syphon Filter 3 `SCUS-94640`.

Requisitos: Windows 10/11 de 64 bits, GPU con OpenGL, ~2 GB libres e internet la primera vez.

1. Baja `SyphonFilterRecomped-v<versión>-windows-x64.zip` desde [Releases](../../releases) y
   descomprímelo en una ruta corta (por ejemplo `C:\Juegos\SyphonFilterRecomped`).
2. Abre `SyphonFilterRecomped.exe`. Si Windows muestra SmartScreen: *Más información* →
   *Ejecutar de todas formas* (el exe no tiene firma digital).
3. **Carpeta de mis discos...** → elige la carpeta con tus `.cue/.bin`. El launcher
   reconoce cada disco por su serial (SF1 v1.1, SF2 discos 1 y 2, SF3).
4. **INSTALAR** en cada juego. La primera vez baja las herramientas de compilación
   (~200 MB, una sola vez), genera el juego desde tu disco y lo compila en tu PC.
5. **JUGAR**.

Sin líneas de comando. El zip no trae nada de Sony: ni discos, ni BIOS (se usa
OpenBIOS, libre), ni código generado desde el juego. Por eso la compilación ocurre en
la PC de cada jugador (modelo *setup-host* de PSXRecomp,
`psxrecomp/docs/GAME_PROJECT_SETUP.md`).

Tus partidas quedan en `games\sfN\saves` dentro de la carpeta del zip: respáldalas antes
de borrar o actualizar. Teclas, controles y más detalles: `LEEME.txt` del zip.

## Reportar un problema

Abre un [Issue](../../issues/new/choose) con la plantilla "Reportar un problema". Si un juego
se cayó, el launcher muestra una pantalla de error: aprieta **Copiar reporte** y pégalo en el
issue. No adjuntes discos, BIOS ni partes de los juegos.

## Publicar una versión

1. En [`CHANGELOG.md`](CHANGELOG.md), cambiar el título **Sin publicar** por
   `## [<versión>] - <fecha>` (y dejar un **Sin publicar** vacío arriba), y poner el mismo
   número en `VERSION`. Esa sección sale como "Novedades" en el release.
2. Subir el tag: `git tag v<versión> && git push origin v<versión>`.
3. GitHub Actions ([`.github/workflows/release.yml`](.github/workflows/release.yml)) compila
   todo desde cero con `tools/build_release.sh`, arma el zip con su `.sha256` y crea el
   release **en borrador** con las notas ya rellenadas (plantilla
   [`tools/release/NOTAS_RELEASE.md`](tools/release/NOTAS_RELEASE.md) + el changelog). Se revisa y se publica desde la
   página de Releases.

En local, lo mismo: `bash tools/build_release.sh` → `dist/SyphonFilterRecomped-v<versión>-windows-x64.zip`
(el empaquetado revisa que no vaya nada de Sony ni rutas locales). Cada push a `main` también
deja el zip como *artifact* del workflow, para probarlo antes de publicar.

## Cómo armarlo (desarrollo)

Requisitos: Windows 10/11, [MSYS2](https://www.msys2.org/) con MinGW-w64 (gcc, cmake,
ninja, python, pillow), git, y tus discos de SF1 (v1.1), SF2 (discos 1 y 2) y SF3 en
formato `.cue/.bin`.

```bash
git clone --recursive https://github.com/MatiasSeb/Syphon-Filtered-Recomp.git
cd Syphon-Filtered-Recomp
bash tools/setup_dev.sh                              # filtro de git: tus rutas de discos no se commitean
bash tools/apply_psxrecomp_patch.sh                  # cambios locales del runtime
python tools/verify_discs.py --root "<carpeta con tus discos>"
python tools/new_game.py --id sf1 --name "Syphon Filter" --cue "<ruta>/Syphon Filter (USA) (v1.1).cue"
bash tools/build_release.sh sf1                     # y lo mismo para sf2 / sf3
tools/mingw.sh cmake -S launcher -B launcher/build -G Ninja -DCMAKE_BUILD_TYPE=Release
tools/mingw.sh cmake --build launcher/build
```

Después abre `launcher/build/SyphonFilterRecomped.exe`.

Los niveles que se cargan desde el disco (overlays) se capturan mientras juegas y se
compilan a nativo con `bash tools/compile_overlays.sh sfN`. El arte del launcher se
captura de tu propio disco con `tools/capture_art.py` y no sale de tu PC.

## Estructura

```
psxrecomp/        submódulo (fork Alexbeav, c3cf19ad) + patches/psxrecomp/
recomp-ui/        submódulo
collection.toml   los tres juegos (seriales esperados)
launcher/         launcher propio (SDL3 + Dear ImGui)
games/sf1|2|3/    proyecto PSXRecomp de cada juego: game.toml, plugins, mods, notas
common/           código compartido (mouse aim) + tests/
tools/            scripts de verificación, build, overlays y arte
```

Arquitectura y decisiones: [`docs/ARQUITECTURA.md`](docs/ARQUITECTURA.md). Notas de ingeniería inversa por
juego: `games/sfN/NOTES.md`. Lo que viene: [`ROADMAP.md`](ROADMAP.md). Licencias de
terceros: [`THIRD_PARTY.md`](THIRD_PARTY.md).

## Licencia

El código propio de este repo (launcher, plugins, scripts, código común) está bajo
[PolyForm Noncommercial 1.0.0](LICENSE), la misma licencia de PSXRecomp: uso libre, pero no
comercial.
