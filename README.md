# 🦇 BatCut

Editor de video y audio en **C++17 + Qt 6** que usa **FFmpeg**, para **Windows y Linux**.
Es la versión de escritorio de la aplicación web `VideoEditor`, con la misma estructura y el
mismo aspecto que **BatCode**.

| Editar un archivo | Convertir varios |
|---|---|
| ![Editar un archivo](docs/captura.png) | ![Convertir varios](docs/captura-lote.png) |

> **Versión 1.0.0:** las cuatro fases de [docs/PLAN.md](docs/PLAN.md) están hechas.

## Qué hace

| Modo | Funciones |
|---|---|
| **Editar un archivo** | Cortar un video MP4/MKV o un audio por segundos, cambiar la altura del video sin deformarlo, convertir el audio (MP3, M4A, OGG, WAV, FLAC) o guardar solo el sonido de un video |
| **Convertir varios** | Convertir muchos audios, o el sonido de muchos videos, a un mismo formato y guardarlos en una carpeta, sin sobrescribir nada |

Se cambia de modo con el interruptor **[ ✂ Editar un archivo | ⇉ Convertir varios ]** de la
esquina superior derecha, o con `Ctrl+1` y `Ctrl+2`.

## Editar un archivo

1. Abre un video o un audio con **Abrir…** (`Ctrl+O`), arrastrándolo a la ventana o pasándolo
   como argumento: `BatCut.exe "mi video.mp4"`.
2. Elige el tramo:
   - arrastra las **asas amarillas** de la línea de tiempo (sobre la forma de onda del audio);
   - haz clic en la línea de tiempo para mover el cabezal y pulsa **Marcar inicio** (`I`) o
     **Marcar fin** (`O`);
   - o escribe los segundos en **Inicio** y **Fin**. **Hasta el final** lleva el fin al último segundo.
3. Revisa el tramo con **▶ Ver corte** (`P`). `Espacio` reproduce o pausa.
4. En **Salida**:
   - con un **video**: guardar el video completo o **solo el audio**; la **altura** (Original,
     2160p…360p o personalizada; el ancho se calcula solo) y **Ajustar al segundo exacto**;
   - con un **audio**, o al guardar solo el audio de un video: el **formato** (MP3, M4A, OGG, WAV,
     FLAC) y la **calidad** en kbps.
   Bajo cada opción se explica qué va a pasar (si se recomprime, el tamaño final…).
5. **Guardar como…** (`Ctrl+S`) propone un nombre (`nombre_edit.mp4` al cortar, `nombre.mp3` al
   convertir) en la última carpeta usada. La barra muestra el progreso; **Cancelar** detiene la
   exportación sin dejar nada a medias. Al terminar, **Mostrar en la carpeta** abre el Explorador
   con el archivo seleccionado.

La vista previa usa Qt Multimedia (con FFmpeg en Windows), que reproduce también MKV, OGG y FLAC.
Si un archivo no se puede reproducir, se puede cortar igual con la línea de tiempo y los segundos.

## Convertir varios

Convierte muchos archivos **completos** (sin cortar) a un mismo formato de audio. Acepta audios y
también videos MP4/MKV, de los que se guarda solo el sonido.

1. Añade archivos con **Añadir archivos…** (`Ctrl+O`), carpetas enteras con **Añadir carpeta…**
   (se recorren sus subcarpetas) o arrastrándolos a la ventana. Lo que no es audio ni video
   compatible se ignora y se avisa. **Quitar** (`Supr`) y **Vaciar la lista** los sacan de la lista.
2. Elige el **formato** (MP3, M4A, OGG, WAV, FLAC) y, en los formatos con pérdida, la **calidad**.
3. Elige **dónde guardar**: **junto a cada archivo original** o **todos en una carpeta**
   (**Elegir…** abre el selector de carpetas del sistema).
4. Pulsa **Convertir**. Cada fila muestra su progreso y, al terminar, el nombre con el que se
   guardó o el motivo del error (completo al pasar el ratón). **Cancelar** detiene la conversión;
   los archivos ya convertidos se conservan.

Cada archivo conserva su nombre y solo cambia la extensión (`cancion.m4a` → `cancion.mp3`).
**Nunca se sobrescribe nada**: si el nombre ya existe, se guarda como `cancion (1).mp3`.
Si vuelves a pulsar **Convertir**, solo se procesan los que faltan (por ejemplo, los que dieron
error); si ya estaban todos, se convierten todos de nuevo. Doble clic en una fila muestra el
resultado en el Explorador. El formato, la calidad y el destino se recuerdan para la próxima vez.

## Compilar y ejecutar

### Windows

Hace falta **Visual Studio 2022** con la carga de trabajo «Desarrollo para el escritorio con C++»
(incluye CMake y Ninja). Lo demás lo descarga `build.bat` la primera vez:

```bat
build.bat          :: compila en build\windows
build.bat --test   :: compila y ejecuta las pruebas del motor
run.bat            :: compila si hace falta y abre BatCut
```

`build.bat`:

1. Carga el entorno de Visual Studio.
2. Busca **Qt 6** en `QT_DIR`, en `.deps\Qt`, en el Qt que ya descargó **BatCode**
   (`..\BatCode\.deps\Qt`, así no se bajan otros 300 MB) o en `C:\Qt`. Si no hay ninguno, descarga
   Qt 6.8.3 con aqtinstall.
3. Descarga **FFmpeg** (versión *essentials* de gyan.dev: incluye x264, LAME, Vorbis y Opus) en
   `.deps\ffmpeg`. Si no puede, usa el del `PATH`.
4. Compila con CMake + Ninja.
5. Copia las DLL de Qt, `ffmpeg.exe` y `ffprobe.exe` junto a `BatCut.exe`.

Otras opciones: `Debug`, `--clean` (borra `build\windows`) y `--no-pause`.

#### Llevar BatCut a otro PC

```bat
build.bat --dist
```

Crea `dist\BatCut-1.0.0-win64\` y `dist\BatCut-1.0.0-win64.zip`: `BatCut.exe` con las DLL de Qt,
`ffmpeg.exe`, `ffprobe.exe` y el runtime de Visual C++, así que en el otro PC basta con
descomprimir y ejecutar (no hay que instalar nada).

### Linux

```bash
chmod +x build.sh run.sh
./build.sh --install-deps   # instala Qt 6, CMake y FFmpeg con el gestor de paquetes (sudo)
./build.sh --test           # compila y ejecuta las pruebas
./run.sh
```

## Atajos de teclado

También están en **Help › Keyboard shortcuts** (**Ayuda › Atajos de teclado**, `F1`).

| Atajo | Acción |
|---|---|
| `Ctrl+O` | Abrir un archivo (editor) / añadir archivos (convertir varios) |
| `Ctrl+S` | Guardar como… |
| `Espacio` | Reproducir / pausa |
| `I` / `O` | Marcar el inicio / el fin en la posición actual |
| `P` | Ver el corte |
| `←` / `→` | Retroceder / avanzar 5 s |
| `Mayús+←` / `Mayús+→` | Retroceder / avanzar 0,1 s |
| `Inicio` / `Fin` | Ir al inicio / al fin del corte |
| `Supr` | Quitar de la lista los seleccionados (convertir varios) |
| `Ctrl+1` / `Ctrl+2` | Editar un archivo / Convertir varios |
| `Ctrl+,` | Preferencias |

Mientras escribes en un campo (por ejemplo, los segundos de inicio), las flechas, `Inicio`, `Fin` y
las letras siguen siendo del campo. Un clic en el video o en la línea de tiempo devuelve el teclado
a los atajos.

## Explorador de Windows y línea de comandos

En **Preferencias** puedes activar **«Mostrar Editar con BatCut y Convertir con BatCut en el
Explorador»** (solo para tu usuario, sin permisos de administrador):

- **Editar con BatCut** (clic derecho en un video o audio admitido): lo abre en el editor.
- **Convertir con BatCut** (en esos archivos o en una carpeta): los añade a «Convertir varios». Con
  varios archivos seleccionados, van todos a la misma lista.
- BatCut aparece también en **Abrir con** para esos formatos.

Solo hay **una ventana de BatCut**: si ya está abierta, lo que abras desde el Explorador o la línea
de comandos llega a esa ventana. Desde la línea de comandos:

```bat
BatCut.exe "mi video.mp4"              :: abre el editor
BatCut.exe "C:\Música" a.mp3 b.ogg     :: carpetas o varios archivos: «Convertir varios»
BatCut.exe --batch cancion.m4a         :: aunque sea uno, a «Convertir varios»
BatCut.exe --new-window …              :: otra ventana aunque ya haya una
```

## FFmpeg

BatCut ejecuta `ffmpeg` y `ffprobe` como programas externos. Los busca en este orden:

1. La carpeta indicada en **File › Preferences…** (**Archivo › Preferencias…**, `Ctrl+,`).
2. Junto a `BatCut.exe`, o en su subcarpeta `ffmpeg`.
3. El `PATH`.

Si no los encuentra, la ventana lo avisa con un botón para abrir Preferencias. La barra de estado
muestra la versión de FFmpeg que se está usando.

> **Licencia.** El FFmpeg que descarga `build.bat` incluye x264, por lo que se distribuye con
> licencia **GPL**. Para uso personal no cambia nada; si algún día publicas BatCut junto con
> `ffmpeg.exe`, tenlo en cuenta (`build.bat` copia su licencia como `LICENSE-ffmpeg.txt`).

## Idioma

BatCut está en **inglés** (por defecto) y **español**. Se cambia en Preferencias o con el botón
de idioma de la barra de estado, y se aplica al reiniciar.

Los textos del código están en español (`tr("…")` y, fuera de las clases de Qt, `gtr("…")`), y la
traducción al inglés está compilada dentro del programa (`src/I18nTable.cpp`), igual que en
BatCode. Si añades o cambias textos, ejecuta:

```bash
python tools/i18n/update_translations.py
```

Regenera la tabla y lista los textos que aún no tienen traducción; se añaden en
`tools/i18n/translations_en.py`.

## Estructura

```
src/
  main.cpp, MainWindow       ventana, menús, aviso de FFmpeg, barra de estado, atajos (F1)
  SingleInstance             una sola ventana: las peticiones nuevas llegan a la abierta
  ShellIntegration           «Editar/Convertir con BatCut» en el Explorador (Windows)
  ModeSwitch                 interruptor [ Editar | Convertir varios ]
  PreferencesDialog          idioma y carpeta de FFmpeg
  Theme, I18n, I18nTable     paleta "Noche" e idiomas (de BatCode)
  ui/
    EditorPage               modo «Editar un archivo»: recorte, salida y exportación
    BatchPage                modo «Convertir varios»: lista, formato, destino y progreso
    Desktop                  «Mostrar en la carpeta» y abrir carpetas
    PreviewPanel             vista previa con QMediaPlayer (o aviso si falta Qt Multimedia)
    TimelineWidget           línea de tiempo: forma de onda, asas de inicio y fin, cabezal
  core/                      el motor: sin interfaz, solo QtCore
    Formats                  extensiones, nombres de salida seguros, rangos, alturas, recoger
                             archivos de carpetas
    FfmpegTools              dónde están ffmpeg/ffprobe; procesos sin ventana de consola
    MediaProbe               ffprobe → MediaInfo (tipo, duración, tamaño, códecs, canales…)
    FfmpegCommands           los comandos de ffmpeg de cada exportación, con intentos alternativos
    ExportJob                ejecuta ffmpeg con progreso y cancelación; escribe en un temporal
    BatchJob                 conversión de varios archivos en cola
    Waveform                 forma de onda (picos cada 20 ms) leída con ffmpeg
tests/CoreTests.cpp          pruebas del motor (QtTest)
tools/i18n/                  generador de la tabla de traducciones
```

### El motor

`src/core` es la traducción a C++ de la lógica de `app.py` de la versión web, con estas mejoras:

- **Sin subidas ni copias:** trabaja directamente sobre la ruta del archivo.
- **Cancelar:** `ExportJob::cancel()` detiene ffmpeg y borra el archivo a medias.
- **Nunca deja archivos a medias:** ffmpeg escribe en `nombre.batcut-tmp.ext` y solo al terminar
  bien se renombra al nombre final.
- **Corte rápido de video corregido:** sin recodificar, el salto va antes de `-i`, así que el corte
  empieza en el fotograma clave anterior. En la versión web, un corte corto sin fotograma clave
  dentro podía salir sin imagen.
- **WAV de 24 bits:** si el original tiene más de 16 bits, el WAV se guarda a 24 bits.
- **Errores claros:** «el video no tiene audio», «falta el codificador X», «disco lleno» o «sin
  permiso», en lugar de la última línea de ffmpeg.

### Pruebas

`tests/CoreTests.cpp` genera sus propios archivos de prueba con ffmpeg (tonos y barras de color) y
comprueba, entre otras cosas:

- Lectura de los 7 formatos de audio y de MP4/MKV (también un MP3 y un M4A con carátula, un video
  sin audio, un WAV de 24 bits y un archivo dañado).
- Las 35 combinaciones de conversión de audio (7 formatos de entrada × 5 de salida) con corte.
- Extracción del audio de MP4 y MKV a los 5 formatos.
- Corte exacto y cambio de altura de video, y el corte rápido que conserva la imagen.
- Cancelar, reemplazar un archivo existente y fallar sin dejar restos.
- Conversión por lotes: nombres sin sobrescribir, archivos dañados, videos sin audio y cancelación.
- Forma de onda de audios, del audio de un video y de un video sin audio.

Se ejecutan con `build.bat --test` / `./build.sh --test`, o con `batcut_tests` desde la carpeta de
compilación (necesitan `ffmpeg` y `ffprobe` junto a ellas o en el `PATH`).
