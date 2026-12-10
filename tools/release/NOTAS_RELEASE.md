<!--
Notas del release. GitHub Actions (.github/workflows/release.yml) las usa al subir un tag:
quita este comentario y rellena el SHA-256. Antes del tag, actualizar "Novedades" y la versión.
-->
**Necesitas tus propios discos.** No se incluye nada de los juegos. / **You need your own discs.** No game data is included.

Discos (USA, `.cue/.bin`): Syphon Filter v1.1 `SCUS-94240` · Syphon Filter 2 discos 1 y 2
`SCUS-94451` / `SCUS-94492` · Syphon Filter 3 `SCUS-94640`.

## Novedades en v0.1.0

Primera versión pública.

- Syphon Filter 1, 2 y 3 recompilados a nativo para Windows, con un launcher para los tres.
- **Mouse 1:1**: el mouse gira la cámara y apunta directo, clic derecho apunta, clic
  izquierdo dispara y la rueda cambia de arma.
- Pantalla ancha 16:9 / 21:9, hasta 4× de resolución interna y presets de gráficos
  **Fiel** (como la PS1) y **Mejorado**.
- Carga rápida, rebobinar (F8) y guardado rápido (F7).
- SF2 cambia solo al disco 2.
- Controles de teclado y mando configurables, iguales en los tres juegos o por juego.

## Cómo instalar

1. Descarga `SyphonFilterRecomped-v0.1.0-windows-x64.zip` (abajo, en *Assets*) y
   descomprímelo en una ruta corta, por ejemplo `C:\Juegos\SyphonFilterRecomped`.
2. Abre `SyphonFilterRecomped.exe`. Si sale SmartScreen: *Más información* → *Ejecutar
   de todas formas* (el exe no tiene firma digital).
3. **Carpeta de mis discos...** → elige la carpeta con tus `.cue`.
4. **INSTALAR** en cada juego (la primera vez baja ~200 MB de herramientas y compila el
   juego desde tu disco; tarda unos minutos). Después, **JUGAR**.

Requisitos: Windows 10/11 de 64 bits, GPU con OpenGL, ~2 GB libres, internet la primera vez.

## Limitaciones conocidas

- Solo Windows.
- Solo las versiones USA de los discos indicados arriba.
- SF3: guardar y cargar partida no está probado a fondo.
- La interpolación de cuadros es experimental.
- El mando funciona, pero el proyecto está pensado para mouse y teclado.

## Reportar un problema

Abre un *Issue* con la plantilla "Reportar un problema". Si el juego se cayó, pega el texto
de **Copiar reporte** de la pantalla de error del launcher.

---

**English:** Unofficial native Windows ports of Syphon Filter 1, 2 and 3 (PS1, USA), made by
static recompilation with PSXRecomp, with true 1:1 mouse aiming and widescreen. Bring your
own discs (serials above): unzip, run `SyphonFilterRecomped.exe`, pick your discs folder,
click INSTALL (INSTALAR) on each game, then PLAY (JUGAR). The game is generated and compiled
on your PC from your own disc. Free and non-commercial (PolyForm Noncommercial 1.0.0).

SHA-256 `SyphonFilterRecomped-v0.1.0-windows-x64.zip`: `<pegar aquí>`
