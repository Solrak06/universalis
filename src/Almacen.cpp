#include "Almacen.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>

#include "Json.hpp"
#include "Rutas.hpp"

Almacen::Almacen(std::string ruta) : ruta_(std::move(ruta)) {}

// --------------------------------------------------------------- conversion

static js::Valor aJson(const Examen& e) {
    js::Valor v = js::Valor::objeto();
    v["nombre"] = js::Valor(e.nombre);
    v["fecha"] = js::Valor(e.fecha.aTexto());
    v["ponderacion"] = js::Valor(e.ponderacion);
    v["calificado"] = js::Valor(e.calificado);
    v["nota"] = js::Valor(e.nota);
    v["apuntes"] = js::Valor(e.apuntes);
    return v;
}

static Examen examenDesdeJson(const js::Valor& v) {
    Examen e;
    e.nombre = v["nombre"].comoCadena("Sin nombre");
    Fecha::desdeTexto(v["fecha"].comoCadena(), e.fecha);
    e.ponderacion = v["ponderacion"].comoNumero(0.0);
    e.calificado = v["calificado"].comoBool(false);
    e.nota = v["nota"].comoNumero(0.0);
    e.apuntes = v["apuntes"].comoCadena();
    e.fecha.hora = -1;  // ya no se guarda la hora de los examenes
    return e;
}

static js::Valor aJson(const Asignatura& a) {
    js::Valor v = js::Valor::objeto();
    v["codigo"] = js::Valor(a.codigo);
    v["nombre"] = js::Valor(a.nombre);
    v["profesor"] = js::Valor(a.profesor);
    v["creditos"] = js::Valor(a.creditos);
    v["cuatrimestre"] = js::Valor(a.cuatrimestre);
    v["cuatri"] = js::Valor(a.cuatri);
    v["diasClase"] = js::Valor(a.diasClase);
    if (!a.horario.empty()) v["horario"] = js::Valor(a.horario);
    v["color"] = js::Valor(a.color);
    v["carpetaTemario"] = js::Valor(a.carpetaTemario);
    v["carpetaPracticas"] = js::Valor(a.carpetaPracticas);
    if (!a.aula.empty()) v["aula"] = js::Valor(a.aula);
    if (!a.correo.empty()) v["correo"] = js::Valor(a.correo);
    if (!a.enlace.empty()) v["enlace"] = js::Valor(a.enlace);
    if (a.asistencia) v["asistencia"] = js::Valor(a.asistencia);
    if (!a.faltas.empty()) {
        js::Valor f = js::Valor::array();
        for (const Fecha& d : a.faltas) f.agregar(js::Valor(d.aTexto()));
        v["faltas"] = f;
    }
    if (!a.temas.empty()) {
        js::Valor l = js::Valor::array();
        for (const Tema& q : a.temas) {
            js::Valor x = js::Valor::objeto();
            x["nombre"] = js::Valor(q.nombre);
            if (q.nivel) {
                x["nivel"] = js::Valor(q.nivel);
                x["visto"] = js::Valor(q.visto.anio > 0 ? q.visto.aTexto() : std::string());
                x["repaso"] = js::Valor(q.repaso.anio > 0 ? q.repaso.aTexto() : std::string());
            }
            l.agregar(x);
        }
        v["temas"] = l;
    }
    js::Valor lista = js::Valor::array();
    for (const auto& e : a.examenes) lista.agregar(aJson(e));
    v["examenes"] = lista;
    return v;
}

static Asignatura asignaturaDesdeJson(const js::Valor& v) {
    Asignatura a;
    a.codigo = v["codigo"].comoCadena();
    a.nombre = v["nombre"].comoCadena("Sin nombre");
    a.profesor = v["profesor"].comoCadena();
    a.creditos = v["creditos"].comoEntero(6);
    a.cuatrimestre = v["cuatrimestre"].comoCadena();
    a.cuatri = v["cuatri"].comoEntero(1);
    if (a.cuatri != 1 && a.cuatri != 2) a.cuatri = 1;
    a.diasClase = normalizarDiasClase(v["diasClase"].comoCadena());
    a.horario = v["horario"].comoCadena();
    a.color = v["color"].comoCadena();
    a.carpetaTemario = v["carpetaTemario"].comoCadena();
    a.carpetaPracticas = v["carpetaPracticas"].comoCadena();
    a.aula = v["aula"].comoCadena();
    a.correo = v["correo"].comoCadena();
    a.enlace = v["enlace"].comoCadena();
    a.asistencia = v["asistencia"].comoEntero(0);
    if (a.asistencia < 0 || a.asistencia > 100) a.asistencia = 0;
    for (std::size_t i = 0; i < v["faltas"].tam(); ++i) {
        Fecha f;
        if (Fecha::desdeTexto(v["faltas"][i].comoCadena(), f)) a.faltas.push_back(f);
    }
    for (std::size_t i = 0; i < v["temas"].tam(); ++i) {
        const js::Valor& x = v["temas"][i];
        Tema q;
        q.nombre = x["nombre"].comoCadena();
        if (q.nombre.empty()) continue;
        q.nivel = x["nivel"].comoEntero(0);
        if (q.nivel < 0 || q.nivel > 9) q.nivel = 0;
        if (!Fecha::desdeTexto(x["visto"].comoCadena(), q.visto)) q.visto = Fecha();
        if (!Fecha::desdeTexto(x["repaso"].comoCadena(), q.repaso)) q.repaso = Fecha();
        a.temas.push_back(q);
    }
    const js::Valor& lista = v["examenes"];
    for (std::size_t i = 0; i < lista.tam(); ++i) {
        a.examenes.push_back(examenDesdeJson(lista[i]));
    }
    a.ordenarExamenes();
    return a;
}

// Una fecha sin poner se guarda como "" y se lee como anio 0.
static std::string fechaOpcional(const Fecha& f) { return f.anio > 0 ? f.aTexto() : std::string(); }

static Fecha leerFecha(const js::Valor& v) {
    Fecha f;
    if (!Fecha::desdeTexto(v.comoCadena(), f)) f = Fecha();
    return f;
}

static int entreLimites(int v, int minimo, int maximo) { return v < minimo ? minimo : v > maximo ? maximo : v; }

static js::Valor aJson(const Perfil& p) {
    js::Valor v = js::Valor::objeto();
    v["nombre"] = js::Valor(p.nombre);
    v["carrera"] = js::Valor(p.carrera);
    v["centro"] = js::Valor(p.centro);
    v["curso"] = js::Valor(p.curso);
    v["meta"] = js::Valor(p.meta);
    v["foto"] = js::Valor(p.foto);
    v["color"] = js::Valor(p.color);
    js::Valor dias = js::Valor::array();
    for (int m : p.minutosDia) dias.agregar(js::Valor(m));
    v["minutosDia"] = dias;
    v["horaEstudio"] = js::Valor(p.horaEstudio);
    return v;
}

static Perfil perfilDesdeJson(const js::Valor& v) {
    Perfil p;
    p.nombre = v["nombre"].comoCadena();
    p.carrera = v["carrera"].comoCadena();
    p.centro = v["centro"].comoCadena();
    p.curso = v["curso"].comoCadena();
    p.meta = v["meta"].comoCadena();
    p.foto = v["foto"].comoCadena();
    p.color = v["color"].comoCadena();
    const js::Valor& dias = v["minutosDia"];
    for (std::size_t i = 0; i < 7 && i < dias.tam(); ++i) p.minutosDia[i] = entreLimites(dias[i].comoEntero(), 0, 720);
    p.horaEstudio = entreLimites(v["horaEstudio"].comoEntero(p.horaEstudio), 0, 23 * 60);
    return p;
}

static js::Valor aJson(const Tarea& t) {
    js::Valor v = js::Valor::objeto();
    v["id"] = js::Valor(t.id);
    v["texto"] = js::Valor(t.texto);
    v["asignatura"] = js::Valor(t.asignatura);
    v["fecha"] = js::Valor(fechaOpcional(t.fecha));
    v["minutos"] = js::Valor(t.minutos);
    v["importante"] = js::Valor(t.importante);
    v["hecha"] = js::Valor(t.hecha);
    v["hechaEl"] = js::Valor(fechaOpcional(t.hechaEl));
    return v;
}

static Tarea tareaDesdeJson(const js::Valor& v) {
    Tarea t;
    t.id = v["id"].comoEntero();
    t.texto = v["texto"].comoCadena();
    t.asignatura = v["asignatura"].comoCadena();
    t.fecha = leerFecha(v["fecha"]);
    t.minutos = entreLimites(v["minutos"].comoEntero(), 0, 6000);
    t.importante = v["importante"].comoBool(false);
    t.hecha = v["hecha"].comoBool(false);
    t.hechaEl = leerFecha(v["hechaEl"]);
    return t;
}

static js::Valor aJson(const Bloque& b) {
    js::Valor v = js::Valor::objeto();
    v["id"] = js::Valor(b.id);
    v["asignatura"] = js::Valor(b.asignatura);
    v["que"] = js::Valor(b.que);
    v["dia"] = js::Valor(fechaOpcional(b.dia));
    v["inicio"] = js::Valor(b.inicio);
    v["minutos"] = js::Valor(b.minutos);
    v["hecho"] = js::Valor(b.hecho);
    v["fijo"] = js::Valor(b.fijo);
    return v;
}

static Bloque bloqueDesdeJson(const js::Valor& v) {
    Bloque b;
    b.id = v["id"].comoEntero();
    b.asignatura = v["asignatura"].comoCadena();
    b.que = v["que"].comoCadena();
    b.dia = leerFecha(v["dia"]);
    b.minutos = entreLimites(v["minutos"].comoEntero(60), 5, 720);
    b.inicio = entreLimites(v["inicio"].comoEntero(17 * 60), 0, 24 * 60 - b.minutos);
    b.hecho = v["hecho"].comoBool(false);
    b.fijo = v["fijo"].comoBool(false);
    return b;
}

static js::Valor aJson(const Sesion& s) {
    js::Valor v = js::Valor::objeto();
    v["asignatura"] = js::Valor(s.asignatura);
    v["que"] = js::Valor(s.que);
    v["cuando"] = js::Valor(fechaOpcional(s.cuando));
    v["minutos"] = js::Valor(s.minutos);
    return v;
}

static Sesion sesionDesdeJson(const js::Valor& v) {
    Sesion s;
    s.asignatura = v["asignatura"].comoCadena();
    s.que = v["que"].comoCadena();
    s.cuando = leerFecha(v["cuando"]);
    s.minutos = entreLimites(v["minutos"].comoEntero(), 0, 1440);
    return s;
}

static js::Valor aJson(const Evento& e) {
    js::Valor v = js::Valor::objeto();
    v["id"] = js::Valor(e.id);
    v["titulo"] = js::Valor(e.titulo);
    if (!e.lugar.empty()) v["lugar"] = js::Valor(e.lugar);
    if (!e.asignatura.empty()) v["asignatura"] = js::Valor(e.asignatura);
    v["dia"] = js::Valor(fechaOpcional(e.dia));
    if (e.inicio >= 0) {
        v["inicio"] = js::Valor(e.inicio);
        v["minutos"] = js::Valor(e.minutos);
    }
    if (!e.origen.empty()) v["origen"] = js::Valor(e.origen);
    return v;
}

static Evento eventoDesdeJson(const js::Valor& v) {
    Evento e;
    e.id = v["id"].comoEntero();
    e.titulo = v["titulo"].comoCadena();
    e.lugar = v["lugar"].comoCadena();
    e.asignatura = v["asignatura"].comoCadena();
    e.dia = leerFecha(v["dia"]);
    e.inicio = entreLimites(v["inicio"].comoEntero(-1), -1, 24 * 60 - 1);
    e.minutos = entreLimites(v["minutos"].comoEntero(0), 0, 24 * 60);
    e.origen = v["origen"].comoCadena();
    return e;
}

static js::Valor aJson(const Cursada& q) {
    js::Valor v = js::Valor::objeto();
    v["nombre"] = js::Valor(q.nombre);
    v["creditos"] = js::Valor(q.creditos);
    v["nota"] = js::Valor(q.nota);
    if (q.matricula) v["matricula"] = js::Valor(true);
    v["anio"] = js::Valor(q.anio);
    return v;
}

static Cursada cursadaDesdeJson(const js::Valor& v) {
    Cursada q;
    q.nombre = v["nombre"].comoCadena();
    q.creditos = entreLimites(v["creditos"].comoEntero(6), 0, 60);
    q.nota = v["nota"].comoNumero(-1);
    if (q.nota > 10 || q.nota < 0) q.nota = -1;
    q.matricula = v["matricula"].comoBool(false);
    q.anio = entreLimites(v["anio"].comoEntero(1), 1, 9);
    return q;
}

// ------------------------------------------------------------------ ficheros

bool Almacen::cargar(Curso& curso) {
    error_.clear();
    if (!rutas::existe(ruta_)) {
        curso = cursoDeEjemplo();
        return true;  // primer arranque: datos de ejemplo
    }

    std::ifstream f(ruta_, std::ios::binary);
    if (!f) {
        error_ = "No se pudo abrir " + ruta_;
        return false;
    }
    std::ostringstream ss;
    ss << f.rdbuf();

    js::Valor raiz;
    std::string errorJson;
    if (!js::Valor::parsear(ss.str(), raiz, errorJson)) {
        error_ = "JSON invalido: " + errorJson;
        return false;
    }

    Curso nuevo;
    nuevo.titulo = raiz["titulo"].comoCadena("Mi curso");
    nuevo.temaOscuro = raiz["temaOscuro"].comoBool(true);
    const js::Valor& aj = raiz["ajustes"];
    Ajustes& ajustes = nuevo.ajustes;
    ajustes.colorAcento = aj["colorAcento"].comoCadena("#5b9dff");
    ajustes.escalaInterfaz = aj["escalaInterfaz"].comoEntero(100);
    if (ajustes.escalaInterfaz < 100) ajustes.escalaInterfaz = 100;
    if (ajustes.escalaInterfaz > 150) ajustes.escalaInterfaz = 150;
    ajustes.primerDiaLunes = aj["primerDiaLunes"].comoBool(true);
    ajustes.mostrarFinDeSemana = aj["mostrarFinDeSemana"].comoBool(true);
    ajustes.diasDeAviso = aj["diasDeAviso"].comoEntero(7);
    if (ajustes.diasDeAviso < 0) ajustes.diasDeAviso = 0;
    if (ajustes.diasDeAviso > 60) ajustes.diasDeAviso = 60;
    ajustes.notaObjetivo = aj["notaObjetivo"].comoNumero(5.0);
    if (ajustes.notaObjetivo < 0) ajustes.notaObjetivo = 0;
    if (ajustes.notaObjetivo > 10) ajustes.notaObjetivo = 10;
    ajustes.ordenarPorDia = aj["ordenarPorDia"].comoBool(false);
    ajustes.confirmarBorrado = aj["confirmarBorrado"].comoBool(true);
    auto entre = [](int v, int minimo, int maximo) { return v < minimo ? minimo : v > maximo ? maximo : v; };
    ajustes.temaSistema = aj["temaSistema"].comoBool(false);
    ajustes.paleta = entre(aj["paleta"].comoEntero(0), 0, 40);
    ajustes.fuente = aj["fuente"].comoCadena("");
    ajustes.tamTexto = entre(aj["tamTexto"].comoEntero(100), 85, 135);
    ajustes.esquinas = entre(aj["esquinas"].comoEntero(100), 0, 200);
    ajustes.fondo = entre(aj["fondo"].comoEntero(2), 0, 3);
    ajustes.cristal = aj["cristal"].comoBool(true);
    ajustes.animaciones = aj["animaciones"].comoBool(true);
    ajustes.barra = entre(aj["barra"].comoEntero(0), 0, 4);
    ajustes.contraste = aj["contraste"].comoBool(false);
    ajustes.anchura = entre(aj["anchura"].comoEntero(0), 0, 2);
    ajustes.pomodoro = entre(aj["pomodoro"].comoEntero(25), 5, 90);
    ajustes.descanso = entre(aj["descanso"].comoEntero(5), 1, 30);
    ajustes.musicaAlConcentrarse = aj["musicaAlConcentrarse"].comoBool(false);
    ajustes.campana = aj["campana"].comoBool(true);
    ajustes.respiracion = aj["respiracion"].comoBool(true);
    ajustes.objetivoDiario = entre(aj["objetivoDiario"].comoEntero(60), 0, 600);
    ajustes.efectosAmbiente = aj["efectosAmbiente"].comoBool(true);
    const js::Valor& lista = raiz["asignaturas"];
    for (std::size_t i = 0; i < lista.tam(); ++i) {
        nuevo.asignaturas.push_back(asignaturaDesdeJson(lista[i]));
    }
    nuevo.perfil = perfilDesdeJson(raiz["perfil"]);
    const js::Valor& periodos = raiz["periodos"];
    for (std::size_t i = 0; i < 2 && i < periodos.tam(); ++i) {
        nuevo.periodos[i].desde = leerFecha(periodos[i]["desde"]);
        nuevo.periodos[i].hasta = leerFecha(periodos[i]["hasta"]);
    }
    const js::Valor& tareas = raiz["tareas"];
    for (std::size_t i = 0; i < tareas.tam(); ++i) {
        Tarea t = tareaDesdeJson(tareas[i]);
        if (!t.texto.empty()) nuevo.tareas.push_back(t);
    }
    const js::Valor& bloques = raiz["bloques"];
    for (std::size_t i = 0; i < bloques.tam(); ++i) {
        Bloque b = bloqueDesdeJson(bloques[i]);
        if (b.dia.anio > 0) nuevo.bloques.push_back(b);
    }
    const js::Valor& sesiones = raiz["sesiones"];
    for (std::size_t i = 0; i < sesiones.tam(); ++i) {
        Sesion s = sesionDesdeJson(sesiones[i]);
        if (s.cuando.anio > 0 && s.minutos > 0) nuevo.sesiones.push_back(s);
    }
    for (std::size_t i = 0; i < raiz["eventos"].tam(); ++i) {
        Evento e = eventoDesdeJson(static_cast<const js::Valor&>(raiz)["eventos"][i]);
        if (e.dia.anio > 0 && !e.titulo.empty()) nuevo.eventos.push_back(e);
    }
    for (std::size_t i = 0; i < raiz["cursadas"].tam(); ++i) {
        Cursada q = cursadaDesdeJson(static_cast<const js::Valor&>(raiz)["cursadas"][i]);
        if (!q.nombre.empty()) nuevo.cursadas.push_back(q);
    }
    nuevo.creditosCarrera = entreLimites(raiz["creditosCarrera"].comoEntero(240), 30, 600);
    curso = std::move(nuevo);
    return true;
}

static void ponerDatos(js::Valor& raiz, const Curso& curso) {
    js::Valor lista = js::Valor::array();
    for (const auto& a : curso.asignaturas) lista.agregar(aJson(a));
    raiz["asignaturas"] = lista;

    raiz["perfil"] = aJson(curso.perfil);
    js::Valor periodos = js::Valor::array();
    for (const Periodo& p : curso.periodos) {
        js::Valor v = js::Valor::objeto();
        v["desde"] = js::Valor(fechaOpcional(p.desde));
        v["hasta"] = js::Valor(fechaOpcional(p.hasta));
        periodos.agregar(v);
    }
    raiz["periodos"] = periodos;
    js::Valor tareas = js::Valor::array();
    for (const auto& t : curso.tareas) tareas.agregar(aJson(t));
    raiz["tareas"] = tareas;
    js::Valor bloques = js::Valor::array();
    for (const auto& b : curso.bloques) bloques.agregar(aJson(b));
    raiz["bloques"] = bloques;
    js::Valor sesiones = js::Valor::array();
    for (const auto& s : curso.sesiones) sesiones.agregar(aJson(s));
    raiz["sesiones"] = sesiones;
    js::Valor eventos = js::Valor::array();
    for (const Evento& e : curso.eventos) eventos.agregar(aJson(e));
    raiz["eventos"] = eventos;
    js::Valor cursadas = js::Valor::array();
    for (const Cursada& q : curso.cursadas) cursadas.agregar(aJson(q));
    raiz["cursadas"] = cursadas;
    raiz["creditosCarrera"] = js::Valor(curso.creditosCarrera);
}

std::string Almacen::datos(const Curso& curso) {
    js::Valor raiz = js::Valor::objeto();
    ponerDatos(raiz, curso);
    return raiz.volcar(0);
}

bool Almacen::guardar(const Curso& curso) {
    error_.clear();
    js::Valor raiz = js::Valor::objeto();
    raiz["titulo"] = js::Valor(curso.titulo);
    raiz["temaOscuro"] = js::Valor(curso.temaOscuro);
    raiz["guardadoEl"] = js::Valor(Fecha::hoy().aTexto());

    js::Valor ajustes = js::Valor::objeto();
    ajustes["colorAcento"] = js::Valor(curso.ajustes.colorAcento);
    ajustes["escalaInterfaz"] = js::Valor(curso.ajustes.escalaInterfaz);
    ajustes["primerDiaLunes"] = js::Valor(curso.ajustes.primerDiaLunes);
    ajustes["mostrarFinDeSemana"] = js::Valor(curso.ajustes.mostrarFinDeSemana);
    ajustes["diasDeAviso"] = js::Valor(curso.ajustes.diasDeAviso);
    ajustes["notaObjetivo"] = js::Valor(curso.ajustes.notaObjetivo);
    ajustes["ordenarPorDia"] = js::Valor(curso.ajustes.ordenarPorDia);
    ajustes["confirmarBorrado"] = js::Valor(curso.ajustes.confirmarBorrado);
    const Ajustes& a = curso.ajustes;
    ajustes["temaSistema"] = js::Valor(a.temaSistema);
    ajustes["paleta"] = js::Valor(a.paleta);
    ajustes["fuente"] = js::Valor(a.fuente);
    ajustes["tamTexto"] = js::Valor(a.tamTexto);
    ajustes["esquinas"] = js::Valor(a.esquinas);
    ajustes["fondo"] = js::Valor(a.fondo);
    ajustes["cristal"] = js::Valor(a.cristal);
    ajustes["animaciones"] = js::Valor(a.animaciones);
    ajustes["barra"] = js::Valor(a.barra);
    ajustes["contraste"] = js::Valor(a.contraste);
    ajustes["anchura"] = js::Valor(a.anchura);
    ajustes["pomodoro"] = js::Valor(a.pomodoro);
    ajustes["descanso"] = js::Valor(a.descanso);
    ajustes["musicaAlConcentrarse"] = js::Valor(a.musicaAlConcentrarse);
    ajustes["campana"] = js::Valor(a.campana);
    ajustes["respiracion"] = js::Valor(a.respiracion);
    ajustes["objetivoDiario"] = js::Valor(a.objetivoDiario);
    ajustes["efectosAmbiente"] = js::Valor(a.efectosAmbiente);
    raiz["ajustes"] = ajustes;
    ponerDatos(raiz, curso);

    const std::string carpeta = rutas::padre(ruta_);
    if (!carpeta.empty() && !rutas::crearDirectorios(carpeta)) {
        error_ = "No se pudo crear la carpeta " + carpeta;
        return false;
    }

    const std::string temporal = ruta_ + ".tmp";
    {
        std::ofstream f(temporal.c_str(), std::ios::binary | std::ios::trunc);
        if (!f) {
            error_ = "No se pudo escribir en " + temporal;
            return false;
        }
        f << raiz.volcar(2) << "\n";
        if (!f.good()) {
            error_ = "Error escribiendo los datos";
            return false;
        }
    }

    if (!rutas::renombrarSobrescribiendo(temporal, ruta_)) {
        error_ = "No se pudo reemplazar el fichero " + ruta_;
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Curso inicial: Grado en Ingenieria Informatica (G781), 3 curso, grupo 3A.
// Los dias salen del horario oficial 2026/2027 (solo interesa el dia, no la hora).
// ---------------------------------------------------------------------------
static Asignatura mkAsignatura(const char* codigo, const char* nombre, int cuatri,
                               const char* dias, const char* color) {
    Asignatura a;
    a.codigo = codigo;
    a.nombre = nombre;
    a.profesor = "";
    a.creditos = 6;
    a.cuatrimestre = "3.º curso · grupo 3A";
    a.cuatri = cuatri;
    a.diasClase = normalizarDiasClase(dias);
    a.color = color;
    return a;
}

Curso Almacen::cursoDeEjemplo() {
    Curso c;
    c.titulo = "Grado en Ingeniería Informática (G781) · 3.º curso, grupo 3A";

    c.asignaturas.push_back(
        mkAsignatura("SOA", "Sistemas Operativos Avanzados", 1, "L", "#5b9dff"));
    c.asignaturas.push_back(
        mkAsignatura("ISA", "Ingeniería del Software Avanzada", 1, "M", "#3ecf8e"));
    c.asignaturas.push_back(
        mkAsignatura("PL", "Procesadores del Lenguaje", 1, "X", "#f2c14e"));
    c.asignaturas.push_back(
        mkAsignatura("IA", "Inteligencia Artificial", 1, "J", "#ff6b6b"));
    c.asignaturas.push_back(
        mkAsignatura("CU", "Computación Ubicua", 1, "V", "#b57bff"));

    c.asignaturas.push_back(
        mkAsignatura("GP", "Gestión de Proyectos", 2, "L", "#4dd0e1"));
    c.asignaturas.push_back(
        mkAsignatura("SE", "Sistemas Empresariales", 2, "M", "#ff9f68"));
    c.asignaturas.push_back(
        mkAsignatura("CRA", "Conocimiento y Razonamiento Automatizado", 2, "X", "#9ccc65"));
    c.asignaturas.push_back(
        mkAsignatura("PLA", "Planificación Automática", 2, "J", "#f06292"));
    c.asignaturas.push_back(
        mkAsignatura("PAV", "Programación Avanzada", 2, "J", "#80cbc4"));
    c.asignaturas.push_back(
        mkAsignatura("PAP", "Paradigmas Avanzados de Programación", 2, "V", "#7c8cff"));

    for (std::size_t i = 0; i < c.asignaturas.size(); ++i) c.asignaturas[i].ordenarExamenes();
    return c;
}
