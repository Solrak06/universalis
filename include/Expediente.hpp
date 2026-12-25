// Expediente.hpp - Temario con repasos espaciados, asistencia y expediente de la carrera, sin interfaz.
// Lo prueba pruebas/test_curso.cpp.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "Modelo.hpp"

namespace temario {

const int NIVEL_FIJADO = 5;              // a partir de aqui ya se considera aprendido
int diasHastaRepaso(int nivel);          // 1 -> 2 dias, 2 -> 5, 3 -> 12, 4 -> 28, 5 o mas -> 60
// Se ha estudiado o repasado. bien = false: ha costado, vuelve a empezar la cuenta (pero no se pierde lo visto).
void estudiado(Tema& t, const Fecha& hoy, bool bien = true);
void olvidar(Tema& t);                   // como si no se hubiera empezado

struct Repaso {
    std::size_t asignatura = 0, tema = 0;
    long dias = 0;                       // que lleva de retraso (0 = toca hoy)
};
std::vector<Repaso> paraHoy(const Curso& c, const Fecha& hoy);  // lo que toca repasar, lo mas atrasado primero

struct Marcha {
    int temas = 0, empezados = 0, fijados = 0;
    int porRepasar = 0;                  // toca hoy o antes
    int primero = -1;                    // el primer tema sin empezar (-1 = ninguno)
    long diasExamen = -1;                // hasta la proxima prueba sin nota (-1 = no hay)
    double diasPorTema = 0;              // para llegar con todo visto dos dias antes de esa prueba (0 = no se sabe)
};
Marcha marcha(const Asignatura& a, const Fecha& hoy);

// «Tema 1. Introducción\nTema 2...» o los nombres de los archivos del temario, limpios y sin repetir.
std::vector<std::string> leerLista(const std::string& texto);
std::string limpiarNombre(std::string t);          // sin extension, guiones bajos ni espacios de sobra
bool anadir(Asignatura& a, const std::vector<std::string>& nombres);  // los que no esten ya. false = ninguno nuevo

}  // namespace temario

namespace asistencia {

struct Cuenta {
    int total = 0, dadas = 0, faltas = 0;
    int permitidas = -1;                 // faltas que se pueden tener en todo el cuatrimestre (-1 = no se controla)
    int quedan() const { return permitidas < 0 ? -1 : permitidas - faltas; }
    double porcentaje() const { return dadas ? 100.0 * (dadas - faltas) / dadas : 100.0; }
};
Cuenta cuenta(const Curso& c, std::size_t asignatura, const Fecha& hoy);
bool falto(const Asignatura& a, const Fecha& dia);
void cambiar(Asignatura& a, const Fecha& dia);     // pone o quita la falta de ese dia
// Los dias con clase, del ultimo al primero, hasta hoy.
std::vector<Fecha> diasDeClase(const Curso& c, std::size_t asignatura, const Fecha& hoy);

}  // namespace asistencia

namespace expediente {

struct Curso1 {
    int anio = 0, creditos = 0;          // creditos: los superados
    double media = -1;                   // -1 = sin notas
};
struct Resumen {
    int superados = 0;                   // creditos aprobados, con nota o sin ella
    int conNota = 0;
    double media = -1;                   // de 0 a 10, ponderada por creditos (-1 = sin notas)
    double media4 = -1;                  // la del Real Decreto 1125/2003: de 0 a 4
    int matriculas = 0;
    std::vector<Curso1> cursos;
};
// Cuentan las cursadas y las de este curso que ya tengan nota en todas sus pruebas y esten aprobadas.
Resumen resumen(const Curso& c);
bool cerrada(const Asignatura& a);                 // con el 100 % de la nota puesto
// La media con la que se acabaria la carrera sacando `nota` en todo lo que falta (-1 = no se puede calcular).
double mediaFinal(const Curso& c, double nota);
// La nota que hace falta de media en lo que queda para acabar con `media` (mas de 10 = ya no llega).
double hacenFalta(const Curso& c, double media);
// «Nombre;creditos;nota» por linea, como se copia de una hoja de calculo (tambien con tabuladores).
std::vector<Cursada> leerTabla(const std::string& texto, int anio);

}  // namespace expediente
