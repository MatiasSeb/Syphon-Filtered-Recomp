# Cambios locales sobre psxrecomp

El submódulo `psxrecomp/` está fijado al fork `Alexbeav/psxrecomp` en `c3cf19ad`. Estos
parches se aplican encima con `bash tools/apply_psxrecomp_patch.sh` (antes de generar o
compilar cualquier juego).

`0001-syphon-filter-recomped.patch` toca:

| Archivo | Para qué |
|---|---|
| `runtime/src/mouse_camera.c`, `runtime/src/mouse_pad_adapter.c`, `runtime/include/mouse_pad_adapter.h` | Mouse 1:1: "modo simple" sin cadena de puntero al jugador (SF1), el mouse manda en la mira mientras se apunta, y solo botones cuando la cámara la mueve el mouse directo |
| `recompiler/src/config_loader.cpp` | `application_state_addr` / `player_pointer_addr` pasan a ser opcionales en `[controller.mouse_camera]` |
| `runtime/src/bios_hle.c` | Compatibilidad con el verificador de VBlank de OpenBIOS |
| `runtime/src/interrupts.c` | Guarda las fuentes de interrupción pendientes al entrar a la excepción |
| `runtime/src/main.cpp`, `runtime/src/debug_server.c` | Cambio al siguiente disco del juego (`disc_next`, `psx_debug_request_next_disc`, lo usa el plugin de SF2) |
| `runtime/tests/test_mouse_camera.c` | Tests del modo simple |
| `runtime/src/mouse_pad_adapter.c`, `runtime/src/main.cpp`, `recompiler/src/config_loader.*` | Rueda del mouse → pulsos de botón de PS1 (`[controller.mouse_wheel]`: modificador mantenido + botón por paso). Apagado si el `game.toml` no lo activa |
| `runtime/src/mouse_pad_adapter.c`, `runtime/include/mouse_pad_adapter.h`, `runtime/src/main.cpp`, `recompiler/src/config_loader.*`, `runtime/tests/test_mouse_pad_adapter.c` | Botones del mouse reasignables (`[controller.mouse_buttons]`: left/right/middle/x1/x2 = botón de PS1 o "none"). Por defecto el esquema de Syphon (cuadrado, L1, select, círculo, triángulo). Apunta el botón que tenga L1 |
| `runtime/src/hd_texture_dump.cpp`, `runtime/include/hd_texture_dump.h`, `runtime/src/hd_texture_pack.cpp`, `runtime/include/hd_texture_pack.h`, `runtime/src/gpu.c`, `runtime/src/gpu_render.c`, `runtime/src/gpu_gl_renderer.c`, `runtime/src/png_write.h`, `runtime/runtime.cmake` | Volcado y reemplazo de texturas para hacer packs HD: con `PSXRECOMP_HD_TEXTURE_DUMP=<carpeta>` cada textura dibujada se guarda una vez como `<hash>-<paleta>.png` (las claves que lee `hd_texture_pack`). Apagado sin la variable. Con `PSXRECOMP_HD_TEXTURE_ROOT=<carpeta>` el renderer OpenGL (`runtime/src/gpu_gl_renderer.c`) dibuja los PNG del pack: toma el color del pack y deja la transparencia y la semitransparencia de la textura original. Sin la variable no hace nada |
| `runtime/src/gpu_gl_renderer.c`, `runtime/include/gpu_gl_renderer.h`, `runtime/src/main.cpp`, `recompiler/src/config_loader.*` | Filtro CRT: `[video] crt_curvature` y `crt_mask` (0..1) en settings.toml → curvatura de pantalla y máscara de fósforo en el shader de presentación de OpenGL. 0 = apagado |

Son fixes genéricos: la idea es ofrecerlos upstream (docs/ARQUITECTURA.md, decisión 7) y borrar
el parche cuando el fork los tenga.

Regenerar el parche después de tocar el submódulo:

```bash
git -C psxrecomp add -N runtime/include/hd_texture_dump.h runtime/src/hd_texture_dump.cpp
git -C psxrecomp diff --binary > patches/psxrecomp/0001-syphon-filter-recomped.patch
git -C psxrecomp reset -q runtime/include/hd_texture_dump.h runtime/src/hd_texture_dump.cpp
```

(`add -N` hace que el diff incluya los archivos nuevos del parche.)
