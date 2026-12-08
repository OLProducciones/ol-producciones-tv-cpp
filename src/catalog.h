#pragma once
// Catálogo de la TV: lee el mismo catalog.js que usa la TV v1.17 (window.CAT=...).
// Función propia de Ol Producciones TV: un solo archivo de datos para las dos versiones.
#include <string>
#include <vector>

namespace catalogo {

struct Canal {
    std::wstring titulo;   // nombre del canal
    std::wstring pais;     // país o grupo
    std::wstring url;      // dirección del stream
    int seccion;           // índice de la sección
};

struct Seccion {
    std::wstring id;       // "canales", "peliculas", ...
    std::wstring nombre;   // nombre visible
};

// Carga catalog.js (busca junto al exe). Devuelve cuántos canales leyó.
int Cargar(const std::wstring& rutaArchivo);
const std::vector<Seccion>& Secciones();
const std::vector<Canal>& Canales();
std::vector<int> DeSeccion(int seccion);   // índices de canales de esa sección

}
