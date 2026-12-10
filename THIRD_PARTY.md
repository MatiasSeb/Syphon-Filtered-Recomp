# Terceros

El código propio del repo está bajo PolyForm Noncommercial 1.0.0 (`LICENSE`). Lo de
terceros conserva su licencia:

| Componente | Dónde | Licencia |
|---|---|---|
| PSXRecomp (fork Alexbeav) | `psxrecomp/` (submódulo) + `patches/psxrecomp/` | PolyForm Noncommercial 1.0.0 — `psxrecomp/LICENSE`. **Por esto todo el proyecto es no comercial.** |
| recomp-ui | `recomp-ui/` (submódulo) | MIT — `recomp-ui/LICENSE` |
| Dear ImGui | `recomp-ui/src/third_party/imgui/`, usado por el launcher | MIT — `recomp-ui/src/third_party/imgui/LICENSE.txt` |
| stb_image | `recomp-ui/src/third_party/stb_image.h`, usado por el launcher | MIT / dominio público (cabecera del archivo) |
| SDL3 | descargado por el build de PSXRecomp (`_deps/sdl3-src`), estático en el launcher | zlib |
| Fuente Lato | `recomp-ui/assets/common/fonts/`, copiada junto al launcher | SIL Open Font License 1.1 — `recomp-ui/assets/common/fonts/NOTICE.md` |
| Runtime de MinGW-w64 (`libgcc_s_seh-1.dll`, `libstdc++-6.dll`) | en el zip, junto a los emitters de `psxrecomp/recompiler/build` | GPL-3.0 con la excepción de runtime de GCC (permite redistribuirlas con programas de cualquier licencia) |
| winpthreads (`libwinpthread-1.dll`) | en el zip, mismo lugar | MIT / BSD-3 (MinGW-w64) |
| OpenBIOS de PSXRecomp | `psxrecomp/generated/OpenBIOS_*` en el zip (recompilado) | la de PSXRecomp. Es un BIOS libre: no contiene código de Sony |

**Herramientas que se descargan al instalar (no van en el zip).** La primera vez, el
launcher baja el toolchain de compilación `cmake-clang-v1` desde los releases de
[RetroPorting-Toolchains](https://github.com/RetroPortingToolKit/RetroPorting-Toolchains)
(LLVM/Clang, CMake y Ninja, cada uno con su licencia). Queda en `%LOCALAPPDATA%` y lo
comparten los tres juegos.

Arte del launcher: el emblema y el ícono (`launcher/res/`) son propios. Las imágenes de cada
juego se capturan del disco del propio usuario (`tools/capture_art.py`) y **no** se
distribuyen.

Syphon Filter y todo su contenido son propiedad de Sony Interactive Entertainment. Este
repositorio no incluye datos de los juegos.
