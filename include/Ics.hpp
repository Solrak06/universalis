// Ics.hpp - Calendarios en formato iCalendar (.ics): los que dan Google, Outlook, Moodle o la universidad.
#pragma once

#include <string>
#include <vector>

#include "Modelo.hpp"

namespace ics {

// Lo que hay en el archivo, con las repeticiones ya desplegadas entre las dos fechas (incluidas).
// Las horas UTC pasan a la del equipo. false si no es un calendario.
bool leer(const std::string& texto, const Fecha& desde, const Fecha& hasta, std::vector<Evento>& eventos, std::string& error);

struct Resultado {
    int nuevos = 0, cambiados = 0, quitados = 0;
};
// Pone los eventos en el curso. Los que ya vinieron del mismo calendario se sustituyen: importar dos veces no duplica.
Resultado importar(Curso& c, const std::vector<Evento>& eventos, const std::string& origen);

// Pruebas, clases, estudio y eventos propios, para abrirlo en el movil. `que`: 1 pruebas, 2 clases, 4 estudio, 8 eventos.
enum { PRUEBAS = 1, CLASES = 2, ESTUDIO = 4, EVENTOS = 8, TODO = 15 };
std::string escribir(const Curso& c, int que, const Fecha& ahora);

}  // namespace ics
