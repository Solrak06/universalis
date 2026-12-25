// Planificador.hpp - Logica de estudio, sin interfaz: horarios de clase, tareas escritas en una
// linea, prioridades, reparto de la semana y actividad por dias. La prueban pruebas/test_plan.cpp.
#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "Agenda.hpp"
#include "Json.hpp"
#include "Modelo.hpp"

namespace plan {

// ------------------------------------------------------------------- fechas
Fecha soloDia(Fecha f);                  // sin hora
Fecha sumarDias(const Fecha& f, int dias);
Fecha lunesDe(const Fecha& f);
bool mismoDia(const Fecha& a, const Fecha& b);
std::string hora(int minutos);           // 1050 -> "17:30"
std::string duracion(int minutos);       // 90 -> "1 h 30 min"
int ahoraEnMinutos(const Fecha& f);

// ------------------------------------------------------------------- clases
struct Tramo {
    int dia = 0;                         // 0 = lunes
    int inicio = 0, fin = 0;             // minutos desde medianoche
};
// "15:00-17:00" (todos los dias de clase) o "L 15-17, X 9:30-11". false si algo no se entiende.
bool leerHorario(const std::string& texto, const std::string& diasClase, std::vector<Tramo>& tramos);
// Primer y ultimo dia de clase: los puestos en el perfil o, si no, septiembre-enero y febrero-junio.
Periodo periodoDeClases(const Curso& curso, int cuatri, const Fecha& ref);
bool hayClasesDe(const Curso& curso, int cuatri, const Fecha& dia);
int cuatriActual(const Curso& curso, const Fecha& dia);
struct Clase {
    std::size_t asignatura = 0;
    int inicio = -1, fin = -1;           // -1 = no se sabe la hora
};
// «Navidad», «Semana Santa» o el festivo nacional que sea; vacio si es un dia corriente. Los de cada comunidad no estan.
std::string diaSinClase(const Fecha& dia);
std::vector<Clase> clasesDelDia(const Curso& curso, const Fecha& dia);  // ordenadas por hora

// ------------------------------------------------------------------- tareas
// «memoria de CU el viernes 2h !» -> texto, asignatura, fecha, duracion e importancia.
Tarea leerTarea(const std::string& texto, const Curso& curso, const Fecha& hoy);
// Pendientes por fecha (las que no tienen, al final) y luego las hechas, de la mas reciente a la mas antigua.
std::vector<std::size_t> ordenTareas(const Curso& curso);

// ------------------------------------------------------------------- pruebas
struct Prueba {
    std::size_t asignatura = 0;
    std::size_t examen = 0;
    long dias = 0;                       // que faltan (negativo: ya paso)
};
std::vector<Prueba> pruebasPorDelante(const Curso& curso, const Fecha& hoy);  // sin nota y de hoy en adelante
std::vector<Prueba> notasPorPoner(const Curso& curso, const Fecha& hoy);      // ya pasaron y siguen sin nota

// La barra de la nota, en tantos por ciento de la asignatura.
struct Reparto {
    double conseguido = 0;               // puntos ya ganados
    double perdido = 0;                  // puntos que ya no se pueden ganar
    double enJuego = 0;                  // pruebas sin nota
    double sinPoner = 0;                 // lo que falta hasta el 100 % por definir
};
Reparto reparto(const Asignatura& a);

// ------------------------------------------------------------------- semana
struct Prioridad {
    std::size_t asignatura = 0;
    int examen = -1;                     // -1 = repaso, sin prueba a la vista
    long dias = 0;
    double puntos = 0;                   // cuanto conviene dedicarle (fecha, peso y nota necesaria)
    double necesaria = -1;               // media que hace falta en lo que queda
};
std::vector<Prioridad> prioridades(const Curso& curso, const Fecha& dia);  // de mayor a menor

struct ResultadoReparto {
    int bloques = 0, minutos = 0;
};
// Rellena la semana que empieza en `lunes`, desde `ahora`, con las horas libres del perfil. Quita antes
// los bloques automaticos que quedaban por hacer; los hechos y los puestos a mano no se tocan.
ResultadoReparto repartirSemana(Curso& curso, const Fecha& lunes, const Fecha& ahora);
// true si [inicio, inicio + minutos) choca ese dia con otro bloque (menos `salvo`) o con una clase.
bool choca(const Curso& curso, const Fecha& dia, int inicio, int minutos, int salvo = 0);

struct Siguiente {
    bool hay = false;
    std::size_t asignatura = 0;
    std::string que;
    int minutos = 0;
    int bloque = 0;                      // id del bloque de hoy, si sale del plan
    int inicio = -1;
    Prioridad motivo;
};
Siguiente siguienteEstudio(const Curso& curso, const Fecha& ahora);

// ---------------------------------------------------------------- actividad
struct Dia {
    int minutos = 0, respuestas = 0, aciertos = 0, tarjetas = 0;
    bool algo() const { return minutos > 0 || respuestas > 0 || tarjetas > 0; }
};
typedef std::map<long, Dia> Actividad;   // por Fecha::numeroDeDia()
// Sesiones del temporizador mas lo que publica el Profesor en resumen.json (`dias` de cada asignatura:
// [["2026-10-11", minutos, respuestas, aciertos, tarjetas], ...]). Con codigo, solo esa asignatura.
Actividad actividad(const Curso& curso, const js::Valor& resumen, const std::string& codigo = "");
int racha(const Actividad& a, const Fecha& hoy);         // dias seguidos hasta hoy (o hasta ayer)
int mejorRacha(const Actividad& a);
Dia suma(const Actividad& a, const Fecha& desde, const Fecha& hasta);  // los dos incluidos

// ------------------------------------------------------------------ agenda
// Clases, pruebas, tareas, ratos de estudio y citas de aqui a unas semanas, para Lis.
lis::Agenda agendaDe(const Curso& curso, const Fecha& hoy);
// Una tarea escrita en una linea, desde fuera. false: no dice nada
bool apuntarTarea(Curso& curso, const std::string& texto, const Fecha& hoy, std::string& que);

}  // namespace plan
