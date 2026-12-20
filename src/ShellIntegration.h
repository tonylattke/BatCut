#pragma once

#include <QString>

// Integración con el Explorador de Windows (solo para el usuario actual, sin permisos de
// administrador). En los archivos de vídeo y audio admitidos añade «Editar con BatCut»
// (abre el editor) y «Convertir con BatCut» (los añade a «Convertir varios»); en las
// carpetas, «Convertir con BatCut». BatCut también aparece en «Abrir con». En otros
// sistemas no hace nada.
namespace ShellIntegration {

bool isSupported();                 // true solo en Windows
bool isRegistered();                // las entradas existen y apuntan a este ejecutable
bool setRegistered(bool registered, QString *error = nullptr);
// Si ya estaba registrado con otra ruta del ejecutable (se movió la carpeta), la actualiza
void refreshIfRegistered();

} // namespace ShellIntegration
