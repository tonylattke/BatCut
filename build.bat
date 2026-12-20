@echo off
rem ===========================================================================
rem  BatCut - compilacion en Windows con Visual Studio 2022
rem
rem  Uso:   build.bat [Release^|Debug] [--clean] [--no-pause] [--test] [--dist]
rem
rem  Lo que hace (solo la primera vez descarga cosas):
rem    1. Carga el entorno de Visual Studio (MSVC x64) con vswhere y busca CMake y Ninja
rem       (Visual Studio, los que descargo BatCode o, si no hay, los descarga en .deps)
rem    2. Busca Qt 6 (variable QT_DIR, .deps\Qt, el Qt de BatCode, C:\Qt);
rem       si no lo encuentra, lo descarga con aqtinstall en .deps\Qt
rem    3. Descarga FFmpeg (ffmpeg.exe y ffprobe.exe) en .deps\ffmpeg
rem    4. Configura y compila con CMake + Ninja en build\windows
rem    5. Copia las DLL de Qt y FFmpeg junto al ejecutable
rem    6. Con --test, ejecuta las pruebas del motor (batcut_tests.exe)
rem    7. Con --dist, crea dist\BatCut-<version>-win64 (y su .zip): BatCut listo para
rem       copiar a otro PC, con Qt, FFmpeg y el runtime de Visual C++
rem
rem  Variables opcionales:
rem    QT_DIR       carpeta de Qt para MSVC (p. ej. C:\Qt\6.8.3\msvc2022_64)
rem    QT_VERSION   version de Qt a descargar si no hay ninguna (por defecto 6.8.3)
rem    FFMPEG_URL   zip de FFmpeg para Windows (por defecto, la version
rem                 "essentials" de gyan.dev: incluye x264, LAME, Vorbis y Opus)
rem ===========================================================================
setlocal EnableExtensions EnableDelayedExpansion

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
cd /d "%ROOT%"

set "CONFIG=Release"
set "CLEAN=0"
set "PAUSE_AT_END=0"
set "RUN_TESTS=0"
set "MAKE_DIST=0"
rem Si se abrio con doble clic (cmd /c ...), espera una tecla al final para poder leer el resultado
set "BATCUT_CMDLINE=%cmdcmdline%"
if /i not "!BATCUT_CMDLINE:/c =!"=="!BATCUT_CMDLINE!" set "PAUSE_AT_END=1"
for %%A in (%*) do (
    if /i "%%~A"=="Debug"      set "CONFIG=Debug"
    if /i "%%~A"=="Release"    set "CONFIG=Release"
    if /i "%%~A"=="--clean"    set "CLEAN=1"
    if /i "%%~A"=="--no-pause" set "PAUSE_AT_END=0"
    if /i "%%~A"=="--test"     set "RUN_TESTS=1"
    if /i "%%~A"=="--dist"     set "MAKE_DIST=1"
)

set "DEPS=%ROOT%\.deps"
set "BUILD_DIR=%ROOT%\build\windows"
if not defined QT_VERSION set "QT_VERSION=6.8.3"
set "QT_ARCH=win64_msvc2022_64"
set "QT_SUBDIR=msvc2022_64"
if not defined FFMPEG_URL set "FFMPEG_URL=https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip"

echo.
echo ==== BatCut: compilacion %CONFIG% para Windows ====
echo.

rem ---------------------------------------------------------------------------
rem 1) Visual Studio
rem ---------------------------------------------------------------------------
echo [1/6] Buscando Visual Studio...
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo ERROR: no se encontro vswhere.exe. Instala Visual Studio 2022 con
    echo        la carga de trabajo "Desarrollo para el escritorio con C++".
    goto :fail
)
set "VSINSTALL="
set "VSTMP=%TEMP%\batcut_vswhere.txt"
rem Primero Visual Studio 2022; si no esta, la version mas reciente con MSVC
"%VSWHERE%" -version [17.0^,18.0^) -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath -latest > "%VSTMP%" 2>nul
set /p VSINSTALL=<"%VSTMP%"
if not defined VSINSTALL (
    "%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath > "%VSTMP%" 2>nul
    set /p VSINSTALL=<"%VSTMP%"
)
del "%VSTMP%" >nul 2>&1
if not defined VSINSTALL (
    echo ERROR: Visual Studio no tiene instalado el compilador de C++ ^(MSVC x64^).
    echo        Abre "Visual Studio Installer" y anade "Desarrollo para el escritorio con C++".
    goto :fail
)
echo       %VSINSTALL%
call "%VSINSTALL%\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 -no_logo
if not "%ERRORLEVEL%"=="0" (
    echo ERROR: no se pudo cargar el entorno de Visual Studio.
    goto :fail
)
where cl >nul 2>&1 || (
    echo ERROR: cl.exe no esta disponible tras cargar Visual Studio.
    goto :fail
)
rem CMake y Ninja: del PATH, de Visual Studio, los que ya descargo BatCode o se descargan
if not exist "%DEPS%" mkdir "%DEPS%"
call :find_cmake
if errorlevel 1 goto :fail
call :find_ninja
if errorlevel 1 goto :fail
set "NINJA_PATH="
for /f "delims=" %%N in ('where ninja 2^>nul') do if not defined NINJA_PATH set "NINJA_PATH=%%N"

rem ---------------------------------------------------------------------------
rem 2) Qt 6
rem ---------------------------------------------------------------------------
echo.
echo [2/6] Buscando Qt 6...
if not exist "%DEPS%" mkdir "%DEPS%"
set "QTDIR_FOUND="
if defined QT_DIR if exist "%QT_DIR%\bin\qmake.exe" set "QTDIR_FOUND=%QT_DIR%"
if not defined QTDIR_FOUND if exist "%DEPS%\Qt\%QT_VERSION%\%QT_SUBDIR%\bin\qmake.exe" set "QTDIR_FOUND=%DEPS%\Qt\%QT_VERSION%\%QT_SUBDIR%"
rem El Qt que ya descargo BatCode (carpeta hermana): evita bajar otros 300 MB
if not defined QTDIR_FOUND if exist "%ROOT%\..\BatCode\.deps\Qt\%QT_VERSION%\%QT_SUBDIR%\bin\qmake.exe" (
    for %%Q in ("%ROOT%\..\BatCode\.deps\Qt\%QT_VERSION%\%QT_SUBDIR%") do set "QTDIR_FOUND=%%~fQ"
)
if not defined QTDIR_FOUND if exist "C:\Qt" (
    rem La version mas alta de C:\Qt\6.* con compilacion MSVC 2022 o 2019
    for /f "delims=" %%V in ('dir /b /ad /o-n "C:\Qt\6.*" 2^>nul') do (
        if not defined QTDIR_FOUND if exist "C:\Qt\%%V\msvc2022_64\bin\qmake.exe" set "QTDIR_FOUND=C:\Qt\%%V\msvc2022_64"
        if not defined QTDIR_FOUND if exist "C:\Qt\%%V\msvc2019_64\bin\qmake.exe" set "QTDIR_FOUND=C:\Qt\%%V\msvc2019_64"
    )
)
if not defined QTDIR_FOUND (
    echo       No se encontro Qt. Descargando Qt %QT_VERSION% ^(%QT_ARCH%^) en %DEPS%\Qt
    echo       con aqtinstall. Son unos 300 MB y solo se hace una vez...
    call :get_aqt
    if not exist "%DEPS%\aqt.exe" (
        echo ERROR: no se pudo descargar aqt.exe. Instala Qt manualmente desde
        echo        https://www.qt.io/download-qt-installer ^(componente MSVC 2022 64-bit y Qt Multimedia^)
        echo        y vuelve a ejecutar:  set QT_DIR=C:\Qt\6.x.x\msvc2022_64  ^&^&  build.bat
        goto :fail
    )
    "%DEPS%\aqt.exe" install-qt windows desktop %QT_VERSION% %QT_ARCH% --outputdir "%DEPS%\Qt" -m qtmultimedia
    if exist "%DEPS%\Qt\%QT_VERSION%\%QT_SUBDIR%\bin\qmake.exe" set "QTDIR_FOUND=%DEPS%\Qt\%QT_VERSION%\%QT_SUBDIR%"
)
if not defined QTDIR_FOUND (
    echo ERROR: no se pudo obtener Qt 6.
    goto :fail
)
echo       %QTDIR_FOUND%
rem Qt Multimedia: la vista previa de video y audio (fase 2). Sin el, BatCut compila igual.
if not exist "%QTDIR_FOUND%\lib\cmake\Qt6Multimedia" (
    if /i "%QTDIR_FOUND%"=="%DEPS%\Qt\%QT_VERSION%\%QT_SUBDIR%" (
        echo       Descargando Qt Multimedia ^(solo la primera vez^)...
        call :get_aqt
        if exist "%DEPS%\aqt.exe" "%DEPS%\aqt.exe" install-qt windows desktop %QT_VERSION% %QT_ARCH% --outputdir "%DEPS%\Qt" --noarchives -m qtmultimedia
    ) else (
        echo       AVISO: a este Qt le falta Qt Multimedia ^(anadelo con el Maintenance Tool de Qt^).
    )
)

rem ---------------------------------------------------------------------------
rem 3) FFmpeg
rem ---------------------------------------------------------------------------
echo.
echo [3/6] Buscando FFmpeg...
set "FFMPEG_DIR=%DEPS%\ffmpeg"
if exist "%FFMPEG_DIR%\ffmpeg.exe" if exist "%FFMPEG_DIR%\ffprobe.exe" goto :ffmpeg_ready
echo       Descargando FFmpeg en %FFMPEG_DIR% ^(unos 100 MB, solo la primera vez^)...
set "FFMPEG_ZIP=%DEPS%\ffmpeg.zip"
set "FFMPEG_TMP=%DEPS%\ffmpeg-tmp"
if exist "%FFMPEG_TMP%" rmdir /s /q "%FFMPEG_TMP%"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$ProgressPreference='SilentlyContinue'; [Net.ServicePointManager]::SecurityProtocol='Tls12'; try { Invoke-WebRequest -UseBasicParsing -Uri '%FFMPEG_URL%' -OutFile '%FFMPEG_ZIP%'; Expand-Archive -LiteralPath '%FFMPEG_ZIP%' -DestinationPath '%FFMPEG_TMP%' -Force; $exe = Get-ChildItem -LiteralPath '%FFMPEG_TMP%' -Recurse -Filter ffmpeg.exe | Select-Object -First 1; if (-not $exe) { exit 1 }; New-Item -ItemType Directory -Force -Path '%FFMPEG_DIR%' | Out-Null; Copy-Item -LiteralPath (Join-Path $exe.DirectoryName 'ffmpeg.exe'), (Join-Path $exe.DirectoryName 'ffprobe.exe') -Destination '%FFMPEG_DIR%' -Force; $lic = Get-ChildItem -LiteralPath '%FFMPEG_TMP%' -Recurse -Filter LICENSE* | Select-Object -First 1; if ($lic) { Copy-Item -LiteralPath $lic.FullName -Destination '%FFMPEG_DIR%\LICENSE-ffmpeg.txt' -Force } } catch { exit 1 }"
del /q "%FFMPEG_ZIP%" >nul 2>&1
if exist "%FFMPEG_TMP%" rmdir /s /q "%FFMPEG_TMP%"
if exist "%FFMPEG_DIR%\ffmpeg.exe" if exist "%FFMPEG_DIR%\ffprobe.exe" goto :ffmpeg_ready
set "FFMPEG_DIR="
where ffmpeg >nul 2>&1 && where ffprobe >nul 2>&1 && (
    echo       AVISO: no se pudo descargar FFmpeg; BatCut usara el que hay en el PATH.
    goto :ffmpeg_done
)
echo       AVISO: no se pudo descargar FFmpeg y no esta en el PATH. BatCut se compila igual;
echo              indica la carpeta de FFmpeg en Archivo ^> Preferencias.
goto :ffmpeg_done
:ffmpeg_ready
echo       %FFMPEG_DIR%
:ffmpeg_done

rem ---------------------------------------------------------------------------
rem 4) CMake: configurar y compilar
rem ---------------------------------------------------------------------------
echo.
echo [4/6] Compilando...
rem Windows no deja sobrescribir un .exe en uso: si BatCut esta abierto se le pide que se cierre
tasklist /FI "IMAGENAME eq BatCut.exe" /NH 2>nul | find /I "BatCut.exe" >nul
if not errorlevel 1 (
    echo       BatCut esta abierto: cerrandolo para poder compilar...
    taskkill /IM BatCut.exe >nul 2>&1
    for /L %%I in (1,1,15) do (
        tasklist /FI "IMAGENAME eq BatCut.exe" /NH 2>nul | find /I "BatCut.exe" >nul && ping -n 2 127.0.0.1 >nul
    )
    tasklist /FI "IMAGENAME eq BatCut.exe" /NH 2>nul | find /I "BatCut.exe" >nul
    if not errorlevel 1 (
        echo ERROR: BatCut sigue abierto. Cierralo y vuelve a compilar.
        goto :fail
    )
)
if "%CLEAN%"=="1" if exist "%BUILD_DIR%" (
    echo       Limpiando %BUILD_DIR%
    rmdir /s /q "%BUILD_DIR%"
)
rem Una configuracion anterior fallida deja una cache inservible: se descarta
if exist "%BUILD_DIR%\CMakeCache.txt" if not exist "%BUILD_DIR%\build.ninja" (
    echo       Descartando una configuracion anterior incompleta...
    del /q "%BUILD_DIR%\CMakeCache.txt" >nul 2>&1
    if exist "%BUILD_DIR%\CMakeFiles" rmdir /s /q "%BUILD_DIR%\CMakeFiles"
)
cmake -S "%ROOT%" -B "%BUILD_DIR%" -G Ninja ^
    -DCMAKE_C_COMPILER=cl ^
    -DCMAKE_CXX_COMPILER=cl ^
    -DCMAKE_BUILD_TYPE=%CONFIG% ^
    -DCMAKE_PREFIX_PATH="%QTDIR_FOUND%" ^
    -DCMAKE_MAKE_PROGRAM="%NINJA_PATH%"
if not "%ERRORLEVEL%"=="0" (
    echo ERROR: fallo la configuracion de CMake.
    goto :fail
)
cmake --build "%BUILD_DIR%" --parallel
if not "%ERRORLEVEL%"=="0" (
    echo ERROR: fallo la compilacion.
    goto :fail
)

rem ---------------------------------------------------------------------------
rem 5) DLL de Qt y FFmpeg junto al ejecutable
rem ---------------------------------------------------------------------------
echo.
echo [5/6] Copiando Qt y FFmpeg junto al ejecutable...
set "DEPLOY_MODE=--release"
if /i "%CONFIG%"=="Debug" set "DEPLOY_MODE=--debug"
"%QTDIR_FOUND%\bin\windeployqt.exe" %DEPLOY_MODE% --no-translations --no-system-d3d-compiler --no-opengl-sw --no-compiler-runtime "%BUILD_DIR%\BatCut.exe" >nul
if not "%ERRORLEVEL%"=="0" (
    echo ERROR: windeployqt fallo.
    goto :fail
)
rem Las pruebas usan solo QtCore y QtTest: se copian sus DLL junto a ellas
if exist "%BUILD_DIR%\batcut_tests.exe" (
    "%QTDIR_FOUND%\bin\windeployqt.exe" %DEPLOY_MODE% --no-translations --no-system-d3d-compiler --no-opengl-sw --no-compiler-runtime "%BUILD_DIR%\batcut_tests.exe" >nul
)
if defined FFMPEG_DIR (
    copy /y "%FFMPEG_DIR%\ffmpeg.exe" "%BUILD_DIR%\" >nul
    copy /y "%FFMPEG_DIR%\ffprobe.exe" "%BUILD_DIR%\" >nul
    if exist "%FFMPEG_DIR%\LICENSE-ffmpeg.txt" copy /y "%FFMPEG_DIR%\LICENSE-ffmpeg.txt" "%BUILD_DIR%\" >nul
)

rem ---------------------------------------------------------------------------
rem 6) Pruebas (opcional)
rem ---------------------------------------------------------------------------
echo.
if "%RUN_TESTS%"=="1" (
    echo [6/6] Ejecutando las pruebas del motor...
    pushd "%BUILD_DIR%"
    batcut_tests.exe -silent
    set "TEST_RESULT=!ERRORLEVEL!"
    popd
    if not "!TEST_RESULT!"=="0" (
        echo ERROR: fallaron !TEST_RESULT! pruebas. Mira los mensajes FAIL de arriba.
        goto :fail
    )
    echo       Todas las pruebas pasaron.
) else (
    echo [6/6] Pruebas omitidas ^(usa build.bat --test para ejecutarlas^)
)

rem ---------------------------------------------------------------------------
rem 7) Carpeta para distribuir (opcional)
rem ---------------------------------------------------------------------------
if "%MAKE_DIST%"=="1" (
    call :make_dist
    if errorlevel 1 goto :fail
)

echo.
echo ==== Listo: %BUILD_DIR%\BatCut.exe ====
echo      Ejecutalo con run.bat
if defined DIST_DIR echo      Para otro PC: %DIST_DIR% ^(y %DIST_DIR%.zip^)
if "%PAUSE_AT_END%"=="1" pause
endlocal & exit /b 0

:fail
echo.
echo ==== La compilacion NO se completo. Revisa los mensajes de arriba. ====
if "%PAUSE_AT_END%"=="1" pause
endlocal & exit /b 1

rem ---------------------------------------------------------------------------
:make_dist
echo.
echo [+] Creando la carpeta para distribuir...
if /i "%CONFIG%"=="Debug" (
    echo ERROR: --dist solo con la compilacion Release.
    exit /b 1
)
set "APP_VERSION="
for /f "tokens=2 delims==" %%V in ('findstr /b /c:"CMAKE_PROJECT_VERSION:STATIC=" "%BUILD_DIR%\CMakeCache.txt"') do set "APP_VERSION=%%V"
if not defined APP_VERSION set "APP_VERSION=dev"
set "DIST_DIR=%ROOT%\dist\BatCut-%APP_VERSION%-win64"
if exist "%DIST_DIR%" rmdir /s /q "%DIST_DIR%"
if exist "%DIST_DIR%.zip" del /q "%DIST_DIR%.zip"
mkdir "%DIST_DIR%"
copy /y "%BUILD_DIR%\BatCut.exe" "%DIST_DIR%\" >nul || exit /b 1
"%QTDIR_FOUND%\bin\windeployqt.exe" --release --no-translations --no-system-d3d-compiler --no-opengl-sw --no-compiler-runtime "%DIST_DIR%\BatCut.exe" >nul
if errorlevel 1 (
    echo ERROR: windeployqt fallo en la carpeta para distribuir.
    exit /b 1
)
rem Runtime de Visual C++ junto al ejecutable: asi no hace falta instalar vc_redist en el otro PC
set "CRT_COPIED=0"
if defined VCToolsRedistDir (
    for /d %%C in ("%VCToolsRedistDir%x64\Microsoft.VC*.CRT") do (
        copy /y "%%~C\*.dll" "%DIST_DIR%\" >nul && set "CRT_COPIED=1"
    )
)
if "%CRT_COPIED%"=="0" echo       AVISO: no se encontro el runtime de Visual C++; el otro PC necesitara vc_redist.x64.exe.
if defined FFMPEG_DIR (
    copy /y "%FFMPEG_DIR%\ffmpeg.exe" "%DIST_DIR%\" >nul
    copy /y "%FFMPEG_DIR%\ffprobe.exe" "%DIST_DIR%\" >nul
    if exist "%FFMPEG_DIR%\LICENSE-ffmpeg.txt" copy /y "%FFMPEG_DIR%\LICENSE-ffmpeg.txt" "%DIST_DIR%\" >nul
) else (
    echo       AVISO: la carpeta no incluye FFmpeg; en el otro PC habra que indicarlo en Preferencias.
)
copy /y "%ROOT%\README.md" "%DIST_DIR%\" >nul
powershell -NoProfile -ExecutionPolicy Bypass -Command "Compress-Archive -Path '%DIST_DIR%' -DestinationPath '%DIST_DIR%.zip' -Force"
if not exist "%DIST_DIR%.zip" (
    echo       AVISO: no se pudo crear el .zip; la carpeta si esta lista.
)
echo       %DIST_DIR%
exit /b 0

rem ---------------------------------------------------------------------------
:find_cmake
where cmake >nul 2>&1 && exit /b 0
set "VS_CMAKE=%VSINSTALL%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
if exist "%VS_CMAKE%\cmake.exe" (
    set "PATH=%VS_CMAKE%;%PATH%"
    exit /b 0
)
for /d %%D in ("%ROOT%\..\BatCode\.deps\vcpkg\downloads\tools\cmake-*") do (
    for /d %%E in ("%%~D\cmake-*-windows-x86_64") do (
        if exist "%%~E\bin\cmake.exe" (
            echo       CMake: el que descargo BatCode ^(%%~nxD^)
            set "PATH=%%~E\bin;%PATH%"
            exit /b 0
        )
    )
)
for /d %%E in ("%DEPS%\cmake\cmake-*-windows-x86_64") do (
    if exist "%%~E\bin\cmake.exe" (
        set "PATH=%%~E\bin;%PATH%"
        exit /b 0
    )
)
echo       CMake no esta instalado: descargandolo en %DEPS%\cmake ^(unos 45 MB, solo la primera vez^)...
powershell -NoProfile -ExecutionPolicy Bypass -Command "$ProgressPreference='SilentlyContinue'; [Net.ServicePointManager]::SecurityProtocol='Tls12'; try { $v='3.31.6'; Invoke-WebRequest -UseBasicParsing -Uri ('https://github.com/Kitware/CMake/releases/download/v' + $v + '/cmake-' + $v + '-windows-x86_64.zip') -OutFile '%DEPS%\cmake.zip'; Expand-Archive -LiteralPath '%DEPS%\cmake.zip' -DestinationPath '%DEPS%\cmake' -Force } catch { exit 1 }"
del /q "%DEPS%\cmake.zip" >nul 2>&1
for /d %%E in ("%DEPS%\cmake\cmake-*-windows-x86_64") do (
    if exist "%%~E\bin\cmake.exe" (
        set "PATH=%%~E\bin;%PATH%"
        exit /b 0
    )
)
echo ERROR: no se pudo obtener CMake. Instalalo desde https://cmake.org/download/ o anade en
echo        "Visual Studio Installer" el componente "Herramientas de CMake de C++ para Windows".
exit /b 1

rem ---------------------------------------------------------------------------
:find_ninja
where ninja >nul 2>&1 && exit /b 0
set "VS_NINJA=%VSINSTALL%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja"
if exist "%VS_NINJA%\ninja.exe" (
    set "PATH=%VS_NINJA%;%PATH%"
    exit /b 0
)
for /d %%D in ("%ROOT%\..\BatCode\.deps\vcpkg\downloads\tools\ninja-*") do (
    if exist "%%~D\ninja.exe" (
        echo       Ninja: el que descargo BatCode ^(%%~nxD^)
        set "PATH=%%~D;%PATH%"
        exit /b 0
    )
)
if exist "%DEPS%\ninja\ninja.exe" (
    set "PATH=%DEPS%\ninja;%PATH%"
    exit /b 0
)
echo       Ninja no esta instalado: descargandolo en %DEPS%\ninja ^(menos de 1 MB^)...
powershell -NoProfile -ExecutionPolicy Bypass -Command "$ProgressPreference='SilentlyContinue'; [Net.ServicePointManager]::SecurityProtocol='Tls12'; try { Invoke-WebRequest -UseBasicParsing -Uri 'https://github.com/ninja-build/ninja/releases/latest/download/ninja-win.zip' -OutFile '%DEPS%\ninja.zip'; Expand-Archive -LiteralPath '%DEPS%\ninja.zip' -DestinationPath '%DEPS%\ninja' -Force } catch { exit 1 }"
del /q "%DEPS%\ninja.zip" >nul 2>&1
if exist "%DEPS%\ninja\ninja.exe" (
    set "PATH=%DEPS%\ninja;%PATH%"
    exit /b 0
)
echo ERROR: no se pudo obtener Ninja. Descargalo de https://github.com/ninja-build/ninja/releases
echo        ^(ninja-win.zip^) y deja ninja.exe en %DEPS%\ninja
exit /b 1

rem ---------------------------------------------------------------------------
:get_aqt
if exist "%DEPS%\aqt.exe" exit /b 0
powershell -NoProfile -ExecutionPolicy Bypass -Command "$ProgressPreference='SilentlyContinue'; [Net.ServicePointManager]::SecurityProtocol='Tls12'; try { Invoke-WebRequest -UseBasicParsing -Uri 'https://github.com/miurahr/aqtinstall/releases/latest/download/aqt.exe' -OutFile '%DEPS%\aqt.exe' } catch { Invoke-WebRequest -UseBasicParsing -Uri 'https://github.com/miurahr/aqtinstall/releases/download/Continuous/aqt.exe' -OutFile '%DEPS%\aqt.exe' }"
exit /b 0
