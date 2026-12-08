// Ol Producciones TV (versión C++). creado por Osvaldo Luis Ortiz Martínez.
// Win32 nativo y accesible: todo por teclado, NVDA habla todo, y también se ve.
// Función propia: lee el mismo catalog.js de la TV v1.17.
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include <algorithm>
#include "catalog.h"
#include "player.h"
#include "voice.h"
#include "update.h"

#pragma comment(lib, "comctl32")

static const UINT MSG_ACTUALIZA = WM_APP + 7;
static HFONT g_fuente = nullptr;
static HWND g_ventana = nullptr, g_video = nullptr, g_combo = nullptr, g_busca = nullptr,
            g_lista = nullptr, g_estado = nullptr;
static HWND g_bPlay, g_bStop, g_bMute, g_bFull, g_bAyuda;
static std::vector<int> g_visibles;          // índices de canales que se ven en la lista
static bool g_full = false;
static RECT g_antes{};

#define ID_PLAY   1001
#define ID_STOP   1002
#define ID_MUTE   1003
#define ID_FULL   1004
#define ID_AYUDA  1005
#define ID_BUSCA  1006
#define ID_COMBO  1007
#define ID_LISTA  1008
#define IDM_SALIR        2001
#define IDM_ACTUALIZAR   2002
#define IDM_COMANDOS     2003
#define IDM_ACERCA       2004

static std::wstring CarpetaExe() {
    wchar_t m[MAX_PATH]{};
    GetModuleFileNameW(nullptr, m, MAX_PATH);
    std::wstring p = m;
    size_t b = p.find_last_of(L"\\/");
    return p.substr(0, b + 1);
}

static void Estado(const std::wstring& t) {
    SetWindowTextW(g_estado, t.c_str());
    voz::Decir(t);
}

static void LlenarLista() {
    SendMessageW(g_lista, LB_RESETCONTENT, 0, 0);
    g_visibles.clear();
    int sec = (int)SendMessageW(g_combo, CB_GETCURSEL, 0, 0);
    wchar_t filtro[256]{};
    GetWindowTextW(g_busca, filtro, 255);
    std::wstring f = filtro;
    for (auto& c : f) c = (wchar_t)towlower(c);
    for (int idx : catalogo::DeSeccion(sec)) {
        const auto& c = catalogo::Canales()[idx];
        if (!f.empty()) {
            std::wstring t = c.titulo + L" " + c.pais;
            for (auto& ch : t) ch = (wchar_t)towlower(ch);
            if (t.find(f) == std::wstring::npos) continue;
        }
        std::wstring texto = c.titulo;
        if (!c.pais.empty()) texto += L" — " + c.pais;
        int pos = (int)SendMessageW(g_lista, LB_ADDSTRING, 0, (LPARAM)texto.c_str());
        SendMessageW(g_lista, LB_SETITEMDATA, pos, idx);
        g_visibles.push_back(idx);
    }
    if (SendMessageW(g_lista, LB_GETCOUNT, 0, 0) > 0)
        SendMessageW(g_lista, LB_SETCURSEL, 0, 0);
}

static void ReproducirSeleccion() {
    int sel = (int)SendMessageW(g_lista, LB_GETCURSEL, 0, 0);
    if (sel < 0) { Estado(L"Elige un canal de la lista y pulsa Intro."); return; }
    int idx = (int)SendMessageW(g_lista, LB_GETITEMDATA, sel, 0);
    const auto& c = catalogo::Canales()[idx];
    Estado(L"Cargando " + c.titulo + L". Espera un momento.");
    std::wstring err;
    if (tv::Reproducir(c.url, g_video, err)) {
        SetWindowTextW(g_ventana, (L"Ol Producciones TV - " + c.titulo).c_str());
        Estado(L"Sonando " + c.titulo + L". Espacio pausa o sigue, M silencia, F pantalla completa.");
    } else {
        Estado(L"No se pudo reproducir " + c.titulo + L". " + err);
    }
}

static void PantallaCompleta() {
    if (!g_full) {
        GetWindowRect(g_ventana, &g_antes);
        int sx = GetSystemMetrics(SM_CXSCREEN), sy = GetSystemMetrics(SM_CYSCREEN);
        SetWindowLongW(g_ventana, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(g_ventana, HWND_TOP, 0, 0, sx, sy, SWP_FRAMECHANGED);
        ShowWindow(g_combo, SW_HIDE); ShowWindow(g_busca, SW_HIDE); ShowWindow(g_lista, SW_HIDE);
        ShowWindow(g_bPlay, SW_HIDE); ShowWindow(g_bStop, SW_HIDE); ShowWindow(g_bMute, SW_HIDE);
        ShowWindow(g_bFull, SW_HIDE); ShowWindow(g_bAyuda, SW_HIDE); ShowWindow(g_estado, SW_HIDE);
        MoveWindow(g_video, 0, 0, sx, sy, TRUE);
        g_full = true;
        Estado(L"Pantalla completa. La F o Escape vuelve a la ventana.");
    } else {
        SetWindowLongW(g_ventana, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        SetWindowPos(g_ventana, nullptr, g_antes.left, g_antes.top,
                     g_antes.right - g_antes.left, g_antes.bottom - g_antes.top, SWP_FRAMECHANGED);
        ShowWindow(g_combo, SW_SHOW); ShowWindow(g_busca, SW_SHOW); ShowWindow(g_lista, SW_SHOW);
        ShowWindow(g_bPlay, SW_SHOW); ShowWindow(g_bStop, SW_SHOW); ShowWindow(g_bMute, SW_SHOW);
        ShowWindow(g_bFull, SW_SHOW); ShowWindow(g_bAyuda, SW_SHOW); ShowWindow(g_estado, SW_SHOW);
        g_full = false;
        SetFocus(g_lista);
    }
}

static const wchar_t* TEXTO_COMANDOS =
    L"Atajos de Ol Producciones TV: Intro reproduce el canal elegido. "
    L"Espacio pausa o continúa. M silencia o devuelve el sonido. F pantalla completa; "
    L"la F o Escape vuelve. Más y menos suben y bajan el volumen. "
    L"Control F va al buscador: escribe y la lista se filtra sola. Control L va a la lista. "
    L"Control K va a las secciones: Países, Películas, Series y Canales de novelas, "
    L"en orden alfabético por nombre. Control Alt U busca actualizaciones. "
    L"F1 abre esta lista. La tecla Alt abre los menús. Escape cierra y vuelve a la lista. "
    L"Los canales son transmisiones libres de internet reunidas por el proyecto iptv-org; "
    L"no son oficiales y a veces fallan o se caen.";

static void MostrarComandos() {
    MessageBoxW(g_ventana, TEXTO_COMANDOS, L"Lista de comandos - Ol Producciones TV", MB_OK | MB_ICONINFORMATION);
}

static void AcercaDe() {
    MessageBoxW(g_ventana,
        L"Ol Producciones TV, versión C++ 0.1.0.\r\n"
        L"creado por Osvaldo Luis Ortiz Martínez.\r\n\r\n"
        L"Programa gratis, de código cerrado. Los canales son transmisiones libres de internet "
        L"reunidas por el proyecto iptv-org; no son oficiales.",
        L"Acerca de Ol Producciones TV", MB_OK | MB_ICONINFORMATION);
}

static void Acomodar() {
    RECT rc; GetClientRect(g_ventana, &rc);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    if (g_full) { MoveWindow(g_video, 0, 0, w, h, TRUE); return; }
    int altoVideo = h * 55 / 100;
    MoveWindow(g_video, 0, 0, w, altoVideo, TRUE);
    int y = altoVideo + 6;
    MoveWindow(g_combo, 8, y, 220, 300, TRUE);
    MoveWindow(g_busca, 236, y, w - 244, 24, TRUE);
    y += 32;
    int altoBotones = 34;
    MoveWindow(g_lista, 8, y, w - 16, h - y - altoBotones - 34, TRUE);
    y = h - altoBotones - 30;
    int bx = 8;
    auto pon = [&](HWND b, int an) { MoveWindow(b, bx, y, an, altoBotones, TRUE); bx += an + 6; };
    pon(g_bPlay, 150); pon(g_bStop, 180); pon(g_bMute, 110); pon(g_bFull, 170); pon(g_bAyuda, 210);
    MoveWindow(g_estado, 8, h - 24, w - 16, 20, TRUE);
}

static LRESULT CALLBACK WndProc(HWND v, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_SIZE: Acomodar(); return 0;
    case WM_COMMAND: {
        int id = LOWORD(wp), aviso = HIWORD(wp);
        if (id == ID_PLAY) { ReproducirSeleccion(); return 0; }
        if (id == ID_STOP) { tv::PausarContinuar(); Estado(tv::Sonando() ? L"Pausa o continúa." : L"No hay nada sonando."); return 0; }
        if (id == ID_MUTE) { tv::Silencio(); Estado(L"Silencio cambiado. La M hace lo mismo."); return 0; }
        if (id == ID_FULL) { PantallaCompleta(); return 0; }
        if (id == ID_AYUDA) { MostrarComandos(); return 0; }
        if (id == IDM_SALIR) { DestroyWindow(v); return 0; }
        if (id == IDM_ACTUALIZAR) { actualiza::AvisarAhora(); return 0; }
        if (id == IDM_COMANDOS) { MostrarComandos(); return 0; }
        if (id == IDM_ACERCA) { AcercaDe(); return 0; }
        if (id == ID_BUSCA && aviso == EN_CHANGE) { LlenarLista(); return 0; }
        if (id == ID_COMBO && aviso == CBN_SELCHANGE) { LlenarLista(); SetFocus(g_lista); return 0; }
        if (id == ID_LISTA && aviso == LBN_DBLCLK) { ReproducirSeleccion(); return 0; }
        return 0;
    }
    case MSG_ACTUALIZA:
        actualiza::AvisarAhora();
        return 0;
    case WM_KEYDOWN: {
        bool ctrl = GetKeyState(VK_CONTROL) & 0x8000;
        bool alt = GetKeyState(VK_MENU) & 0x8000;
        HWND f = GetFocus();
        if (wp == VK_F1) { MostrarComandos(); return 0; }
        if (ctrl && !alt && wp == 'F') { SetFocus(g_busca); return 0; }
        if (ctrl && !alt && wp == 'L') { SetFocus(g_lista); return 0; }
        if (ctrl && !alt && wp == 'K') { SetFocus(g_combo); return 0; }
        if (ctrl && alt && wp == 'U') { actualiza::AvisarAhora(); return 0; }
        if (wp == VK_ESCAPE) {
            if (g_full) { PantallaCompleta(); return 0; }
            SetFocus(g_lista); return 0;
        }
        if (f == g_busca || f == g_combo) return 0;   // escribir tranquilo
        switch (wp) {
        case VK_RETURN: ReproducirSeleccion(); return 0;
        case VK_SPACE: tv::PausarContinuar(); return 0;
        case 'M': tv::Silencio(); Estado(L"Silencio cambiado."); return 0;
        case 'F': PantallaCompleta(); return 0;
        case 'H': MostrarComandos(); return 0;
        case VK_OEM_PLUS: case VK_ADD: tv::Volumen(10); return 0;
        case VK_OEM_MINUS: case VK_SUBTRACT: tv::Volumen(-10); return 0;
        }
        return 0;
    }
    case WM_DESTROY:
        tv::Cerrar();
        actualiza::Cerrar();
        voz::Cerrar();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(v, msg, wp, lp);
}

static HWND Boton(HWND padre, const wchar_t* texto, int id, HFONT fuente) {
    HWND b = CreateWindowW(L"BUTTON", texto,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        0, 0, 10, 10, padre, (HMENU)(INT_PTR)id, nullptr, nullptr);
    SendMessageW(b, WM_SETFONT, (WPARAM)fuente, TRUE);
    return b;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int mostrar) {
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_BAR_CLASSES | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    g_fuente = CreateFontW(18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                           CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"OlProduccionesTV";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    HMENU barra = CreateMenu();
    HMENU mArchivo = CreatePopupMenu();
    AppendMenuW(mArchivo, MF_STRING, IDM_ACTUALIZAR, L"&Buscar actualizaciones (Control+Alt+U)");
    AppendMenuW(mArchivo, MF_STRING, IDM_SALIR, L"&Salir");
    HMENU mAyuda = CreatePopupMenu();
    AppendMenuW(mAyuda, MF_STRING, IDM_COMANDOS, L"&Lista de comandos (F1)");
    AppendMenuW(mAyuda, MF_STRING, IDM_ACERCA, L"&Acerca de");
    AppendMenuW(barra, MF_POPUP, (UINT_PTR)mArchivo, L"&Archivo");
    AppendMenuW(barra, MF_POPUP, (UINT_PTR)mAyuda, L"Ay&uda");

    g_ventana = CreateWindowExW(0, wc.lpszClassName, L"Ol Producciones TV",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, 980, 680,
        nullptr, barra, inst, nullptr);

    g_video = CreateWindowExW(0, L"STATIC", L"",
        WS_CHILD | WS_VISIBLE | SS_BLACKRECT, 0, 0, 10, 10, g_ventana, nullptr, inst, nullptr);
    g_combo = CreateWindowW(L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        0, 0, 10, 10, g_ventana, (HMENU)ID_COMBO, inst, nullptr);
    g_busca = CreateWindowW(L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL,
        0, 0, 10, 10, g_ventana, (HMENU)ID_BUSCA, inst, nullptr);
    g_lista = CreateWindowW(L"LISTBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | WS_VSCROLL | LBS_NOTIFY,
        0, 0, 10, 10, g_ventana, (HMENU)ID_LISTA, inst, nullptr);
    g_estado = CreateWindowW(L"STATIC", L"", WS_CHILD | WS_VISIBLE,
        0, 0, 10, 10, g_ventana, nullptr, inst, nullptr);
    g_bPlay = Boton(g_ventana, L"&Reproducir (Intro)", ID_PLAY, g_fuente);
    g_bStop = Boton(g_ventana, L"&Detener o continuar (Espacio)", ID_STOP, g_fuente);
    g_bMute = Boton(g_ventana, L"&Silenciar (M)", ID_MUTE, g_fuente);
    g_bFull = Boton(g_ventana, L"&Pantalla completa (F)", ID_FULL, g_fuente);
    g_bAyuda = Boton(g_ventana, L"Lista de &comandos (F1)", ID_AYUDA, g_fuente);
    for (HWND c : { g_combo, g_busca, g_lista, g_estado })
        SendMessageW(c, WM_SETFONT, (WPARAM)g_fuente, TRUE);

    voz::Iniciar();

    int n = catalogo::Cargar(CarpetaExe() + L"catalog.js");
    for (const auto& s : catalogo::Secciones())
        SendMessageW(g_combo, CB_ADDSTRING, 0, (LPARAM)s.nombre.c_str());
    if (!catalogo::Secciones().empty()) SendMessageW(g_combo, CB_SETCURSEL, 0, 0);
    LlenarLista();
    if (n > 0) {
        Estado(L"Ol Producciones TV lista. " + std::to_wstring(n) +
               L" canales y videos en la lista. Escribe para buscar, Intro para ver. "
               L"Los canales son transmisiones libres de internet, no oficiales.");
    } else {
        Estado(L"No encontré el archivo catalog.js junto al programa. No hay canales que mostrar.");
    }

    if (!tv::Iniciar())
        Estado(L"No pude iniciar el reproductor de Windows. La lista funciona, pero no se verá nada.");

    actualiza::EnlazarVentana(g_ventana, MSG_ACTUALIZA);
    actualiza::Iniciar([](const std::wstring& texto, const std::wstring& url) {
        voz::Decir(texto);
        std::wstring cuerpo = texto + L"\n\n¿Quieres abrir la página de descarga ahora?";
        if (MessageBoxW(g_ventana, cuerpo.c_str(), L"Actualización de Ol Producciones TV", MB_YESNO | MB_ICONINFORMATION) == IDYES && !url.empty())
            ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    });

    ShowWindow(g_ventana, mostrar);
    SetFocus(g_busca);

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) {
        if (IsDialogMessageW(g_ventana, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    return 0;
}
