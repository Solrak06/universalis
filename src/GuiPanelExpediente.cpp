// GuiPanelExpediente.cpp - El expediente de la carrera: creditos, media y con que nota se acabaria.
#include "PanelUi.hpp"

#include <algorithm>
#include <cmath>

#include "Expediente.hpp"

namespace panel {

namespace {

// Los creditos de toda la carrera en una sola linea, un tramo por curso.
int barraCarrera(Panel* p, HDC dc, int x, int y, int w, const expediente::Resumen& r) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const int total = std::max(app::curso().creditosCarrera, r.superados), alto = E(s, 14);
    rellenar(dc, rect(x, y, w, alto), mezcla(tm.fondo, tm.texto, 0.10));
    int xi = x;
    for (std::size_t i = 0; i < r.cursos.size(); ++i) {
        const expediente::Curso1& q = r.cursos[i];
        const int wq = (int)((long long)w * q.creditos * crecer(p) / std::max(1, total));
        if (wq < 1) continue;
        const RECT t = rect(xi, y, std::max(1, wq - E(s, 2)), alto);
        rellenar(dc, t, mezcla(tm.fondo, tm.acento, i % 2 ? 0.62 : 0.95));
        anadirPista(s, rect(xi, y - E(s, 8), wq, alto + E(s, 16)), (q.anio > 0 ? std::to_wstring(q.anio) + L".º curso: " : L"Este curso: ") + plural(q.creditos, L"crédito", L"créditos") + (q.media >= 0 ? L", media " + num(q.media) : L""));
        xi += wq;
    }
    return y + alto;
}

// La nota de cada curso, unida: se ve si vas a mas o a menos.
int lineaCursos(Panel* p, HDC dc, int x, int y, int w, const expediente::Resumen& r) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    std::vector<const expediente::Curso1*> v;
    for (const expediente::Curso1& q : r.cursos)
        if (q.media >= 0) v.push_back(&q);
    if (v.size() < 2) return y;
    const int alto = E(s, 120), pie = altoDeLetra(dc, s->f.peque) + E(s, 6), paso = w / (int)v.size();
    double lo = 10, hi = 0;
    for (const auto* q : v) lo = std::min(lo, q->media), hi = std::max(hi, q->media);
    lo = std::max(0.0, std::floor(lo - 0.6));
    hi = std::min(10.0, std::ceil(hi + 0.4));
    auto yDe = [&](double n) { return (float)(y + E(s, 22) + (alto - E(s, 30)) * (hi - n) / std::max(0.5, hi - lo)); };
    for (std::size_t i = 0; i < v.size(); ++i) {
        const float cx = (float)(x + paso * (int)i + paso / 2), cy = yDe(v[i]->media);
        if (i) linea(dc, (float)(x + paso * (int)(i - 1) + paso / 2), yDe(v[i - 1]->media), cx, cy, mezcla(tm.fondo, tm.acento, 0.6), std::max(1.5f, (float)s->factor * 1.6f));
    }
    for (std::size_t i = 0; i < v.size(); ++i) {
        const int cx = x + paso * (int)i + paso / 2, cy = (int)yDe(v[i]->media);
        circulo(dc, cx, cy, E(s, 5), tm.acento, tm.fondo, (float)E(s, 2));
        texto(dc, s->f.negrita, tm.texto, num(v[i]->media), rect(cx - paso / 2, cy - E(s, 28), paso, E(s, 20)), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s->f.peque, tm.textoSuave, v[i]->anio > 0 ? std::to_wstring(v[i]->anio) + L".º" : L"Este curso", rect(cx - paso / 2, y + alto, paso, pie), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    return y + alto + pie;
}

}  // namespace

int pintarExpediente(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const expediente::Resumen r = expediente::resumen(c);
    const int falta = std::max(0, c.creditosCarrera - r.superados);
    const std::wstring nueva = L"Añadir asignatura";
    const int wb = anchoBoton(p, dc, nueva, true), wp = anchoBoton(p, dc, L"Pegar notas");
    const bool vacia = c.cursadas.empty() && !r.superados;
    botonIcono(s, dc, rect(a.x + a.w - wb, a.y + E(s, 2), wb, E(s, 38)), "plus", nueva, P_CURSADA_NUEVA, 0, vacia ? SECUNDARIO : PRIMARIO);
    if (!vacia) boton(s, dc, rect(a.x + a.w - wb - wp - E(s, 8), a.y + E(s, 2), wp, E(s, 38)), L"Pegar notas", P_CURSADAS_PEGAR);
    if (!vacia) anadirPista(s, rect(a.x + a.w - wb - wp - E(s, 8), a.y + E(s, 2), wp, E(s, 38)), L"Copia la tabla de tu expediente y pégala: nombre, créditos y nota en cada línea");
    a.y += cabeceraPantalla(p, dc, a, L"Expediente", c.cursadas.empty() && !r.superados ? L"Las asignaturas que ya has superado y la nota con la que acabarás." : falta ? L"Te quedan " + plural(falta, L"crédito", L"créditos") + L" para acabar la carrera." : L"Tienes todos los créditos de la carrera.",
                            wb + wp + E(s, 24));
    if (c.cursadas.empty() && !r.superados)
        return nada(p, dc, a, L"Empieza por los cursos anteriores", L"Añade lo que ya has aprobado, una a una o pegando la tabla de tu expediente. Lo de este curso entra solo cuando tenga puestas todas sus notas.", L"Pegar notas", P_CURSADAS_PEGAR);

    a.y = barraCarrera(p, dc, a.x, a.y, a.w, r) + E(s, 10);
    const std::wstring tt = L"Cambiar los créditos de la carrera";
    texto(dc, s->f.peque, tm.textoSuave, std::to_wstring(r.superados) + L" de " + std::to_wstring(c.creditosCarrera) + L" créditos", rect(a.x, a.y, a.w / 2, E(s, 22)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    enlace(s, dc, a.x + a.w, a.y - E(s, 3), tt, P_CARRERA);
    a.y += E(s, 42);
    std::vector<Cifra> v = {{r.media >= 0 ? num(r.media) : L"–", L"Nota media", r.media >= 0 ? gui::aW(calificacionDeNota(r.media)) : L"Sin notas"},
                            {r.media4 >= 0 ? num(r.media4) : L"–", L"Sobre 4", L"la que piden algunas becas"},
                            {num(100.0 * r.superados / std::max(1, c.creditosCarrera), 0) + L" %", L"De la carrera", plural(r.superados, L"crédito", L"créditos")}};
    if (r.matriculas) v.push_back({std::to_wstring(r.matriculas), r.matriculas == 1 ? L"Matrícula de honor" : L"Matrículas de honor", L""});
    a.y = filaCifras(p, dc, a.x, a.y, a.w, v) + E(s, 34);

    // --- Con que nota acabarias
    if (falta && r.media >= 0) {
        a.y = cabeza(s, dc, a.x, a.y, a.w, L"¿Con qué nota acabarás?") + E(s, 20);
        const double fin = expediente::mediaFinal(c, p->supuesta);
        const bool dos = a.w >= E(s, 720);
        const int wi = dos ? a.w * 54 / 100 : a.w;
        texto(dc, s->f.texto, tm.textoSuave, L"Si en lo que falta sacas un " + num(p->supuesta, 1) + L" de media", rect(a.x, a.y, wi, E(s, 24)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        const RECT carril = rect(a.x, a.y + E(s, 46), wi - E(s, 20), E(s, 4));
        const int wc = carril.right - carril.left, px = carril.left + (int)(wc * p->supuesta / 10), cy = carril.top + E(s, 2);
        const bool act = p->simulando == 100 || encima(s, P_SUPUESTA);
        redondeado(dc, carril, E(s, 2), mezcla(tm.fondo, tm.texto, 0.14));
        redondeado(dc, rect(carril.left, carril.top, px - carril.left, E(s, 4)), E(s, 2), tm.acento);
        circulo(dc, px, cy, E(s, act ? 9 : 7), tm.acento, tm.fondo, (float)E(s, 2));
        const RECT z = rect(carril.left - E(s, 10), cy - E(s, 16), wc + E(s, 20), E(s, 32));
        accesible::describir(accesible::DESLIZADOR, L"Nota media en lo que falta", false, num(p->supuesta, 1));
        zona(s, z, P_SUPUESTA, 1);
        p->deslizadores.push_back({100, z});
        for (const int n : {5, 6, 7, 8, 9, 10}) {
            accesible::Callado callado;
            texto(dc, s->f.mini, tm.textoSuave, std::to_wstring(n), rect(carril.left + wc * n / 10 - E(s, 14), cy + E(s, 12), E(s, 28), E(s, 18)), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        const int he = altoDeLetra(dc, s->f.enorme), xd = dos ? a.x + wi + E(s, 40) : a.x, yd = dos ? a.y : a.y + E(s, 92);
        texto(dc, s->f.texto, tm.textoSuave, L"Acabarías con un", rect(xd, yd, E(s, 200), E(s, 24)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s->f.enorme, tm.texto, num(fin), rect(xd, yd + E(s, 24), E(s, 160), he), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        // Y al reves: que hace falta para cada meta
        int xm = xd + E(s, 160), ym = yd;
        for (const double m : {7.0, 8.0, 9.0}) {
            if (xm + E(s, 90) > a.x + a.w) break;
            const double n = expediente::hacenFalta(c, m);
            cifraSuelta(p, dc, xm, ym, E(s, 90), n > 10 ? L"No llega" : n <= 5 ? L"Basta un 5" : necesita(n), L"Para un " + metaCorta(m), L"");
            xm += E(s, 96);
        }
        a.y = std::max(a.y + E(s, 92), yd + E(s, 24) + he) + E(s, 30);
    }

    // --- Las asignaturas, por curso
    if (r.cursos.size() > 2) {
        a.y = cabeza(s, dc, a.x, a.y, a.w, L"Curso a curso") + E(s, 12);
        a.y = lineaCursos(p, dc, a.x, a.y, std::min(a.w, E(s, 640)), r) + E(s, 34);
    }
    std::vector<int> anios;
    for (const Cursada& q : c.cursadas)
        if (std::find(anios.begin(), anios.end(), q.anio) == anios.end()) anios.push_back(q.anio);
    std::sort(anios.begin(), anios.end(), [](int q, int w) { return q > w; });
    for (const int anio : anios) {
        std::wstring dato;
        for (const expediente::Curso1& q : r.cursos)
            if (q.anio == anio) dato = plural(q.creditos, L"crédito", L"créditos") + (q.media >= 0 ? L", media " + num(q.media) : L"");
        const int y0 = a.y;
        a.y = cabeza(s, dc, a.x, a.y, a.w, std::to_wstring(anio) + L".º curso");
        texto(dc, s->f.texto, tm.textoSuave, dato, rect(a.x + a.w / 2, y0, a.w / 2, altoDeLetra(dc, s->f.subtitulo)), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        for (std::size_t i = 0; i < c.cursadas.size(); ++i) {
            const Cursada& q = c.cursadas[i];
            if (q.anio != anio) continue;
            Fila f;
            f.t = gui::aW(q.nombre);
            f.dato = q.nota < 0 ? L"Superada" : num(q.nota) + (q.matricula ? L", matrícula" : L"");
            f.cDato = q.nota >= 0 ? (q.matricula ? tm.ok : tm.texto) : tm.textoSuave;
            f.sub = plural(q.creditos, L"crédito", L"créditos") + (q.nota >= 0 ? L", " + gui::aW(calificacionDeNota(q.nota)) : L"");
            f.accion = P_CURSADA;
            f.dato_ = (int)i;
            fila(p, dc, a.x, a.y, a.w, f, E(s, 38));
            puntos(p, dc, a.x + a.w - E(s, 14), a.y + E(s, ALTO_FILA) / 2, P_CURSADA_MENU, (int)i, gui::aW(q.nombre));
            a.y += E(s, ALTO_FILA);
        }
        a.y += E(s, 30);
    }
    // Las de este curso ya terminadas cuentan solas; se ofrece pasarlas a su curso
    std::vector<std::size_t> cerradas;
    for (std::size_t i = 0; i < c.asignaturas.size(); ++i)
        if (expediente::cerrada(c.asignaturas[i])) cerradas.push_back(i);
    if (!cerradas.empty()) {
        a.y = cabeza(s, dc, a.x, a.y, a.w, L"De este curso, ya cerradas");
        for (const std::size_t i : cerradas) {
            const Asignatura& q = c.asignaturas[i];
            Fila f;
            f.t = gui::aW(q.nombre);
            f.sub = plural(q.creditos, L"crédito", L"créditos") + L", " + gui::aW(calificacionDeNota(q.notaAcumulada()));
            f.dato = num(q.notaAcumulada());
            f.cDato = q.notaAcumulada() < 5 ? tm.mal : tm.texto;
            f.c = colorDe(i);
            f.accion = P_ASIG_VER;
            f.dato_ = (int)i * 100;
            fila(p, dc, a.x, a.y, a.w, f);
            a.y += E(s, ALTO_FILA);
        }
        a.y += E(s, 10);
    }
    return a.y;
}

bool expedienteAccion(Panel* p, int accion, int dato) {
    Estado* s = &p->ui;
    Curso& c = app::curso();
    const bool hay = dato >= 0 && dato < (int)c.cursadas.size();
    switch (accion) {
        case P_CURSADA_NUEVA: app::editarCursada(-1); return true;
        case P_CURSADA: if (hay) app::editarCursada(dato); return true;
        case P_CURSADA_MENU:
            if (hay) abrirMenu(s, {{L"Editar", P_CURSADA, dato, false}, {L"Borrar", P_CURSADA_BORRAR, dato, true}});
            return true;
        case P_CURSADA_BORRAR:
            if (hay) c.cursadas.erase(c.cursadas.begin() + dato), app::guardar(L"Asignatura quitada del expediente");
            return true;
        case P_CURSADAS_PEGAR: app::pegarExpediente(); return true;
        case P_CARRERA: app::editarCarrera(); return true;
        case P_SUPUESTA:
            p->supuesta = std::max(5.0, std::min(10.0, p->supuesta + (dato < 0 ? -0.5 : 0.5)));
            repintar(s);
            return true;
        default: return false;
    }
}

}  // namespace panel
