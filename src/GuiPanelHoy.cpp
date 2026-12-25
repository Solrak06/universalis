// GuiPanelHoy.cpp - Hoy (la carta del cuatrimestre, que estudiar, repasos, tu dia) y Tareas.
#include "PanelUi.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "Expediente.hpp"
#include "Musica.hpp"

namespace panel {

namespace {

Tarea* tareaPorId(int id) {
    for (Tarea& t : app::curso().tareas)
        if (t.id == id) return &t;
    return NULL;
}

Bloque* bloquePorId(int id) {
    for (Bloque& b : app::curso().bloques)
        if (b.id == id) return &b;
    return NULL;
}

// El tema por el que seguir: el que toca repasar o, si no hay ninguno, el primero sin empezar.
std::string temaQueToca(std::size_t asignatura) {
    const Curso& c = app::curso();
    const Asignatura& a = c.asignaturas[asignatura];
    for (const temario::Repaso& r : temario::paraHoy(c, plan::soloDia(Fecha::hoy())))
        if (r.asignatura == asignatura) return a.temas[r.tema].nombre;
    const temario::Marcha m = temario::marcha(a, plan::soloDia(Fecha::hoy()));
    return m.primero >= 0 ? a.temas[(std::size_t)m.primero].nombre : "";
}

std::wstring porQue(const plan::Siguiente& s) {
    const Curso& c = app::curso();
    const Asignatura& a = c.asignaturas[s.asignatura];
    if (s.motivo.examen < 0) return L"No tiene pruebas a la vista: un buen momento para llevarla al día.";
    const Examen& e = a.examenes[(std::size_t)s.motivo.examen];
    std::wstring t = (s.motivo.dias == 0 ? L"Es hoy" : s.motivo.dias == 1 ? L"Es mañana" : L"Faltan " + std::to_wstring(s.motivo.dias) + L" días") + std::wstring(L" (") + diaCorto(e.fecha) + L") y vale el " +
                     num(e.ponderacion, 0) + L" % de la nota. ";
    const double n = a.notaNecesaria(c.ajustes.notaObjetivo);
    const std::wstring obj = metaCorta(c.ajustes.notaObjetivo);
    const int faltan = sinPoner(a);
    if (faltan) t += faltanNotas(faltan) + L" por poner: hasta entonces no se sabe cuánto necesitas.";
    else if (n > 10) t += L"El " + obj + L" ya no sale solo con lo que queda: cada punto cuenta.";
    else if (n > 0) t += L"Necesitas un " + necesita(n) + L" en lo que queda para llegar al " + obj + L".";
    else t += L"Ya tienes el " + obj + L": lo que saques, sube la nota.";
    return t;
}

// Una fila de «Tu dia»: la hora, que es y, en los ratos de estudio, la casilla.
struct Linea {
    int orden;
    std::wstring hora, t, sub;
    COLORREF c;
    int casilla;       // id del bloque (0 = no lleva)
    bool hecho;
    int accion, dato;
};

std::vector<Linea> loDeHoy() {
    const Curso& c = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    std::vector<Linea> l;
    for (std::size_t i = 0; i < c.asignaturas.size(); ++i)
        for (std::size_t j = 0; j < c.asignaturas[i].examenes.size(); ++j) {
            const Examen& e = c.asignaturas[i].examenes[j];
            if (plan::mismoDia(e.fecha, hoy))
                l.push_back({0, L"Prueba", gui::aW(e.nombre) + L" de " + gui::aW(c.asignaturas[i].codigo), L"Vale el " + num(e.ponderacion, 0) + L" %", colorDe(i), 0, false, P_ASIG_VER, (int)i * 100});
        }
    for (const plan::Clase& k : plan::clasesDelDia(c, hoy)) {
        const Asignatura& a = c.asignaturas[k.asignatura];
        std::wstring sub = k.inicio < 0 ? L"Clase" : L"Clase hasta las " + gui::aW(plan::hora(k.fin));
        if (!a.aula.empty()) sub += L", " + gui::aW(a.aula);
        l.push_back({k.inicio < 0 ? 1 : k.inicio, k.inicio < 0 ? L"" : gui::aW(plan::hora(k.inicio)), gui::aW(a.nombre), sub, colorDe(k.asignatura), 0, false, P_ASIG_VER, (int)k.asignatura * 100});
    }
    for (const Evento& e : c.eventos)
        if (plan::mismoDia(e.dia, hoy)) {
            std::wstring sub = e.inicio < 0 ? L"Todo el día" : e.minutos ? L"Hasta las " + gui::aW(plan::hora(e.inicio + e.minutos)) : L"";
            if (!e.lugar.empty()) sub += (sub.empty() ? L"" : L", ") + gui::aW(e.lugar);
            l.push_back({e.inicio < 0 ? 2 : e.inicio, e.inicio < 0 ? L"" : gui::aW(plan::hora(e.inicio)), gui::aW(e.titulo), sub, colorDeCodigo(e.asignatura), 0, false, P_EVENTO, e.id});
        }
    for (const Bloque& b : c.bloques)
        if (plan::mismoDia(b.dia, hoy))
            l.push_back({b.inicio, gui::aW(plan::hora(b.inicio)), gui::aW(b.asignatura.empty() ? b.que : b.asignatura + ", " + b.que), horas(b.minutos) + (b.hecho ? L", hecho" : L" de estudio"),
                         colorDeCodigo(b.asignatura), b.id, b.hecho, P_BLOQUE_MENU, b.id});
    std::stable_sort(l.begin(), l.end(), [](const Linea& a, const Linea& b) { return a.orden < b.orden; });
    return l;
}

int pintarDia(Panel* p, HDC dc, int x, int y, int w) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const std::vector<Linea> l = loDeHoy();
    y = cabeza(s, dc, x, y, w, L"Tu día", L"La semana", A_SECCION, S_SEMANA);
    const int ahora = plan::ahoraEnMinutos(Fecha::hoy()), wh = E(s, 58), alto = E(s, ALTO_FILA), hn = altoDeLetra(dc, s->f.negrita), hp = altoDeLetra(dc, s->f.peque);
    for (const Linea& q : l) {
        const int dw = q.casilla ? E(s, 40) : 0, ty = y + (alto - hn - hp) / 2;
        const bool pasado = q.orden > 2 && q.orden + 15 < ahora && !q.casilla;
        realce(s, dc, rect(x - E(s, 10), y + 1, w + E(s, 20) - dw, alto - 1), q.accion, q.dato);
        texto(dc, s->f.peque, tm.textoSuave, q.hora, rect(x, ty, wh, hn), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        redondeado(dc, rect(x + wh, y + E(s, 12), E(s, 3), alto - E(s, 24)), E(s, 1), q.hecho || pasado ? mezcla(tm.fondo, q.c, 0.4) : q.c);
        const int xt = x + wh + E(s, 15), wt = w - wh - E(s, 15) - dw;
        texto(dc, s->f.negrita, q.hecho || pasado ? tm.textoSuave : tm.texto, q.t, rect(xt, ty, wt, hn), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        texto(dc, s->f.peque, tm.textoSuave, q.sub, rect(xt, ty + hn, wt, hp), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        accesible::describir(accesible::BOTON, (q.hora.empty() ? L"" : q.hora + L", ") + q.t + L", " + q.sub);
        zona(s, rect(x - E(s, 10), y, w + E(s, 20) - dw, alto), q.accion, q.dato);
        if (q.casilla) {
            const RECT cz = rect(x + w - E(s, 20), y + (alto - E(s, 20)) / 2, E(s, 20), E(s, 20));
            casilla(s, dc, cz, q.hecho);
            const RECT z = rect(x + w - dw, y, dw + E(s, 10), alto);
            accesible::describir(accesible::CASILLA, L"Hecho: " + q.t + L", a las " + q.hora, q.hecho);
            zona(s, z, P_BLOQUE_HECHO, q.casilla);
            anadirPista(s, z, q.hecho ? L"Marcar como pendiente" : L"Marcar como hecho");
        }
        y += alto;
        raya(s, dc, x, y, w);
    }
    // Sin nada de estudio para hoy: planificarlo es lo que toca
    if (std::none_of(l.begin(), l.end(), [](const Linea& q) { return q.casilla != 0; })) {
        const std::wstring fiesta = gui::aW(plan::diaSinClase(Fecha::hoy()));
        const std::wstring t = l.empty() ? (fiesta.empty() ? L"Nada en el plan para hoy." : fiesta + L": hoy no hay clase.") : L"Aún no has puesto cuándo estudiar.", b = L"Repartir la semana";
        const int wb = anchoBoton(p, dc, b);
        const bool cabe = anchoTexto(dc, s->f.texto, t) + wb + E(s, 16) <= w;
        texto(dc, s->f.texto, tm.textoSuave, t, rect(x, y + E(s, 14), w, E(s, 38)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        boton(s, dc, rect(cabe ? x + w - wb : x, y + E(s, cabe ? 14 : 52), wb, E(s, 38)), b, P_REPARTIR, 1);
        y += E(s, cabe ? 62 : 100);
    }
    return y;
}

// Minutos de cada dia de esta semana, con la linea del objetivo.
void barrasSemana(Panel* p, HDC dc, RECT r, const plan::Actividad& act) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy()), lunes = plan::lunesDe(hoy);
    const int objetivo = c.ajustes.objetivoDiario;
    int tope = std::max(60, objetivo * 5 / 4), mins[7];
    for (int i = 0; i < 7; ++i) {
        mins[i] = plan::suma(act, plan::sumarDias(lunes, i), plan::sumarDias(lunes, i)).minutos;
        tope = std::max(tope, mins[i]);
    }
    const int pie = altoDeLetra(dc, s->f.mini) + E(s, 6), alto = r.bottom - r.top - pie, paso = (r.right - r.left) / 7, ancho = std::min(E(s, 30), paso * 6 / 10);
    if (objetivo > 0) {
        const int y = r.top + alto - alto * objetivo / tope;
        for (int x = r.left; x < r.right; x += E(s, 8)) linea(dc, (float)x, (float)y, (float)std::min((int)r.right, x + E(s, 4)), (float)y, mezcla(tm.fondo, tm.textoSuave, 0.7), 1.0f);
    }
    for (int i = 0; i < 7; ++i) {
        const Fecha d = plan::sumarDias(lunes, i);
        const bool es = plan::mismoDia(d, hoy);
        const int cx = r.left + paso * i + paso / 2, h = std::max(E(s, 2), (int)(alto * mins[i] * crecer(p) / tope));
        rellenar(dc, rect(cx - ancho / 2, r.top + alto - h, ancho, h), mins[i] ? es ? tm.acento : mezcla(tm.fondo, tm.acento, 0.55) : mezcla(tm.fondo, tm.texto, 0.18));
        const wchar_t letra[2] = {(wchar_t)towupper(L"lmxjvsd"[i]), 0};
        accesible::Callado callado;  // el dia entero lo dice la pista
        texto(dc, s->f.mini, es ? tm.texto : tm.textoSuave, letra, rect(cx - paso / 2, r.top + alto + E(s, 5), paso, pie - E(s, 5)), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        anadirPista(s, rect(cx - paso / 2, r.top, paso, r.bottom - r.top), mayuscula(diaCorto(d)) + L": " + (mins[i] ? horas(mins[i]) : L"sin tiempo de estudio"));
    }
}

int pintarSemanaCorta(Panel* p, HDC dc, int x, int y, int w) {
    Estado* s = &p->ui;
    const Curso& c = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy()), lunes = plan::lunesDe(hoy);
    const plan::Actividad act = plan::actividad(c, p->resumen);
    const plan::Dia sem = plan::suma(act, lunes, hoy), deHoy = plan::suma(act, hoy, hoy);
    const int objetivo = c.ajustes.objetivoDiario, racha = plan::racha(act, hoy);
    y = cabeza(s, dc, x, y, w, L"Tiempo de estudio", L"Estadísticas", A_SECCION, S_ESTADISTICAS) + E(s, 16);
    barrasSemana(p, dc, rect(x, y, w, E(s, 96)), act);
    y += E(s, 96) + E(s, 14);
    const int col = w / 3;
    cifraSuelta(p, dc, x, y, col - E(s, 10), horas(deHoy.minutos), L"Hoy", objetivo ? L"de " + horas(objetivo) : L"");
    cifraSuelta(p, dc, x + col, y, col - E(s, 10), horas(sem.minutos), L"Semana", L"");
    return y + cifraSuelta(p, dc, x + 2 * col, y, col - E(s, 10), plural(racha, L"día", L"días"), L"Racha", L"La mejor: " + std::to_wstring(plan::mejorRacha(act)));
}

int pintarQueEstudiar(Panel* p, HDC dc, int x, int y, int w) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    if (p->sesion.activa) {
        y = cabeza(s, dc, x, y, w, p->sesion.pausada ? L"En pausa" : L"Estudiando ahora", L"Ver el reloj", A_SECCION, S_SESION) + E(s, 16);
        const int he = altoDeLetra(dc, s->f.enorme);
        texto(dc, s->f.enorme, tm.texto, reloj(p), rect(x, y, w, he), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        y += he + E(s, 4);
        texto(dc, s->f.texto, tm.textoSuave, gui::aW(p->sesion.asignatura.empty() ? p->sesion.que : p->sesion.asignatura + ", " + p->sesion.que), rect(x, y, w, E(s, 24)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        y += E(s, 36);
        barra(dc, rect(x, y, w, E(s, 6)), p->sesion.hecho() / (p->sesion.minutos * 60000.0), colorDeCodigo(p->sesion.asignatura));
        y += E(s, 22);
        const int w1 = anchoBoton(p, dc, p->sesion.pausada ? L"Seguir" : L"Pausar", true) + E(s, 10);
        botonIcono(s, dc, rect(x, y, w1, E(s, 42)), p->sesion.pausada ? "play" : "pause", p->sesion.pausada ? L"Seguir" : L"Pausar", P_PAUSA, 0, PRIMARIO);
        boton(s, dc, rect(x + w1 + E(s, 8), y, anchoBoton(p, dc, L"Terminar ya"), E(s, 42)), L"Terminar ya", P_TERMINAR);
        return y + E(s, 42);
    }
    const Actual q = propuesta(p);
    if (!q.s.hay) {
        y = cabeza(s, dc, x, y, w, L"Qué estudiar ahora");
        return vacio(s, dc, x, y - E(s, 6), w, L"Nada urgente", L"Añade las pruebas de tus asignaturas para saber qué conviene estudiar.");
    }
    const Asignatura& as = c.asignaturas[q.s.asignatura];
    const Fecha ahora = Fecha::hoy();
    const bool pasada = q.s.bloque && q.s.inicio + 15 < plan::ahoraEnMinutos(ahora);
    y = cabeza(s, dc, x, y, w, L"Qué estudiar ahora", L"Elegir otra", P_ELEGIR_ESTUDIO) + E(s, 16);
    const int ht = altoDeLetra(dc, s->f.titulo);
    texto(dc, anchoTexto(dc, s->f.titulo, gui::aW(as.nombre)) > w ? s->f.subtitulo : s->f.titulo, tm.texto, gui::aW(as.nombre), rect(x, y, w, ht), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    y += ht + E(s, 2);
    const std::string tema = temaQueToca(q.s.asignatura);
    std::wstring que = gui::aW(q.s.que);
    if (!tema.empty()) que += L". Sigue por «" + gui::aW(tema) + L"»";
    if (q.s.bloque) que += (pasada ? L", era a las " : L", a las ") + gui::aW(plan::hora(q.s.inicio));
    y += parrafo(s, dc, s->f.texto, tm.texto, que, x, y, w, 2) + E(s, 6);
    y += parrafo(s, dc, s->f.texto, tm.textoSuave, porQue(q.s), x, y, std::min(w, E(s, 560)), 3) + E(s, 18);
    if (!as.examenes.empty()) {
        barraNota(p, dc, rect(x, y, w, E(s, 10)), q.s.asignatura);
        leyendaNota(p, dc, x, y + E(s, 18), q.s.asignatura);
        y += E(s, 54);
    }
    const std::wstring te = L"Empezar " + horas(q.minutos);
    const int bw = anchoBoton(p, dc, te, true) + E(s, 12);
    botonIcono(s, dc, rect(x, y, bw, E(s, 42)), "play", te, P_EMPEZAR, 0, PRIMARIO);
    int bx = x + bw + E(s, 10);
    for (int m : {25, 45, 60, 90}) {
        const std::wstring t = std::to_wstring(m) + L" min";
        if (bx + anchoChip(s, dc, t) > x + w) break;
        bx += chip(s, dc, bx, y + E(s, 4), t, q.minutos == m, P_MINUTOS, m) + E(s, 6);
    }
    return y + E(s, 42);
}

// Los temas que toca repasar hoy, con lo que ha costado cada uno: de eso depende cuando vuelven.
int pintarRepasos(Panel* p, HDC dc, int x, int y, int w) {
    Estado* s = &p->ui;
    const Curso& c = app::curso();
    const std::vector<temario::Repaso> v = temario::paraHoy(c, plan::soloDia(Fecha::hoy()));
    if (v.empty()) return y;
    y = cabeza(s, dc, x, y + E(s, 34), w, v.size() == 1 ? L"Toca repasar 1 tema" : L"Toca repasar " + std::to_wstring(v.size()) + L" temas");
    const int ver = (int)std::min<std::size_t>(4, v.size()), w1 = anchoBoton(p, dc, L"Me lo sé"), w2 = anchoBoton(p, dc, L"Me cuesta");
    for (int i = 0; i < ver; ++i) {
        const temario::Repaso& q = v[(std::size_t)i];
        const Asignatura& a = c.asignaturas[q.asignatura];
        const int dato = (int)q.asignatura * 1000 + (int)q.tema;
        Fila f;
        f.t = gui::aW(a.temas[q.tema].nombre);
        f.sub = gui::aW(a.nombre) + (q.dias > 0 ? L", " + cuentaAtras(-q.dias) : L"");
        f.c = colorDe(q.asignatura);
        f.accion = P_ASIG_VER;
        f.dato_ = (int)q.asignatura * 100 + 99;  // 99 = al temario
        fila(p, dc, x, y, w, f, w1 + w2 + E(s, 20));
        const int by = y + (E(s, ALTO_FILA) - E(s, 34)) / 2;
        boton(s, dc, rect(x + w - w1 - w2 - E(s, 8), by, w1, E(s, 34)), L"Me lo sé", P_TEMA_BIEN, dato);
        boton(s, dc, rect(x + w - w2, by, w2, E(s, 34)), L"Me cuesta", P_TEMA_MAL, dato, FANTASMA);
        y += E(s, ALTO_FILA);
    }
    if ((int)v.size() > ver) {
        enlace(s, dc, x + w, y + E(s, 8), L"y " + std::to_wstring((int)v.size() - ver) + L" más", A_SECCION, S_ASIGNATURAS);
        y += E(s, 40);
    }
    return y;
}

int pintarPruebas(Panel* p, HDC dc, int x, int y, int w) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    const std::vector<plan::Prueba> v = plan::pruebasPorDelante(c, hoy);
    const std::vector<plan::Prueba> sinNota = plan::notasPorPoner(c, hoy);
    y = cabeza(s, dc, x, y, w, L"Próximas pruebas", L"Añadir", P_PRUEBA_NUEVA, -1);
    const int alto = E(s, ALTO_FILA), hn = altoDeLetra(dc, s->f.negrita), hp = altoDeLetra(dc, s->f.peque), wd = E(s, 58);
    if (v.empty()) {
        texto(dc, s->f.texto, tm.textoSuave, L"No queda ninguna prueba con fecha.", rect(x, y, w, alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        y += alto;
    }
    for (std::size_t i = 0; i < v.size() && i < 5; ++i) {
        const plan::Prueba& q = v[i];
        const Asignatura& as = c.asignaturas[q.asignatura];
        const Examen& e = as.examenes[q.examen];
        const int dato = (int)q.asignatura * 100 + (int)i, ty = y + (alto - hn - hp) / 2;
        realce(s, dc, rect(x - E(s, 10), y + 1, w + E(s, 20), alto - 1), P_ASIG_VER, dato);
        // Los dias que faltan mandan: es lo primero que se busca
        texto(dc, s->f.subtitulo, q.dias <= c.ajustes.diasDeAviso ? colorDias(q.dias) : tm.texto, std::to_wstring(q.dias), rect(x, ty - E(s, 2), wd - E(s, 12), hn + E(s, 2)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s->f.mini, tm.textoSuave, q.dias == 1 ? L"día" : L"días", rect(x, ty + hn, wd, hp), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        redondeado(dc, rect(x + wd, y + E(s, 12), E(s, 3), alto - E(s, 24)), E(s, 1), colorDe(q.asignatura));
        double nec = as.notaNecesaria(c.ajustes.notaObjetivo);
        const int faltan = sinPoner(as);  // sin esas notas, lo que «necesitas» seria mentira
        if (faltan) nec = 0;
        const std::wstring der = faltan ? faltanNotas(faltan) : nec > 10 ? L"No llega al " + metaCorta(c.ajustes.notaObjetivo) : nec > 0 ? L"Necesitas " + necesita(nec) : L"Objetivo cumplido";
        const int xt = x + wd + E(s, 15), dw = anchoTexto(dc, s->f.peque, der);
        texto(dc, s->f.peque, nec > 10 ? tm.mal : nec > 7 ? tm.medio : tm.textoSuave, der, rect(x + w - dw, y, dw + 2, alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        const int wt = x + w - dw - E(s, 12) - xt;
        texto(dc, s->f.negrita, tm.texto, gui::aW(e.nombre) + L" de " + gui::aW(as.codigo), rect(xt, ty, wt, hn), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        texto(dc, s->f.peque, tm.textoSuave, mayuscula(diaCorto(e.fecha)) + L", vale el " + num(e.ponderacion, 0) + L" %", rect(xt, ty + hn, wt, hp), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        accesible::describir(accesible::BOTON, gui::aW(e.nombre) + L" de " + gui::aW(as.nombre) + L", " + cuentaAtras(q.dias) + L", vale el " + num(e.ponderacion, 0) + L" %. " + der);
        zona(s, rect(x - E(s, 10), y, w + E(s, 20), alto), P_ASIG_VER, dato);
        y += alto;
        raya(s, dc, x, y, w);
    }
    if (!sinNota.empty()) {
        const std::wstring b = L"Poner notas";
        const int wb = anchoBoton(p, dc, b);
        texto(dc, s->f.texto, tm.texto, sinNota.size() == 1 ? L"Falta 1 nota por poner" : L"Faltan " + std::to_wstring(sinNota.size()) + L" notas por poner", rect(x, y + E(s, 12), w - wb - E(s, 12), E(s, 38)),
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        boton(s, dc, rect(x + w - wb, y + E(s, 12), wb, E(s, 38)), b, P_NOTAS_TODAS, 0);
        y += E(s, 58);
    }
    return y;
}

int pintarTareasCortas(Panel* p, HDC dc, int x, int y, int w) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const std::vector<std::size_t> orden = plan::ordenTareas(c);
    int pend = 0;
    for (const Tarea& t : c.tareas) pend += !t.hecha;
    const int ver = std::min(6, pend), alto = E(s, 42);
    y = cabeza(s, dc, x, y + E(s, 34), w, L"Tareas", c.tareas.empty() ? L"" : pend > ver ? L"Ver las " + std::to_wstring(pend) : L"Ver todas", A_SECCION, S_TAREAS) + E(s, 12);
    y += campoTarea(p, dc, x, y, w) + E(s, 6);
    if (!ver) {
        texto(dc, s->f.texto, tm.textoSuave, c.tareas.empty() ? L"Escribe la primera, con su fecha: «" + tareaDeEjemplo() + L"»." : L"Nada pendiente.", rect(x, y, w, alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        return y + alto;
    }
    for (int i = 0; i < ver; ++i) {
        filaTarea(p, dc, rect(x - E(s, 8), y, w + E(s, 16), alto), c.tareas[orden[(std::size_t)i]]);
        y += alto;
        raya(s, dc, x, y, w);
    }
    return y;
}

// Con el programa vacio: que hacer, en orden, y que esta ya hecho.
int pintarPrimerosPasos(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const bool hayPruebas = std::any_of(c.asignaturas.begin(), c.asignaturas.end(), [](const Asignatura& q) { return !q.examenes.empty(); });
    const struct { bool hecho, puede; const wchar_t *t, *sub, *boton; int accion, dato; } pasos[] = {
        {c.perfil.creado(), true, L"Crea tu perfil", L"Tu nombre y tu carrera. Se guarda solo en este equipo.", L"Crear perfil", P_PERFIL_EDITAR, 0},
        {!c.asignaturas.empty(), true, L"Añade tus asignaturas", L"Con su nombre y los días que tienes clase.", L"Nueva asignatura", P_ASIG_NUEVA, 0},
        {hayPruebas, !c.asignaturas.empty(), L"Apunta sus pruebas", L"Exámenes, prácticas y entregas, con fecha y peso. Así se sabe qué nota necesitas.", L"Añadir prueba", P_PRUEBA_NUEVA, -1},
        {!c.bloques.empty(), hayPruebas, L"Reparte la semana", L"Universalis te propone cuándo estudiar cada cosa.", L"Repartir", P_REPARTIR, 1}};
    const int n = (int)(sizeof(pasos) / sizeof(pasos[0])), alto = E(s, 72), w = std::min(a.w, E(s, 760));
    int y = cabeza(s, dc, a.x, a.y, w, L"Primeros pasos", L"Ver la guía", P_GUIA);
    bool toca = true;  // el primero sin hacer es el que destaca
    for (int i = 0; i < n; ++i) {
        const auto& q = pasos[i];
        const bool este = !q.hecho && toca && q.puede;
        if (este) toca = false;
        const int cy = y + alto / 2, bw = q.hecho || !q.puede ? E(s, 70) : anchoBoton(p, dc, q.boton) + E(s, 8), tx = a.x + E(s, 38), tw = w - E(s, 38) - bw - E(s, 16);
        if (q.hecho) icono(s, dc, "check", a.x + E(s, 10), cy, E(s, 18), tm.ok, 2.4);
        else texto(dc, s->f.titulo, este ? tm.acento : tm.textoSuave, std::to_wstring(i + 1), rect(a.x, y, E(s, 30), alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s->f.negrita, q.hecho ? tm.textoSuave : tm.texto, q.t, rect(tx, cy - E(s, 22), tw, E(s, 22)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        texto(dc, s->f.peque, tm.textoSuave, q.sub, rect(tx, cy, tw, E(s, 34)), DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS | DT_EDITCONTROL);
        if (q.hecho) texto(dc, s->f.texto, tm.textoSuave, L"Hecho", rect(a.x + w - bw, y, bw, alto), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        else if (q.puede) boton(s, dc, rect(a.x + w - bw, cy - E(s, 19), bw, E(s, 38)), q.boton, q.accion, q.dato, este ? PRIMARIO : SECUNDARIO);
        y += alto;
        raya(s, dc, a.x, y, w);
    }
    return y;
}

}  // namespace

// Lo que se propone estudiar ahora, con lo que se haya elegido a mano.
Actual propuesta(Panel* p) {
    const Curso& c = app::curso();
    Actual a;
    a.s = plan::siguienteEstudio(c, Fecha::hoy());
    if (p->estudioElegido >= 0 && (std::size_t)p->estudioElegido < c.asignaturas.size() && (!a.s.hay || a.s.asignatura != (std::size_t)p->estudioElegido)) {
        a.s = plan::Siguiente();
        a.s.hay = true;
        a.s.asignatura = (std::size_t)p->estudioElegido;
        a.s.que = "Repaso";
        a.s.minutos = 60;
        a.s.motivo.asignatura = a.s.asignatura;
        for (const plan::Prioridad& q : plan::prioridades(c, plan::soloDia(Fecha::hoy())))
            if (q.asignatura == a.s.asignatura) {
                a.s.motivo = q;
                if (q.examen >= 0) a.s.que = c.asignaturas[q.asignatura].examenes[(std::size_t)q.examen].nombre;
                break;
            }
    }
    a.minutos = p->minutosElegidos ? p->minutosElegidos : a.s.minutos;
    return a;
}

int pintarHoy(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const Curso& c = app::curso();
    const Fecha ahora = Fecha::hoy(), hoy = plan::soloDia(ahora);

    std::wstring saludo = ahora.hora < 6 ? L"Buenas noches" : ahora.hora < 13 ? L"Buenos días" : ahora.hora < 21 ? L"Buenas tardes" : L"Buenas noches";
    if (c.perfil.creado()) {
        const std::wstring n = gui::aW(c.perfil.nombre);
        saludo += L", " + n.substr(0, n.find(L' '));
    }
    int queda = 0, hecho = 0;
    for (const Bloque& b : c.bloques)
        if (plan::mismoDia(b.dia, hoy)) (b.hecho ? hecho : queda) += b.minutos;
    std::wstring sub = saludo + L". ";
    const std::vector<plan::Prueba> pruebas = plan::pruebasPorDelante(c, hoy);
    if (queda) sub += L"Te quedan " + horas(queda) + L" de estudio en el plan.";
    else if (hecho) sub += L"Has hecho todo lo de hoy.";
    else if (!pruebas.empty()) {
        const Asignatura& q = c.asignaturas[pruebas[0].asignatura];
        sub += L"Lo próximo es " + gui::aW(q.examenes[pruebas[0].examen].nombre) + L" de " + gui::aW(q.codigo) + L", " + cuentaAtras(pruebas[0].dias) + L".";
    } else sub += L"No tienes nada planificado para hoy.";
    a.y += cabeceraPantalla(p, dc, a, mayuscula(diaLargo(hoy)), sub);

    // Hasta que haya una prueba no hay nada que calcular ni que proponer
    if (std::none_of(c.asignaturas.begin(), c.asignaturas.end(), [](const Asignatura& q) { return !q.examenes.empty(); })) return pintarPrimerosPasos(p, dc, a);

    const int y = pintarCarta(p, dc, a, E(s, 30)) + E(s, 34);
    const bool dos = a.w >= E(s, 780);
    const int hueco = E(s, 48), wi = dos ? (a.w - hueco) * 56 / 100 : a.w, wd = dos ? a.w - hueco - wi : a.w;
    int yi = pintarQueEstudiar(p, dc, a.x, y, wi);
    yi = pintarRepasos(p, dc, a.x, yi, wi);
    int yd = dos ? y : yi + E(s, 34);
    const int xd = dos ? a.x + wi + hueco : a.x;
    if (dos) yi = pintarTareasCortas(p, dc, a.x, yi, wi);
    yd = pintarDia(p, dc, xd, yd, wd);
    yd = pintarPruebas(p, dc, xd, yd + E(s, 34), wd);
    if (!dos) yd = pintarTareasCortas(p, dc, a.x, yd, wi);
    yd = pintarSemanaCorta(p, dc, xd, yd + E(s, 34), wd);
    return std::max(yi, yd);
}

// ================================================================ tareas

std::wstring cuandoTarea(const Tarea& t) {
    if (!t.tieneFecha()) return L"";
    const long d = Fecha::hoy().diasHasta(t.fecha);
    if (d >= -1 && d <= 1) return cuentaAtras(d);
    if (d > 1 && d < 7) return L"el " + std::wstring(nombreDia(t.fecha.diaSemana()));
    return diaCorto(t.fecha);
}

// El campo de escribir tareas. Debajo, lo que se ha entendido.
int campoTarea(Panel* p, HDC dc, int x, int y, int w) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const int h = E(s, 42), hl = altoDeLetra(dc, s->f.texto);
    const COLORREF fondo = mezcla(tm.fondo, tm.texto, tm.oscuro ? 0.07 : 0.05);
    const bool activo = campoActivo(s, C_TAREA);
    redondeado(dc, rect(x, y, w, h), E(s, 8), fondo, activo ? tm.acento : CLR_INVALID, activo ? 2 : 1);
    const std::wstring t = textoDe(s, C_TAREA);
    const int bw = t.empty() ? 0 : anchoBoton(p, dc, L"Añadir");
    icono(s, dc, "plus", x + E(s, 21), y + h / 2, E(s, 16), tm.textoSuave);
    ponerCampo(s, dc, C_TAREA, rect(x + E(s, 40), y + (h - hl) / 2, w - E(s, 54) - bw, hl + 2), fondo, s->f.texto);
    if (t.empty()) return h;
    boton(s, dc, rect(x + w - bw - E(s, 5), y + E(s, 5), bw, h - E(s, 10)), L"Añadir", P_TAREA_ANADIR, 0, PRIMARIO);
    const Tarea q = plan::leerTarea(gui::aUtf8(t), app::curso(), Fecha::hoy());
    if (q.texto.empty()) return h;
    int px = x;
    const int py = y + h + E(s, 8);
    auto pieza = [&](const std::wstring& u, COLORREF col) {
        if (px + anchoTexto(dc, s->f.peque, u) + E(s, 20) > x + w) return;
        px += etiqueta(s, dc, px, py, u, col) + E(s, 6);
    };
    std::wstring corto = gui::aW(q.texto);
    if (corto.size() > 34) corto = corto.substr(0, 33) + L"…";
    pieza(corto, tm.texto);
    if (!q.asignatura.empty()) pieza(gui::aW(q.asignatura), colorDeCodigo(q.asignatura));
    if (q.tieneFecha()) pieza(diaCorto(q.fecha), tm.acento);
    if (q.minutos) pieza(horas(q.minutos), tm.acento);
    if (q.importante) pieza(L"Importante", tm.medio);
    return h + E(s, 42);
}

void filaTarea(Panel* p, HDC dc, RECT r, const Tarea& t, bool conFecha) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    auto suya = [&](int accion, int dato) { return dato == t.id && (accion == P_TAREA || accion == P_TAREA_EDITAR || accion == P_TAREA_BORRAR); };
    const bool enc = suya(s->hoverAccion, s->hoverDato) || (s->foco && suya(s->focoAccion, s->focoDato));
    if (enc) redondeado(dc, rect(r.left, r.top + 1, r.right - r.left, r.bottom - r.top - 1), E(s, 6), mezcla(tm.fondo, tm.texto, 0.05));
    const int cy = (r.top + r.bottom) / 2, alto = r.bottom - r.top;
    const RECT cz = rect(r.left + E(s, 8), cy - E(s, 10), E(s, 20), E(s, 20));
    casilla(s, dc, cz, t.hecha);
    int derecha = r.right - E(s, 8);
    if (enc) {  // la papelera solo sale al pasar por encima o al llegar con el teclado
        icono(s, dc, "trash-2", derecha - E(s, 12), cy, E(s, 16), encima(s, P_TAREA_BORRAR, t.id) ? tm.mal : tm.textoSuave);
        derecha -= E(s, 34);
    }
    std::wstring datos = conFecha ? cuandoTarea(t) : L"";
    if (t.minutos) datos += (datos.empty() ? L"" : L", ") + horas(t.minutos);
    if (!datos.empty()) {
        const long d = t.tieneFecha() ? Fecha::hoy().diasHasta(t.fecha) : 99;
        const int w = anchoTexto(dc, s->f.peque, datos);
        texto(dc, s->f.peque, t.hecha || !conFecha || d > 1 ? tm.textoSuave : d == 1 ? tm.medio : tm.mal, datos, rect(derecha - w, r.top, w + 2, alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        derecha -= w + E(s, 14);
    }
    const Curso& c = app::curso();
    for (std::size_t i = 0; i < c.asignaturas.size(); ++i)
        if (!t.asignatura.empty() && c.asignaturas[i].codigo == t.asignatura) {
            const int w = std::min(anchoTexto(dc, s->f.peque, gui::aW(t.asignatura)), E(s, 96)) + E(s, 13);
            codigo(p, dc, derecha - w, cy - E(s, 10), i);
            derecha -= w + E(s, 14);
            break;
        }
    int x = cz.right + E(s, 12);
    if (t.importante && !t.hecha) {
        icono(s, dc, "flag", x + E(s, 7), cy, E(s, 14), tm.medio);
        x += E(s, 22);
    }
    const RECT rt = rect(x, r.top, derecha - x, alto);
    texto(dc, s->f.texto, t.hecha ? tm.textoSuave : tm.texto, gui::aW(t.texto), rt, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (t.hecha) {
        const int w = std::min(anchoTexto(dc, s->f.texto, gui::aW(t.texto)), (int)(rt.right - rt.left));
        linea(dc, (float)x, (float)cy + 1, (float)(x + w), (float)cy + 1, tm.textoSuave, 1.0f);
    }
    const std::wstring nombre = gui::aW(t.texto);
    accesible::describir(accesible::CASILLA, nombre, t.hecha);
    zona(s, rect(r.left, r.top, E(s, 38), alto), P_TAREA, t.id);
    accesible::describir(accesible::BOTON, L"Editar " + nombre + (t.asignatura.empty() ? L"" : L", " + gui::aW(t.asignatura)) + (t.importante ? L", importante" : L"") + (datos.empty() ? L"" : L", " + datos));
    zona(s, rect(r.left + E(s, 38), r.top, r.right - r.left - E(s, 38), alto), P_TAREA_EDITAR, t.id);
    const RECT papelera = rect(r.right - E(s, 40), r.top, E(s, 40), alto);
    accesible::describir(accesible::BOTON, L"Borrar " + nombre);
    zona(s, papelera, P_TAREA_BORRAR, t.id);
    if (enc) anadirPista(s, papelera, L"Borrar la tarea");
}

std::vector<std::wstring> ejemplosTarea() {
    const Curso& c = app::curso();
    const std::wstring de = c.asignaturas.empty() ? L"" : L" de " + gui::aW(c.asignaturas[0].codigo);
    return {L"Repasar el tema 1" + de + L" mañana 1h", L"Entregar la práctica" + de + L" el viernes !"};
}

int pintarTareas(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    int pend = 0, tarde = 0, minutos = 0;
    for (const Tarea& t : c.tareas) {
        if (t.hecha) continue;
        ++pend;
        minutos += t.minutos;
        if (t.tieneFecha() && hoy.diasHasta(t.fecha) < 0) ++tarde;
    }
    std::wstring sub = pend ? plural(pend, L"pendiente", L"pendientes") : L"Nada pendiente";
    if (tarde) sub += L", " + plural(tarde, L"atrasada", L"atrasadas");
    if (minutos) sub += L". Unas " + horas(minutos) + L" de trabajo en total";
    a.w = std::min(a.w, E(s, 860));
    a.y += cabeceraPantalla(p, dc, a, L"Tareas", sub + L".");
    a.y += campoTarea(p, dc, a.x, a.y, a.w) + E(s, 26);
    if (c.tareas.empty()) {
        a.y = vacio(s, dc, a.x, a.y - E(s, 20), a.w, L"Escríbelas como te salgan",
                    L"Pon la asignatura, el día y lo que te llevará en la misma línea: se reconocen solos. Con «!» queda como importante, y si dices cuánto dura entra en el plan de la semana.") + E(s, 18);
        const std::vector<std::wstring> ej = ejemplosTarea();
        std::vector<Chip> v;
        for (std::size_t i = 0; i < ej.size(); ++i) v.push_back({ej[i], false, P_EJEMPLO, (int)i});
        return chips(s, dc, a.x, a.y, a.w, v);
    }
    const wchar_t* GRUPOS[] = {L"Atrasadas", L"Hoy", L"Próximos 7 días", L"Más adelante", L"Sin fecha", L"Hechas"};
    std::vector<const Tarea*> grupos[6];
    for (std::size_t i : plan::ordenTareas(c)) {
        const Tarea& t = c.tareas[i];
        const long d = t.tieneFecha() ? hoy.diasHasta(t.fecha) : 0;
        grupos[t.hecha ? 5 : !t.tieneFecha() ? 4 : d < 0 ? 0 : d == 0 ? 1 : d <= 7 ? 2 : 3].push_back(&t);
    }
    const int alto = E(s, 44);
    for (int g = 0; g < 6; ++g) {
        if (grupos[g].empty()) continue;
        const int n = g == 5 ? std::min(12, (int)grupos[g].size()) : (int)grupos[g].size();
        a.y = cabeza(s, dc, a.x, a.y, a.w, GRUPOS[g] + (g == 5 && n < (int)grupos[g].size() ? L", las últimas " + std::to_wstring(n) : std::wstring()), g == 5 ? L"Borrar las hechas" : L"", P_TAREAS_LIMPIAR);
        for (int i = 0; i < n; ++i) {
            filaTarea(p, dc, rect(a.x - E(s, 8), a.y, a.w + E(s, 16), alto), *grupos[g][(std::size_t)i], g != 1);
            a.y += alto;
            raya(s, dc, a.x, a.y, a.w);
        }
        a.y += E(s, 30);
    }
    if (!pend) a.y = std::max(a.y, vacio(s, dc, a.x, a.y - E(s, 20), a.w, L"Todo hecho", L"No queda ninguna tarea pendiente."));
    (void)tm;
    return a.y;
}

// ================================================================ acciones

bool hoyAccion(Panel* p, int accion, int dato) {
    Estado* s = &p->ui;
    Curso& c = app::curso();
    switch (accion) {
        case P_ELEGIR_ESTUDIO: {
            std::vector<OpcionMenu> m;
            std::vector<bool> puesta(c.asignaturas.size(), false);
            auto poner = [&](std::size_t i) {  // las que mas prisa tienen, primero
                if (puesta[i] || m.size() >= 14) return;
                puesta[i] = true;
                m.push_back({gui::aW(c.asignaturas[i].nombre), P_ELEGIDO, (int)i, false});
            };
            for (const plan::Prioridad& q : plan::prioridades(c, plan::soloDia(Fecha::hoy()))) poner(q.asignatura);
            for (std::size_t i = 0; i < c.asignaturas.size(); ++i)
                if (c.asignaturas[i].cuatri == plan::cuatriActual(c, Fecha::hoy())) poner(i);
            for (std::size_t i = 0; i < c.asignaturas.size(); ++i) poner(i);
            abrirMenu(s, m);
            return true;
        }
        case P_ELEGIDO:
            p->estudioElegido = dato;
            p->minutosElegidos = 0;
            return true;
        case P_MINUTOS: p->minutosElegidos = dato; return true;
        case P_EMPEZAR: {
            if (p->sesion.activa) return irA(S_SESION), true;
            const Actual q = propuesta(p);
            if (!q.s.hay) return true;
            p->minutosElegidos = 0;
            p->estudioElegido = -1;
            const std::string tema = temaQueToca(q.s.asignatura);
            empezarSesion(p, c.asignaturas[q.s.asignatura].codigo, tema.empty() ? q.s.que : tema, q.minutos, q.s.bloque);
            return true;
        }
        case P_EMPEZAR_BLOQUE:
            if (p->sesion.activa) return avisar(L"Ya hay un rato de estudio en marcha."), true;
            if (const Bloque* b = bloquePorId(dato)) empezarSesion(p, b->asignatura, b->que, b->minutos, b->id);
            return true;
        case P_PAUSA:
            if (!p->sesion.activa) return true;
            if (p->sesion.pausada) {
                p->sesion.desde = GetTickCount64();
                p->sesion.pausada = false;
            } else {
                p->sesion.acumulado = p->sesion.hecho();
                p->sesion.pausada = true;
            }
            repintar(s);
            return true;
        case P_TERMINAR: acabarSesion(p, false); return true;
        case P_DESCARTAR_SESION:
            if (!gui::preguntar(s->ventana, L"¿Descartar este rato? No se apuntará en tus estadísticas.")) return true;
            ponerEntera(p, false);
            p->sesion = SesionViva();
            irA(S_HOY);
            return true;
        case P_ENTERA: ponerEntera(p, !p->entera); return true;
        case P_MUSICA: {
            std::vector<OpcionMenu> m;
            for (int i = 0; i < musica::N_SONIDOS; ++i) {
                if (i == musica::MIA && !musica::canciones()) continue;
                m.push_back({(i == musica::sonando() ? L"✓ " : L"") + std::wstring(i ? musica::nombre(i) : L"Silencio"), P_MUSICA_ES, i, false});
            }
            abrirMenu(s, m);
            return true;
        }
        case P_MUSICA_ES:
            if (dato) musica::tocar(dato);
            else musica::parar();
            return true;
        case P_BLOQUE_HECHO:
            if (Bloque* b = bloquePorId(dato)) {
                b->hecho = !b->hecho;
                app::guardar(b->hecho ? L"Rato de estudio hecho" : L"");
            }
            return true;

        case P_TAREA:
            if (Tarea* t = tareaPorId(dato)) {
                t->hecha = !t->hecha;
                t->hechaEl = t->hecha ? Fecha::hoy() : Fecha();
                app::guardar(t->hecha ? L"Tarea hecha" : L"Tarea pendiente otra vez");
            }
            return true;
        case P_TAREA_EDITAR: app::editarTarea(dato); return true;
        case P_TAREA_BORRAR: {
            Tarea* t = tareaPorId(dato);  // sin preguntar: se puede deshacer
            if (!t) return true;
            c.tareas.erase(c.tareas.begin() + (t - &c.tareas[0]));
            app::guardar(L"Tarea borrada");
            return true;
        }
        case P_TAREA_MENU: {
            const Tarea* t = tareaPorId(dato);
            if (!t) return true;
            abrirMenu(s, {{t->hecha ? L"Marcar como pendiente" : L"Marcar como hecha", P_TAREA, dato, false}, {L"Dejarla para mañana", P_TAREA_MANANA, dato, false}, {L"Editar", P_TAREA_EDITAR, dato, false}, {L"Borrar", P_TAREA_BORRAR, dato, true}});
            return true;
        }
        case P_TAREA_MANANA:
            if (Tarea* t = tareaPorId(dato)) {
                t->fecha = plan::sumarDias(plan::soloDia(Fecha::hoy()), 1);
                app::guardar(L"Tarea para mañana");
            }
            return true;
        case P_TAREA_ANADIR: {
            Tarea t = plan::leerTarea(gui::aUtf8(textoDe(s, C_TAREA)), c, Fecha::hoy());
            if (t.texto.empty()) return true;
            t.id = c.nuevoId();
            c.tareas.push_back(t);
            ponerTexto(s, C_TAREA, L"");
            const std::wstring cuando = cuandoTarea(t);
            app::guardar(L"Tarea añadida" + (cuando.empty() ? L"" : L" para " + cuando));
            return true;
        }
        case P_TAREAS_LIMPIAR:
            c.tareas.erase(std::remove_if(c.tareas.begin(), c.tareas.end(), [](const Tarea& t) { return t.hecha; }), c.tareas.end());
            app::guardar(L"Tareas hechas borradas");
            return true;
        case P_EJEMPLO: {
            const std::vector<std::wstring> ej = ejemplosTarea();
            if (dato < 0 || dato >= (int)ej.size()) return true;
            ponerTexto(s, C_TAREA, ej[(std::size_t)dato]);
            SendMessageW(campo(s, C_TAREA), EM_SETSEL, ej[(std::size_t)dato].size(), (LPARAM)ej[(std::size_t)dato].size());
            quitarFoco(s);
            SetFocus(campo(s, C_TAREA));
            return true;
        }
        case P_TAREA_ESCRIBIR:  // desde donde se este
            if (s->seccion != S_HOY && s->seccion != S_TAREAS) irA(S_TAREAS);
            lis::ejecutar(s, A_CAMPO, C_TAREA);
            return true;
        default: return false;
    }
}

}  // namespace panel
