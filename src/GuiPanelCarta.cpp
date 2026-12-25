// GuiPanelCarta.cpp - La carta del cuatrimestre: el gesto de firma de Universalis.
//
// Como en un atlas celeste: a lo ancho, las semanas; una fila por asignatura. Cada prueba es una estrella:
// cuanto mas pesa, mas grande; llena si ya tiene nota y hueca si aun no; mas arriba cuanto mejor ha salido.
// Las de una asignatura van unidas en su constelacion, y la linea vertical es hoy.
#include "PanelUi.hpp"

#include <algorithm>
#include <cmath>

namespace panel {

int pintarCarta(Panel* p, HDC dc, Area a, int altoFila) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    const bool sola = s->seccion == S_FICHA;

    // --- Que asignaturas y entre que dias
    std::vector<std::size_t> v;
    int cuatri = plan::cuatriActual(c, hoy);
    if (sola) {
        v.push_back((std::size_t)p->asignatura);
        cuatri = c.asignaturas[v[0]].cuatri;
    } else {
        for (int k = 0; k < 2 && v.empty(); ++k) {
            if (k) cuatri = 3 - cuatri;
            for (std::size_t i : asignaturasDe(c, cuatri, false))
                if (!c.asignaturas[i].examenes.empty()) v.push_back(i);
        }
    }
    long desde = 0, hasta = 0;
    for (std::size_t i : v)
        for (const Examen& e : c.asignaturas[i].examenes) {
            const long d = e.fecha.numeroDeDia();
            desde = desde ? std::min(desde, d) : d;
            hasta = std::max(hasta, d);
        }
    if (!desde) return a.y;
    const Periodo per = plan::periodoDeClases(c, cuatri, desdeNumero(desde));
    const long finClases = per.hasta.numeroDeDia(), nHoy = hoy.numeroDeDia();
    if (per.desde.numeroDeDia() < desde && desde - per.desde.numeroDeDia() < 60) desde = per.desde.numeroDeDia();
    if (nHoy >= desde - 21 && nHoy < desde) desde = nHoy;
    if (nHoy > hasta && nHoy <= hasta + 21) hasta = nHoy;
    desde -= 4;
    hasta += 6;

    // --- El papel de la carta
    const int regla = altoDeLetra(dc, s->f.mini) + E(s, 14), wCod = sola ? E(s, 20) : E(s, 92), pad = E(s, 10);
    const int fila = sola ? E(s, 88) : altoFila, alto = regla + pad + (int)v.size() * fila + pad;
    const RECT papel = rect(a.x, a.y, a.w, alto);
    const COLORREF base = tm.oscuro ? mezcla(tm.fondo, RGB(0, 0, 0), 0.32) : mezcla(tm.fondo, RGB(255, 255, 255), 0.75);
    redondeado(dc, papel, E(s, 6), base, mezcla(base, tm.texto, tm.oscuro ? 0.13 : 0.16));
    const int x0 = a.x + wCod, x1 = a.x + a.w - E(s, 18), y0 = a.y + regla, y1 = a.y + alto;
    auto xDe = [&](long d) { return x0 + (float)((d - desde) * (double)(x1 - x0) / std::max(1L, hasta - desde)); };
    const COLORREF tinta = mezcla(base, tm.texto, tm.oscuro ? 0.62 : 0.68), trazo = mezcla(base, tm.texto, tm.oscuro ? 0.10 : 0.11), trazoMes = mezcla(base, tm.texto, tm.oscuro ? 0.24 : 0.26);

    // --- Semanas, meses y epoca de examenes
    {
        accesible::Callado callado;
        if (finClases > desde && finClases < hasta) {
            const int xf = (int)xDe(finClases + 1);
            rellenar(dc, rect(xf, y0, a.x + a.w - 1 - xf, y1 - y0 - 1), mezcla(base, tm.texto, tm.oscuro ? 0.035 : 0.03));
        }
        for (long d = desde; d <= hasta; ++d) {
            const Fecha f = desdeNumero(d);
            const float x = xDe(d);
            if (f.dia == 1) linea(dc, x, (float)a.y + E(s, 6), x, (float)y1 - 1, trazoMes, 1);
            else if (f.diaSemana() == 0) linea(dc, x, (float)y0, x, (float)y1 - 1, trazo, 1);
        }
        const int wHoy = anchoTexto(dc, s->f.mini, L"Hoy") + E(s, 14), xHoy = nHoy >= desde && nHoy <= hasta ? (int)xDe(nHoy) - wHoy / 2 : a.x + a.w;
        for (long d = desde; d <= hasta; ++d) {  // el nombre del mes, donde empieza lo que se ve de el
            const Fecha f = desdeNumero(d);
            if (d != desde && f.dia != 1) continue;
            const int x = (int)xDe(d) + E(s, 7), quedan = Fecha::diasEnMes(f.anio, f.mes) - f.dia + 1, libre = (int)(xDe(std::min(hasta, d + quedan)) - xDe(d)) - E(s, 9);
            const int w = xHoy > x ? std::min(libre, xHoy - x - E(s, 3)) : xHoy + wHoy > x ? 0 : libre;  // sin meterse debajo de «Hoy»
            const std::wstring largo = mayuscula(gui::aW(Fecha::nombreMes(f.mes))), t = anchoTexto(dc, s->f.mini, largo) <= w ? largo : largo.substr(0, 3);
            if (anchoTexto(dc, s->f.mini, t) <= w) texto(dc, s->f.mini, tinta, t, rect(x, a.y, w, regla), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
        linea(dc, (float)a.x + 1, (float)y0, (float)a.x + a.w - 1, (float)y0, trazoMes, 1);
    }

    // --- Hoy
    const COLORREF meridiano = tm.oscuro ? mezcla(tm.acento, RGB(255, 255, 255), 0.35) : tm.acento;
    if (nHoy >= desde && nHoy <= hasta) {
        const float x = xDe(nHoy);
        linea(dc, x, (float)a.y + E(s, 5), x, (float)y1 - E(s, 5), meridiano, (float)std::max(1, E(s, 2) * 3 / 4));
        accesible::Callado callado;
        const std::wstring t = L"Hoy";
        const int w = anchoTexto(dc, s->f.mini, t) + E(s, 14), h = regla - E(s, 10), xt = std::max(a.x + E(s, 4), std::min(a.x + a.w - w - E(s, 4), (int)x - w / 2));
        redondeado(dc, rect(xt, a.y + E(s, 5), w, h), E(s, 4), meridiano);
        texto(dc, s->f.mini, gui::tintaSobre(meridiano), t, rect(xt, a.y + E(s, 5), w, h), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    // --- Las constelaciones
    struct Estrella { float x, y; int r, dato; bool nota; COLORREF c; long dias; };
    std::vector<Estrella> todas;
    const double k = crecer(p);
    for (std::size_t n = 0; n < v.size(); ++n) {
        const Asignatura& as = c.asignaturas[v[n]];
        const int yf = y0 + pad + (int)n * fila, cy = yf + fila / 2;
        const COLORREF col = colorDe(v[n]);
        if (!sola) {
            const RECT rc = rect(a.x + E(s, 14), yf, wCod - E(s, 22), fila);
            const bool h = encima(s, P_ASIG_VER, (int)v[n] * 100);
            texto(dc, s->f.peque, h ? tm.texto : tinta, gui::aW(as.codigo), rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            accesible::describir(accesible::BOTON, gui::aW(as.nombre) + L", " + plural((int)as.examenes.size(), L"prueba", L"pruebas"));
            zona(s, rect(a.x, yf, wCod, fila), P_ASIG_VER, (int)v[n] * 100);
            anadirPista(s, rect(a.x, yf, wCod, fila), gui::aW(as.nombre));
        }
        std::vector<Estrella> suyas;
        for (std::size_t j = 0; j < as.examenes.size(); ++j) {
            const Examen& e = as.examenes[j];
            const double amplitud = fila * (sola ? 0.30 : 0.26), sube = e.calificado ? (e.nota - 5) / 5 : 0;
            const int r = std::max(E(s, 3), std::min(E(s, sola ? 11 : 8), (int)std::lround(E(s, 2) + std::sqrt(std::max(0.0, e.ponderacion)) * E(s, sola ? 13 : 9) / 10.0)));
            suyas.push_back({xDe(e.fecha.numeroDeDia()), (float)(cy - amplitud * sube * k), r, (int)v[n] * 100 + (int)j, e.calificado, col, hoy.diasHasta(e.fecha)});
        }
        std::stable_sort(suyas.begin(), suyas.end(), [](const Estrella& q, const Estrella& w) { return q.x < w.x; });
        for (std::size_t j = 1; j < suyas.size(); ++j) {
            const Estrella &u = suyas[j - 1], &w = suyas[j];
            const float dx = w.x - u.x, dy = w.y - u.y, largo = std::sqrt(dx * dx + dy * dy), m1 = (float)(u.r + E(s, 4)), m2 = (float)(w.r + E(s, 4));
            if (largo > m1 + m2) linea(dc, u.x + dx * m1 / largo, u.y + dy * m1 / largo, w.x - dx * m2 / largo, w.y - dy * m2 / largo, mezcla(base, col, w.nota ? 0.62 : 0.34), std::max(1.0f, (float)s->factor));
        }
        todas.insert(todas.end(), suyas.begin(), suyas.end());
    }
    int proxima = -1;  // la que lleva su nombre escrito
    for (std::size_t i = 0; i < todas.size(); ++i)
        if (!todas[i].nota && todas[i].dias >= 0 && (proxima < 0 || todas[i].dias < todas[(std::size_t)proxima].dias)) proxima = (int)i;
    for (std::size_t i = 0; i < todas.size(); ++i) {
        const Estrella& q = todas[i];
        const Examen& e = c.asignaturas[(std::size_t)q.dato / 100].examenes[(std::size_t)q.dato % 100];
        const bool h = encima(s, P_ESTRELLA, q.dato);
        const int x = (int)std::lround(q.x), y = (int)std::lround(q.y);
        if (h || (int)i == proxima) circulo(dc, x, y, q.r + E(s, 5), base, mezcla(base, q.c, h ? 0.9 : 0.6), (float)std::max(1, E(s, 1)));
        if (q.nota) {
            circulo(dc, x, y, q.r, q.c);
        } else {
            const bool espera = q.dias < 0;  // hecha y sin nota: la que pide que la mires
            circulo(dc, x, y, q.r, base, espera ? tm.medio : q.c, std::max(1.5f, (float)s->factor * 1.6f));
        }
        const RECT z = rect(x - q.r - E(s, 7), y - q.r - E(s, 7), 2 * (q.r + E(s, 7)), 2 * (q.r + E(s, 7)));
        accesible::describir(accesible::NADA);
        zona(s, z, P_ESTRELLA, q.dato);
        anadirPista(s, z, gui::aW(e.nombre) + L" de " + gui::aW(c.asignaturas[(std::size_t)q.dato / 100].codigo) + L", " + num(e.ponderacion, 0) + L" %\n" + mayuscula(diaCorto(e.fecha)) + L", " +
                              (q.nota ? L"nota " + num(e.nota) : cuentaAtras(q.dias) + (q.dias < 0 ? L", sin nota" : L"")));
    }
    // Los nombres, donde no pisen a otra estrella ni a otro nombre: a un lado o al otro y, si hace falta, algo mas arriba o mas abajo
    std::vector<RECT> puestos;
    auto rotular = [&](const Estrella& q, const std::wstring& t) {
        accesible::Callado callado;
        const int w = anchoTexto(dc, s->f.mini, t), h = altoDeLetra(dc, s->f.mini), m = q.r + E(s, 9);
        for (const int baja : {0, -h * 3 / 5, h * 3 / 5, -h, h, -h * 8 / 5, h * 8 / 5})
            for (int lado = 0; lado < 2; ++lado) {
                const int x = lado ? (int)q.x - m - w : (int)q.x + m, y = (int)q.y - h / 2 + baja;
                if (x < x0 || x + w > a.x + a.w - E(s, 6) || y < y0 + 2 || y + h > y1 - 2) continue;
                const RECT r = rect(x - E(s, 3), y, w + E(s, 6), h);
                bool pisa = false;
                for (const Estrella& o : todas)
                    if (&o != &q && o.x + o.r > r.left && o.x - o.r < r.right && o.y + o.r > y + E(s, 3) && o.y - o.r < y + h - E(s, 3)) pisa = true;
                RECT comun;
                for (const RECT& o : puestos) pisa = pisa || IntersectRect(&comun, &o, &r);
                if (pisa) continue;
                rellenar(dc, r, base);
                texto(dc, s->f.mini, tm.texto, t, rect(x, y, w + 2, h), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                puestos.push_back(r);
                return;
            }
    };
    for (std::size_t i = 0; i < todas.size(); ++i) {
        const Examen& e = c.asignaturas[(std::size_t)todas[i].dato / 100].examenes[(std::size_t)todas[i].dato % 100];
        if (sola) rotular(todas[i], gui::aW(e.nombre) + (e.calificado ? L"  " + num(e.nota) : L""));
        else if ((int)i == proxima) rotular(todas[i], gui::aW(e.nombre) + L", " + cuentaAtras(todas[i].dias));
    }
    return a.y + alto;
}

}  // namespace panel
