cmake_minimum_required(VERSION 3.21)

project(BatCut
    VERSION 1.0.0
    DESCRIPTION "Editor de video y audio con FFmpeg"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de compilación" FORCE)
endif()

option(BATCUT_BUILD_TESTS "Compilar las pruebas del motor (necesitan ffmpeg para ejecutarse)" ON)

# --- Qt 6 -------------------------------------------------------------------
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets)
# Vista previa de vídeo y audio (fase 2). Sin Qt Multimedia, BatCut compila igual.
find_package(Qt6 QUIET OPTIONAL_COMPONENTS Multimedia MultimediaWidgets)

if(MSVC)
    set(BATCUT_WARNINGS /W4 /utf-8 /permissive-)
else()
    set(BATCUT_WARNINGS -Wall -Wextra)
endif()

# --- Motor: sin interfaz, solo QtCore (lo usan la aplicación y las pruebas) --
add_library(batcut_core STATIC
    src/core/Text.h
    src/core/Formats.h          src/core/Formats.cpp
    src/core/FfmpegTools.h      src/core/FfmpegTools.cpp
    src/core/MediaProbe.h       src/core/MediaProbe.cpp
    src/core/FfmpegCommands.h   src/core/FfmpegCommands.cpp
    src/core/ExportJob.h        src/core/ExportJob.cpp
    src/core/BatchJob.h         src/core/BatchJob.cpp
    src/core/Waveform.h         src/core/Waveform.cpp
)
target_include_directories(batcut_core PUBLIC src)
target_link_libraries(batcut_core PUBLIC Qt6::Core)
target_compile_definitions(batcut_core PUBLIC QT_NO_KEYWORDS)
target_compile_options(batcut_core PRIVATE ${BATCUT_WARNINGS})

# --- Aplicación -------------------------------------------------------------
set(BATCUT_SOURCES
    src/main.cpp
    src/Theme.h              src/Theme.cpp
    src/I18n.h               src/I18n.cpp               src/I18nTable.cpp
    src/ModeSwitch.h         src/ModeSwitch.cpp
    src/PreferencesDialog.h  src/PreferencesDialog.cpp
    src/SingleInstance.h     src/SingleInstance.cpp
    src/ShellIntegration.h   src/ShellIntegration.cpp
    src/MainWindow.h         src/MainWindow.cpp
    src/ui/TimelineWidget.h  src/ui/TimelineWidget.cpp
    src/ui/PreviewPanel.h    src/ui/PreviewPanel.cpp
    src/ui/EditorPage.h      src/ui/EditorPage.cpp
    src/ui/BatchPage.h       src/ui/BatchPage.cpp
    src/ui/Desktop.h         src/ui/Desktop.cpp
    assets/batcut.qrc
)
if(WIN32)
    list(APPEND BATCUT_SOURCES assets/batcut.rc)
endif()

add_executable(BatCut ${BATCUT_SOURCES})

set_target_properties(BatCut PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON)

target_include_directories(BatCut PRIVATE src)
target_compile_definitions(BatCut PRIVATE BATCUT_VERSION="${PROJECT_VERSION}")
target_link_libraries(BatCut PRIVATE batcut_core Qt6::Gui Qt6::Widgets)
target_compile_options(BatCut PRIVATE ${BATCUT_WARNINGS})

if(TARGET Qt6::Multimedia AND TARGET Qt6::MultimediaWidgets)
    target_link_libraries(BatCut PRIVATE Qt6::Multimedia Qt6::MultimediaWidgets)
    target_compile_definitions(BatCut PRIVATE BATCUT_HAS_MULTIMEDIA)
    message(STATUS "Vista previa de vídeo y audio: sí (Qt Multimedia)")
else()
    message(STATUS "Vista previa de vídeo y audio: no (falta Qt Multimedia)")
endif()

install(TARGETS BatCut
    RUNTIME DESTINATION bin
    BUNDLE DESTINATION .)

if(UNIX AND NOT APPLE)
    install(FILES assets/batcut.desktop DESTINATION share/applications)
    install(FILES assets/logo.png
        DESTINATION share/icons/hicolor/256x256/apps
        RENAME batcut.png)
endif()

# --- Pruebas ----------------------------------------------------------------
if(BATCUT_BUILD_TESTS)
    find_package(Qt6 QUIET COMPONENTS Test)
    if(TARGET Qt6::Test)
        enable_testing()
        add_executable(batcut_tests tests/CoreTests.cpp)
        target_link_libraries(batcut_tests PRIVATE batcut_core Qt6::Test)
        target_compile_options(batcut_tests PRIVATE ${BATCUT_WARNINGS})
        add_test(NAME batcut_tests COMMAND batcut_tests)
    else()
        message(STATUS "Pruebas: no (falta Qt Test)")
    endif()
endif()
