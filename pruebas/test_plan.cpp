// test_plan.cpp - Pruebas del planificador (src/Planificador.cpp) y de que el JSON conserva lo nuevo.
#include <cstdio>
#include <set>
#include <string>

#include "Almacen.hpp"
#include "Planificador.hpp"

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

static Asignatura A(const char* codigo, const char* nombre, int cuatri, const char* dias) {
    Asignatura a;
    a.codigo = codigo;
    a.nombre = nombre;
    a.cuatri = cuatri;
    a.diasClase = dias;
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

static Curso curso() {
    Curso c;
    c.asignaturas.push_back(A("SOA", "Sistemas Operativos Avanzados", 1, "L"));
    c.asignaturas.push_back(A("CU", "Computación Ubicua", 1, "V"));
    c.asignaturas.push_back(A("SE", "Sistemas Empresariales", 2, "M"));
    c.asignaturas.push_back(A("GP", "Gestión de Proyectos", 2, "L"));
    c.asignaturas[0].examenes.push_back(P("PEI1", "2026-10-20", 60, 6.4));
    c.asignaturas[0].examenes.push_back(P("PEF", "2027-01-20", 40));
    c.asignaturas[1].examenes.push_back(P("PL1", "2026-10-10", 70));
    c.asignaturas[1].examenes.push_back(P("PL3", "2027-01-08", 30));
    return c;
}

static void fechas() {
    ESPERA(plan::mismoDia(plan::sumarDias(F("2026-12-31"), 1), F("2027-01-01")));
    ESPERA(plan::mismoDia(plan::sumarDias(F("2028-03-01"), -1), F("2028-02-29")));
    ESPERA(plan::mismoDia(plan::sumarDias(F("2026-12-21"), 400), F("2028-01-25")));
    ESPERA(plan::mismoDia(plan::lunesDe(F("2026-12-27")), F("2026-12-21")));
    ESPERA(plan::mismoDia(plan::lunesDe(F("2026-12-21")), F("2026-12-21")));
    ESPERA(plan::hora(17 * 60 + 5) == "17:05");
    ESPERA(plan::duracion(90) == "1 h 30 min" && plan::duracion(60) == "1 h" && plan::duracion(45) == "45 min");
}

static void clases() {
    std::vector<plan::Tramo> t;
    ESPERA(plan::leerHorario("15:00-17:00", "LX", t) && t.size() == 2 && t[1].dia == 2 && t[1].fin == 17 * 60);
    ESPERA(plan::leerHorario("L 15-17, XJ 9:30-11", "", t) && t.size() == 3 && t[2].dia == 3 && t[2].inicio == 9 * 60 + 30);
    ESPERA(plan::leerHorario("", "L", t) && t.empty());
    ESPERA(!plan::leerHorario("por la tarde", "L", t) && t.empty());
    ESPERA(!plan::leerHorario("17-15", "L", t));
    ESPERA(!plan::leerHorario("25-26", "L", t));

    Curso c = curso();
    // El fallo de antes: un lunes de diciembre salia tambien la asignatura del segundo cuatrimestre
    std::vector<plan::Clase> hoy = plan::clasesDelDia(c, F("2026-12-21"));
    ESPERA(hoy.size() == 1 && c.asignaturas[hoy[0].asignatura].codigo == "SOA" && hoy[0].inicio == -1);
    hoy = plan::clasesDelDia(c, F("2027-03-01"));
    ESPERA(hoy.size() == 1 && c.asignaturas[hoy[0].asignatura].codigo == "GP");
    ESPERA(plan::clasesDelDia(c, F("2027-07-05")).empty());
    ESPERA(plan::clasesDelDia(c, F("2026-12-28")).empty());  // lunes, vacaciones de Navidad
    ESPERA(!plan::clasesDelDia(c, F("2027-01-11")).empty());
    ESPERA(plan::cuatriActual(c, F("2026-12-21")) == 1 && plan::cuatriActual(c, F("2027-02-10")) == 2);
    c.periodos[0].desde = F("2026-09-07");
    c.periodos[0].hasta = F("2026-12-18");
    ESPERA(plan::clasesDelDia(c, F("2026-12-21")).empty());
    ESPERA(plan::cuatriActual(c, F("2027-01-15")) == 1);  // examenes: aun es el primero
}

static void tareas() {
    Curso c = curso();
    const Fecha hoy = F("2026-12-21");  // lunes
    Tarea t = plan::leerTarea("memoria de CU el viernes", c, hoy);
    ESPERA(t.texto == "Memoria de CU" && t.asignatura == "CU" && plan::mismoDia(t.fecha, F("2026-12-25")));
    t = plan::leerTarea("Entregar práctica SOA 14/1 2h !", c, hoy);
    ESPERA(t.texto == "Entregar práctica SOA" && t.asignatura == "SOA" && t.minutos == 120 && t.importante);
    ESPERA(plan::mismoDia(t.fecha, F("2027-01-14")));
    t = plan::leerTarea("mirar si se entrega mañana", c, hoy);
    ESPERA(t.asignatura.empty() && t.texto == "Mirar si se entrega" && plan::mismoDia(t.fecha, F("2026-12-22")));
    t = plan::leerTarea("trabajo SE para el lunes", c, hoy);
    ESPERA(t.asignatura == "SE" && plan::mismoDia(t.fecha, F("2026-12-28")) && t.texto == "Trabajo SE");
    t = plan::leerTarea("repasar apuntes del lunes", c, hoy);
    ESPERA(!t.tieneFecha() && t.texto == "Repasar apuntes del lunes");
    t = plan::leerTarea("resumen antes del jueves 45 min", c, hoy);
    ESPERA(plan::mismoDia(t.fecha, F("2026-12-24")) && t.minutos == 45 && t.texto == "Resumen");
    t = plan::leerTarea("leer capítulo 3 en 2 semanas", c, hoy);
    ESPERA(plan::mismoDia(t.fecha, F("2027-01-04")) && t.texto == "Leer capítulo 3" && t.minutos == 0);
    t = plan::leerTarea("examen el 12 de enero", c, hoy);
    ESPERA(plan::mismoDia(t.fecha, F("2027-01-12")) && t.texto == "Examen");
    t = plan::leerTarea("tutoría 3 feb de 2028", c, hoy);
    ESPERA(plan::mismoDia(t.fecha, F("2028-02-03")));
    t = plan::leerTarea("CU: subir vídeo pasado mañana 1h30", c, hoy);
    ESPERA(t.asignatura == "CU" && t.texto == "Subir vídeo" && t.minutos == 90 && plan::mismoDia(t.fecha, F("2026-12-23")));
    t = plan::leerTarea("#soa ejercicios", c, hoy);
    ESPERA(t.asignatura == "SOA" && t.texto == "Ejercicios");
    t = plan::leerTarea("trabajo de computación ubicua", c, hoy);
    ESPERA(t.asignatura == "CU");
    t = plan::leerTarea("problema 31/2", c, hoy);
    ESPERA(!t.tieneFecha() && t.texto == "Problema 31/2");
    t = plan::leerTarea("mañana", c, hoy);
    ESPERA(!t.texto.empty() && t.tieneFecha());
    t = plan::leerTarea("élite", c, hoy);
    ESPERA(t.texto == "Élite");
    t = plan::leerTarea("   ", c, hoy);
    ESPERA(t.texto.empty());

    c.tareas.clear();
    const char* lineas[] = {"sin fecha", "tarde en 5 días", "pronto mañana", "importante mañana !"};
    for (const char* l : lineas) c.tareas.push_back(plan::leerTarea(l, c, hoy));
    std::vector<std::size_t> o = plan::ordenTareas(c);
    ESPERA(o[0] == 3 && o[1] == 2 && o[2] == 1 && o[3] == 0);
    c.tareas[3].hecha = true;
    ESPERA(plan::ordenTareas(c)[3] == 3);
}

static void notas() {
    Curso c = curso();
    const Fecha hoy = F("2026-12-21");
    std::vector<plan::Prueba> v = plan::pruebasPorDelante(c, hoy);
    ESPERA(v.size() == 2 && v[0].dias == 18 && v[1].dias == 30);
    v = plan::notasPorPoner(c, hoy);
    ESPERA(v.size() == 1 && v[0].asignatura == 1);
    plan::Reparto r = plan::reparto(c.asignaturas[0]);
    ESPERA(r.conseguido > 38.3 && r.conseguido < 38.5 && r.perdido > 21.5 && r.perdido < 21.7 && r.enJuego == 40 && r.sinPoner == 0);
}

static void semana() {
    Curso c = curso();
    const Fecha lunes = F("2026-12-21");
    std::vector<plan::Prioridad> p = plan::prioridades(c, lunes);
    ESPERA(p.size() == 2 && p[0].puntos >= p[1].puntos);

    for (int& m : c.perfil.minutosDia) m = 120;
    c.perfil.minutosDia[6] = 0;
    plan::ResultadoReparto r = plan::repartirSemana(c, lunes, F("2026-12-21 10:00"));
    ESPERA(r.minutos == 6 * 120 && r.bloques == 12);
    int soa = 0, cu = 0;
    for (const Bloque& b : c.bloques) {
        ESPERA(b.inicio >= 17 * 60 && b.dia.diaSemana() != 6);
        ESPERA(!plan::choca(c, b.dia, b.inicio, b.minutos, b.id));
        (b.asignatura == "SOA" ? soa : cu) += b.minutos;
    }
    ESPERA(soa >= 180 && cu >= 180);  // ninguna se queda sin tiempo

    // Repetirlo no duplica, y respeta lo hecho y lo puesto a mano
    c.bloques[0].hecho = true;
    c.bloques[1].fijo = true;
    int hecho = c.bloques[0].id, fijo = c.bloques[1].id;
    plan::repartirSemana(c, lunes, F("2026-12-21 10:00"));
    int total = 0;
    bool sigueHecho = false, sigueFijo = false;
    for (const Bloque& b : c.bloques) {
        total += b.minutos;
        sigueHecho = sigueHecho || b.id == hecho;
        sigueFijo = sigueFijo || b.id == fijo;
    }
    ESPERA(total == 6 * 120 && sigueHecho && sigueFijo);

    // Una clase a la hora de estudiar desplaza los bloques; lo pasado no se planifica
    c = curso();
    for (int& m : c.perfil.minutosDia) m = 60;
    c.asignaturas[0].horario = "17:00-19:00";
    plan::repartirSemana(c, lunes, F("2026-12-21 10:00"));
    ESPERA(c.bloques[0].inicio == 19 * 60);
    c.bloques.clear();
    plan::repartirSemana(c, lunes, F("2026-12-23 20:07"));
    ESPERA(c.bloques[0].dia.dia == 23 && c.bloques[0].inicio == 20 * 60 + 15);
    c.bloques.clear();
    ESPERA(plan::repartirSemana(c, lunes, F("2027-01-04 10:00")).bloques == 0);

    // Tarea con duracion: entra antes que las pruebas
    c.bloques.clear();
    c.tareas.push_back(plan::leerTarea("memoria CU mañana 1h", c, lunes));
    plan::repartirSemana(c, lunes, F("2026-12-21 10:00"));
    int deTarea = 0;
    for (const Bloque& b : c.bloques) deTarea += b.que == "Memoria CU" ? b.minutos : 0;
    ESPERA(deTarea == 60);

    // Sin pruebas a la vista: repaso del cuatrimestre; sin asignaturas, nada
    Curso v = curso();
    for (Asignatura& a : v.asignaturas) a.examenes.clear();
    ESPERA(plan::repartirSemana(v, lunes, F("2026-12-21 10:00")).bloques > 0);
    for (const Bloque& b : v.bloques) ESPERA(b.que == "Repaso" && (b.asignatura == "SOA" || b.asignatura == "CU"));
    Curso vacio;
    ESPERA(plan::repartirSemana(vacio, lunes, F("2026-12-21 10:00")).bloques == 0);
    ESPERA(!plan::siguienteEstudio(vacio, lunes).hay);

    // Que toca ahora
    c = curso();
    plan::Siguiente s = plan::siguienteEstudio(c, F("2026-12-21 10:00"));
    ESPERA(s.hay && s.bloque == 0 && !s.que.empty() && s.motivo.examen >= 0);
    plan::repartirSemana(c, lunes, F("2026-12-21 10:00"));
    s = plan::siguienteEstudio(c, F("2026-12-21 10:00"));
    ESPERA(s.hay && s.bloque == c.bloques[0].id && s.inicio == c.bloques[0].inicio);
    s = plan::siguienteEstudio(c, F("2026-12-21 23:50"));
    ESPERA(s.hay && s.bloque != 0);  // quedo sin hacer: se sigue ofreciendo
}

static void actividad() {
    Curso c = curso();
    Sesion s;
    s.asignatura = "SOA";
    s.cuando = F("2026-12-20 18:00");
    s.minutos = 50;
    c.sesiones.push_back(s);
    js::Valor r;
    std::string error;
    ESPERA(js::Valor::parsear("{\"SOA\":{\"dias\":[[\"2026-12-19\",25,10,8],[\"2026-12-20\",0,4,2]]},\"CU\":{\"dias\":[[\"2026-12-10\",30,0,0]]}}", r, error));
    plan::Actividad a = plan::actividad(c, r);
    ESPERA(a.size() == 3);
    plan::Dia t = plan::suma(a, F("2026-12-19"), F("2026-12-20"));
    ESPERA(t.minutos == 75 && t.respuestas == 14 && t.aciertos == 10);
    ESPERA(plan::racha(a, F("2026-12-21")) == 2 && plan::racha(a, F("2026-12-20")) == 2 && plan::racha(a, F("2026-12-23")) == 0);
    ESPERA(plan::mejorRacha(a) == 2);
    ESPERA(plan::actividad(c, r, "CU").size() == 1);
    ESPERA(plan::actividad(c, js::Valor()).size() == 1);
}

static void guardado() {
    const std::string ruta = "test_plan_datos.json";
    Curso c = curso();
    c.perfil.nombre = "Ana Núñez";
    c.perfil.meta = "Aprobar todo en junio";
    c.perfil.minutosDia[6] = 45;
    c.perfil.horaEstudio = 9 * 60 + 30;
    c.periodos[0].desde = F("2026-09-07");
    c.periodos[0].hasta = F("2026-12-18");
    c.asignaturas[0].horario = "L 15-17";
    Tarea t = plan::leerTarea("memoria de CU el viernes 2h !", c, F("2026-12-21"));
    t.id = c.nuevoId();
    c.tareas.push_back(t);
    plan::repartirSemana(c, F("2026-12-21"), F("2026-12-21 10:00"));
    Sesion s;
    s.asignatura = "SOA";
    s.cuando = F("2026-12-20 18:05");
    s.minutos = 50;
    c.sesiones.push_back(s);
    Almacen al(ruta);
    ESPERA(al.guardar(c));
    Curso d;
    ESPERA(al.cargar(d));
    std::remove(ruta.c_str());
    ESPERA(d.perfil.nombre == c.perfil.nombre && d.perfil.meta == c.perfil.meta && d.perfil.minutosDia[6] == 45 && d.perfil.horaEstudio == 570);
    ESPERA(d.periodos[0].puesto() && !d.periodos[1].puesto());
    ESPERA(d.asignaturas[0].horario == "L 15-17" && d.asignaturas[0].examenes.size() == 2);
    ESPERA(d.tareas.size() == 1 && d.tareas[0].minutos == 120 && d.tareas[0].importante && plan::mismoDia(d.tareas[0].fecha, F("2026-12-25")));
    ESPERA(d.bloques.size() == c.bloques.size() && d.bloques.back().inicio == c.bloques.back().inicio);
    ESPERA(d.sesiones.size() == 1 && d.sesiones[0].cuando.hora == 18 && d.sesiones[0].cuando.minuto == 5);

    d.cambiarCodigo("SOA", "SO2");
    ESPERA(d.sesiones[0].asignatura == "SO2");
    std::set<int> ids;
    ids.insert(d.tareas[0].id);
    for (const Bloque& b : d.bloques) ids.insert(b.id);
    ESPERA(ids.size() == d.bloques.size() + 1);
}

static void agenda() {  // lo que lee Lis
    Curso c = curso();
    const Fecha hoy = F("2026-12-21");
    std::string que;
    const std::size_t antes = c.tareas.size();
    ESPERA(plan::apuntarTarea(c, "memoria de SOA el viernes!", hoy, que) && c.tareas.size() == antes + 1 && que.find(", el 25 de diciembre") != std::string::npos);
    ESPERA(!plan::apuntarTarea(c, "", hoy, que));
    Evento e;
    e.titulo = "Tutoría", e.lugar = "Despacho 12", e.dia = F("2026-12-22"), e.inicio = 10 * 60 + 30, e.minutos = 30;
    c.eventos.push_back(e);
    Bloque b;
    b.que = "Repaso", b.asignatura = c.asignaturas[0].codigo, b.dia = hoy, b.inicio = 17 * 60, b.minutos = 90;
    c.bloques.push_back(b);
    const lis::Agenda a = plan::agendaDe(c, hoy);
    int clases = 0, citas = 0, tareas = 0, estudio = 0;
    long ultimo = 0;
    for (const lis::Cosa& q : a.cosas) {
        ESPERA(q.dia >= ultimo && !q.texto.empty());
        ultimo = q.dia;
        clases += q.clase == "clase", tareas += q.clase == "tarea", estudio += q.clase == "estudio";
        citas += q.clase == "fecha" && q.hora == "10:30" && q.fin == "11:00" && q.sub == "Despacho 12";
    }
    ESPERA(clases > 0 && citas == 1 && tareas >= 1 && estudio >= 1);
    ESPERA(a.programa == "Universalis" && a.dia == hoy.numeroDeDia() && a.sub.find("1 h 30 min de estudio") != std::string::npos);
}

int main() {
    fechas();
    agenda();
    clases();
    tareas();
    notas();
    semana();
    actividad();
    guardado();
    std::printf("%d comprobaciones del planificador, %d fallos\n", hechas, fallos);
    return fallos ? 1 : 0;
}
