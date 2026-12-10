# Cambios

Todos los cambios que le importan al jugador, versión por versión. El release de GitHub copia
la sección de su versión como "Novedades" (ver `tools/release_notes.py`).

Cómo usarlo: lo nuevo se anota en **Sin publicar** mientras se trabaja. Al sacar una versión,
se cambia ese título por `## [X.Y.Z] - AAAA-MM-DD`, se deja un **Sin publicar** vacío arriba,
se pone el mismo número en `VERSION` y se sube el tag `vX.Y.Z`.

Grupos: **Nuevo**, **Cambios**, **Arreglos**, **Quitado**.

## [Sin publicar]

## [0.1.0] - 2026-12-10

Primera versión pública.

### Nuevo

- Syphon Filter 1, 2 y 3 recompilados a nativo para Windows, con un launcher para los tres.
- **Mouse 1:1**: el mouse gira la cámara y apunta directo, clic derecho apunta, clic
  izquierdo dispara y la rueda cambia de arma.
- Pantalla ancha 16:9 / 21:9, hasta 4× de resolución interna y presets de gráficos
  **Fiel** (como la PS1) y **Mejorado**.
- Carga rápida, rebobinar (F8) y guardado rápido (F7).
- SF2 cambia solo al disco 2.
- Controles de teclado y mando configurables, iguales en los tres juegos o por juego
  ("Igual en los 3 juegos").
- Al elegir la carpeta de discos, el launcher instala solo todos los juegos que encuentra.
- Tiempo jugado por juego y pantalla de error con "Copiar reporte" si un juego se cae.
