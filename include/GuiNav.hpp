// GuiNav.hpp - Barra de navegacion de la ventana principal: una capsula con las
// partes del programa (Estudiar, Informe, Ajustes, Ayuda y tema). Al pasar el raton,
// un resalte se desliza de una opcion a otra; al pulsar, avisa al padre con WM_COMMAND
// (el mismo id que tenian los botones de antes).
#pragma once


#include "Gui.hpp"

#include <string>
#include <vector>

namespace nav {

struct Opcion {
    int id = 0;
    gui::Icono icono = gui::ICONO_NINGUNO;
    std::wstring texto;      // vacio = solo icono
    bool destacada = false;  // boton principal (relleno del color de acento)
    std::wstring ayuda;      // texto de la ayuda emergente
};

HWND crear(HWND padre, int id);
void ponerOpciones(HWND barra, const std::vector<Opcion>& opciones);
void ponerTexto(HWND barra, int id, const std::wstring& texto);
void ponerIcono(HWND barra, int id, gui::Icono icono);
void habilitar(HWND barra, int id, bool si);
int anchoIdeal(HWND barra);  // ancho que necesita para que quepan todas las opciones

}  // namespace nav
