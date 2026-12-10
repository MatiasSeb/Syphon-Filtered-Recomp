# Roadmap — Syphon Filter Recomped

Revisado el 2026-12-10. La arquitectura está en `docs/ARQUITECTURA.md` y lo que ya funciona en
el README. Formato **Ahora / Después / Más adelante**. Lo hecho queda al final como registro.

Estado: el launcher y los tres juegos están completos para una primera versión. Lo que
sigue es **publicar en GitHub la v0.1.0** (repo + release con el zip listo para jugar).

---

## Ahora — Publicación en GitHub (v0.1.0)

Modelo a seguir: [kigold-recomp](https://github.com/geno55/kigold-recomp) (Killer Instinct
Gold recompilado). Release armado a mano, sin CI: un zip `…-windows-x64.zip` con el exe, un
léeme en texto, licencia y avisos de terceros; notas del release con "necesitas tu propia
copia", novedades y limitaciones; y una plantilla de issues para reportar errores.

**Imprescindible (sin esto no se sube)**

| # | Qué | Estado |
|---|---|---|
| 1 | `.gitmodules`: `psxrecomp` apunta a `Alexbeav/psxrecomp` (el commit fijado `c3cf19ad` es del fork; con `mstan` un `git clone --recurse-submodules` fallaba). | **Hecho** |
| 2 | Sin rutas ni datos de esta PC en el repo: filtro de git `nodiscs` (`tools/strip_discs.py`, se instala con `tools/setup_dev.sh`) para las rutas de discos de `games/*/game.toml`; ejemplos de `tools/` y `NOTES.md` con rutas genéricas; `CLAUDE.md` y `KICKOFF.md` fuera del repo (lo público pasó a `docs/ARQUITECTURA.md`). | **Hecho** |
| 3 | Probar el zip como en un PC limpio (carpeta nueva, perfil vacío, sin MSYS2; 2026-12-10): descarga del toolchain + generar + compilar SF1 en **77 s**. Bug encontrado y arreglado: el instalador ahora crea las junctions `games/sfN/psxrecomp` y `recomp-ui` (`link_framework`); sin ellas los overlays quedaban interpretados. Verificado con el launcher en SF3: junctions creadas, toolchain de overlays instalado, juego abierto y cerrado sin error. | **Hecho** |
| 4 | Licencias: `THIRD_PARTY.md` con las DLL de MinGW, OpenBIOS y el toolchain descargado; en el zip van como `LICENSE.txt` y `THIRD-PARTY-NOTICES.txt`. | **Hecho** |
| 5 | `LEEME.txt` del zip: requisitos, SmartScreen, controles, dónde quedan partidas y reportes, qué hacer si se cae. | **Hecho** (falta medir el tiempo de instalación en el PC limpio) |
| 6 | README para GitHub: resumen en inglés, discos y requisitos, descarga desde Releases, cómo reportar, cómo publicar una versión. | **Hecho** (revisar con el repo ya creado) |
| 7 | Zip `SyphonFilterRecomped-v0.1.0-windows-x64.zip` (`tools/package_release.sh`). | **Hecho** |
| 8 | Notas del release: plantilla en `tools/release/NOTAS_RELEASE.md` (con SHA-256 del zip). | **Hecho** |
| 9 | Decisiones del usuario: repo público `MatiasSeb/Syphon-Filtered-Recomp`, autor `MatiasSeb` (como Killer Instinct), primer commit y tag `v0.1.0`. | Hecho |
| 10 | Controles del launcher en instalaciones nuevas (antes quedaban los de fábrica del runtime) y copia de las secciones "Igual en los 3 juegos" al juego recién instalado. Probado en carpeta nueva. | Hecho |
| 11 | Instalar en fila todos los juegos encontrados al elegir la carpeta de discos. Probado en carpeta nueva. | Hecho |
| 12 | GitHub Actions (`.github/workflows/release.yml` + `tools/build_release.sh`): zip + `.sha256` como artifact en cada push; release en borrador al subir el tag. Script probado en local; falta ver la primera corrida en GitHub. | Casi |

**Debería ir**

- [x] Plantilla de issues `.github/ISSUE_TEMPLATE/bug_report.yml` (juego, versión, qué
      pasó, reporte de "Copiar reporte" o `install.log`).
- [ ] Capturas para el README sin contenido del juego (solo el launcher sin arte), o
      ninguna, como kigold.
- [ ] Fijar la versión del toolchain en el launcher en vez de `releases/latest`.
- [ ] Etiquetas del repo (topics): `static-recompilation`, `ps1`, `psxrecomp`, `syphon-filter`.

**Puede esperar**

- CI: correr también `tests/` en el workflow (hoy solo compila y empaqueta).
- `tools/build_all.sh` (parche + generar + compilar + release en un comando).
- Ofrecer upstream los cambios de `patches/psxrecomp/`.

**Riesgos**

- El instalador depende de descargar el toolchain de RetroPorting-Toolchains: si ese
  release cambia, la instalación falla. Mitigación: fijar la versión en vez de `latest`.
- Overlays sin capturas en el release: en una instalación de prueba desde el zip se jugó hasta la misión 2 de SF1
  sin pausas ni caídas; falta recorrer más niveles de SF2 y SF3.
- Los reportes de error reales van a venir de otros jugadores (la pantalla de error no
  se ha visto con un crash real).

## Después — Probar con más horas de juego

- [ ] **SF2: cambio a disco 2** al terminar el disco 1 (automático; si falla, F1 → Disc →
      Next disc, que ya se probó).
- [ ] **SF3: guardar y cargar partida** y que aparezca en Configurar → Partidas.
- [ ] **SF3: HUD en pantalla ancha** (misma config que SF2, verificada solo en SF2).
- [ ] Presets Fiel / Mejorado vistos dentro del juego.
- [ ] Perfil global en Controles y Mouse (Comodidad ya se probó).
- [ ] Probar `frame_interpolation`: recomendarlo o quitarlo.

## Más adelante

**Juego**
- [ ] Curva de aceleración opcional para trackpad.
- [ ] Botones del mouse configurables (hoy: derecho apunta, izquierdo dispara).
- [ ] Revisar `texture_lod`, `anisotropic_filtering` y `dithering` del runtime.
- [ ] Saltar videos: en esta versión de psxrecomp es un mod que no viene incluido.
- [ ] `CD Speed` (acelerador de cargas más agresivo): evaluar.
- [ ] PGXP completo: build variante `-DPSX_PGXP_VARIANT=ON` (duplica el tiempo de
      compilación). Probarlo en SF1 antes de decidir.
- [ ] PGO (`-DPSX_PGO=generate/use`) para el build de juego.

**Launcher**
- [ ] Botón "Recapturar arte" (`tools/capture_art.py`).
- [ ] Overlays: compilar las capturas del jugador al cerrar el juego, si hiciera falta.

**Mando** (al final: el proyecto apunta a jugar con mouse y teclado)
- [ ] Recorrer todas las pantallas del launcher con un mando real.
- [ ] Confirmar en el juego que `input.ini` toma la reasignación de botones.
- [ ] Marcar los botones de mando repetidos (el teclado ya los marca).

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
- [x] **Perfil global**: "Igual en los 3 juegos" en Gráficos/Pantalla, Audio, Controles,
      Mouse y Comodidad (activado por defecto). La pantalla ancha siempre es por juego.
- [x] Esquema de teclado + mouse por acción y "Restaurar controles por defecto".
- [x] Tiempo jugado en la tarjeta (probado 2026-12-10), también con el launcher cerrado.
- [x] Pantalla de error cuando un juego se cae: detalle de `psx_crash.txt`, datos del
      reporte, "Copiar reporte" y "Abrir carpeta".
- [x] El estado del launcher guarda discos elegidos, carpeta de discos y "cerrar al jugar".

**Empaquetado (fase 8)**
- [x] Asistente: "Carpeta de mis discos..." reconoce los discos por serial; INSTALAR baja
      el toolchain si falta, genera y compila con barra de progreso y log.
- [x] `tools/package_release.sh` → zip de ~36 MB (launcher, proyectos, psxrecomp con el
      parche, recomp-ui, emitters precompilados, OpenBIOS recompilado), con revisión de
      que no vaya nada de Sony ni rutas de esta PC.
- [x] Instalación completa probada desde el zip (carpeta de prueba aparte), los tres juegos.
- [x] Sin ruta del disco en el zip: el launcher la escribe con los discos del jugador.
