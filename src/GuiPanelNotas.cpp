// GuiPanelNotas.cpp - Asignaturas (lista y ficha con simulador) y Notas.
#include "PanelUi.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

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
    if (n < 0) return {L"No llega", tm.textoSuave};
    if (n > 10 + 1e-9) return {L"No llega", tm.textoSuave};
    if (sinPoner(a)) return {L"Faltan notas", tm.medio};  // sin ellas, la cifra seria mentira
    return {necesita(n), n > 8 ? tm.mal : n > 6 ? tm.medio : tm.texto};
}

std::wstring metaCorta(double m) { return num(m, m == std::floor(m) ? 0 : 1); }

// La nota con la que se acabaria si salen las notas supuestas en el simulador.
double notaSimulada(Panel* p, int i, bool& hay) {
    const Asignatura& a = app::curso().asignaturas[(std::size_t)i];
    double t = a.notaAcumulada();
    hay = false;
    for (std::size_t j = 0; j < a.examenes.size(); ++j) {
        if (a.examenes[j].calificado) continue;
        auto it = p->simuladas.find({i, (int)j});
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

// Boton de tres puntos.
void puntos(Panel* p, HDC dc, int cx, int cy, int accion, int dato, const std::wstring& de) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    RECT r = rect(cx - E(s, 17), cy - E(s, 17), E(s, 34), E(s, 34));
    const bool h = encima(s, accion, dato);
    if (h) redondeado(dc, r, E(s, 8), mezcla(tm.panelAlt, tm.textoSuave, 0.2));
    for (int i = -1; i <= 1; ++i) circulo(dc, cx + i * E(s, 5), cy, std::max(1, E(s, 2) * 3 / 4), h ? tm.texto : tm.textoSuave);
    accesible::describir(accesible::BOTON, L"Más opciones de " + de);
    zona(s, r, accion, dato);
    p->pistas.push_back({r, L"Editar, duplicar, borrar…"});
}

void filtroCuatri(Panel* p, HDC dc, int x, int y) {
    Estado* s = &p->ui;
    const wchar_t* t[] = {L"Todas", L"1.er cuatrimestre", L"2.º cuatrimestre"};
    for (int i = 0; i < 3; ++i) x += chip(s, dc, x, y, t[i], p->cuatri == i, P_CUATRI, i) + E(s, 6);
}

const Examen* proxima(const Asignatura& a, long& dias) {
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    const Examen* e = NULL;
    for (const Examen& q : a.examenes) {
        if (q.calificado) continue;
        long d = hoy.diasHasta(q.fecha);
        if (d >= 0 && (!e || d < dias)) {
            e = &q;
            dias = d;
        }
    }
    return e;
}

}  // namespace

// ============================================================= asignaturas

int pintarAsignaturas(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    int creditos = 0;
    for (const Asignatura& q : c.asignaturas) creditos += q.creditos;
    const std::wstring nueva = L"Nueva asignatura";
    const int wb = anchoBoton(p, dc, nueva);
    boton(s, dc, rect(a.x + a.w - wb, a.y + E(s, 2), wb, E(s, 38)), nueva, P_ASIG_NUEVA, 0, PRIMARIO);
    a.y += cabeceraPantalla(p, dc, a, L"Asignaturas",
                            c.asignaturas.empty() ? L"Aún no has añadido ninguna." : plural((int)c.asignaturas.size(), L"asignatura", L"asignaturas") + L", " + std::to_wstring(creditos) + L" créditos.",
                            wb + E(s, 16));
    if (c.asignaturas.empty()) {
        RECT r = rect(a.x, a.y, a.w, E(s, 240));
        tarjeta(p, dc, r);
        vacio(p, dc, r, L"Añade tu primera asignatura", L"Pulsa «Nueva asignatura». Luego ponle sus pruebas con fecha y peso, y verás lo que llevas, lo que está en juego y la nota que necesitas.");
        return r.bottom;
    }
    // Primero el cuatrimestre en el que estamos
    const int actual = plan::cuatriActual(c, Fecha::hoy());
    const bool ancha = a.w >= E(s, 820);
    for (int k = 0; k < 2; ++k) {
        const int q = k == 0 ? actual : 3 - actual;
        const std::vector<std::size_t> v = asignaturasDe(c, q, c.ajustes.ordenarPorDia);
        if (v.empty()) continue;
        const double media = mediaDeCuatrimestre(c, q);
        const int wPrueba = ancha ? E(s, 160) : E(s, 118);
        const int xPrueba = a.x + a.w - E(s, 52) - wPrueba, xFalta = xPrueba - E(s, ancha ? 116 : 108), xAcum = xFalta - E(s, ancha ? 74 : 62);
        const int xNombre = a.x + E(s, 22), xBarra = ancha ? a.x + (xAcum - a.x) * 68 / 100 : 0;  // el nombre manda: es lo que se busca
        texto(dc, s->f.subtitulo, tm.texto, q == 1 ? L"Primer cuatrimestre" : L"Segundo cuatrimestre", rect(a.x, a.y, a.w / 2, E(s, 26)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        if (media > 0) texto(dc, s->f.peque, tm.textoSuave, L"Media acumulada " + num(media), rect(a.x + a.w / 2, a.y, a.w / 2, E(s, 26)), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        a.y += E(s, 34);
        const int fila = E(s, 64), cab = E(s, 34);
        RECT r = rect(a.x, a.y, a.w, cab + (int)v.size() * fila + E(s, 8));
        tarjeta(p, dc, r);
        auto titulo = [&](int x, int w, const std::wstring& t, UINT al) { texto(dc, s->f.mini, tm.textoSuave, t, rect(x, a.y + E(s, 8), w, E(s, 22)), al | DT_VCENTER | DT_SINGLELINE); };
        titulo(xNombre, E(s, 200), L"Asignatura", DT_LEFT);
        if (ancha) titulo(xBarra, E(s, 200), L"Nota sobre 10", DT_LEFT);
        titulo(xAcum, xFalta - xAcum - E(s, 6), L"Llevas", DT_RIGHT);
        titulo(xFalta, E(s, 102), L"Para llegar al " + metaCorta(c.ajustes.notaObjetivo), DT_RIGHT);
        anadirPista(p, rect(xFalta, a.y + E(s, 6), E(s, 106), E(s, 26)), L"La media que necesitas en lo que queda");
        titulo(xPrueba + E(s, 14), wPrueba - E(s, 14), L"Próxima prueba", DT_LEFT);
        a.y += cab;
        for (std::size_t n = 0; n < v.size(); ++n) {
            const std::size_t i = v[n];
            const Asignatura& as = c.asignaturas[i];
            RECT f = rect(a.x + E(s, 6), a.y, a.w - E(s, 12), fila);
            redondeado(dc, rect(a.x + E(s, 20), a.y, a.w - E(s, 40), 1), 0, mezcla(tm.panel, tm.borde, 0.8));
            if (encima(s, P_ASIG_VER, (int)i * 100)) redondeado(dc, rect(f.left, f.top + E(s, 2), f.right - f.left, fila - E(s, 3)), E(s, 9), mezcla(tm.panel, tm.panelAlt, 0.7));
            const int cy = a.y + fila / 2, wNombre = (ancha ? xBarra : xAcum) - xNombre - E(s, ancha ? 28 : 18);
            redondeado(dc, rect(xNombre, cy - E(s, 18), E(s, 4), E(s, 36)), E(s, 2), colorDe(i));
            texto(dc, s->f.negrita, tm.texto, gui::aW(as.nombre), rect(xNombre + E(s, 16), cy - E(s, 21), wNombre, E(s, 22)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            if (anchoTexto(dc, s->f.negrita, gui::aW(as.nombre)) > wNombre) p->pistas.push_back({rect(xNombre, a.y, wNombre + E(s, 16), fila), gui::aW(as.nombre)});
            std::wstring sub = gui::aW(as.codigo);
            if (!as.diasClase.empty()) sub += L"  ·  " + gui::aW(diasClaseLegibles(as));
            texto(dc, s->f.peque, tm.textoSuave, sub, rect(xNombre + E(s, 16), cy + E(s, 1), wNombre, E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            if (ancha) {
                if (as.examenes.empty()) texto(dc, s->f.peque, tm.textoSuave, L"Sin pruebas todavía", rect(xBarra, a.y, xAcum - xBarra, fila), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                else barraNota(p, dc, rect(xBarra, cy - E(s, 5), xAcum - xBarra - E(s, 6), E(s, 10)), i);
            }
            texto(dc, s->f.pregunta, as.tieneNotas() ? tm.texto : tm.textoSuave, as.tieneNotas() ? num(as.notaAcumulada()) : L"–", rect(xAcum, a.y, xFalta - xAcum - E(s, 6), fila), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            if (!as.examenes.empty()) {
                Falta q2 = falta(as, c.ajustes.notaObjetivo);
                texto(dc, s->f.negrita, q2.c, q2.t, rect(xFalta, a.y, E(s, 102), fila), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            }
            long dias = 0;
            if (const Examen* e = proxima(as, dias)) {
                texto(dc, s->f.texto, tm.texto, gui::aW(e->nombre), rect(xPrueba + E(s, 14), cy - E(s, 21), wPrueba - E(s, 14), E(s, 22)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                texto(dc, s->f.peque, dias <= c.ajustes.diasDeAviso ? colorDias(dias) : tm.textoSuave, mayuscula(cuentaAtras(dias)), rect(xPrueba + E(s, 14), cy + E(s, 1), wPrueba - E(s, 14), E(s, 20)),
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            } else if (!as.examenes.empty()) {
                texto(dc, s->f.peque, tm.textoSuave, L"Ninguna", rect(xPrueba + E(s, 14), a.y, wPrueba - E(s, 14), fila), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }
            const Examen* pr = proxima(as, dias);
            accesible::describir(accesible::BOTON, leida(as, c.ajustes.notaObjetivo) + (pr ? L". Próxima prueba: " + gui::aW(pr->nombre) + L", " + cuentaAtras(dias) : L""));
            zona(s, f, P_ASIG_VER, (int)i * 100);
            puntos(p, dc, a.x + a.w - E(s, 30), cy, P_ASIG_MENU, (int)i, gui::aW(as.nombre));
            a.y += fila;
        }
        a.y = r.bottom + E(s, 26);
    }
    return a.y;
}

// =================================================================== ficha

int pintarFicha(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const int i = p->asignatura;
    const Asignatura& as = c.asignaturas[(std::size_t)i];
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    const int hueco = E(s, 16);

    // --- Volver, nombre y acciones
    const std::wstring vuelta = L"Asignaturas";
    const int wv = anchoTexto(dc, s->f.peque, vuelta) + E(s, 22);
    RECT rv = rect(a.x - E(s, 6), a.y - E(s, 10), wv + E(s, 8), E(s, 26));
    const bool hv = encima(s, P_ASIG_VOLVER);
    gui::dibujarIcono(dc, gui::ICONO_ANTERIOR, a.x + E(s, 6), (rv.top + rv.bottom) / 2, E(s, 13), hv ? tm.texto : tm.textoSuave);
    texto(dc, s->f.peque, hv ? tm.texto : tm.textoSuave, vuelta, rect(a.x + E(s, 18), rv.top, wv, E(s, 26)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    zona(s, rv, P_ASIG_VOLVER);
    a.y += E(s, 20);
    int bx = a.x + a.w - E(s, 38);
    puntos(p, dc, bx + E(s, 19), a.y + E(s, 21), P_ASIG_MENU, i, gui::aW(as.nombre));
    int w = anchoBoton(p, dc, L"Nueva prueba");
    bx -= w + E(s, 6);
    boton(s, dc, rect(bx, a.y + E(s, 2), w, E(s, 38)), L"Nueva prueba", P_PRUEBA_NUEVA, i);
    w = anchoBoton(p, dc, L"Estudiar", true);
    bx -= w + E(s, 8);
    botonIcono(s, dc, rect(bx, a.y + E(s, 2), w, E(s, 38)), I_LIBRO, L"Estudiar", P_PROFESOR, i, PRIMARIO);
    anadirPista(p, rect(bx, a.y + E(s, 2), w, E(s, 38)), L"Abre el Profesor con el temario de esta asignatura");
    std::wstring sub = gui::aW(as.codigo) + L"  ·  " + std::to_wstring(as.creditos) + L" créditos";
    if (!as.profesor.empty()) sub += L"  ·  " + gui::aW(as.profesor);
    if (!as.diasClase.empty()) sub += L"  ·  " + gui::aW(diasClaseLegibles(as)) + (as.horario.empty() ? L"" : L" " + gui::aW(as.horario));
    a.y += cabeceraPantalla(p, dc, a, gui::aW(as.nombre), sub, a.x + a.w - bx + E(s, 14));

    // --- La nota
    bool sim = false;
    const double fin = notaSimulada(p, i, sim);
    RECT r = rect(a.x, a.y, a.w, E(s, 184));
    tarjeta(p, dc, r);
    const int x = a.x + E(s, 26), wi = a.w - E(s, 52);
    int y = a.y + E(s, 20);
    if (as.examenes.empty()) {
        vacio(p, dc, r, L"Aún no tiene pruebas", L"Añade parciales, prácticas y finales con su fecha y su peso para calcular la nota que necesitas.");
    } else {
        const int col = wi / 5;
        cifraSuelta(p, dc, x, y, col - E(s, 10), num(as.notaAcumulada()), L"Llevas", num(as.ponderacionEvaluada(), 0) + L" % ya evaluado");
        cifraSuelta(p, dc, x + col, y, col - E(s, 10), as.tieneNotas() ? num(as.notaMediaActual()) : L"–", col < E(s, 134) ? L"Media" : L"Media de lo hecho", as.tieneNotas() ? gui::aW(calificacionDeNota(as.notaMediaActual())) : L"Sin notas aún");
        const int faltan = sinPoner(as);
        if (faltan) {  // antes de decir que nota hace falta, hay que saber las que ya se han sacado
            const int cx = x + 2 * col, wt = wi - 2 * col;
            redondeado(dc, rect(cx - E(s, 14), y + E(s, 2), 1, E(s, 70)), 0, tm.borde);
            texto(dc, s->f.negrita, tm.texto, faltanNotas(faltan) + L" por poner", rect(cx, y + E(s, 4), wt - E(s, 130), E(s, 22)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            texto(dc, s->f.peque, tm.textoSuave, L"De pruebas que ya has hecho. Ponlas y verás qué necesitas en lo que queda.", rect(cx, y + E(s, 28), wt - E(s, 130), E(s, 40)), DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS | DT_EDITCONTROL);
            boton(s, dc, rect(x + wi - E(s, 116), y + E(s, 14), E(s, 116), E(s, 40)), L"Ponerlas", P_NOTAS_TODAS, i + 1, PRIMARIO);
        }
        for (int k = 0; k < 3 && !faltan; ++k) {
            Falta q = falta(as, METAS[k]);
            const int cx = x + (2 + k) * col;
            redondeado(dc, rect(cx - E(s, 14), y + E(s, 2), 1, E(s, 70)), 0, tm.borde);
            texto(dc, s->f.peque, tm.textoSuave, L"Para un " + metaCorta(METAS[k]), rect(cx, y, col - E(s, 10), E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            const bool cifra = q.t[0] >= L'0' && q.t[0] <= L'9';
            texto(dc, cifra ? s->f.titulo : s->f.pregunta, q.c, q.t, rect(cx, y + E(s, 20), col - E(s, 10), E(s, 36)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            if (cifra) texto(dc, s->f.mini, tm.textoSuave, col < E(s, 150) ? L"en lo que queda" : L"de media en lo que queda", rect(cx, y + E(s, 57), col - E(s, 10), E(s, 18)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
        barraNota(p, dc, rect(x, y + E(s, 98), wi, E(s, 14)), (std::size_t)i, sim ? fin : -1);
        leyendaNota(p, dc, x, y + E(s, 124), (std::size_t)i);
        const double total = as.ponderacionTotal();
        if (std::fabs(total - 100) > 0.05)
            texto(dc, s->f.peque, tm.medio, total < 100 ? L"Falta definir un " + num(100 - total, 0) + L" % de la nota" : L"Las pruebas suman un " + num(total, 0) + L" %: revisa los pesos",
                  rect(x + wi / 2, y + E(s, 124), wi / 2, E(s, 20)), DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    a.y = r.bottom + hueco;
    if (as.examenes.empty()) return a.y;

    // --- Pruebas, con un deslizador en las que quedan
    int quedan = 0;
    for (const Examen& e : as.examenes) quedan += !e.calificado;
    const int fila = E(s, 58), cab = E(s, quedan ? 72 : 50);
    r = rect(a.x, a.y, a.w, cab + (int)as.examenes.size() * fila + E(s, 10));
    tarjeta(p, dc, r);
    if (sim) {
        const std::wstring q = L"Quitar";
        enlace(p, dc, x + wi, a.y + E(s, 16), q, P_SIMULAR_LIMPIAR);
        tituloTarjeta(p, dc, rect(x, a.y + E(s, 16), wi - anchoTexto(dc, s->f.negrita, q) - E(s, 20), E(s, 26)), L"Acabarías con un " + num(fin) + L", " + gui::aW(calificacionDeNota(fin)));
    } else {
        tituloTarjeta(p, dc, rect(x, a.y + E(s, 16), wi, E(s, 26)), L"Pruebas", num(as.ponderacionTotal(), 0) + L" % definido");
    }
    if (quedan) texto(dc, s->f.peque, tm.textoSuave, L"Mueve los deslizadores, con el ratón o con las flechas, para ver con qué nota acabarías.", rect(x, a.y + E(s, 41), wi, E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    a.y += cab;
    const int xMenu = a.x + a.w - E(s, 32), wNota = E(s, 118), xNota = xMenu - E(s, 26) - wNota, wPeso = E(s, 60);
    const int xCarril = x + wi * 46 / 100, xPeso = xCarril - wPeso - E(s, 20);
    for (std::size_t j = 0; j < as.examenes.size(); ++j) {
        const Examen& e = as.examenes[j];
        const int dato = i * 100 + (int)j, cy = a.y + fila / 2;
        redondeado(dc, rect(x - E(s, 6), a.y, wi + E(s, 12), 1), 0, mezcla(tm.panel, tm.borde, 0.8));
        texto(dc, s->f.negrita, tm.texto, gui::aW(e.nombre), rect(x, cy - E(s, 21), xPeso - x - E(s, 10), E(s, 22)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        const long d = hoy.diasHasta(e.fecha);
        std::wstring cuando = mayuscula(diaCorto(e.fecha));
        if (!e.calificado) cuando += L", " + cuentaAtras(d);
        texto(dc, s->f.peque, !e.calificado && d >= 0 && d <= c.ajustes.diasDeAviso ? colorDias(d) : tm.textoSuave, cuando, rect(x, cy + E(s, 1), xPeso - x - E(s, 10), E(s, 20)),
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        RECT rn = rect(x, a.y, xPeso - x - E(s, 10), fila);
        zona(s, rn, P_PRUEBA_EDITAR, dato);
        if (!e.apuntes.empty()) anadirPista(p, rn, gui::aW(e.apuntes));
        texto(dc, s->f.texto, tm.textoSuave, num(e.ponderacion, e.ponderacion == std::floor(e.ponderacion) ? 0 : 1) + L" %", rect(xPeso, a.y, wPeso, fila), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        RECT carril = rect(xCarril, cy - E(s, 3), xNota - xCarril - E(s, 20), E(s, 6));
        const int wc = carril.right - carril.left;
        if (e.calificado) {
            redondeado(dc, carril, E(s, 3), tm.panelAlt);
            redondeado(dc, rect(carril.left, carril.top, std::max(E(s, 6), (int)(wc * e.nota / 10 * crecer(p))), E(s, 6)), E(s, 3), colorDe((std::size_t)i));
            texto(dc, s->f.pregunta, colorNota(e.nota), num(e.nota), rect(xNota, cy - E(s, 20), wNota, E(s, 24)), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            texto(dc, s->f.mini, tm.textoSuave, L"suma " + num(e.aportacion()), rect(xNota, cy + E(s, 4), wNota, E(s, 16)), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            RECT zn = rect(xNota, a.y, wNota, fila);
            accesible::describir(accesible::BOTON, L"Cambiar la nota de " + gui::aW(e.nombre) + L", ahora " + num(e.nota));
            zona(s, zn, P_NOTA, dato);
            p->pistas.push_back({zn, L"Cambiar la nota"});
        } else {
            auto it = p->simuladas.find({i, (int)j});
            const bool puesta = it != p->simuladas.end();
            const double v = puesta ? it->second : 0;
            const COLORREF col = colorDe((std::size_t)i);
            redondeado(dc, carril, E(s, 3), tm.panelAlt, mezcla(tm.panelAlt, tm.textoSuave, 0.25));
            if (puesta) redondeado(dc, rect(carril.left, carril.top, std::max(E(s, 6), (int)(wc * v / 10)), E(s, 6)), E(s, 3), mezcla(tm.panelAlt, col, 0.65));
            const int px = carril.left + (int)(wc * v / 10);
            const bool act = p->simulando == (int)j || encima(s, P_SIMULAR, dato);
            circulo(dc, px, cy, E(s, act ? 9 : 7), puesta ? col : mezcla(tm.panelAlt, tm.textoSuave, 0.45), tm.panel, (float)E(s, 2));
            if (puesta) texto(dc, s->f.mini, tm.texto, num(v, 1), rect(px - E(s, 30), cy - E(s, 27), E(s, 60), E(s, 16)), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            RECT zc = rect(carril.left - E(s, 10), cy - E(s, 16), wc + E(s, 20), E(s, 32));
            accesible::describir(accesible::DESLIZADOR, L"Y si saco en " + gui::aW(e.nombre), false, puesta ? num(v, 1) : L"sin suponer");
            zona(s, zc, P_SIMULAR, dato);
            p->deslizadores.push_back({(int)j, zc});
            boton(s, dc, rect(xNota + E(s, 6), cy - E(s, 17), wNota - E(s, 6), E(s, 34)), L"Poner nota", P_NOTA, dato);
        }
        puntos(p, dc, xMenu, cy, P_PRUEBA_MENU, dato, gui::aW(e.nombre));
        a.y += fila;
    }
    a.y = r.bottom + hueco;

    // --- Tiempo dedicado
    const plan::Actividad act = plan::actividad(c, p->resumen, as.codigo);
    const plan::Dia todo = plan::suma(act, plan::sumarDias(hoy, -20000), hoy), mes = plan::suma(act, plan::sumarDias(hoy, -27), hoy);
    if (todo.algo()) {
        r = rect(a.x, a.y, a.w, E(s, 116));
        tarjeta(p, dc, r);
        const int col = wi / 4;
        cifraSuelta(p, dc, x, a.y + E(s, 20), col, gui::aW(plan::duracion(todo.minutos)), L"Tiempo de estudio", L"desde que lo mides");
        cifraSuelta(p, dc, x + col, a.y + E(s, 20), col, gui::aW(plan::duracion(mes.minutos)), L"Últimas 4 semanas", L"");
        cifraSuelta(p, dc, x + 2 * col, a.y + E(s, 20), col, std::to_wstring(todo.respuestas), L"Preguntas respondidas", L"con el Profesor");
        cifraSuelta(p, dc, x + 3 * col, a.y + E(s, 20), col, todo.respuestas ? std::to_wstring((int)std::lround(100.0 * todo.aciertos / todo.respuestas)) + L" %" : L"–", L"Aciertos", L"");
        a.y = r.bottom + hueco;
    }
    return a.y;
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
        for (std::size_t i : asignaturasDe(c, k == 0 ? plan::cuatriActual(c, hoy) : 3 - plan::cuatriActual(c, hoy), false)) {
            const Asignatura& q = c.asignaturas[i];
            if (p->cuatri && q.cuatri != p->cuatri) continue;
            v.push_back(i);
            if (q.tieneNotas()) {
                suma += q.notaAcumulada() * q.creditos;
                creditos += q.creditos;
            }
        }
    std::wstring sub = creditos ? L"Media acumulada de " + num(suma / creditos) + L" en " + std::to_wstring(creditos) + L" créditos con nota." : L"Aún no hay ninguna nota puesta.";
    a.y += cabeceraPantalla(p, dc, a, L"Notas", sub);

    const int x = a.x + E(s, 22), wi = a.w - E(s, 44);
    if (!pend.empty()) {
        const int fila = E(s, 50);
        RECT r = rect(a.x, a.y, a.w, E(s, 56) + (int)pend.size() * fila + E(s, 8));
        tarjeta(p, dc, r);
        tituloTarjeta(p, dc, rect(x, a.y + E(s, 16), wi, E(s, 26)), pend.size() == 1 ? L"Hay 1 prueba hecha sin nota" : L"Hay " + std::to_wstring(pend.size()) + L" pruebas hechas sin nota");
        if (pend.size() > 1) {
            const int wt = anchoBoton(p, dc, L"Ponerlas todas");
            boton(s, dc, rect(x + wi - wt, a.y + E(s, 11), wt, E(s, 36)), L"Ponerlas todas", P_NOTAS_TODAS, 0, PRIMARIO);
        }
        a.y += E(s, 54);
        for (const plan::Prueba& q : pend) {
            const Asignatura& as = c.asignaturas[q.asignatura];
            const Examen& e = as.examenes[q.examen];
            const int dato = (int)q.asignatura * 100 + (int)q.examen, wb = E(s, 118);
            redondeado(dc, rect(x, a.y, wi, 1), 0, mezcla(tm.panel, tm.borde, 0.8));
            redondeado(dc, rect(x, a.y + E(s, 9), E(s, 3), fila - E(s, 18)), E(s, 1), colorDe(q.asignatura));
            texto(dc, s->f.negrita, tm.texto, gui::aW(e.nombre) + L" de " + gui::aW(as.codigo), rect(x + E(s, 14), a.y, wi * 36 / 100, fila), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            const std::wstring vale = L"ale el " + num(e.ponderacion, 0) + L" %";
            const int wt = wi * 64 / 100 - wb - E(s, 40);
            std::wstring detalle = mayuscula(diaCorto(e.fecha)) + L", " + cuentaAtras(q.dias) + L". V" + vale;
            if (anchoTexto(dc, s->f.texto, detalle) > wt) detalle = mayuscula(cuentaAtras(q.dias)) + L", v" + vale;
            texto(dc, s->f.texto, tm.textoSuave, detalle, rect(x + E(s, 24) + wi * 36 / 100, a.y, wt, fila), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            boton(s, dc, rect(x + wi - wb, a.y + E(s, 8), wb, E(s, 34)), L"Poner nota", P_NOTA, dato);
            a.y += fila;
        }
        a.y = r.bottom + E(s, 24);
    }
    if (c.asignaturas.empty()) {
        RECT r = rect(a.x, a.y, a.w, E(s, 220));
        tarjeta(p, dc, r);
        vacio(p, dc, {r.left, r.top, r.right, r.bottom - E(s, 56)}, L"Aquí irán tus notas", L"Añade asignaturas y sus pruebas para ver qué necesitas en cada una.");
        const int wn = anchoBoton(p, dc, L"Nueva asignatura") + E(s, 10);
        boton(s, dc, rect(a.x + (a.w - wn) / 2, r.bottom - E(s, 66), wn, E(s, 40)), L"Nueva asignatura", P_ASIG_NUEVA, 0, PRIMARIO);
        return r.bottom;
    }

    // --- Que necesitas en cada una
    filtroCuatri(p, dc, a.x, a.y);
    a.y += E(s, 46);
    const int fila = E(s, 56), cab = E(s, 56), wm = E(s, 82), wAc = E(s, 76);
    RECT r = rect(a.x, a.y, a.w, cab + std::max(1, (int)v.size()) * fila + E(s, 10));
    tarjeta(p, dc, r);
    const int xm = x + wi - 3 * wm, xa = xm - wAc - E(s, 14), wn = std::min(E(s, 250), (xa - x) * 45 / 100), xb = x + wn + E(s, 14);
    auto titulo = [&](int xx, int w, const std::wstring& t, UINT al) { texto(dc, s->f.mini, tm.textoSuave, t, rect(xx, a.y + E(s, 28), w, E(s, 20)), al | DT_VCENTER | DT_SINGLELINE); };
    titulo(x, wn, L"Asignatura", DT_LEFT);
    titulo(xb, E(s, 160), L"Nota sobre 10", DT_LEFT);
    titulo(xa, wAc, L"Llevas", DT_RIGHT);
    texto(dc, s->f.mini, tm.textoSuave, L"Media que necesitas en lo que queda", rect(xm - E(s, 40), a.y + E(s, 9), 3 * wm + E(s, 40), E(s, 18)), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    for (int k = 0; k < 3; ++k) titulo(xm + k * wm, wm, L"para un " + metaCorta(METAS[k]), DT_RIGHT);
    a.y += cab;
    for (std::size_t i : v) {
        const Asignatura& as = c.asignaturas[i];
        const int cy = a.y + fila / 2;
        redondeado(dc, rect(x, a.y, wi, 1), 0, mezcla(tm.panel, tm.borde, 0.8));
        if (encima(s, P_ASIG_VER, (int)i * 100)) redondeado(dc, rect(a.x + E(s, 6), a.y + E(s, 2), a.w - E(s, 12), fila - E(s, 3)), E(s, 9), mezcla(tm.panel, tm.panelAlt, 0.7));
        redondeado(dc, rect(x, cy - E(s, 15), E(s, 3), E(s, 30)), E(s, 1), colorDe(i));
        texto(dc, s->f.negrita, tm.texto, gui::aW(as.codigo), rect(x + E(s, 14), cy - E(s, 20), wn - E(s, 14), E(s, 21)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        texto(dc, s->f.mini, tm.textoSuave, gui::aW(as.nombre), rect(x + E(s, 14), cy + E(s, 1), wn - E(s, 14), E(s, 18)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (as.examenes.empty()) {
            texto(dc, s->f.peque, tm.textoSuave, L"Sin pruebas todavía", rect(xb, a.y, xa - xb, fila), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else {
            barraNota(p, dc, rect(xb, cy - E(s, 5), xa - xb - E(s, 4), E(s, 10)), i);
            texto(dc, s->f.pregunta, as.tieneNotas() ? tm.texto : tm.textoSuave, as.tieneNotas() ? num(as.notaAcumulada()) : L"–", rect(xa, a.y, wAc, fila), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            const int faltan = sinPoner(as);
            if (faltan) texto(dc, s->f.negrita, tm.medio, faltanNotas(faltan) + L" por poner", rect(xm, a.y, 3 * wm, fila), DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            for (int k = 0; k < 3 && !faltan; ++k) {
                Falta q = falta(as, METAS[k]);
                texto(dc, s->f.negrita, q.c, q.t, rect(xm + k * wm, a.y, wm, fila), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            }
        }
        accesible::describir(accesible::BOTON, leida(as, c.ajustes.notaObjetivo));
        zona(s, rect(a.x + E(s, 6), a.y, a.w - E(s, 12), fila), P_ASIG_VER, (int)i * 100);
        a.y += fila;
    }
    if (v.empty()) texto(dc, s->f.texto, tm.textoSuave, L"No hay asignaturas en este cuatrimestre.", rect(x, a.y, wi, fila), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    a.y = r.bottom + E(s, 12);
    texto(dc, s->f.peque, tm.textoSuave, L"Color: conseguido. Tenue: en juego. Gris: perdido. La raya marca tu objetivo, un " + metaCorta(c.ajustes.notaObjetivo) + L".", rect(a.x, a.y, a.w, E(s, 22)),
          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    return a.y + E(s, 22);
}

// ================================================================ acciones

bool notasAccion(Panel* p, int accion, int dato) {
    const Curso& c = app::curso();
    const int i = dato / 100, j = dato % 100;
    const bool hayPrueba = dato >= 0 && i < (int)c.asignaturas.size() && j < (int)c.asignaturas[(std::size_t)i].examenes.size();
    switch (accion) {
        case P_ASIG_NUEVA: app::nuevaAsignatura(); return true;
        case P_ASIG_VER: if (i < (int)c.asignaturas.size()) irA(S_ASIGNATURAS, i); return true;
        case P_ASIG_VOLVER: irA(S_ASIGNATURAS); return true;
        case P_ASIG_MENU:
            abrirMenu(p, p->raton, dato, {{L"Editar", P_ASIG_EDITAR, dato, false}, {L"Nueva prueba", P_PRUEBA_NUEVA, dato, false}, {L"Estudiar con el Profesor", P_PROFESOR, dato, false},
                                          {L"Abrir el temario", P_CARPETA, dato * 10 + 1, false}, {L"Abrir las prácticas", P_CARPETA, dato * 10 + 2, false},
                                          {L"Duplicar", P_ASIG_DUPLICAR, dato, false}, {L"Borrar", P_ASIG_BORRAR, dato, true}});
            return true;
        case P_ASIG_EDITAR: app::editarAsignatura(dato); return true;
        case P_ASIG_DUPLICAR: app::duplicarAsignatura(dato); return true;
        case P_ASIG_BORRAR: app::borrarAsignatura(dato); return true;
        case P_CARPETA: app::abrirCarpeta(dato / 10, dato % 10); return true;
        case P_PRUEBA_NUEVA: app::nuevaPrueba(dato, plan::soloDia(Fecha::hoy())); return true;
        case P_PRUEBA_MENU: {
            if (!hayPrueba) return true;
            const bool con = c.asignaturas[(std::size_t)i].examenes[(std::size_t)j].calificado;
            std::vector<OpcionMenu> m = {{con ? L"Cambiar la nota" : L"Poner nota", P_NOTA, dato, false}};
            if (con) m.push_back({L"Quitar la nota", P_NOTA_QUITAR, dato, false});
            m.push_back({L"Editar", P_PRUEBA_EDITAR, dato, false});
            m.push_back({L"Duplicar", P_PRUEBA_DUPLICAR, dato, false});
            m.push_back({L"Borrar", P_PRUEBA_BORRAR, dato, true});
            abrirMenu(p, p->raton, dato, m);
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
        case P_SIMULAR_PASO: {
            double& v = p->simuladas[{dato / 2 / 100, dato / 2 % 100}];
            v = std::max(0.0, std::min(10.0, std::floor(v * 2 + (dato % 2 ? 1 : -1) + 0.5) / 2));
            return true;
        }
        case P_SIMULAR: {  // con Intro: medio punto mas cada vez
            double& v = p->simuladas[{i, j}];
            v = v >= 10 ? 0 : std::min(10.0, v + 0.5);
            return true;
        }
        case P_SIMULAR_LIMPIAR: p->simuladas.clear(); return true;
        case P_CUATRI: p->cuatri = dato; return true;
        default: return false;
    }
}

// Los deslizadores del simulador.
bool notasRaton(Panel* p, UINT msg, POINT pt) {
    if (p->seccion != S_ASIGNATURAS || p->asignatura < 0) return false;
    Estado* s = &p->ui;
    auto poner = [&]() {
        for (const auto& d : p->deslizadores)
            if (d.first == p->simulando) {
                const int izq = d.second.left + E(s, 10), ancho = std::max(1, (int)(d.second.right - d.second.left) - 2 * E(s, 10));
                double v = std::max(0.0, std::min(10.0, 10.0 * (pt.x - izq) / ancho));
                p->simuladas[{p->asignatura, p->simulando}] = std::floor(v * 10 + 0.5) / 10;
            }
        InvalidateRect(s->ventana, NULL, FALSE);
    };
    if (msg == WM_LBUTTONDOWN) {
        if (!PtInRect(&s->cuerpo, pt)) return false;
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
    if (msg == WM_MOUSEMOVE) {
        poner();
        return true;
    }
    if (msg == WM_LBUTTONUP) {
        p->simulando = -1;
        ReleaseCapture();
        InvalidateRect(s->ventana, NULL, FALSE);
        return true;
    }
    return false;
}

}  // namespace panel
