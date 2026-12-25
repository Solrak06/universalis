// Colores.hpp - Los colores que son solo de Universalis: el de cada asignatura y el de cada nota.
// Lo demas (temas, letras, dibujo) viene de lis/, la base que comparte con los otros programas de LIS.
#pragma once

#include "Gui.hpp"

#include <cstddef>
#include <string>

namespace gui {

COLORREF colorDeAsignatura(const std::string& colorHex, std::size_t indice);
COLORREF colorDeNota(double nota);       // segun suspenso, aprobado, bien...
COLORREF colorDeNivel(int nivel);
// Mapa de memoria de 32 bits para pintar una ventana entera: GDI+ dibuja directo en el.
HBITMAP lienzo(HDC dc, int ancho, int alto);

}  // namespace gui
