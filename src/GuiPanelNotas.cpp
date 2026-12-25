// GuiPanelNotas.cpp - Asignaturas, la ficha de una (notas con simulador, temario y asistencia) y Notas.
#include "PanelUi.hpp"

#include <shellapi.h>

#include <algorithm>
#include <cmath>

#include "Expediente.hpp"

namespace panel {

namespace {

const double METAS[] = {5, 7, 9};

// Lo que hace falta de media en lo que queda para llegar a una nota, dicho en corto.
struct Falta {
    std::wstring t;
    COLORREF c;
};
Falta falta(const Asignatura& a, double meta) {
    const gui::Tema& tm = gui::tema();
    if (a.notaAcumulada() >= meta - 1e-9) return {L"Hecho", tm.ok};
    const double n = a.notaNecesaria(meta);
    if (n < 0 || n > 10 + 1e-9) return {L"No llega", tm.textoSuave};
    if (sinPoner(a)) return {L"Faltan notas", tm.medio};  // sin ellas, la cifra seria mentira
    return {necesita(n), n > 8 ? tm.mal : n > 6 ? tm.medio : tm.texto};
}

// La nota con la que se acabaria si salen las notas supuestas en el simulador.
double notaSimulada(Panel* p, int i, bool& hay) {
    const Asignatura& a = app::curso().asignaturas[(std::size_t)i];
    double t = a.notaAcumulada();
    hay = false;
    for (std::size_t j = 0; j < a.examenes.size(); ++j) {
        if (a.examenes[j].calificado) continue;
        const auto it = p->simuladas.find({i, (int)j});
        if (it == p->simuladas.end()) continue;
        hay = true;
        t += it->second * a.examenes[j].ponderacion / 100.0;
    }
    return std::min(10.0, t);
}

// La fila entera, dicha de una vez para el lector de pantalla.
std::wstring leida(const Asignatura& a, double meta) {
    if (a.examenes.empty()) return gui::aW(a.nombre) + L". Sin pruebas todavía";
    std::wstring t = gui::aW(a.nombre) + (a.tieneNotas() ? L". Llevas " + num(a.notaAcumulada()) : L". Sin notas");
    const std::wstring m = metaCorta(meta);
    const double n = a.notaNecesaria(meta);
    if (a.notaAcumulada() >= meta - 1e-9) t += L". El " + m + L" ya es tuyo";
    else if (n < 0 || n > 10 + 1e-9) t += L". Ya no llegas al " + m;
    else if (int f = sinPoner(a)) t += L". " + faltanNotas(f) + L" por poner";
    else t += L". Necesitas un " + necesita(n) + L" de media para el " + m;
    return t;
}

COLORREF colorNota(double nota) {
    const gui::Tema& tm = gui::tema();
    return nota < 5 ? tm.mal : nota < 7 ? tm.texto : tm.ok;
}

const Examen* proxima(const Asignatura& a, long& dias) {
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    const Examen* e = NULL;
    for (const Examen& q : a.examenes) {
        if (q.calificado) continue;
        const long d = hoy.diasHasta(q.fecha);
        if (d >= 0 && (!e || d < dias)) {
            e = &q;
            dias = d;
        }
    }
    return e;
}

COLORREF tenue(double k) { return mezcla(gui::tema().fondo, gui::tema().texto, k); }

const Asignatura* abierta(Panel* p) {
    const Curso& c = app::curso();
    return p->ui.seccion == S_FICHA && p->asignatura >= 0 && p->asignatura < (int)c.asignaturas.size() ? &c.asignaturas[(std::size_t)p->asignatura] : NULL;
}

void abrirFuera(const std::wstring& que) { ShellExecuteW(estado().ui.ventana, L"open", que.c_str(), NULL, NULL, SW_SHOWNORMAL); }

}  // namespace

// ============================================================= asignaturas

// «los lunes y los jueves de 10:00 a 12:00»
static std::wstring diasDeClase(const Asignatura& a, bool horas) {
    const auto junta = [](const std::vector<std::wstring>& v) {
        std::wstring t;
        for (std::size_t i = 0; i < v.size(); ++i) t += (i ? i + 1 == v.size() ? L" y " : L", " : L"") + v[i];
        return t;
    };
    std::vector<std::wstring> dias, conHora;
    for (int d = 0; d < 7; ++d)
        if (hayClase(a, d)) dias.push_back(std::wstring(L"los ") + nombreDia(d));
    std::vector<plan::Tramo> t;
    if (!horas || a.horario.empty() || !plan::leerHorario(a.horario, a.diasClase, t) || t.empty()) return junta(dias);
    bool igual = true;
    for (const plan::Tramo& q : t) {
        const std::wstring h = L" de " + gui::aW(plan::hora(q.inicio)) + L" a " + gui::aW(plan::hora(q.fin));
        igual = igual && q.inicio == t[0].inicio && q.fin == t[0].fin;
        conHora.push_back(std::wstring(L"los ") + nombreDia(q.dia) + h);
    }
    return igual ? junta(dias) + L" de " + gui::aW(plan::hora(t[0].inicio)) + L" a " + gui::aW(plan::hora(t[0].fin)) : junta(conHora);
}

int pintarAsignaturas(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    int creditos = 0;
    for (const Asignatura& q : c.asignaturas) creditos += q.creditos;
    const std::wstring nueva = L"Nueva asignatura";
    const int wb = anchoBoton(p, dc, nueva, true);
    if (!c.asignaturas.empty()) botonIcono(s, dc, rect(a.x + a.w - wb, a.y + E(s, 2), wb, E(s, 38)), "plus", nueva, P_ASIG_NUEVA, 0, PRIMARIO);
    a.y += cabeceraPantalla(p, dc, a, L"Asignaturas", c.asignaturas.empty() ? L"Aún no has añadido ninguna." : plural((int)c.asignaturas.size(), L"asignatura", L"asignaturas") + L", " + std::to_wstring(creditos) + L" créditos.", wb + E(s, 16));
    if (c.asignaturas.empty())
        return nada(p, dc, a, L"Añade tu primera asignatura", L"Luego ponle sus pruebas con fecha y peso, y verás lo que llevas, lo que está en juego y la nota que necesitas.", nueva, P_ASIG_NUEVA);
    const int actual = plan::cuatriActual(c, Fecha::hoy());  // primero el cuatrimestre en el que estamos
    const bool ancha = a.w >= E(s, 820);
    const int alto = E(s, 64), hn = altoDeLetra(dc, s->f.negrita), hp = altoDeLetra(dc, s->f.peque);
    for (int k = 0; k < 2; ++k) {
        const int q = k == 0 ? actual : 3 - actual;
        const std::vector<std::size_t> v = asignaturasDe(c, q, c.ajustes.ordenarPorDia);
        if (v.empty()) continue;
        const double media = mediaDeCuatrimestre(c, q);
        const int wPrueba = ancha ? E(s, 168) : E(s, 124), xPrueba = a.x + a.w - E(s, 40) - wPrueba, xFalta = xPrueba - E(s, ancha ? 126 : 112), xAcum = xFalta - E(s, ancha ? 74 : 62);
        const int xNombre = a.x, xBarra = ancha ? a.x + (xAcum - a.x) * 66 / 100 : 0;  // el nombre manda: es lo que se busca
        const int hs = altoDeLetra(dc, s->f.subtitulo), yt = a.y + (hs - hp);
        texto(dc, s->f.subtitulo, tm.texto, q == 1 ? L"Primer cuatrimestre" : L"Segundo cuatrimestre", rect(a.x, a.y, E(s, 260), hs), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        auto titulo = [&](int x, int w, const std::wstring& t, UINT al) { texto(dc, s->f.peque, tm.textoSuave, t, rect(x, yt, w, hp), al | DT_VCENTER | DT_SINGLELINE); };
        if (ancha && media > 0) titulo(xBarra, xAcum - xBarra, L"Media, " + num(media), DT_LEFT);
        titulo(xAcum, xFalta - xAcum - E(s, 14), L"Llevas", DT_RIGHT);
        titulo(xFalta - E(s, 10), E(s, 112), L"Para el " + metaCorta(c.ajustes.notaObjetivo), DT_RIGHT);
        anadirPista(s, rect(xFalta, yt, E(s, 106), hp), L"La media que necesitas en lo que queda para llegar a tu objetivo");
        titulo(xPrueba + E(s, 14), wPrueba - E(s, 14), wPrueba - E(s, 14) < anchoTexto(dc, s->f.peque, L"Próxima prueba") ? L"Próxima" : L"Próxima prueba", DT_LEFT);
        a.y += hs + E(s, 8);
        rellenar(dc, rect(a.x, a.y, a.w, 1), tenue(0.55));
        ++a.y;
        for (const std::size_t i : v) {
            const Asignatura& as = c.asignaturas[i];
            const int cy = a.y + alto / 2, wNombre = (ancha ? xBarra : xAcum) - xNombre - E(s, ancha ? 40 : 22), ty = a.y + (alto - hn - hp) / 2;
            realce(s, dc, rect(a.x - E(s, 10), a.y + 1, a.w + E(s, 20), alto - 1), P_ASIG_VER, (int)i * 100);
            redondeado(dc, rect(xNombre, a.y + E(s, 13), E(s, 3), alto - E(s, 26)), E(s, 1), colorDe(i));
            texto(dc, s->f.negrita, tm.texto, gui::aW(as.nombre), rect(xNombre + E(s, 15), ty, wNombre, hn), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            if (anchoTexto(dc, s->f.negrita, gui::aW(as.nombre)) > wNombre) anadirPista(s, rect(xNombre, a.y, wNombre + E(s, 16), alto), gui::aW(as.nombre));
            std::wstring sub = gui::aW(as.codigo);
            if (!as.diasClase.empty()) sub += L", " + diasDeClase(as, false);
            const temario::Marcha m = temario::marcha(as, hoy);
            if (m.temas) sub += L", " + std::to_wstring(m.empezados) + L" de " + std::to_wstring(m.temas) + L" temas";
            texto(dc, s->f.peque, tm.textoSuave, sub, rect(xNombre + E(s, 15), ty + hn, wNombre, hp), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            if (ancha) {
                if (as.examenes.empty()) texto(dc, s->f.peque, tm.textoSuave, L"Sin pruebas todavía", rect(xBarra, a.y, xAcum - xBarra, alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                else barraNota(p, dc, rect(xBarra, cy - E(s, 4), xAcum - xBarra - E(s, 6), E(s, 8)), i);
            }
            texto(dc, s->f.subtitulo, as.tieneNotas() ? tm.texto : tm.textoSuave, as.tieneNotas() ? num(as.notaAcumulada()) : L"–", rect(xAcum - E(s, 10), a.y, xFalta - xAcum - E(s, 4), alto), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            if (!as.examenes.empty()) {
                const Falta q2 = falta(as, c.ajustes.notaObjetivo);
                texto(dc, s->f.texto, q2.c, q2.t, rect(xFalta - E(s, 10), a.y, E(s, 112), alto), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            }
            long dias = 0;
            const Examen* e = proxima(as, dias);
            if (e) {
                texto(dc, s->f.texto, tm.texto, gui::aW(e->nombre), rect(xPrueba + E(s, 14), ty, wPrueba - E(s, 14), hn), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                texto(dc, s->f.peque, dias <= c.ajustes.diasDeAviso ? colorDias(dias) : tm.textoSuave, mayuscula(cuentaAtras(dias)), rect(xPrueba + E(s, 14), ty + hn, wPrueba - E(s, 14), hp), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            } else if (!as.examenes.empty()) {
                texto(dc, s->f.peque, tm.textoSuave, L"Ninguna", rect(xPrueba + E(s, 14), a.y, wPrueba - E(s, 14), alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }
            accesible::describir(accesible::BOTON, leida(as, c.ajustes.notaObjetivo) + (e ? L". Próxima prueba: " + gui::aW(e->nombre) + L", " + cuentaAtras(dias) : L""));
            zona(s, rect(a.x - E(s, 10), a.y, a.w - E(s, 28), alto), P_ASIG_VER, (int)i * 100);
            puntos(p, dc, a.x + a.w - E(s, 14), cy, P_ASIG_MENU, (int)i, gui::aW(as.nombre));
            a.y += alto;
            raya(s, dc, a.x, a.y, a.w);
        }
        a.y += E(s, 34);
    }
    return a.y;
}

// =================================================================== ficha

namespace {

// --- Las notas: cuanto llevas, que hace falta y las pruebas con su simulador
int fichaNotas(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const int i = p->asignatura;
    const Asignatura& as = c.asignaturas[(std::size_t)i];
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    if (as.examenes.empty()) return nada(p, dc, a, L"Aún no tiene pruebas", L"Añade parciales, prácticas y finales con su fecha y su peso para calcular la nota que necesitas.", L"Añadir pruebas", P_PRUEBA_NUEVA);

    a.y = pintarCarta(p, dc, a, 0) + E(s, 26);
    bool sim = false;
    const double fin = notaSimulada(p, i, sim);
    const int faltan = sinPoner(as);
    std::vector<Cifra> v = {{num(as.notaAcumulada()), L"Llevas", num(as.ponderacionEvaluada(), 0) + L" % ya evaluado"},
                            {as.tieneNotas() ? num(as.notaMediaActual()) : L"–", L"Media de lo hecho", as.tieneNotas() ? gui::aW(calificacionDeNota(as.notaMediaActual())) : L"Sin notas aún"}};
    if (!faltan)
        for (const double m : METAS) {
            const Falta q = falta(as, m);
            const bool cifra = q.t[0] >= L'0' && q.t[0] <= L'9';
            v.push_back({q.t, L"Para un " + metaCorta(m), cifra ? L"en lo que queda" : L""});
        }
    a.y = filaCifras(p, dc, a.x, a.y, a.w, v) + E(s, 22);
    if (faltan) {  // antes de decir que nota hace falta, hay que saber las que ya se han sacado
        const std::wstring b = L"Ponerlas";
        const int wb = anchoBoton(p, dc, b);
        texto(dc, s->f.texto, tm.texto, faltanNotas(faltan) + L" de pruebas que ya has hecho. Con ellas verás qué necesitas en lo que queda.", rect(a.x, a.y, a.w - wb - E(s, 16), E(s, 38)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        boton(s, dc, rect(a.x + a.w - wb, a.y, wb, E(s, 38)), b, P_NOTAS_TODAS, i + 1, PRIMARIO);
        a.y += E(s, 58);
    }
    barraNota(p, dc, rect(a.x, a.y, a.w, E(s, 12)), (std::size_t)i, sim ? fin : -1);
    leyendaNota(p, dc, a.x, a.y + E(s, 22), (std::size_t)i);
    const double total = as.ponderacionTotal();
    if (std::fabs(total - 100) > 0.05)
        texto(dc, s->f.peque, tm.medio, total < 100 ? L"Falta definir un " + num(100 - total, 0) + L" % de la nota" : L"Las pruebas suman un " + num(total, 0) + L" %: revisa los pesos", rect(a.x + a.w / 2, a.y + E(s, 22), a.w / 2, E(s, 20)),
              DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    a.y += E(s, 74);

    // Pruebas, con un deslizador en las que quedan
    int quedan = 0;
    for (const Examen& e : as.examenes) quedan += !e.calificado;
    a.y = cabeza(s, dc, a.x, a.y, a.w, sim ? L"Acabarías con un " + num(fin) + L", " + gui::aW(calificacionDeNota(fin)) : L"Pruebas", sim ? L"Quitar lo supuesto" : L"", P_SIMULAR_LIMPIAR);
    const int alto = E(s, 60), hn = altoDeLetra(dc, s->f.negrita), hp = altoDeLetra(dc, s->f.peque);
    const int xMenu = a.x + a.w - E(s, 14), wNota = E(s, 116), xNota = xMenu - E(s, 26) - wNota, wPeso = E(s, 60), xCarril = a.x + a.w * 44 / 100, xPeso = xCarril - wPeso - E(s, 24);
    for (std::size_t j = 0; j < as.examenes.size(); ++j) {
        const Examen& e = as.examenes[j];
        const int dato = i * 100 + (int)j, cy = a.y + alto / 2, ty = a.y + (alto - hn - hp) / 2, wt = xPeso - a.x - E(s, 10);
        const RECT rn = rect(a.x - E(s, 10), a.y, wt + E(s, 10), alto);
        realce(s, dc, rect(rn.left, rn.top + 1, rn.right - rn.left, alto - 1), P_PRUEBA_EDITAR, dato);
        texto(dc, s->f.negrita, tm.texto, gui::aW(e.nombre), rect(a.x, ty, wt, hn), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        const long d = hoy.diasHasta(e.fecha);
        std::wstring cuando = mayuscula(diaCorto(e.fecha));
        if (!e.calificado) cuando += L", " + cuentaAtras(d);
        texto(dc, s->f.peque, !e.calificado && d >= 0 && d <= c.ajustes.diasDeAviso ? colorDias(d) : tm.textoSuave, cuando, rect(a.x, ty + hn, wt, hp), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        accesible::describir(accesible::BOTON, L"Editar " + gui::aW(e.nombre) + L", " + cuando + L", vale el " + num(e.ponderacion, 0) + L" %");
        zona(s, rn, P_PRUEBA_EDITAR, dato);
        if (!e.apuntes.empty()) anadirPista(s, rn, gui::aW(e.apuntes));
        texto(dc, s->f.texto, tm.textoSuave, num(e.ponderacion, e.ponderacion == std::floor(e.ponderacion) ? 0 : 1) + L" %", rect(xPeso, a.y, wPeso, alto), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        const RECT carril = rect(xCarril, cy - E(s, 2), xNota - xCarril - E(s, 24), E(s, 4));
        const int wc = carril.right - carril.left;
        const COLORREF col = colorDe((std::size_t)i);
        redondeado(dc, carril, E(s, 2), tenue(0.14));
        if (e.calificado) {
            redondeado(dc, rect(carril.left, carril.top, std::max(E(s, 4), (int)(wc * e.nota / 10 * crecer(p))), E(s, 4)), E(s, 2), col);
            texto(dc, s->f.subtitulo, colorNota(e.nota), num(e.nota), rect(xNota, ty - E(s, 1), wNota, hn + E(s, 2)), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            texto(dc, s->f.mini, tm.textoSuave, L"suma " + num(e.aportacion()), rect(xNota, ty + hn, wNota, hp), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            const RECT zn = rect(xNota, a.y, wNota, alto);
            accesible::describir(accesible::BOTON, L"Cambiar la nota de " + gui::aW(e.nombre) + L", ahora " + num(e.nota));
            zona(s, zn, P_NOTA, dato);
            anadirPista(s, zn, L"Cambiar la nota");
        } else {
            const auto it = p->simuladas.find({i, (int)j});
            const bool puesta = it != p->simuladas.end();
            const double q = puesta ? it->second : 0;
            if (puesta) redondeado(dc, rect(carril.left, carril.top, std::max(E(s, 4), (int)(wc * q / 10)), E(s, 4)), E(s, 2), mezcla(tm.fondo, col, 0.65));
            const int px = carril.left + (int)(wc * q / 10);
            const bool act = p->simulando == (int)j || encima(s, P_SIMULAR, dato);
            circulo(dc, px, cy, E(s, act ? 9 : 7), puesta ? col : tenue(0.45), tm.fondo, (float)E(s, 2));
            if (puesta) texto(dc, s->f.mini, tm.texto, num(q, 1), rect(px - E(s, 30), cy - E(s, 27), E(s, 60), E(s, 16)), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            const RECT zc = rect(carril.left - E(s, 10), cy - E(s, 16), wc + E(s, 20), E(s, 32));
            accesible::describir(accesible::DESLIZADOR, L"Y si saco en " + gui::aW(e.nombre), false, puesta ? num(q, 1) : L"sin suponer");
            zona(s, zc, P_SIMULAR, dato);
            p->deslizadores.push_back({(int)j, zc});
            const std::wstring b = L"Poner nota";
            const int wb = anchoBoton(p, dc, b);
            boton(s, dc, rect(xNota + wNota - wb, cy - E(s, 17), wb, E(s, 34)), b, P_NOTA, dato);
        }
        puntos(p, dc, xMenu, cy, P_PRUEBA_MENU, dato, gui::aW(e.nombre));
        a.y += alto;
        raya(s, dc, a.x, a.y, a.w);
    }
    if (quedan) {
        texto(dc, s->f.peque, tm.textoSuave, L"Mueve los deslizadores, con el ratón o con las flechas, para ver con qué nota acabarías.", rect(a.x, a.y + E(s, 10), a.w, E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        a.y += E(s, 30);
    }

    // Tiempo dedicado
    const plan::Actividad act = plan::actividad(c, p->resumen, as.codigo);
    const plan::Dia todo = plan::suma(act, plan::sumarDias(hoy, -20000), hoy), mes = plan::suma(act, plan::sumarDias(hoy, -27), hoy);
    if (!todo.algo()) return a.y;
    a.y = cabeza(s, dc, a.x, a.y + E(s, 32), a.w, L"Tiempo dedicado") + E(s, 16);
    return filaCifras(p, dc, a.x, a.y, a.w,
                      {{horas(todo.minutos), L"En total", L"desde que lo mides"},
                       {horas(mes.minutos), L"Últimas 4 semanas", L""},
                       {std::to_wstring(todo.respuestas), L"Preguntas respondidas", L"con el Profesor"},
                       {todo.respuestas ? std::to_wstring((int)std::lround(100.0 * todo.aciertos / todo.respuestas)) + L" %" : L"–", L"Aciertos", L""}});
}

// --- El temario: que esta visto, que toca repasar y a que ritmo hay que ir
int fichaTemario(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const int i = p->asignatura;
    const Asignatura& as = app::curso().asignaturas[(std::size_t)i];
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    const temario::Marcha m = temario::marcha(as, hoy);
    const COLORREF col = colorDe((std::size_t)i);
    if (m.temas) {
        std::wstring ritmo;
        if (m.empezados == m.temas) ritmo = L"Todo visto. Ahora solo quedan los repasos.";
        else if (m.diasExamen < 0) ritmo = L"Sin una prueba con fecha no se puede calcular a qué ritmo ir.";
        else if (m.diasPorTema >= 1) ritmo = L"La próxima prueba es " + cuentaAtras(m.diasExamen) + L": con un tema cada " + (m.diasPorTema < 1.5 ? std::wstring(L"día") : num(std::floor(m.diasPorTema), 0) + L" días") + L" llegas con todo visto.";
        else ritmo = L"La próxima prueba es " + cuentaAtras(m.diasExamen) + L" y quedan " + plural(m.temas - m.empezados, L"tema", L"temas") + L" por empezar: más de uno al día.";
        a.y = filaCifras(p, dc, a.x, a.y, std::min(a.w, E(s, 760)),
                         {{std::to_wstring(m.empezados) + L" de " + std::to_wstring(m.temas), L"Vistos", L""}, {std::to_wstring(m.fijados), L"Aprendidos", L""}, {std::to_wstring(m.porRepasar), L"Por repasar hoy", L""}}) + E(s, 14);
        // Una casilla por tema: vacia, a medias segun lo asentado o llena
        const int hueco = E(s, 3), wt = std::max(E(s, 4), std::min(E(s, 60), (a.w - hueco * (m.temas - 1)) / m.temas));
        for (int k = 0; k < m.temas; ++k) {
            const Tema& t = as.temas[(std::size_t)k];
            const double lleno = std::min(1.0, t.nivel / (double)temario::NIVEL_FIJADO);
            const RECT r = rect(a.x + k * (wt + hueco), a.y, wt, E(s, 10));
            rellenar(dc, r, t.nivel ? mezcla(tm.fondo, col, 0.25 + 0.75 * lleno) : tenue(0.12));
            anadirPista(s, rect(r.left, r.top - E(s, 6), wt + hueco, E(s, 22)), gui::aW(t.nombre));
        }
        a.y += E(s, 24);
        texto(dc, s->f.texto, tm.textoSuave, ritmo, rect(a.x, a.y, a.w, E(s, 24)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        a.y += E(s, 46);
    }
    // El campo de escribir temas
    const int h = E(s, 42), hl = altoDeLetra(dc, s->f.texto), w2 = anchoBoton(p, dc, L"De la carpeta"), w1 = anchoBoton(p, dc, L"Pegar una lista"), wc = a.w - w1 - w2 - E(s, 16);
    const COLORREF fondo = tenue(tm.oscuro ? 0.07 : 0.05);
    redondeado(dc, rect(a.x, a.y, wc, h), E(s, 8), fondo, campoActivo(s, C_TEMA) ? tm.acento : CLR_INVALID, campoActivo(s, C_TEMA) ? 2 : 1);
    icono(s, dc, "plus", a.x + E(s, 21), a.y + h / 2, E(s, 16), tm.textoSuave);
    ponerCampo(s, dc, C_TEMA, rect(a.x + E(s, 40), a.y + (h - hl) / 2, wc - E(s, 54), hl + 2), fondo, s->f.texto);
    boton(s, dc, rect(a.x + wc + E(s, 8), a.y, w1, h), L"Pegar una lista", P_TEMAS_PEGAR, i);
    boton(s, dc, rect(a.x + wc + w1 + E(s, 16), a.y, w2, h), L"De la carpeta", P_TEMAS_CARPETA, i);
    anadirPista(s, rect(a.x + wc + w1 + E(s, 16), a.y, w2, h), L"Los nombres de los archivos que hay en la carpeta Temario de la asignatura");
    a.y += h + E(s, 24);
    if (!m.temas)
        return nada(p, dc, {a.x, a.y - E(s, 16), a.w}, L"Pon aquí los temas", L"Uno a uno, pegando el índice o desde los archivos del temario. Al estudiarlos, Universalis te dirá qué día toca repasar cada uno: a los 2 días, a los 5, a los 12…");

    const int alto = E(s, 56), hn = altoDeLetra(dc, s->f.negrita), hp = altoDeLetra(dc, s->f.peque);
    a.y = cabeza(s, dc, a.x, a.y, a.w, L"Temas", L"Abrir la carpeta", P_CARPETA, i * 10 + 1);
    for (int k = 0; k < m.temas; ++k) {
        const Tema& t = as.temas[(std::size_t)k];
        const int dato = i * 1000 + k, cy = a.y + alto / 2, ty = a.y + (alto - hn - hp) / 2;
        const long d = t.empezado() ? hoy.diasHasta(t.repaso) : 0;
        const bool toca = t.empezado() && d <= 0;
        const std::wstring b1 = !t.empezado() ? L"Ya lo he visto" : L"Me lo sé", b2 = L"Me cuesta";
        const int wb1 = !t.empezado() || toca ? anchoBoton(p, dc, b1) : 0, wb2 = toca ? anchoBoton(p, dc, b2) : 0, derecha = E(s, 38) + (wb1 ? wb1 + E(s, 8) : 0) + (wb2 ? wb2 + E(s, 8) : 0);
        const RECT rf = rect(a.x - E(s, 10), a.y, a.w + E(s, 10) - derecha, alto);
        realce(s, dc, rect(rf.left, rf.top + 1, rf.right - rf.left, alto - 1), P_TEMA_ESTUDIAR, dato);
        // Un circulo que se llena con cada repaso bien hecho
        const int r = E(s, 9), cx = a.x + r;
        circulo(dc, cx, cy, r, tm.fondo, tenue(0.35), std::max(1.2f, (float)s->factor * 1.3f));
        if (t.nivel >= temario::NIVEL_FIJADO) circulo(dc, cx, cy, r, col), icono(s, dc, "check", cx, cy, E(s, 11), gui::tintaSobre(col), 2.6);
        else if (t.nivel) arco(dc, cx, cy, r, (float)E(s, 3), -90, 360.0f * t.nivel / temario::NIVEL_FIJADO, col);
        texto(dc, s->f.negrita, tm.texto, gui::aW(t.nombre), rect(a.x + E(s, 34), ty, rf.right - a.x - E(s, 44), hn), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        const std::wstring sub = !t.empezado() ? L"Sin empezar" : toca ? (d == 0 ? L"Toca repasarlo hoy" : L"Tocaba repasarlo " + cuentaAtras(d)) : L"Visto " + cuentaAtras(hoy.diasHasta(t.visto)) + L", repaso " + cuentaAtras(d);
        texto(dc, s->f.peque, toca ? tm.medio : tm.textoSuave, sub, rect(a.x + E(s, 34), ty + hn, rf.right - a.x - E(s, 44), hp), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        accesible::describir(accesible::BOTON, L"Estudiar " + gui::aW(t.nombre) + L", " + sub);
        zona(s, rf, P_TEMA_ESTUDIAR, dato);
        anadirPista(s, rf, L"Empezar un rato de estudio con este tema");
        int x = a.x + a.w - E(s, 38);
        if (wb2) boton(s, dc, rect(x - wb2, cy - E(s, 17), wb2, E(s, 34)), b2, P_TEMA_MAL, dato, FANTASMA), x -= wb2 + E(s, 8);
        if (wb1) boton(s, dc, rect(x - wb1, cy - E(s, 17), wb1, E(s, 34)), b1, P_TEMA_BIEN, dato);
        puntos(p, dc, a.x + a.w - E(s, 14), cy, P_TEMA_MENU, dato, gui::aW(t.nombre));
        a.y += alto;
        raya(s, dc, a.x, a.y, a.w);
    }
    return a.y;
}

// --- Las faltas: cuantas quedan y que dias se ha ido
int fichaAsistencia(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const int i = p->asignatura;
    const Asignatura& as = c.asignaturas[(std::size_t)i];
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    a.w = std::min(a.w, E(s, 760));
    if (as.diasClase.empty())
        return nada(p, dc, a, L"Faltan sus días de clase", L"Pon qué días tienes clase y a qué hora para poder llevar la cuenta de las faltas.", L"Editar la asignatura", P_ASIG_ABIERTA_EDITAR);
    const asistencia::Cuenta q = asistencia::cuenta(c, (std::size_t)i, hoy);
    std::vector<Cifra> v = {{std::to_wstring(q.faltas), L"Faltas", L"de " + plural(q.dadas, L"clase dada", L"clases dadas")}, {num(q.porcentaje(), 0) + L" %", L"Asistencia", L""}};
    if (q.permitidas >= 0) v.push_back({q.quedan() < 0 ? L"Ninguna" : std::to_wstring(q.quedan()), q.quedan() < 0 ? L"Te has pasado" : L"Te quedan", L"de " + std::to_wstring(q.permitidas) + L" permitidas"});
    a.y = filaCifras(p, dc, a.x, a.y, a.w, v) + E(s, 22);
    texto(dc, s->f.texto, tm.textoSuave, L"Asistencia mínima que piden", rect(a.x, a.y, a.w, E(s, 34)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    int x = a.x + anchoTexto(dc, s->f.texto, L"Asistencia mínima que piden") + E(s, 16);
    for (const int m : {0, 70, 75, 80, 90, 100}) x += chip(s, dc, x, a.y, m ? std::to_wstring(m) + L" %" : L"Ninguna", as.asistencia == m, P_ASISTENCIA, m) + E(s, 6);
    a.y += E(s, 60);

    const std::vector<Fecha> dias = asistencia::diasDeClase(c, (std::size_t)i, hoy);
    if (dias.empty()) {
        texto(dc, s->f.texto, tm.textoSuave, L"Aún no ha habido clases este cuatrimestre.", rect(a.x, a.y, a.w, E(s, 30)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        return a.y + E(s, 30);
    }
    a.y = cabeza(s, dc, a.x, a.y, a.w, L"Días de clase") + E(s, 14);
    // Un cuadro por dia de clase, agrupados por mes: se pulsa el dia que se falto
    const int lado = E(s, 40), hueco = E(s, 6);
    int xm = a.x, y = a.y;
    int mes = 0;
    for (std::size_t k = dias.size(); k-- > 0;) {  // del mas antiguo al de hoy
        const Fecha& f = dias[k];
        if (f.mes != mes) {
            if (mes) y += lado + E(s, 18);
            mes = f.mes;
            texto(dc, s->f.texto, tm.textoSuave, mayuscula(gui::aW(Fecha::nombreMes(f.mes))), rect(a.x, y, E(s, 110), lado), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            xm = a.x + E(s, 110);
        } else if (xm + lado > a.x + a.w) {
            xm = a.x + E(s, 110);
            y += lado + hueco;
        }
        const bool falto = asistencia::falto(as, f), h = encima(s, P_FALTA, (int)f.numeroDeDia());
        const RECT r = rect(xm, y, lado, lado);
        redondeado(dc, r, E(s, 6), falto ? mezcla(tm.fondo, tm.mal, h ? 0.38 : 0.26) : tenue(h ? 0.13 : 0.06), falto ? tm.mal : CLR_INVALID);
        texto(dc, s->f.texto, falto ? tm.texto : tm.texto, std::to_wstring(f.dia), r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        accesible::describir(accesible::CASILLA, L"Falté el " + diaLargo(f), falto);
        zona(s, r, P_FALTA, (int)f.numeroDeDia());
        anadirPista(s, r, mayuscula(diaCorto(f)) + (falto ? L": faltaste" : L": fuiste"));
        xm += lado + hueco;
    }
    y += lado + E(s, 14);
    texto(dc, s->f.peque, tm.textoSuave, L"Pulsa los días que faltaste.", rect(a.x, y, a.w, E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    return y + E(s, 20);
}

}  // namespace

int pintarFicha(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const int i = p->asignatura;
    const Asignatura& as = c.asignaturas[(std::size_t)i];

    // --- Volver, nombre y acciones
    const std::wstring vuelta = L"Asignaturas";
    const int wv = anchoTexto(dc, s->f.peque, vuelta) + E(s, 22), yv = a.y - E(s, 12);
    const bool hv = encima(s, P_ASIG_VOLVER);
    icono(s, dc, "chevron-left", a.x + E(s, 6), yv + E(s, 13), E(s, 15), hv ? tm.texto : tm.textoSuave);
    texto(dc, s->f.peque, hv ? tm.texto : tm.textoSuave, vuelta, rect(a.x + E(s, 18), yv, wv, E(s, 26)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    zona(s, rect(a.x - E(s, 6), yv, wv + E(s, 8), E(s, 26)), P_ASIG_VOLVER);
    a.y += E(s, 18);
    const int we = anchoBoton(p, dc, L"Estudiar", true), wn = anchoBoton(p, dc, L"Nueva prueba"), acciones = E(s, 34) + we + wn + E(s, 14);
    const bool estrecha = anchoTexto(dc, s->f.titulo, gui::aW(as.nombre)) > a.w - acciones - E(s, 14);
    int bx = a.x + a.w - E(s, 34);
    puntos(p, dc, bx + E(s, 17), a.y + E(s, 21), P_ASIG_MENU, i, gui::aW(as.nombre));
    const auto botones = [&](int x, int y) {
        botonIcono(s, dc, rect(x, y, we, E(s, 38)), "brain", L"Estudiar", P_PROFESOR, i, PRIMARIO);
        anadirPista(s, rect(x, y, we, E(s, 38)), L"Abre el Profesor con el temario de esta asignatura");
        boton(s, dc, rect(x + we + E(s, 8), y, wn, E(s, 38)), L"Nueva prueba", P_PRUEBA_NUEVA, i);
    };
    if (!estrecha) {
        bx -= we + wn + E(s, 14);
        botones(bx, a.y + E(s, 2));
    }
    std::wstring sub = gui::aW(as.codigo) + L", " + std::to_wstring(as.creditos) + L" créditos";
    if (!as.profesor.empty()) sub += L", " + gui::aW(as.profesor);
    if (!as.diasClase.empty()) sub += L", " + diasDeClase(as, true);
    if (!as.aula.empty()) sub += L". " + gui::aW(as.aula);
    a.y += cabeceraPantalla(p, dc, a, gui::aW(as.nombre), sub, a.x + a.w - bx + E(s, 14));
    if (estrecha) {
        botones(a.x, a.y - E(s, 4));
        a.y += E(s, 48);
    }

    // --- Notas, temario o asistencia
    const temario::Marcha m = temario::marcha(as, plan::soloDia(Fecha::hoy()));
    int x = a.x;
    x += chip(s, dc, x, a.y, L"Notas", p->pestana == F_NOTAS, P_FICHA, F_NOTAS) + E(s, 6);
    x += chip(s, dc, x, a.y, m.porRepasar ? L"Temario, " + std::to_wstring(m.porRepasar) + L" por repasar" : L"Temario", p->pestana == F_TEMARIO, P_FICHA, F_TEMARIO) + E(s, 6);
    x += chip(s, dc, x, a.y, L"Asistencia", p->pestana == F_ASISTENCIA, P_FICHA, F_ASISTENCIA);
    int xd = a.x + a.w;
    if (!as.enlace.empty() && xd - x > E(s, 260)) {
        enlace(s, dc, xd, a.y + E(s, 3), L"Abrir su página", P_ENLACE, i);
        xd -= anchoTexto(dc, s->f.negrita, L"Abrir su página") + E(s, 22);
    }
    if (!as.correo.empty() && xd - x > E(s, 160)) enlace(s, dc, xd, a.y + E(s, 3), L"Escribir un correo", P_CORREO, i);
    a.y += E(s, 58);
    if (p->pestana == F_TEMARIO) return fichaTemario(p, dc, a);
    if (p->pestana == F_ASISTENCIA) return fichaAsistencia(p, dc, a);
    return fichaNotas(p, dc, a);
}

// =================================================================== notas

int pintarNotas(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    const std::vector<plan::Prueba> pend = plan::notasPorPoner(c, hoy);
    double suma = 0;
    int creditos = 0;
    std::vector<std::size_t> v;
    for (int k = 0; k < 2; ++k)
        for (const std::size_t i : asignaturasDe(c, k == 0 ? plan::cuatriActual(c, hoy) : 3 - plan::cuatriActual(c, hoy), false)) {
            const Asignatura& q = c.asignaturas[i];
            if (p->cuatri && q.cuatri != p->cuatri) continue;
            v.push_back(i);
            if (q.tieneNotas()) {
                suma += q.notaAcumulada() * q.creditos;
                creditos += q.creditos;
            }
        }
    a.y += cabeceraPantalla(p, dc, a, L"Notas", creditos ? L"Media acumulada de " + num(suma / creditos) + L" en " + std::to_wstring(creditos) + L" créditos con nota." : L"Aún no hay ninguna nota puesta.");
    if (c.asignaturas.empty()) return nada(p, dc, a, L"Aquí irán tus notas", L"Añade asignaturas y sus pruebas para ver qué necesitas en cada una.", L"Nueva asignatura", P_ASIG_NUEVA);

    if (!pend.empty()) {
        a.y = cabeza(s, dc, a.x, a.y, a.w, pend.size() == 1 ? L"Hay 1 prueba hecha sin nota" : L"Hay " + std::to_wstring(pend.size()) + L" pruebas hechas sin nota", pend.size() > 1 ? L"Ponerlas todas" : L"", P_NOTAS_TODAS);
        const std::wstring b = L"Poner nota";
        const int wb = anchoBoton(p, dc, b);
        for (const plan::Prueba& q : pend) {
            const Asignatura& as = c.asignaturas[q.asignatura];
            const Examen& e = as.examenes[q.examen];
            Fila f;
            f.t = gui::aW(e.nombre) + L" de " + gui::aW(as.nombre);
            f.sub = mayuscula(diaCorto(e.fecha)) + L", " + cuentaAtras(q.dias) + L". Vale el " + num(e.ponderacion, 0) + L" %";
            f.c = colorDe(q.asignatura);
            f.accion = P_ASIG_VER;
            f.dato_ = (int)q.asignatura * 100;
            fila(p, dc, a.x, a.y, a.w, f, wb + E(s, 16));
            boton(s, dc, rect(a.x + a.w - wb, a.y + (E(s, ALTO_FILA) - E(s, 34)) / 2, wb, E(s, 34)), b, P_NOTA, (int)q.asignatura * 100 + (int)q.examen);
            a.y += E(s, ALTO_FILA);
        }
        a.y += E(s, 34);
    }

    // --- Que necesitas en cada una
    const int hs = altoDeLetra(dc, s->f.subtitulo), hp = altoDeLetra(dc, s->f.peque), hn = altoDeLetra(dc, s->f.negrita), alto = E(s, 60), wm = E(s, 86), wAc = E(s, 76);
    texto(dc, s->f.subtitulo, tm.texto, L"Qué necesitas en lo que queda", rect(a.x, a.y, a.w / 2, hs), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    {
        const wchar_t* t[] = {L"Todas", L"1.er cuatrimestre", L"2.º cuatrimestre"};
        int x = a.x + a.w;
        for (int i = 2; i >= 0; --i) {
            x -= anchoChip(s, dc, t[i]);
            chip(s, dc, x, a.y + (hs - E(s, 34)) / 2, t[i], p->cuatri == i, P_CUATRI, i);
            x -= E(s, 6);
        }
    }
    a.y += hs + E(s, 18);
    const int xm = a.x + a.w - 3 * wm, xa = xm - wAc - E(s, 14), wn = std::min(E(s, 280), (xa - a.x) * 48 / 100), xb = a.x + wn + E(s, 18);
    auto titulo = [&](int x, int w, const std::wstring& t, UINT al) { texto(dc, s->f.peque, tm.textoSuave, t, rect(x, a.y, w, hp), al | DT_VCENTER | DT_SINGLELINE); };
    titulo(a.x, wn, L"Asignatura", DT_LEFT);
    titulo(xb, E(s, 160), L"Nota sobre 10", DT_LEFT);
    titulo(xa, wAc, L"Llevas", DT_RIGHT);
    for (int k = 0; k < 3; ++k) titulo(xm + k * wm, wm, L"Para un " + metaCorta(METAS[k]), DT_RIGHT);
    a.y += hp + E(s, 7);
    rellenar(dc, rect(a.x, a.y, a.w, 1), tenue(0.55));
    ++a.y;
    for (const std::size_t i : v) {
        const Asignatura& as = c.asignaturas[i];
        const int cy = a.y + alto / 2, ty = a.y + (alto - hn - hp) / 2;
        realce(s, dc, rect(a.x - E(s, 10), a.y + 1, a.w + E(s, 20), alto - 1), P_ASIG_VER, (int)i * 100);
        redondeado(dc, rect(a.x, a.y + E(s, 13), E(s, 3), alto - E(s, 26)), E(s, 1), colorDe(i));
        texto(dc, s->f.negrita, tm.texto, gui::aW(as.codigo), rect(a.x + E(s, 15), ty, wn - E(s, 15), hn), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        texto(dc, s->f.peque, tm.textoSuave, gui::aW(as.nombre), rect(a.x + E(s, 15), ty + hn, wn - E(s, 15), hp), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (as.examenes.empty()) {
            texto(dc, s->f.peque, tm.textoSuave, L"Sin pruebas todavía", rect(xb, a.y, xa - xb, alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else {
            barraNota(p, dc, rect(xb, cy - E(s, 4), xa - xb - E(s, 4), E(s, 8)), i);
            texto(dc, s->f.subtitulo, as.tieneNotas() ? tm.texto : tm.textoSuave, as.tieneNotas() ? num(as.notaAcumulada()) : L"–", rect(xa, a.y, wAc, alto), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            const int faltan = sinPoner(as);
            if (faltan) texto(dc, s->f.texto, tm.medio, faltanNotas(faltan) + L" por poner", rect(xm, a.y, 3 * wm, alto), DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            for (int k = 0; k < 3 && !faltan; ++k) {
                const Falta q = falta(as, METAS[k]);
                texto(dc, s->f.texto, q.c, q.t, rect(xm + k * wm, a.y, wm, alto), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            }
        }
        accesible::describir(accesible::BOTON, leida(as, c.ajustes.notaObjetivo));
        zona(s, rect(a.x - E(s, 10), a.y, a.w + E(s, 20), alto), P_ASIG_VER, (int)i * 100);
        a.y += alto;
        raya(s, dc, a.x, a.y, a.w);
    }
    if (v.empty()) {
        texto(dc, s->f.texto, tm.textoSuave, L"No hay asignaturas en este cuatrimestre.", rect(a.x, a.y, a.w, alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        a.y += alto;
    }
    texto(dc, s->f.peque, tm.textoSuave, L"Color: conseguido. Tenue: en juego. Gris: perdido. La raya marca tu objetivo, un " + metaCorta(c.ajustes.notaObjetivo) + L".", rect(a.x, a.y + E(s, 12), a.w, E(s, 22)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    return a.y + E(s, 34);
}

// ================================================================ acciones

bool notasAccion(Panel* p, int accion, int dato) {
    Estado* s = &p->ui;
    Curso& c = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    const int i = dato / 100, j = dato % 100;
    const bool hayPrueba = dato >= 0 && i < (int)c.asignaturas.size() && j < (int)c.asignaturas[(std::size_t)i].examenes.size();
    // Los temas van como asignatura * 1000 + tema
    const int it = dato / 1000, jt = dato % 1000;
    Asignatura* at = dato >= 0 && it < (int)c.asignaturas.size() ? &c.asignaturas[(std::size_t)it] : NULL;
    Tema* tema = at && jt < (int)at->temas.size() ? &at->temas[(std::size_t)jt] : NULL;
    switch (accion) {
        case P_ASIG_NUEVA: app::nuevaAsignatura(); return true;
        case P_ASIG_VER:
            if (i >= (int)c.asignaturas.size()) return true;
            irA(S_FICHA, i);
            if (j == 99) p->pestana = F_TEMARIO;
            return true;
        case P_ESTRELLA:
            if (hayPrueba && s->seccion == S_FICHA) app::editarPrueba(i, j);
            else if (hayPrueba) irA(S_FICHA, i);
            return true;
        case P_ASIG_VOLVER: irA(S_ASIGNATURAS); return true;
        case P_FICHA:
            p->pestana = dato;
            s->scroll = 0;
            animar(s);
            return true;
        case P_ASIG_MENU:
            abrirMenu(s, {{L"Editar", P_ASIG_EDITAR, dato, false}, {L"Nueva prueba", P_PRUEBA_NUEVA, dato, false}, {L"Estudiar con el Profesor", P_PROFESOR, dato, false},
                          {L"Abrir el temario", P_CARPETA, dato * 10 + 1, false}, {L"Abrir las prácticas", P_CARPETA, dato * 10 + 2, false},
                          {L"Duplicar", P_ASIG_DUPLICAR, dato, false}, {L"Borrar", P_ASIG_BORRAR, dato, true}});
            return true;
        case P_ASIG_EDITAR: app::editarAsignatura(dato); return true;
        case P_ASIG_DUPLICAR: app::duplicarAsignatura(dato); return true;
        case P_ASIG_ABIERTA_EDITAR: if (abierta(p)) app::editarAsignatura(p->asignatura); return true;
        case P_ASIG_ABIERTA_DUPLICAR: if (abierta(p)) app::duplicarAsignatura(p->asignatura); return true;
        case P_ASIG_BORRAR: app::borrarAsignatura(dato); return true;
        case P_CARPETA: app::abrirCarpeta(dato / 10, dato % 10); return true;
        case P_CORREO: if (dato < (int)c.asignaturas.size()) abrirFuera(L"mailto:" + gui::aW(c.asignaturas[(std::size_t)dato].correo)); return true;
        case P_ENLACE:
            if (dato < (int)c.asignaturas.size()) {
                std::wstring u = gui::aW(c.asignaturas[(std::size_t)dato].enlace);
                if (u.compare(0, 7, L"http://") != 0 && u.compare(0, 8, L"https://") != 0) u = L"https://" + u;  // nada que no sea una web
                abrirFuera(u);
            }
            return true;
        case P_PRUEBA_NUEVA:
            if (s->seccion == S_FICHA && (dato < 0 || dato == 0)) dato = p->asignatura;  // desde la ficha, para esa
            app::nuevaPrueba(dato, s->seccion == S_CALENDARIO ? p->dia : hoy);
            return true;
        case P_PRUEBA_MENU: {
            if (!hayPrueba) return true;
            const bool con = c.asignaturas[(std::size_t)i].examenes[(std::size_t)j].calificado;
            std::vector<OpcionMenu> m = {{con ? L"Cambiar la nota" : L"Poner nota", P_NOTA, dato, false}};
            if (con) m.push_back({L"Quitar la nota", P_NOTA_QUITAR, dato, false});
            m.push_back({L"Editar", P_PRUEBA_EDITAR, dato, false});
            m.push_back({L"Duplicar", P_PRUEBA_DUPLICAR, dato, false});
            m.push_back({L"Borrar", P_PRUEBA_BORRAR, dato, true});
            abrirMenu(s, m);
            return true;
        }
        case P_PRUEBA_EDITAR: if (hayPrueba) app::editarPrueba(i, j); return true;
        case P_PRUEBA_DUPLICAR: if (hayPrueba) app::duplicarPrueba(i, j); return true;
        case P_PRUEBA_BORRAR:
            p->simuladas.clear();  // las posiciones de las pruebas cambian
            if (hayPrueba) app::borrarPrueba(i, j);
            return true;
        case P_NOTA:
            if (hayPrueba) app::ponerNota(i, j);
            p->simuladas.erase({i, j});
            return true;
        case P_NOTA_QUITAR: if (hayPrueba) app::quitarNota(i, j); return true;
        case P_NOTAS_TODAS: app::ponerNotas(dato - 1); return true;
        case P_SIMULAR_PASO: {
            double& v = p->simuladas[{dato / 2 / 100, dato / 2 % 100}];
            v = std::max(0.0, std::min(10.0, std::floor(v * 2 + (dato % 2 ? 1 : -1) + 0.5) / 2));
            repintar(s);
            return true;
        }
        case P_SIMULAR: {  // con Intro: medio punto mas cada vez
            double& v = p->simuladas[{i, j}];
            v = v >= 10 ? 0 : std::min(10.0, v + 0.5);
            return true;
        }
        case P_SIMULAR_LIMPIAR: p->simuladas.clear(); return true;
        case P_CUATRI: p->cuatri = dato; return true;

        case P_TEMA_ANADIR: {
            if (!abierta(p)) return true;
            const std::vector<std::string> v = temario::leerLista(gui::aUtf8(textoDe(s, C_TEMA)));
            if (v.empty()) return true;
            ponerTexto(s, C_TEMA, L"");
            if (temario::anadir(c.asignaturas[(std::size_t)p->asignatura], v)) app::guardar(L"Tema añadido");
            else avisar(L"Ese tema ya estaba");
            return true;
        }
        case P_TEMAS_PEGAR: app::anadirTemas(dato); return true;
        case P_TEMAS_CARPETA: app::temasDeLaCarpeta(dato); return true;
        case P_TEMA_BIEN:
        case P_TEMA_MAL:
            if (!tema) return true;
            temario::estudiado(*tema, hoy, accion == P_TEMA_BIEN);
            app::guardar(L"Lo repasas " + cuentaAtras(hoy.diasHasta(tema->repaso)));
            return true;
        case P_TEMA_ESTUDIAR:
            if (!tema) return true;
            if (p->sesion.activa) return avisar(L"Ya hay un rato de estudio en marcha."), true;
            empezarSesion(p, at->codigo, tema->nombre, c.ajustes.pomodoro, 0);
            return true;
        case P_TEMA_MENU: {
            if (!tema) return true;
            std::vector<OpcionMenu> m = {{L"Estudiarlo ahora", P_TEMA_ESTUDIAR, dato, false}, {L"Me lo sé", P_TEMA_BIEN, dato, false}, {L"Me cuesta", P_TEMA_MAL, dato, false}, {L"Cambiar el nombre", P_TEMA_NOMBRE, dato, false}};
            if (jt) m.push_back({L"Subirlo", P_TEMA_SUBIR, dato, false});
            if (tema->empezado()) m.push_back({L"Marcar sin empezar", P_TEMA_OLVIDAR, dato, false});
            m.push_back({L"Borrar", P_TEMA_BORRAR, dato, true});
            abrirMenu(s, m);
            return true;
        }
        case P_TEMA_NOMBRE: if (tema) app::renombrarTema(it, jt); return true;
        case P_TEMA_OLVIDAR:
            if (tema) temario::olvidar(*tema), app::guardar(L"Tema sin empezar");
            return true;
        case P_TEMA_SUBIR:
            if (tema && jt) std::swap(at->temas[(std::size_t)jt], at->temas[(std::size_t)jt - 1]), app::guardar();
            return true;
        case P_TEMA_BORRAR:
            if (tema) at->temas.erase(at->temas.begin() + jt), app::guardar(L"Tema borrado");
            return true;
        case P_FALTA:
            if (!abierta(p)) return true;
            asistencia::cambiar(c.asignaturas[(std::size_t)p->asignatura], desdeNumero(dato));
            app::guardar();
            return true;
        case P_ASISTENCIA:
            if (!abierta(p)) return true;
            c.asignaturas[(std::size_t)p->asignatura].asistencia = dato;
            app::guardar();
            return true;
        default: return false;
    }
}

// Los deslizadores: la nota de una prueba (en la ficha) y la supuesta del expediente (100).
bool notasRaton(Panel* p, UINT msg, POINT pt) {
    Estado* s = &p->ui;
    if ((s->seccion != S_FICHA && s->seccion != S_EXPEDIENTE) || s->comandos) return false;
    auto poner = [&]() {
        for (const auto& d : p->deslizadores)
            if (d.first == p->simulando) {
                const int izq = d.second.left + E(s, 10), ancho = std::max(1, (int)(d.second.right - d.second.left) - 2 * E(s, 10));
                const double v = std::floor(std::max(0.0, std::min(10.0, 10.0 * (pt.x - izq) / ancho)) * 10 + 0.5) / 10;
                if (p->simulando == 100) p->supuesta = std::max(5.0, v);
                else p->simuladas[{p->asignatura, p->simulando}] = v;
            }
        repintar(s);
    };
    if (msg == WM_LBUTTONDOWN) {
        if (!PtInRect(&s->cuerpo, pt) || !s->menu.empty()) return false;
        for (const auto& d : p->deslizadores)
            if (PtInRect(&d.second, pt)) {
                p->simulando = d.first;
                SetCapture(s->ventana);
                poner();
                return true;
            }
        return false;
    }
    if (p->simulando < 0) return false;
    if (msg == WM_MOUSEMOVE) return poner(), true;
    if (msg == WM_LBUTTONUP) {
        p->simulando = -1;
        ReleaseCapture();
        repintar(s);
        return true;
    }
    return false;
}

}  // namespace panel
