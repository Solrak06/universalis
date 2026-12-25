// test_curso.cpp - Temario y repasos, asistencia, expediente y calendarios .ics.
#include <cmath>
#include <cstdio>
#include <string>

#include "Almacen.hpp"
#include "Expediente.hpp"
#include "Ics.hpp"
#include "Planificador.hpp"
#include "Rutas.hpp"

static int fallos = 0, hechas = 0;
#define ESPERA(cond)                                                    \
    do {                                                                \
        ++hechas;                                                       \
        if (!(cond)) {                                                  \
            ++fallos;                                                   \
            std::printf("  FALLA linea %d: %s\n", __LINE__, #cond);     \
        }                                                               \
    } while (0)

static Fecha F(const char* t) {
    Fecha f;
    Fecha::desdeTexto(t, f);
    return f;
}
static bool cerca(double a, double b) { return std::fabs(a - b) < 0.005; }

static Asignatura A(const char* codigo, int cuatri, const char* dias, const char* horario = "") {
    Asignatura a;
    a.codigo = a.nombre = codigo;
    a.cuatri = cuatri;
    a.diasClase = dias;
    a.horario = horario;
    return a;
}
static Examen P(const char* nombre, const char* fecha, double peso, double nota = -1) {
    Examen e;
    e.nombre = nombre;
    e.fecha = F(fecha);
    e.ponderacion = peso;
    e.calificado = nota >= 0;
    e.nota = nota >= 0 ? nota : 0;
    return e;
}

static void temas() {
    ESPERA(temario::limpiarNombre("Tema_1_-_Introducción.pdf") == "Tema 1 - Introducción");
    ESPERA(temario::limpiarNombre("  - Tema 2.  Procesos  ") == "Tema 2. Procesos");
    ESPERA(temario::limpiarNombre("v1.2 del guion") == "v1.2 del guion");
    ESPERA(temario::leerLista("Tema 1\r\n\r\n tema 1 \nTema 2.PDF\n").size() == 2);
    ESPERA(temario::leerLista("").empty());

    Curso c;
    c.asignaturas.push_back(A("SO", 1, "L"));
    Asignatura& a = c.asignaturas[0];
    ESPERA(temario::anadir(a, {"Tema 1", "Tema 2", "Tema 3", "tema 1", ""}));
    ESPERA(a.temas.size() == 3);
    ESPERA(!temario::anadir(a, {"TEMA 2"}));

    const Fecha hoy = F("2026-10-05");
    temario::estudiado(a.temas[0], hoy);
    ESPERA(a.temas[0].nivel == 1 && a.temas[0].repaso == F("2026-10-07"));
    ESPERA(temario::paraHoy(c, hoy).empty());
    ESPERA(temario::paraHoy(c, F("2026-10-07")).size() == 1);
    ESPERA(temario::paraHoy(c, F("2026-10-10"))[0].dias == 3);
    temario::estudiado(a.temas[0], F("2026-10-07"));
    ESPERA(a.temas[0].nivel == 2 && a.temas[0].repaso == F("2026-10-12"));
    temario::estudiado(a.temas[0], F("2026-10-12"), false);  // ha costado: mañana otra vez
    ESPERA(a.temas[0].nivel == 1 && a.temas[0].repaso == F("2026-10-13"));
    for (int i = 0; i < 20; ++i) temario::estudiado(a.temas[1], hoy);
    ESPERA(a.temas[1].nivel == 9 && a.temas[1].repaso == F("2026-12-04"));

    a.examenes.push_back(P("Parcial", "2026-10-17", 40));
    a.examenes.push_back(P("Final", "2027-01-17", 60));
    const temario::Marcha m = temario::marcha(a, F("2026-10-13"));
    ESPERA(m.temas == 3 && m.empezados == 2 && m.fijados == 1 && m.porRepasar == 1 && m.primero == 2);
    ESPERA(m.diasExamen == 4 && cerca(m.diasPorTema, 2));
    temario::olvidar(a.temas[0]);
    ESPERA(!a.temas[0].empezado() && a.temas[0].repaso.anio == 0);
    ESPERA(temario::marcha(Asignatura(), hoy).primero == -1);

    // Con la asignatura cerrada ya no se repasa
    temario::estudiado(a.temas[0], hoy);
    a.examenes[0] = P("Parcial", "2026-10-17", 40, 7);
    ESPERA(temario::paraHoy(c, F("2026-11-01")).size() == 1);
    a.examenes[1] = P("Final", "2026-10-20", 60, 7);
    ESPERA(temario::paraHoy(c, F("2026-11-01")).empty());
}

static void faltas() {
    Curso c;
    c.periodos[0].desde = F("2026-09-07");  // lunes
    c.periodos[0].hasta = F("2026-12-18");  // quince lunes, y el 12 de octubre es fiesta
    c.asignaturas.push_back(A("SO", 1, "L"));
    c.asignaturas.push_back(A("CU", 1, "", "X 15-17, V 9:30-11"));
    Asignatura& a = c.asignaturas[0];
    asistencia::Cuenta q = asistencia::cuenta(c, 0, F("2026-09-21"));
    ESPERA(q.total == 14 && q.dadas == 3 && q.faltas == 0 && q.permitidas == -1 && q.quedan() == -1);
    a.asistencia = 80;
    ESPERA(asistencia::cuenta(c, 0, F("2026-09-21")).permitidas == 2);
    asistencia::cambiar(a, F("2026-09-14"));
    asistencia::cambiar(a, F("2026-09-07"));
    q = asistencia::cuenta(c, 0, F("2026-09-21"));
    ESPERA(q.faltas == 2 && q.quedan() == 0 && cerca(q.porcentaje(), 33.333));
    ESPERA(a.faltas[0] == F("2026-09-07") && asistencia::falto(a, F("2026-09-14")));
    asistencia::cambiar(a, F("2026-09-14"));
    ESPERA(!asistencia::falto(a, F("2026-09-14")) && a.faltas.size() == 1);
    ESPERA(asistencia::cuenta(c, 1, F("2026-09-13")).dadas == 2);  // las de las horas, sin dias marcados
    ESPERA(asistencia::diasDeClase(c, 0, F("2026-09-21")).size() == 3);
    ESPERA(asistencia::diasDeClase(c, 0, F("2026-09-21"))[0] == F("2026-09-21"));
    ESPERA(asistencia::diasDeClase(c, 0, F("2026-09-01")).empty());
    ESPERA(asistencia::cuenta(c, 9, F("2026-09-21")).total == 0);
}

static void carrera() {
    Curso c;
    ESPERA(expediente::resumen(c).media < 0);
    ESPERA(cerca(expediente::mediaFinal(c, 7), 7));
    c.cursadas = {{"Cálculo", 6, 5, false, 1}, {"Álgebra", 6, 9, true, 1}, {"Redes", 12, 7, false, 2}, {"Prácticas", 6, -1, false, 2}, {"Física", 6, 3, false, 2}};
    expediente::Resumen r = expediente::resumen(c);
    ESPERA(r.superados == 30 && r.conNota == 24 && r.matriculas == 1);
    ESPERA(cerca(r.media, (5 * 6 + 9 * 6 + 7 * 12) / 24.0) && cerca(r.media4, (1 * 6 + 4 * 6 + 2 * 12) / 24.0));
    ESPERA(r.cursos.size() == 2 && r.cursos[0].creditos == 12 && cerca(r.cursos[0].media, 7) && r.cursos[1].creditos == 18);
    // Las de este curso cuentan cuando tienen toda la nota
    c.asignaturas.push_back(A("SO", 1, "L"));
    c.asignaturas[0].examenes.push_back(P("Parcial", "2026-10-20", 40, 8));
    ESPERA(expediente::resumen(c).superados == 30 && !expediente::cerrada(c.asignaturas[0]));
    c.asignaturas[0].examenes.push_back(P("Final", "2027-01-20", 60, 8));
    ESPERA(expediente::resumen(c).superados == 36 && expediente::resumen(c).cursos.back().anio == 3);
    c.asignaturas[0].examenes[1].nota = 1;  // suspensa
    ESPERA(expediente::resumen(c).superados == 30);
    c.creditosCarrera = 54;  // quedan 24
    ESPERA(cerca(expediente::mediaFinal(c, 8), 7.5) && cerca(expediente::hacenFalta(c, 7.5), 8));
    ESPERA(expediente::hacenFalta(c, 9) > 10 && expediente::hacenFalta(c, 2) == 0);

    const std::vector<Cursada> t = expediente::leerTabla("Asignatura;Créditos;Nota\nCálculo;6;7,5\nÁlgebra\t6\tMatrícula\nInglés;6;\nRara;cien;4\n;6;5\nLarga;4,5;6.25;MH\n", 2);
    ESPERA(t.size() == 4);
    if (t.size() == 4) {
        ESPERA(t[0].nombre == "Cálculo" && cerca(t[0].nota, 7.5) && t[0].anio == 2);
        ESPERA(t[1].matricula && cerca(t[1].nota, 10));
        ESPERA(t[2].nota < 0);
        ESPERA(t[3].matricula && cerca(t[3].nota, 6.25));
    }
}

static void calendarios() {
    const std::string cal =
        "BEGIN:VCALENDAR\r\nVERSION:2.0\r\nBEGIN:VTIMEZONE\r\nTZID:Europe/Madrid\r\nEND:VTIMEZONE\r\n"
        "BEGIN:VEVENT\r\nUID:1\r\nDTSTART;TZID=Europe/Madrid:20261014T093000\r\nDTEND;TZID=Europe/Madrid:20261014T110000\r\nSUMMARY:Tutoría\\, con un nombre muy la\r\n rgo\r\nLOCATION:Despacho 3\r\nBEGIN:VALARM\r\nTRIGGER:-PT10M\r\nSUMMARY:No\r\nEND:VALARM\r\nEND:VEVENT\r\n"
        "BEGIN:VEVENT\r\nDTSTART;VALUE=DATE:20261101\r\nDTEND;VALUE=DATE:20261103\r\nSUMMARY:Puente\r\nEND:VEVENT\r\n"
        "BEGIN:VEVENT\r\nDTSTART:20261005T160000\r\nDURATION:PT1H30M\r\nSUMMARY:Taller\r\nRRULE:FREQ=WEEKLY;BYDAY=MO,WE;COUNT=5\r\nEXDATE:20261012T160000\r\nEND:VEVENT\r\n"
        "BEGIN:VEVENT\r\nDTSTART:20261005T160000\r\nSUMMARY:Quincenal\r\nRRULE:FREQ=WEEKLY;INTERVAL=2;UNTIL=20261102T230000Z\r\nEND:VEVENT\r\n"
        "BEGIN:VEVENT\r\nDTSTART:20261005T160000\r\nSUMMARY:Anulado\r\nSTATUS:CANCELLED\r\nEND:VEVENT\r\n"
        "BEGIN:VEVENT\r\nDTSTART:nada\r\nSUMMARY:Roto\r\nEND:VEVENT\r\n"
        "END:VCALENDAR\r\n";
    std::vector<Evento> v;
    std::string error;
    ESPERA(ics::leer(cal, F("2026-09-01"), F("2027-08-31"), v, error));
    int taller = 0, puente = 0, quincenal = 0;
    for (const Evento& e : v) {
        if (e.titulo == "Taller") {
            ++taller;
            ESPERA(e.inicio == 960 && e.minutos == 90 && !(e.dia == F("2026-10-12")));
        }
        puente += e.titulo == "Puente" && e.inicio < 0;
        quincenal += e.titulo == "Quincenal";
        if (e.titulo.find("Tutor") == 0) {
            ESPERA(e.titulo == "Tutoría, con un nombre muy largo");
            ESPERA(e.lugar == "Despacho 3" && e.inicio == 570 && e.minutos == 90 && e.dia == F("2026-10-14"));
        }
        ESPERA(e.titulo != "Anulado" && e.titulo != "Roto" && e.titulo != "No");
    }
    ESPERA(taller == 4 && puente == 2 && quincenal == 3);
    ESPERA(v.size() == 10);
    ESPERA(!ics::leer("<html>", F("2026-09-01"), F("2027-08-31"), v, error) && !error.empty());

    // Importar dos veces no duplica, y lo que ya no esta se quita
    Curso c;
    ics::leer(cal, F("2026-09-01"), F("2027-08-31"), v, error);
    ESPERA(ics::importar(c, v, "Uni").nuevos == 10);
    c.eventos[0].asignatura = "SO";
    const int id = c.eventos[0].id;
    Evento mio;
    mio.id = c.nuevoId();
    mio.titulo = "Mío";
    mio.dia = F("2026-10-20");
    c.eventos.push_back(mio);
    v.pop_back();
    const ics::Resultado r = ics::importar(c, v, "Uni");
    ESPERA(r.nuevos == 0 && r.quitados == 1 && c.eventos.size() == 10);
    bool conserva = false;
    for (const Evento& e : c.eventos) conserva = conserva || (e.id == id && e.asignatura == "SO");
    ESPERA(conserva);

    // Lo que se exporta se vuelve a leer igual
    c.asignaturas.push_back(A("SO", 1, "L", "L 15-17"));
    c.asignaturas[0].aula = "Aula 3; planta 1";
    c.asignaturas[0].examenes.push_back(P("Parcial con un nombre larguísimo que obliga a partir la línea en dos o más trozos", "2026-10-20", 40));
    c.periodos[0].desde = F("2026-09-07");
    c.periodos[0].hasta = F("2026-10-04");
    Bloque b;
    b.id = c.nuevoId();
    b.asignatura = "SO";
    b.que = "Repaso";
    b.dia = F("2026-10-19");
    b.inicio = 23 * 60;
    b.minutos = 60;
    c.bloques.push_back(b);
    const std::string t = ics::escribir(c, ics::TODO, F("2026-10-01"));
    std::size_t larga = 0, desde = 0;
    for (std::size_t i = 0; i < t.size(); ++i)
        if (t[i] == '\n') {
            larga = std::max(larga, i - desde - 1);
            desde = i + 1;
        }
    ESPERA(larga <= 75);
    std::vector<Evento> w;
    ESPERA(ics::leer(t, F("2026-09-01"), F("2027-08-31"), w, error));
    int clases = 0;
    bool prueba = false, estudio = false, propio = false;
    for (const Evento& e : w) {
        clases += e.titulo == "SO" && e.inicio == 900 && e.minutos == 120 && e.lugar == "Aula 3; planta 1";
        prueba = prueba || (e.titulo.find("larguísimo que obliga a partir la línea en dos o más trozos · SO") != std::string::npos && e.dia == F("2026-10-20") && e.inicio < 0);
        estudio = estudio || (e.titulo == "SO · Repaso" && e.inicio == 1380 && e.minutos == 60);
        propio = propio || e.titulo == "Mío";
    }
    ESPERA(clases == 4 && prueba && estudio && propio);
    ESPERA(w.size() == 7);  // lo importado de fuera no se vuelve a sacar
    ESPERA(ics::escribir(Curso(), ics::TODO, F("2026-10-01")).empty());
}

static void guardado() {
    const std::string ruta = "obj_test_curso.json";
    Curso c;
    c.asignaturas.push_back(A("SO", 1, "L"));
    Asignatura& a = c.asignaturas[0];
    a.aula = "3.1";
    a.correo = "x@y.es";
    a.enlace = "https://moodle";
    a.asistencia = 80;
    a.faltas.push_back(F("2026-10-05"));
    temario::anadir(a, {"Uno", "Dos"});
    temario::estudiado(a.temas[0], F("2026-10-05"));
    Evento e;
    e.id = 7;
    e.titulo = "Charla";
    e.dia = F("2026-10-06");
    e.inicio = 600;
    e.minutos = 45;
    c.eventos.push_back(e);
    c.cursadas.push_back({"Cálculo", 6, 7.25, true, 1});
    c.creditosCarrera = 180;
    c.ajustes.barra = 4;
    Almacen al(ruta);
    ESPERA(al.guardar(c));
    Curso d;
    ESPERA(al.cargar(d));
    std::remove(ruta.c_str());
    ESPERA(Almacen::datos(c) == Almacen::datos(d));
    ESPERA(d.asignaturas[0].temas.size() == 2 && d.asignaturas[0].temas[0].nivel == 1 && d.asignaturas[0].temas[0].repaso == F("2026-10-07"));
    ESPERA(d.asignaturas[0].faltas.size() == 1 && d.asignaturas[0].asistencia == 80 && d.asignaturas[0].enlace == "https://moodle");
    ESPERA(d.eventos.size() == 1 && d.eventos[0].minutos == 45 && d.cursadas.size() == 1 && d.cursadas[0].matricula && d.creditosCarrera == 180);
    ESPERA(d.ajustes.barra == 4 && d.nuevoId() == 8);
    d.cambiarCodigo("SO", "SOA");
    d.eventos[0].asignatura = "SOA";
    d.cambiarCodigo("SOA", "S");
    ESPERA(d.eventos[0].asignatura == "S");
}

int main() {
    temas();
    faltas();
    carrera();
    calendarios();
    guardado();
    std::printf("curso: %d comprobaciones, %d fallos\n", hechas, fallos);
    return fallos ? 1 : 0;
}
