// Colores.cpp - El color de cada asignatura y de cada nota.
#include "Colores.hpp"

#include "Lis.hpp"
#include "Modelo.hpp"

namespace gui {

COLORREF colorDeAsignatura(const std::string& colorHex, std::size_t indice) {
    unsigned long rgb = 0;
    if (!colorDesdeTexto(colorHex, rgb)) colorDesdeTexto(colorDePaleta(indice), rgb);
    const COLORREF color = RGB((int)((rgb >> 16) & 0xFF), (int)((rgb >> 8) & 0xFF), (int)(rgb & 0xFF));
    return tema().oscuro ? color : mezclar(color, RGB(15, 30, 50), 0.38);
}

COLORREF colorDeNivel(int nivel) {
    const bool oscuro = tema().oscuro;
    switch (nivel) {
        case NIVEL_SUSPENSO:      return oscuro ? RGB(255, 92, 92)  : RGB(206, 45, 45);
        case NIVEL_APROBADO:      return oscuro ? RGB(255, 159, 67) : RGB(196, 106, 12);
        case NIVEL_BIEN:          return oscuro ? RGB(247, 209, 84) : RGB(176, 143, 16);
        case NIVEL_NOTABLE:       return oscuro ? RGB(62, 207, 142) : RGB(20, 148, 92);
        default:                  return oscuro ? RGB(120, 170, 255) : RGB(30, 106, 226);
    }
}

COLORREF colorDeNota(double nota) { return colorDeNivel(nivelDeNota(nota)); }

HBITMAP lienzo(HDC dc, int ancho, int alto) { return lis::lienzo(dc, ancho, alto); }

}  // namespace gui
