// Auto-actualización de la TV C++ con WinINet. Sin dependencias externas.
#include "update.h"
#include "player.h"
#include <windows.h>
#include <wininet.h>
#include <thread>
#include <atomic>

#pragma comment(lib, "wininet")

namespace actualiza {

const wchar_t* VERSION = L"0.1.0";

static std::atomic<bool> g_vivo{false};
static std::thread g_hilo;
static HWND g_avisoHwnd = nullptr;
static UINT g_msg = 0;
static std::wstring g_texto, g_url;

// Compara "0.2.0" con "0.10.0": true si b es más nueva.
static bool MasNueva(const std::wstring& a, const std::wstring& b) {
    int pa[3] = {0,0,0}, pb[3] = {0,0,0};
    swscanf_s(a.c_str(), L"%d.%d.%d", &pa[0], &pa[1], &pa[2]);
    swscanf_s(b.c_str(), L"%d.%d.%d", &pb[0], &pb[1], &pb[2]);
    for (int i = 0; i < 3; i++) {
        if (pb[i] != pa[i]) return pb[i] > pa[i];
    }
    return false;
}

// Descarga una página HTTPS entera como texto.
static std::string Descargar(const wchar_t* url) {
    std::string salida;
    HINTERNET hInet = InternetOpenW(L"OlProduccionesMix/1.0", INTERNET_OPEN_TYPE_PRECONFIG, nullptr, nullptr, 0);
    if (!hInet) return salida;
    HINTERNET hUrl = InternetOpenUrlW(hInet, url, nullptr, 0, INTERNET_FLAG_RELOAD | INTERNET_FLAG_SECURE, 0);
    if (hUrl) {
        char buf[8192];
        DWORD leidos = 0;
        while (InternetReadFile(hUrl, buf, sizeof(buf), &leidos) && leidos > 0)
            salida.append(buf, leidos);
        InternetCloseHandle(hUrl);
    }
    InternetCloseHandle(hInet);
    return salida;
}

static std::function<void(const std::wstring&, const std::wstring&)> g_avisar;

static std::string CampoJson(const std::string& json, const char* nombre) {
    std::string clave = std::string("\"") + nombre + "\"";
    size_t pos = json.find(clave);
    if (pos == std::string::npos) return "";
    pos = json.find('"', pos + clave.size());
    if (pos == std::string::npos) return "";
    size_t fin = json.find('"', pos + 1);
    if (fin == std::string::npos) return "";
    return json.substr(pos + 1, fin - pos - 1);
}

static void Revisar() {
    // No actualizar si la TV está sonando: se intenta en la próxima vuelta.
    if (player::Sonando()) return;
    // Consulta ligera: un archivo JSON crudo del repositorio, sin gastar el límite de la API de GitHub.
    std::string json = Descargar(L"https://raw.githubusercontent.com/OLProducciones/ol-producciones-tv-cpp/main/version-cpp.json");
    if (json.empty()) return; // sin internet; se intenta en la próxima vuelta
    std::string tag = CampoJson(json, "version");
    std::string url = CampoJson(json, "url");
    if (tag.empty() || url.empty()) return;
    std::wstring tagW(tag.begin(), tag.end());
    if (!MasNueva(VERSION, tagW)) return;
    g_texto = L"Hay una versión nueva de Ol Producciones TV, la " + tagW + L". La versión que tienes es la " + VERSION + L".";
    g_url.assign(url.begin(), url.end());
    if (g_avisoHwnd && g_msg) PostMessageW(g_avisoHwnd, g_msg, 0, 0);
}

void Iniciar(std::function<void(const std::wstring&, const std::wstring&)> avisar) {
    g_avisar = avisar;
    g_vivo = true;
    g_hilo = std::thread([] {
        // Primera revisión al minuto de arrancar, y luego cada hora a hora y media (regla del jefe).
        for (int espera = 60; g_vivo; espera = 3600 + (int)(GetTickCount() % 1801)) {
            for (int i = 0; i < espera && g_vivo; i++) Sleep(1000);
            if (!g_vivo) break;
            Revisar();
        }
    });
    g_hilo.detach();
}

void Cerrar() { g_vivo = false; }

// Llamar desde la interfaz para recibir el aviso en su propio hilo.
void EnlazarVentana(void* hwnd, unsigned int msg) { g_avisoHwnd = (HWND)hwnd; g_msg = (UINT)msg; }
std::wstring TextoPendiente() { return g_texto; }
std::wstring UrlPendiente() { return g_url; }
void AvisarAhora() { if (g_avisar) g_avisar(g_texto, g_url); }

} // namespace actualiza
