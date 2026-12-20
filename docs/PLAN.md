# Plan de BatCut

Versión de escritorio en C++ (Qt 6, como BatCode) del editor web `VideoEditor`.

## Decisiones

| Tema | Decisión |
|---|---|
| Proyecto | Repositorio nuevo en `F:\Repository\BatCut` |
| Idiomas | Inglés (por defecto) y español desde el principio |
| FFmpeg | `ffmpeg.exe`/`ffprobe.exe` externos (versión GPL con x264), descargados por `build.bat` |
| Versión web | Se queda en `VideoEditor` sin cambios |
| Tecnología | Qt 6.8.3 Widgets, C++17, CMake + Ninja, MSVC 2022: igual que BatCode |

## De la web al escritorio

| Web (`VideoEditor`) | Escritorio (BatCut) |
|---|---|
| Flask, subir a `work/inbox`, tokens, limpieza a las 24 h | Ruta directa del archivo |
| `subprocess` + hilos + consultar cada 400 ms | `QProcess` asíncrono con señales de progreso |
| `<video>` del navegador (no reproduce MKV) | `QMediaPlayer` + `QVideoWidget` (backend FFmpeg de Qt) |
| Descarga del navegador / ZIP | «Guardar como» y carpeta destino con `QFileDialog` |
| Selector de carpetas con tkinter | `QFileDialog::getExistingDirectory` |
| Sin cancelar | Cancelar: se detiene ffmpeg y se borra el archivo a medias |

## Fases

### ✅ Fase 0: esqueleto

CMake, `build.bat`/`run.bat` y `build.sh`/`run.sh`, tema "Noche", idiomas, interruptor de modo,
ventana con las dos páginas provisionales, Preferencias (idioma y carpeta de FFmpeg), aviso si
falta FFmpeg e icono.

### ✅ Fase 1: motor (`src/core`) y pruebas

`Formats`, `FfmpegTools`, `MediaProbe`, `FfmpegCommands`, `ExportJob` y `BatchJob`, con 81
pruebas en QtTest (`tests/CoreTests.cpp`; 86 con las de las fases 2 y 3).

Correcciones respecto a la web: el corte rápido de video ya no se queda sin imagen, el WAV de 24
bits se conserva, nunca quedan archivos a medias y los errores de ffmpeg se explican.

### ✅ Fase 2: editor de un archivo

- Abrir (botón, `Ctrl+O`, arrastrar y soltar, línea de comandos), información del archivo.
- Vista previa (`PreviewPanel`): vídeo con `QVideoWidget`; audio con una tarjeta con el título.
  Sin Qt Multimedia se avisa y el resto funciona.
- Línea de tiempo (`TimelineWidget`): forma de onda calculada con ffmpeg (`core/Waveform`), dos
  asas, cabezal, regla de tiempos; segundos de inicio y fin; Marcar inicio/fin (`I`/`O`); Ver corte
  (`P`); Hasta el final; `Espacio` reproduce o pausa.
- Salida: video completo o solo el audio; altura (Original, 2160p…360p, personalizada); ajustar al
  segundo exacto; formato y calidad del audio, con las mismas explicaciones que la web.
- «Guardar como…» (`Ctrl+S`), barra de progreso, Cancelar, comprobación del resultado y «Mostrar
  en la carpeta».

### ✅ Fase 3: convertir varios

- Tabla con nombre, tamaño y estado (progreso, archivo resultante o error); añadir archivos o
  carpetas enteras (con subcarpetas), arrastrar y soltar; quitar (`Supr`) y vaciar; menú contextual
  y doble clic para mostrar el resultado o el original en la carpeta.
- Formato y calidad comunes; junto a cada original o todo en una carpeta; nunca sobrescribir.
- Progreso total y por archivo, Cancelar, «Abrir la carpeta» al terminar; volver a convertir solo
  los pendientes o con error. Ajustes recordados entre sesiones.

### ✅ Fase 4: pulido (versión 1.0.0)

- Ajustes recordados: ventana y modo, carpetas de abrir, guardar y añadir, calidad, formato y
  destino de «Convertir varios», volumen de la vista previa.
- Atajos: ←/→ (5 s), Mayús+←/→ (0,1 s), Inicio/Fin (extremos del corte), además de Espacio, I/O/P,
  Ctrl+O/S; ventana de atajos con F1. Un clic en el vídeo o la línea de tiempo devuelve el teclado
  a los atajos.
- Instancia única (`SingleInstance`, de BatCode) y línea de comandos: un archivo abre el editor;
  varios archivos, carpetas o `--batch` van a «Convertir varios»; `--new-window`.
- Explorador de Windows (`ShellIntegration`): «Editar con BatCut» y «Convertir con BatCut» en los
  formatos admitidos y en carpetas, y «Abrir con». Se activa en Preferencias.
- `build.bat --dist`: carpeta y ZIP portables con Qt, FFmpeg y el runtime de Visual C++.

### Para después (opcional)

- Codificación por hardware con el codificador AMD (`h264_amf`) para exportar video más rápido,
  con x264 como plan B.
- Miniaturas en la línea de tiempo.
- Varios cortes del mismo archivo.
