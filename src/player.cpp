#include "player.h"
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mferror.h>
#include <evr.h>
#include <new>

namespace tv {

static IMFMediaSession* g_sesion = nullptr;
static IMFMediaSource* g_fuente = nullptr;
static IMFVideoDisplayControl* g_video = nullptr;
static IMFSimpleAudioVolume* g_vol = nullptr;
static bool g_sonando = false;
static bool g_pausa = false;
static int g_volumen = 100;
static bool g_mute = false;

// Receptor de eventos mínimo: solo para cerrar al terminar.
class Oyente : public IMFAsyncCallback {
    long g_ref = 1;
public:
    STDMETHODIMP QueryInterface(REFIID iid, void** p) {
        if (!p) return E_POINTER;
        if (iid == IID_IUnknown || iid == __uuidof(IMFAsyncCallback)) { *p = this; AddRef(); return S_OK; }
        *p = nullptr; return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&g_ref); }
    STDMETHODIMP_(ULONG) Release() { long r = InterlockedDecrement(&g_ref); if (!r) delete this; return r; }
    STDMETHODIMP GetParameters(DWORD* a, DWORD* b) { *a = 0; *b = 0; return S_OK; }
    STDMETHODIMP Invoke(IMFAsyncResult* r) {
        if (!g_sesion) return S_OK;
        IMFMediaEvent* ev = nullptr;
        if (FAILED(g_sesion->EndGetEvent(r, &ev)) || !ev) return S_OK;
        MediaEventType t; ev->GetType(&t);
        HRESULT st; ev->GetStatus(&st);
        ev->Release();
        if (t == MESessionEnded || (t == MESessionTopologyStatus && FAILED(st))) g_sonando = false;
        g_sesion->BeginGetEvent(this, nullptr);
        return S_OK;
    }
};
static Oyente* g_oyente = nullptr;

bool Iniciar() {
    if (FAILED(MFStartup(MF_VERSION))) return false;
    g_oyente = new (std::nothrow) Oyente();
    return g_oyente != nullptr;
}

void Cerrar() {
    Detener();
    MFShutdown();
    if (g_oyente) { g_oyente->Release(); g_oyente = nullptr; }
}

static void Limpiar() {
    if (g_sesion) { g_sesion->Close(); g_sesion->Release(); g_sesion = nullptr; }
    if (g_fuente) { g_fuente->Shutdown(); g_fuente->Release(); g_fuente = nullptr; }
    if (g_video) { g_video->Release(); g_video = nullptr; }
    if (g_vol) { g_vol->Release(); g_vol = nullptr; }
    g_sonando = false; g_pausa = false;
}

bool Reproducir(const std::wstring& url, HWND ventanaVideo, std::wstring& error) {
    Limpiar();
    if (FAILED(MFCreateMediaSession(nullptr, &g_sesion))) { error = L"No pude crear la sesión de reproducción."; return false; }
    IMFSourceResolver* res = nullptr;
    if (FAILED(MFCreateSourceResolver(&res))) { error = L"No pude crear el resolvedor."; Limpiar(); return false; }
    MF_OBJECT_TYPE tipo;
    HRESULT hr = res->CreateObjectFromURL(url.c_str(), MF_RESOLUTION_MEDIASOURCE, nullptr, &tipo, (IUnknown**)&g_fuente);
    res->Release();
    if (FAILED(hr) || !g_fuente) {
        error = L"No pude abrir ese canal. Puede estar caído o en un formato que Windows no entiende.";
        Limpiar(); return false;
    }
    // Topología: una rama por corriente (video y audio).
    IMFPresentationDescriptor* pd = nullptr;
    g_fuente->CreatePresentationDescriptor(&pd);
    if (!pd) { error = L"Ese canal no tiene una presentación válida."; Limpiar(); return false; }
    IMFTopology* topo = nullptr;
    MFCreateTopology(&topo);
    DWORD n = 0; pd->GetStreamDescriptorCount(&n);
    for (DWORD i = 0; i < n; i++) {
        BOOL sel = FALSE;
        IMFStreamDescriptor* sd = nullptr;
        pd->GetStreamDescriptorByIndex(i, &sel, &sd);
        if (!sel || !sd) { if (sd) sd->Release(); continue; }
        IMFMediaTypeHandler* th = nullptr;
        sd->GetMediaTypeHandler(&th);
        GUID guia{};
        if (th) th->GetMajorType(&guia);
        IMFTopologyNode* nodoFuente = nullptr;
        MFCreateTopologyNode(MF_TOPOLOGY_SOURCESTREAM_NODE, &nodoFuente);
        nodoFuente->SetUnknown(MF_TOPONODE_SOURCE, g_fuente);
        nodoFuente->SetUnknown(MF_TOPONODE_PRESENTATION_DESCRIPTOR, pd);
        nodoFuente->SetUnknown(MF_TOPONODE_STREAM_DESCRIPTOR, sd);
        topo->AddNode(nodoFuente);
        IMFActivate* act = nullptr;
        IMFTopologyNode* nodoSalida = nullptr;
        MFCreateTopologyNode(MF_TOPOLOGY_OUTPUT_NODE, &nodoSalida);
        if (guia == MFMediaType_Video) {
            MFCreateVideoRendererActivate(ventanaVideo, &act);
        } else if (guia == MFMediaType_Audio) {
            MFCreateAudioRendererActivate(&act);
        }
        if (act && nodoSalida) {
            nodoSalida->SetObject(act);
            act->Release();
            topo->AddNode(nodoSalida);
            nodoFuente->ConnectOutput(0, nodoSalida, 0);
        }
        if (nodoSalida) nodoSalida->Release();
        if (nodoFuente) nodoFuente->Release();
        if (th) th->Release();
        sd->Release();
    }
    pd->Release();
    if (!topo) { error = L"No pude armar la reproducción."; Limpiar(); return false; }
    g_sesion->BeginGetEvent(g_oyente, nullptr);
    if (FAILED(g_sesion->SetTopology(0, topo))) { topo->Release(); error = L"No pude poner la topología."; Limpiar(); return false; }
    topo->Release();
    PROPVARIANT vacio; PropVariantInit(&vacio);
    if (FAILED(g_sesion->Start(&GUID_NULL, &vacio))) { error = L"El canal no arrancó."; Limpiar(); return false; }
    // Controles de video y volumen
    MFGetService(g_sesion, MR_VIDEO_RENDER_SERVICE, IID_PPV_ARGS(&g_video));
    MFGetService(g_sesion, MR_POLICY_VOLUME_SERVICE, IID_PPV_ARGS(&g_vol));
    if (g_vol) {
        g_vol->SetMute(g_mute);
        g_vol->SetMasterVolume(g_volumen / 100.0f);
    }
    g_sonando = true; g_pausa = false;
    return true;
}

void Detener() { Limpiar(); }

void PausarContinuar() {
    if (!g_sesion || !g_sonando) return;
    if (g_pausa) {
        PROPVARIANT vacio; PropVariantInit(&vacio);
        g_sesion->Start(&GUID_NULL, &vacio);
        g_pausa = false;
    } else {
        g_sesion->Pause();
        g_pausa = true;
    }
}

void Silencio() {
    g_mute = !g_mute;
    if (g_vol) g_vol->SetMute(g_mute);
}

void Volumen(int delta) {
    g_volumen += delta;
    if (g_volumen < 0) g_volumen = 0;
    if (g_volumen > 100) g_volumen = 100;
    if (g_vol) g_vol->SetMasterVolume(g_volumen / 100.0f);
}

bool Sonando() { return g_sonando; }
int VolumenActual() { return g_volumen; }

}
