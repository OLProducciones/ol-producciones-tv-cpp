#pragma once
// Reproductor de la TV: Media Foundation, sin dependencias externas.
// Función propia de Ol Producciones TV.
#include <windows.h>
#include <string>

namespace tv {

bool Iniciar();                       // MFStartup; llamar una vez
void Cerrar();                        // MFShutdown
bool Reproducir(const std::wstring& url, HWND ventanaVideo, std::wstring& error);
void Detener();                       // para y limpia; se puede volver a Reproducir
void PausarContinuar();               // tecla Espacio
void Silencio();                      // tecla M
void Volumen(int delta);              // +/- 10 de 0 a 100
bool Sonando();

}
