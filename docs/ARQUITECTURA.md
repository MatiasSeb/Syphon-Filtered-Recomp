# Arquitectura y decisiones

Cómo está armado Syphon Filter Recomped y por qué. Lo que funciona hoy está en el
[README](../README.md); lo que viene, en el [ROADMAP](../ROADMAP.md).

## Piezas

| Pieza | Repo | Uso |
|---|---|---|
| PSXRecomp | [Alexbeav/psxrecomp](https://github.com/Alexbeav/psxrecomp) (fork de [mstan/psxrecomp](https://github.com/mstan/psxrecomp)) | Recompilador MIPS→C y runtime de PS1 (GPU/SPU/CD/GTE), overlays, pantalla ancha, corrección de geometría, OpenBIOS, mods y plugins. PolyForm Noncommercial 1.0.0. |
| recomp-ui | [RetroPortingToolKit/recomp-ui](https://github.com/RetroPortingToolKit/recomp-ui) | Dear ImGui + SDL3 y fuentes que usa el launcher. MIT. |

El fork se fija en el commit `c3cf19ad`, el mismo que usa el
[port de SF2](https://github.com/alexbeavs-ps1-ports/syphon-filter-2-recomp). Con el
upstream de ese momento SF1 quedaba en negro (bucle `Setloc/SeekL` sin completar, ver
`games/sf1/NOTES.md`), y el fork trae `cpu_text_overlay_capture` y
`[controller.mouse_camera]`. Los cambios propios al runtime van como parche en
`patches/psxrecomp/` (ver su README).

## Estructura

```
psxrecomp/              submódulo, una sola versión para los tres juegos
recomp-ui/              submódulo
collection.toml         los tres juegos y los seriales esperados
launcher/               launcher de la colección (biblioteca, configuración, instalador)
common/eidetic-engine/  código compartido por los tres (mouse aim)
games/sf1|sf2|sf3/      un proyecto PSXRecomp por juego: game.toml, plugins, mods, notas
tools/                  verificación de discos, build, overlays, arte y release
tests/                  tests del código común (no necesitan los discos)
```

## Decisiones

1. **Un ejecutable por juego y un launcher que los abre como procesos.** El runtime de
   PS1 tiene estado global y el código generado de cada juego usa los mismos nombres
   (`func_8001xxxx`). Meter los tres en un binario obligaría a renombrar símbolos y aislar
   estado. Con procesos separados el aislamiento es gratis: si un juego se cae, el
   launcher sigue vivo y muestra el error.
2. **Una sola versión del framework para los tres.** Si un juego necesita un fix, se sube
   la versión para todos y se prueban los tres.
3. **Mouse aim compartido.** Los tres usan el motor de Eidetic/Bend: la lógica se escribe
   una vez y cada juego aporta sus direcciones y constantes. Cada dirección lleva un
   comentario con juego, serial y cómo se encontró.
4. **Gráficos por juego en `game.toml`** (`[widescreen]`, `[video]`), expuestos en el
   launcher.
5. **Ajustes en dos capas:** cada sección del launcher puede ser igual en los tres juegos
   ("Igual en los 3 juegos") o propia de un juego. El launcher escribe la config y cada
   ejecutable la lee al arrancar.
6. **Nada de los juegos en el repo ni en el release.** Ni discos, ni BIOS, ni código
   generado, ni capturas de overlays, ni partidas. El release trae el launcher, los
   proyectos y el framework en fuente; el jugador elige sus discos y el juego se genera y
   compila en su PC (modelo *setup-host* de PSXRecomp, `psxrecomp/docs/GAME_PROJECT_SETUP.md`).
   El BIOS es OpenBIOS, libre.
7. **Cambios al framework, lo mínimo.** Primero config, plugin o mod en `games/` o
   `common/`. Si hay que tocar `psxrecomp/`, que sea un fix genérico, documentado en el
   parche y ofrecible upstream.

## Launcher

- Biblioteca con los tres juegos: estado de los discos (verificados por serial), último
  jugado y tiempo jugado.
- Instalador: baja el toolchain si falta, genera desde el disco y compila, con progreso.
  El toolchain está **fijado** a `cmake-clang-v1` v1.0.14 de RetroPorting-Toolchains (no
  `latest`) y la descarga se verifica con su SHA-256 antes de descomprimirla; un pack ya
  instalado sirve si es de esa versión o más nueva. Para subir de versión se cambian
  `kToolchainVersion`, `kToolchainUrl` y `kToolchainSha256` en `launcher/src/installer.cpp`
  (el SHA sale de la página del release) y se prueba una instalación desde cero.
- Configurar por juego: gráficos (presets Fiel / Mejorado), pantalla, audio, controles
  (esquema de teclado y mouse por acción), mouse, comodidad y partidas.
- JUGAR abre el ejecutable del juego; el launcher se oculta o se cierra y vuelve con la
  pantalla de error si el juego se cayó.

Detalles de diseño: [`launcher/DESIGN.md`](../launcher/DESIGN.md).

## Mouse aim

Ver `common/eidetic-engine/include/sf_mouse_aim.h` y `[controller.mouse_camera]` en cada
`game.toml`.

- Delta crudo del mouse a unidades de ángulo de PS1 (4096 = 360°), con acumulador de
  fracciones para no perder precisión a baja sensibilidad.
- Escritura directa del yaw/pitch de la mira y de la cámara, con límites de pitch.
- Clic derecho apunta, clic izquierdo dispara, la rueda cambia de arma
  (`[controller.mouse_wheel]`: Select mantenido + L2/R2, como en el control).

## Desarrollo

Requisitos y comandos en el [README](../README.md#cómo-armarlo-desarrollo). En un clon
nuevo, corre una vez `bash tools/setup_dev.sh`: instala el filtro de git que deja fuera de
los commits las rutas a tus discos que el launcher escribe en `games/*/game.toml`.
