#include "catalog.h"
#include <windows.h>
#include <fstream>
#include <sstream>
#include <algorithm>

namespace catalogo {

static std::vector<Seccion> g_secciones;
static std::vector<Canal> g_canales;

const std::vector<Seccion>& Secciones() { return g_secciones; }
const std::vector<Canal>& Canales() { return g_canales; }

// Lee un texto JSON desde s[i] (que debe ser la comilla inicial) y devuelve UTF-16.
// Maneja las secuencias con barra, incluido \uXXXX. Deja i tras la comilla final.
static std::wstring TextoJson(const std::string& s, size_t& i) {
    std::wstring w;
    i++;   // salta la comilla inicial
    while (i < s.size()) {
        char c = s[i++];
        if (c == '"') break;
        if (c == '\\' && i < s.size()) {
            char e = s[i++];
            if (e == 'u' && i + 4 <= s.size()) {
                unsigned v = 0;
                for (int k = 0; k < 4; k++) {
                    char h = s[i++];
                    v <<= 4;
                    v += (h >= '0' && h <= '9') ? (unsigned)(h - '0')
                         : (h >= 'a' && h <= 'f') ? (unsigned)(h - 'a' + 10)
                                                  : (unsigned)(h - 'A' + 10);
                }
                w += (wchar_t)v;
            } else if (e == 'n') w += L'\n';
            else if (e == 't') w += L'\t';
            else w += (wchar_t)e;
        } else if ((unsigned char)c < 0x80) {
            w += (wchar_t)c;
        } else {
            // UTF-8 multibyte -> UTF-16
            unsigned uc = 0; int extra = 0;
            unsigned char u = (unsigned char)c;
            if ((u & 0xE0) == 0xC0) { uc = u & 0x1F; extra = 1; }
            else if ((u & 0xF0) == 0xE0) { uc = u & 0x0F; extra = 2; }
            else { uc = u & 0x07; extra = 3; }
            while (extra-- > 0 && i < s.size()) uc = (uc << 6) | ((unsigned char)s[i++] & 0x3F);
            if (uc > 0xFFFF) {
                uc -= 0x10000;
                w += (wchar_t)(0xD800 + (uc >> 10));
                w += (wchar_t)(0xDC00 + (uc & 0x3FF));
            } else w += (wchar_t)uc;
        }
    }
    return w;
}

// Valor de "clave": "..." buscando desde s[i]; "" si no está. No mueve i si falla.
static std::wstring Campo(const std::string& s, size_t i, const char* clave) {
    std::string patron = std::string("\"") + clave + "\"";
    size_t p = s.find(patron, i);
    if (p == std::string::npos) return L"";
    p = s.find(':', p + patron.size());
    if (p == std::string::npos) return L"";
    p = s.find('"', p);
    if (p == std::string::npos) return L"";
    return TextoJson(s, p);
}

int Cargar(const std::wstring& rutaArchivo) {
    g_secciones.clear();
    g_canales.clear();
    std::ifstream f(rutaArchivo, std::ios::binary);
    if (!f) return 0;
    std::stringstream ss; ss << f.rdbuf();
    std::string s = ss.str();

    size_t i = 0;
    while (true) {
        size_t p = s.find("\"id\"", i);
        if (p == std::string::npos) break;
        Seccion sec;
        sec.id = Campo(s, p, "id");
        sec.nombre = Campo(s, p, "n");
        size_t items = s.find("\"items\"", p);
        if (sec.id.empty() || items == std::string::npos) { i = p + 4; continue; }
        size_t abre = s.find('[', items);
        if (abre == std::string::npos) break;
        // Fin del arreglo respetando comillas, escapes y profundidad: las URLs
        // pueden traer corchetes y llaves dentro del texto.
        size_t fin = std::string::npos;
        {
            int prof = 0; bool enTexto = false, esc = false;
            for (size_t j = abre; j < s.size(); j++) {
                char c = s[j];
                if (enTexto) {
                    if (esc) esc = false;
                    else if (c == '\\') esc = true;
                    else if (c == '"') enTexto = false;
                    continue;
                }
                if (c == '"') { enTexto = true; continue; }
                if (c == '[' || c == '{') prof++;
                else if (c == ']' || c == '}') {
                    prof--;
                    if (prof == 0) { fin = j; break; }
                }
            }
        }
        if (fin == std::string::npos) break;
        int ns = (int)g_secciones.size();
        g_secciones.push_back(sec);
        // Objetos del arreglo: cada canal está entre llaves a profundidad 1.
        size_t k = abre;
        while (true) {
            k = s.find('{', k);
            if (k == std::string::npos || k > fin) break;
            int prof = 1; bool enTexto = false, esc = false;
            size_t cierre = std::string::npos;
            for (size_t j = k + 1; j < fin; j++) {
                char c = s[j];
                if (enTexto) {
                    if (esc) esc = false;
                    else if (c == '\\') esc = true;
                    else if (c == '"') enTexto = false;
                    continue;
                }
                if (c == '"') { enTexto = true; continue; }
                if (c == '{') prof++;
                else if (c == '}') { prof--; if (prof == 0) { cierre = j; break; } }
            }
            if (cierre == std::string::npos) break;
            Canal c; c.seccion = ns;
            c.titulo = Campo(s, k, "t");
            c.pais = Campo(s, k, "p");
            c.url = Campo(s, k, "u");
            if (!c.titulo.empty() && !c.url.empty()) g_canales.push_back(c);
            k = cierre + 1;
        }
        i = fin + 1;
    }
    // Regla de Ol Producciones: listas en orden alfabético por nombre.
    std::stable_sort(g_canales.begin(), g_canales.end(),
        [](const Canal& a, const Canal& b) {
            if (a.seccion != b.seccion) return a.seccion < b.seccion;
            return _wcsicmp(a.titulo.c_str(), b.titulo.c_str()) < 0;
        });
    return (int)g_canales.size();
}

std::vector<int> DeSeccion(int seccion) {
    std::vector<int> v;
    for (int i = 0; i < (int)g_canales.size(); i++)
        if (g_canales[i].seccion == seccion) v.push_back(i);
    return v;
}

}
