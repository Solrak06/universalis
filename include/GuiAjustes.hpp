// GuiAjustes.hpp - Aspecto del programa: tema, letra y tamano, desde los ajustes guardados.
#pragma once

#include <string>

#include "Gui.hpp"
#include "Modelo.hpp"

namespace ajustes {

// Oscuro o claro: el elegido o, con «Como Windows», el del sistema.
bool temaOscuroEfectivo(const Curso& curso);
// Pone el estilo global (gui::ponerEstilo) y el tema (gui::ponerTema) segun los ajustes del curso.
void aplicarApariencia(const Curso& curso);
int estiloActual(const Curso& curso);            // el tema de serie que coincide con los ajustes (-1 si se ha retocado)
void ponerEstiloDeSerie(Curso& curso, int i);    // lo copia a los ajustes (sin aplicarlo ni guardarlo)
int estiloDeNombre(const std::wstring& nombre);
int pareja(int i);                               // el mismo tema, de dia o de noche
// Los dos temas de antes de la version 7 pasan al nuevo si no se habian retocado. true si ha cambiado.
bool alDia(Curso& curso);

}  // namespace ajustes
