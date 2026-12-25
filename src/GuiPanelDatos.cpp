// GuiPanelDatos.cpp - Estadisticas, Profesor, Perfil y Ajustes.
#include "PanelUi.hpp"

#include <algorithm>
#include <cmath>
#include "Expediente.hpp"
#include "GuiAjustes.hpp"
#include "Rutas.hpp"


namespace panel {

namespace {

// Un minuto de estudio o una pregunta respondida pesan igual en el mapa de actividad.
int peso(const plan::Dia& d) { return d.minutos + d.respuestas + d.tarjetas; }

std::wstring detalle(const plan::Dia& d) {
    if (!d.algo()) return L"sin actividad";
    std::wstring t;
    if (d.minutos) t = gui::aW(plan::duracion(d.minutos)) + L" de estudio";
    if (d.respuestas) t += (t.empty() ? L"" : L", ") + plural(d.respuestas, L"pregunta", L"preguntas") + L" (" + std::to_wstring((int)std::lround(100.0 * d.aciertos / d.respuestas)) + L" % bien)";
    if (d.tarjetas) t += (t.empty() ? L"" : L", ") + plural(d.tarjetas, L"tarjeta", L"tarjetas");
    return t;
}

// Tope «redondo» para el eje de minutos.
int topeEje(int maximo) {
    for (int t : {30, 60, 120, 180, 240, 360, 480, 720, 960, 1440, 2400, 3600})
        if (maximo <= t) return t;
    return (maximo / 600 + 1) * 600;
}

struct Barra {
    std::wstring etiqueta, pista;
    int minutos;
    bool actual;
};

void graficaTiempo(Panel* p, HDC dc, RECT r, const std::vector<Barra>& v, int objetivo) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    int maximo = objetivo;
    for (const Barra& b : v) maximo = std::max(maximo, b.minutos);
    const int tope = topeEje(maximo), eje = E(s, 58), pie = E(s, 26);
    const int x0 = r.left + eje, w = r.right - x0, alto = r.bottom - r.top - pie, n = std::max(1, (int)v.size());
    for (int k = 0; k <= 2; ++k) {
        const int y = r.top + alto - alto * k / 2;
        rellenar(dc, rect(x0, y, w, 1), mezcla(tm.fondo, tm.texto, k ? 0.10 : 0.35));
        texto(dc, s->f.mini, tm.textoSuave, k ? gui::aW(plan::duracion(tope * k / 2)) : L"0", rect(r.left, y - E(s, 9), eje - E(s, 10), E(s, 18)), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
    const int ancho = std::max(E(s, 4), std::min(E(s, 34), w / n - E(s, 4)));
    // No caben todas las etiquetas: una de cada tantas, siempre con la ultima
    int cada = 1;
    while (cada < n && n / cada * E(s, 46) > w) ++cada;
    for (int i = 0; i < n && i < (int)v.size(); ++i) {
        const Barra& b = v[(std::size_t)i];
        const int cx = x0 + (int)((i + 0.5) * w / n), h = (int)(alto * (double)b.minutos / tope * crecer(p));
        RECT zonaB = rect(x0 + i * w / n, r.top, w / n, alto + pie);
        const bool sobre = PtInRect(&zonaB, s->raton) && s->menu.empty();
        if (sobre) rellenar(dc, rect(zonaB.left, r.top, w / n, alto), mezcla(tm.fondo, tm.texto, 0.05));
        if (b.minutos) rellenar(dc, rect(cx - ancho / 2, r.top + alto - std::max(E(s, 3), h), ancho, std::max(E(s, 3), h)), sobre ? mezcla(tm.acento, tm.texto, 0.25) : b.actual ? tm.acento : mezcla(tm.fondo, tm.acento, 0.72));
        if ((n - 1 - i) % cada == 0) {
            accesible::Callado callado;  // el dia y su tiempo los dice la pista
            texto(dc, b.actual ? s->f.negrita : s->f.mini, b.actual ? tm.texto : tm.textoSuave, b.etiqueta, rect(std::min(cx - E(s, 40), (int)r.right + (E(s, 80) - anchoTexto(dc, s->f.negrita, b.etiqueta)) / 2 - E(s, 80)), r.top + alto + E(s, 6), E(s, 80), E(s, 18)), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        anadirPista(s, zonaB, b.pista);
    }
    if (objetivo > 0) {
        const int y = r.top + alto - alto * objetivo / tope;
        for (int x = x0; x < r.right; x += E(s, 9)) linea(dc, (float)x, (float)y, (float)std::min((int)r.right, x + E(s, 5)), (float)y, tm.texto, 1.0f);
        texto(dc, s->f.mini, tm.texto, L"Tu objetivo", rect(r.right - E(s, 90), y - E(s, 18), E(s, 90), E(s, 16)), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
}

COLORREF nivelMapa(int valor) {
    const gui::Tema& tm = gui::tema();
    const COLORREF base = mezcla(tm.fondo, tm.texto, 0.07);
    if (valor <= 0) return base;
    const double k = valor < 15 ? 0.30 : valor < 45 ? 0.52 : valor < 90 ? 0.76 : 1.0;
    return mezcla(base, tm.acento, k);
}

int mapa(Panel* p, HDC dc, int x, int y, int w, const plan::Actividad& act) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const int etiquetas = E(s, 34), paso = E(s, 17), lado = E(s, 14);
    const int semanas = std::max(8, std::min(53, (w - etiquetas) / paso));
    const Fecha hoy = plan::soloDia(Fecha::hoy()), inicio = plan::sumarDias(plan::lunesDe(hoy), -(semanas - 1) * 7);
    int mes = -1, ultimoTexto = -100000;
    {  // cientos de cuadros: al lector de pantalla se le resume
        int con = 0;
        for (const auto& q : act) con += q.second.algo() && q.first >= inicio.numeroDeDia() && q.first <= hoy.numeroDeDia();
        accesible::texto(rect(x, y, w, E(s, 20) + 7 * paso), plural(con, L"día", L"días") + L" con actividad en las últimas " + std::to_wstring(semanas) + L" semanas. Racha actual: " + plural(plan::racha(act, hoy), L"día", L"días") + L".");
    }
    accesible::Callado callado;
    for (int c = 0; c < semanas; ++c) {
        const Fecha lunes = plan::sumarDias(inicio, c * 7);
        const int cx = x + etiquetas + c * paso;
        if (lunes.mes != mes && cx - ultimoTexto >= E(s, 34)) {
            mes = lunes.mes;
            ultimoTexto = cx;
            texto(dc, s->f.mini, tm.textoSuave, mayuscula(gui::aW(Fecha::nombreMesCorto(mes))), rect(cx, y, E(s, 40), E(s, 16)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
        for (int d = 0; d < 7; ++d) {
            const Fecha f = plan::sumarDias(lunes, d);
            if (f.numeroDeDia() > hoy.numeroDeDia()) break;
            auto it = act.find(f.numeroDeDia());
            const plan::Dia q = it == act.end() ? plan::Dia() : it->second;
            RECT r = rect(cx, y + E(s, 20) + d * paso, lado, lado);
            redondeado(dc, r, E(s, 2), nivelMapa(peso(q)), plan::mismoDia(f, hoy) ? tm.texto : CLR_INVALID);
            anadirPista(s, rect(cx, r.top, paso, paso), mayuscula(diaCorto(f)) + L": " + detalle(q));
        }
    }
    for (int d = 0; d < 7; d += 2)
        texto(dc, s->f.mini, tm.textoSuave, mayuscula(std::wstring(nombreDia(d)).substr(0, 3)), rect(x, y + E(s, 20) + d * paso - E(s, 1), etiquetas - E(s, 6), lado + E(s, 2)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    int yy = y + E(s, 20) + 7 * paso + E(s, 8), xx = x + etiquetas;
    texto(dc, s->f.mini, tm.textoSuave, L"Menos", rect(xx, yy, E(s, 44), lado), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    xx += E(s, 46);
    for (int v : {0, 10, 30, 60, 120}) {
        redondeado(dc, rect(xx, yy, lado, lado), E(s, 2), nivelMapa(v));
        xx += paso;
    }
    texto(dc, s->f.mini, tm.textoSuave, L"Más. Cuentan igual un minuto de estudio y una pregunta respondida.", rect(xx + E(s, 4), yy, x + w - xx, lado), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    return yy + lado;
}

}  // namespace

// ============================================================ estadisticas

int pintarEstadisticas(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    const plan::Actividad act = plan::actividad(c, p->resumen);

    if (p->rango < 0) p->rango = plan::suma(act, plan::sumarDias(plan::lunesDe(hoy), -21), hoy).algo() ? 1 : 2;
    Fecha desde = plan::lunesDe(hoy);
    if (p->rango == 1) desde = plan::sumarDias(desde, -21);
    else if (p->rango == 2) desde = plan::periodoDeClases(c, plan::cuatriActual(c, hoy), hoy).desde;
    else if (p->rango == 3) {
        desde = plan::sumarDias(plan::lunesDe(hoy), -21);
        for (const auto& q : act)
            if (q.second.algo()) {
                desde = plan::sumarDias(hoy, (int)std::min<long>(0, q.first - hoy.numeroDeDia()));
                break;
            }
    }
    if (hoy.numeroDeDia() < desde.numeroDeDia()) desde = plan::lunesDe(hoy);
    const plan::Dia total = plan::suma(act, desde, hoy);
    int activos = 0;
    for (const auto& q : act) activos += q.second.algo() && q.first >= desde.numeroDeDia() && q.first <= hoy.numeroDeDia();
    const int dias = (int)(hoy.numeroDeDia() - desde.numeroDeDia()) + 1;

    const std::wstring tb = L"Apuntar tiempo";
    const int wb = anchoBoton(p, dc, tb);
    boton(s, dc, rect(a.x + a.w - wb, a.y + E(s, 2), wb, E(s, 38)), tb, P_APUNTAR);
    anadirPista(s, rect(a.x + a.w - wb, a.y + E(s, 2), wb, E(s, 38)), L"Para lo que has estudiado sin el temporizador");
    a.y += cabeceraPantalla(p, dc, a, L"Estadísticas", L"Del " + std::to_wstring(desde.dia) + (desde.mes == hoy.mes && desde.anio == hoy.anio ? L"" : L" de " + gui::aW(Fecha::nombreMes(desde.mes)) + (desde.anio == hoy.anio ? L"" : L" de " + std::to_wstring(desde.anio))) + L" al " + std::to_wstring(hoy.dia) + L" de " + gui::aW(Fecha::nombreMes(hoy.mes)) + L".", wb + E(s, 16));
    {
        const wchar_t* t[] = {L"Esta semana", L"4 semanas", L"Cuatrimestre", L"Todo"};
        int x = a.x;
        for (int i = 0; i < 4; ++i) x += chip(s, dc, x, a.y, t[i], p->rango == i, P_RANGO, i) + E(s, 6);
        a.y += E(s, 48);
    }

    // --- Cifras
    a.y = filaCifras(p, dc, a.x, a.y, a.w,
                     {{horas(total.minutos), L"Tiempo", horas((int)std::lround(total.minutos * 7.0 / std::max(7, dias))) + L" a la semana"},
                      {std::to_wstring(activos) + L" de " + std::to_wstring(dias), L"Días con estudio", std::to_wstring((int)std::lround(100.0 * activos / std::max(1, dias))) + L" % de los días"},
                      {plural(plan::racha(act, hoy), L"día", L"días"), L"Racha actual", L"La mejor: " + plural(plan::mejorRacha(act), L"día", L"días")},
                      {std::to_wstring(total.respuestas), L"Preguntas", total.tarjetas ? L"y " + plural(total.tarjetas, L"tarjeta", L"tarjetas") : L"respondidas en tests"},
                      {total.respuestas ? std::to_wstring((int)std::lround(100.0 * total.aciertos / total.respuestas)) + L" %" : L"–", L"Aciertos", total.respuestas ? std::to_wstring(total.aciertos) + L" bien" : L"Haz un test para verlo"}}) + E(s, 34);

    // --- Tiempo por dia o por semana
    std::vector<Barra> v;
    const bool porSemana = dias > 31;
    if (!porSemana) {
        const int n = p->rango == 0 ? 7 : std::max(dias, 7);
        for (int i = 0; i < n; ++i) {
            const Fecha f = plan::sumarDias(desde, i);
            const plan::Dia q = plan::suma(act, f, f);
            v.push_back({p->rango == 0 ? mayuscula(std::wstring(nombreDia(f.diaSemana())).substr(0, 3)) : std::to_wstring(f.dia) + L" " + gui::aW(Fecha::nombreMesCorto(f.mes)),
                         mayuscula(diaCorto(f)) + L": " + detalle(q), q.minutos, plan::mismoDia(f, hoy)});
        }
    } else {
        for (Fecha l = plan::lunesDe(desde); l.numeroDeDia() <= hoy.numeroDeDia(); l = plan::sumarDias(l, 7)) {
            const plan::Dia q = plan::suma(act, l, plan::sumarDias(l, 6));
            v.push_back({std::to_wstring(l.dia) + L" " + gui::aW(Fecha::nombreMesCorto(l.mes)), L"Semana del " + diaCorto(l) + L": " + detalle(q), q.minutos, plan::sumarDias(l, 7).numeroDeDia() > hoy.numeroDeDia()});
        }
    }
    a.y = cabeza(s, dc, a.x, a.y, a.w, porSemana ? L"Tiempo de estudio por semana" : L"Tiempo de estudio por día") + E(s, 22);
    if (total.minutos) {
        graficaTiempo(p, dc, rect(a.x, a.y, a.w, E(s, 220)), v, porSemana ? 0 : c.ajustes.objetivoDiario);
        a.y += E(s, 220);
    } else {
        a.y = vacio(s, dc, a.x, a.y - E(s, 24), a.w, L"Sin tiempo medido en estas fechas", L"Pulsa «Empezar» en Hoy al ponerte a estudiar, o apunta aquí el rato que hayas hecho por tu cuenta.");
    }
    a.y += E(s, 34);

    // --- Por asignatura
    struct Una { std::size_t i; plan::Dia d; };
    std::vector<Una> f;
    int maximo = 1;
    for (std::size_t i = 0; i < c.asignaturas.size(); ++i) {
        const plan::Dia q = plan::suma(plan::actividad(c, p->resumen, c.asignaturas[i].codigo), desde, hoy);
        if (!q.algo()) continue;
        f.push_back({i, q});
        maximo = std::max(maximo, q.minutos);
    }
    std::stable_sort(f.begin(), f.end(), [](const Una& q, const Una& w) { return q.d.minutos != w.d.minutos ? q.d.minutos > w.d.minutos : q.d.respuestas > w.d.respuestas; });
    const int alto = E(s, 48), wn = std::min(E(s, 280), a.w * 32 / 100), wt = E(s, 96), wp = E(s, 90), wa = E(s, 80), xb = a.x + wn, wbarra = a.w - wn - wt - wp - wa - E(s, 10), hp = altoDeLetra(dc, s->f.peque);
    const int hs = altoDeLetra(dc, s->f.subtitulo);
    texto(dc, s->f.peque, tm.textoSuave, L"Preguntas", rect(a.x + a.w - wa - wp, a.y + hs - hp, wp, hp), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    texto(dc, s->f.peque, tm.textoSuave, L"Aciertos", rect(a.x + a.w - wa, a.y + hs - hp, wa, hp), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    a.y = cabeza(s, dc, a.x, a.y, a.w - wa - wp, L"Por asignatura");
    rellenar(dc, rect(a.x, a.y - 1, a.w, 1), mezcla(tm.fondo, tm.texto, 0.55));
    if (f.empty()) {
        texto(dc, s->f.texto, tm.textoSuave, L"Nada en estas fechas.", rect(a.x, a.y, a.w, alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        a.y += alto;
    }
    for (const Una& q : f) {
        const int cy = a.y + alto / 2;
        realce(s, dc, rect(a.x - E(s, 10), a.y + 1, a.w + E(s, 20), alto - 1), P_ASIG_VER, (int)q.i * 100);
        texto(dc, s->f.texto, tm.texto, gui::aW(c.asignaturas[q.i].nombre), rect(a.x, a.y, wn - E(s, 18), alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        const int w = (int)(wbarra * (double)q.d.minutos / maximo * crecer(p));
        if (q.d.minutos) rellenar(dc, rect(xb, cy - E(s, 4), std::max(E(s, 4), w), E(s, 8)), colorDe(q.i));
        texto(dc, s->f.texto, q.d.minutos ? tm.texto : tm.textoSuave, q.d.minutos ? horas(q.d.minutos) : L"–", rect(xb + (q.d.minutos ? std::max(E(s, 4), w) + E(s, 10) : 0), a.y, wt, alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s->f.texto, tm.texto, q.d.respuestas ? std::to_wstring(q.d.respuestas) : L"–", rect(a.x + a.w - wa - wp, a.y, wp, alto), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s->f.texto, tm.texto, q.d.respuestas ? std::to_wstring((int)std::lround(100.0 * q.d.aciertos / q.d.respuestas)) + L" %" : L"–", rect(a.x + a.w - wa, a.y, wa, alto), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        zona(s, rect(a.x - E(s, 10), a.y, a.w + E(s, 20), alto), P_ASIG_VER, (int)q.i * 100);
        a.y += alto;
        raya(s, dc, a.x, a.y, a.w);
    }
    a.y += E(s, 34);

    // --- Mapa de actividad
    a.y = cabeza(s, dc, a.x, a.y, a.w, L"Mapa de actividad") + E(s, 18);
    return mapa(p, dc, a.x, a.y, a.w, act);
}

// ================================================================ profesor

namespace {

// Cuantos archivos hay en el temario. Se mira como mucho cada diez segundos.
int archivosDe(const Asignatura& a) {
    static std::map<std::string, std::pair<ULONGLONG, int> > visto;
    std::pair<ULONGLONG, int>& q = visto[a.codigo];
    if (q.first && GetTickCount64() - q.first < 10000) return q.second;
    q.first = GetTickCount64();
    q.second = 0;
    const std::wstring ruta = gui::aW(carpetaDeAsignatura(a, true));
    WIN32_FIND_DATAW f;
    const HANDLE h = FindFirstFileW((ruta + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do q.second += f.cFileName[0] != L'.' && !(f.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN);
    while (FindNextFileW(h, &f));
    FindClose(h);
    return q.second;
}

int entero(const js::Valor& v, const char* clave) { return v[std::string(clave)].comoEntero(); }

}  // namespace

int pintarProfesor(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    a.y += cabeceraPantalla(p, dc, a, L"Profesor", L"Lee tu temario y te lo explica: apuntes, resúmenes, tests, tarjetas y exámenes de prueba.");
    if (c.asignaturas.empty()) return nada(p, dc, a, L"Primero, una asignatura", L"El Profesor trabaja con los archivos que pones en su carpeta Temario: PDF, Word, PowerPoint o texto.", L"Nueva asignatura", P_ASIG_NUEVA);

    std::vector<std::size_t> orden;  // las que mas prisa tienen, primero
    auto poner = [&](std::size_t i) {
        if (std::find(orden.begin(), orden.end(), i) == orden.end()) orden.push_back(i);
    };
    for (const plan::Prioridad& q : plan::prioridades(c, hoy)) poner(q.asignatura);
    for (const std::size_t i : asignaturasDe(c, plan::cuatriActual(c, hoy), false)) poner(i);
    for (std::size_t i = 0; i < c.asignaturas.size(); ++i) poner(i);

    const std::wstring be = L"Estudiar", bt = L"Añadir temario";
    const int w1 = anchoBoton(p, dc, be), w2 = anchoBoton(p, dc, bt), wb = std::max(w1, w2), alto = E(s, 64), hn = altoDeLetra(dc, s->f.negrita), hp = altoDeLetra(dc, s->f.peque);
    const bool ancha = a.w >= E(s, 760);
    const int wc = E(s, 104), xc = a.x + a.w - wb - E(s, 24) - 3 * wc, hs = altoDeLetra(dc, s->f.subtitulo);
    if (ancha) {
        const wchar_t* t[] = {L"Preguntas", L"Aciertos", L"Por repasar"};
        for (int k = 0; k < 3; ++k) texto(dc, s->f.peque, tm.textoSuave, t[k], rect(xc + k * wc, a.y + hs - hp, wc, hp), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
    a.y = cabeza(s, dc, a.x, a.y, ancha ? xc - a.x : a.w, L"Elige una asignatura");
    rellenar(dc, rect(a.x, a.y - 1, a.w, 1), mezcla(tm.fondo, tm.texto, 0.55));
    for (const std::size_t i : orden) {
        const Asignatura& as = c.asignaturas[i];
        const js::Valor& r = static_cast<const js::Valor&>(p->resumen)[as.codigo];
        const int n = archivosDe(as), ty = a.y + (alto - hn - hp) / 2, xt = a.x + E(s, 15), wt = (ancha ? xc : a.x + a.w - wb - E(s, 20)) - xt;
        realce(s, dc, rect(a.x - E(s, 10), a.y + 1, a.w + E(s, 20), alto - 1), P_PROFESOR, (int)i);
        redondeado(dc, rect(a.x, a.y + E(s, 13), E(s, 3), alto - E(s, 26)), E(s, 1), colorDe(i));
        texto(dc, s->f.negrita, tm.texto, gui::aW(as.nombre), rect(xt, ty, wt, hn), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        std::wstring sub = n ? plural(n, L"archivo", L"archivos") + L" en el temario" : L"Sin temario todavía";
        Fecha ultimo;
        const std::string dia = r[std::string("ultimo_dia")].comoCadena();
        if (!dia.empty() && Fecha::desdeTexto(dia, ultimo)) sub += L", última vez " + cuentaAtras(hoy.diasHasta(plan::soloDia(ultimo)));
        texto(dc, s->f.peque, tm.textoSuave, sub, rect(xt, ty + hn, wt, hp), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (ancha) {
            const int respuestas = entero(r, "respuestas"), tarjetas = entero(r, "tarjetas_pendientes") + entero(r, "mis_fallos");
            const std::wstring v[] = {respuestas ? std::to_wstring(respuestas) : L"–", respuestas ? std::to_wstring(entero(r, "precision")) + L" %" : L"–", tarjetas ? std::to_wstring(tarjetas) : L"–"};
            for (int k = 0; k < 3; ++k) texto(dc, s->f.texto, v[k] == L"–" ? tm.textoSuave : tm.texto, v[k], rect(xc + k * wc, a.y, wc, alto), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            if (tarjetas) anadirPista(s, rect(xc + 2 * wc, a.y, wc, alto), plural(entero(r, "mis_fallos"), L"pregunta fallada", L"preguntas falladas") + L" y " + plural(entero(r, "tarjetas_pendientes"), L"tarjeta", L"tarjetas"));
        }
        accesible::describir(accesible::BOTON, L"Estudiar " + gui::aW(as.nombre) + L" con el Profesor, " + sub);
        zona(s, rect(a.x - E(s, 10), a.y, a.w - wb, alto), P_PROFESOR, (int)i);
        const RECT rb = rect(a.x + a.w - wb, a.y + (alto - E(s, 36)) / 2, wb, E(s, 36));
        if (n) boton(s, dc, rb, be, P_PROFESOR, (int)i, orden[0] == i ? PRIMARIO : SECUNDARIO);
        else boton(s, dc, rb, bt, P_CARPETA, (int)i * 10 + 1);
        a.y += alto;
        raya(s, dc, a.x, a.y, a.w);
    }
    a.y += E(s, 18);
    a.y += parrafo(s, dc, s->f.peque, tm.textoSuave, L"Para cada asignatura, pon en su carpeta Temario los PDF, presentaciones o apuntes. El Profesor solo usa lo que hay ahí y siempre dice de qué archivo sale cada cosa.", a.x, a.y, std::min(a.w, E(s, 640)));
    return a.y;
}

// ================================================================== perfil

namespace {

// Valor con − y + a los lados.
void ajustador(Panel* p, HDC dc, int x, int y, int w, const std::wstring& t, int menos, int dMenos, int mas, int dMas, const std::wstring& que) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const int l = E(s, 32);
    for (int k = 0; k < 2; ++k) {
        const RECT r = rect(k ? x + w - l : x, y, l, l);
        botonSolo(s, dc, r, k ? "plus" : "minus", que + (k ? L", media hora más" : L", media hora menos"), k ? mas : menos, k ? dMas : dMenos);
    }
    texto(dc, s->f.negrita, tm.texto, t, rect(x + l, y, w - 2 * l, l), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

}  // namespace

int pintarPerfil(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const Perfil& pf = c.perfil;
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    a.w = std::min(a.w, E(s, 940));

    // --- Quien eres
    const int radio = E(s, 48), xt = a.x + 2 * radio + E(s, 24), cy = a.y + radio;
    retrato(p, dc, a.x + radio, cy, radio);
    const RECT rf = rect(a.x, a.y, 2 * radio, 2 * radio);
    if (encima(s, P_FOTO)) arco(dc, a.x + radio, cy, radio, (float)E(s, 3), 0, 360, tm.acento);
    accesible::describir(accesible::BOTON, pf.foto.empty() ? L"Poner una foto" : L"Cambiar la foto");
    zona(s, rf, P_FOTO);
    anadirPista(s, rf, pf.foto.empty() ? L"Poner una foto" : L"Cambiar la foto");
    const std::wstring te = pf.creado() ? L"Editar" : L"Crear mi perfil";
    const int wb = anchoBoton(p, dc, te), ht = altoDeLetra(dc, s->f.titulo), hx = altoDeLetra(dc, s->f.texto);
    const bool estrecha = a.w < E(s, 760);  // con poco sitio, el boton va debajo
    const int wt = a.x + a.w - xt - (estrecha ? 0 : wb + E(s, 20));
    texto(dc, s->f.titulo, tm.texto, pf.creado() ? gui::aW(pf.nombre) : L"¿Quién estudia aquí?", rect(xt, a.y, wt, ht), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    std::wstring l;
    for (const std::string* q : {&pf.carrera, &pf.curso, &pf.centro})
        if (!q->empty()) l += (l.empty() ? L"" : L", ") + gui::aW(*q);
    if (!pf.creado()) l = L"Pon tu nombre, tu carrera y una foto. Sin cuenta ni contraseña: se guarda solo en este equipo.";
    else if (l.empty()) l = L"Añade tu carrera y tu curso.";
    parrafo(s, dc, s->f.texto, tm.textoSuave, l, xt, a.y + ht + E(s, 4), wt, 2);
    if (!pf.meta.empty()) parrafo(s, dc, s->f.texto, tm.texto, L"Este curso: " + gui::aW(pf.meta), xt, a.y + ht + hx + E(s, 12), wt, 2);
    if (estrecha) a.y += 2 * radio + E(s, 14);
    boton(s, dc, rect(estrecha ? a.x : a.x + a.w - wb, a.y + E(s, 2), wb, E(s, 38)), te, P_PERFIL_EDITAR, 0, pf.creado() ? SECUNDARIO : PRIMARIO);
    if (!pf.foto.empty()) enlace(s, dc, a.x + a.w, a.y + (estrecha ? E(s, 7) : E(s, 56)), L"Quitar la foto", P_FOTO_QUITAR);
    a.y += estrecha ? E(s, 66) : 2 * radio + E(s, 34);

    // --- El curso en cifras
    int creditos = 0, hechas = 0, aprobadas = 0;
    for (const Asignatura& q : c.asignaturas) {
        creditos += q.creditos;
        aprobadas += q.notaAcumulada() >= 5 - 1e-9;
        for (const Examen& e : q.examenes) hechas += e.calificado;
    }
    const plan::Dia todo = plan::suma(plan::actividad(c, p->resumen), plan::sumarDias(hoy, -20000), hoy);
    a.y = cabeza(s, dc, a.x, a.y, a.w, L"El curso en cifras", L"Ver el expediente", A_SECCION, S_EXPEDIENTE) + E(s, 16);
    a.y = filaCifras(p, dc, a.x, a.y, a.w,
                     {{std::to_wstring(creditos), L"Créditos", plural((int)c.asignaturas.size(), L"asignatura", L"asignaturas")},
                      {c.creditosConNota() ? num(c.mediaExpediente()) : L"–", L"Media acumulada", L"de lo evaluado"},
                      {std::to_wstring(hechas), L"Pruebas con nota", plural(pruebasPendientes(c), L"queda", L"quedan")},
                      {std::to_wstring(aprobadas), L"Ya aprobadas", L"con un 5 asegurado"},
                      {horas(todo.minutos), L"Tiempo de estudio", L"en total"}}) + E(s, 36);

    // --- Tiempo para estudiar
    int total = 0;
    for (const int m : pf.minutosDia) total += m;
    a.y = cabeza(s, dc, a.x, a.y, a.w, L"Tiempo para estudiar, " + horas(total) + L" a la semana") + E(s, 14);
    a.y += parrafo(s, dc, s->f.texto, tm.textoSuave, L"Lo que sueles tener libre cada día. «Repartir la semana» usa estas horas.", a.x, a.y, a.w, 2) + E(s, 16);
    const int col = a.w / 7;
    for (int i = 0; i < 7; ++i) {
        const int cx = a.x + i * col, wa = std::min(col - E(s, 10), E(s, 76));
        texto(dc, s->f.peque, tm.textoSuave, mayuscula(std::wstring(nombreDia(i)).substr(0, 3)), rect(cx, a.y, wa, E(s, 20)), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s->f.negrita, pf.minutosDia[i] ? tm.texto : tm.textoSuave, pf.minutosDia[i] ? horas(pf.minutosDia[i]) : L"Nada", rect(cx - E(s, 10), a.y + E(s, 20), wa + E(s, 20), E(s, 24)), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        ajustador(p, dc, cx, a.y + E(s, 46), wa, L"", P_DIA_MENOS, i, P_DIA_MAS, i, mayuscula(nombreDia(i)) + L": " + (pf.minutosDia[i] ? horas(pf.minutosDia[i]) : L"nada"));
    }
    a.y += E(s, 98);

    Filas f(s, dc, a);
    f.primera = false;
    const RECT rh = f.fila(L"A qué hora empiezas", L"Los ratos de estudio se ponen a partir de aquí", E(s, 150));
    ajustador(p, dc, rh.left, (rh.top + rh.bottom - E(s, 32)) / 2, E(s, 150), gui::aW(plan::hora(pf.horaEstudio)), P_HORA_ESTUDIO, -30, P_HORA_ESTUDIO, 30, L"Empiezo a las " + gui::aW(plan::hora(pf.horaEstudio)));
    f.opciones(L"Nota que quieres", L"En cada asignatura. Es la raya que marca tu objetivo en las barras", {{L"5", 5}, {L"6", 6}, {L"7", 7}, {L"8", 8}, {L"9", 9}}, (int)std::lround(c.ajustes.notaObjetivo), P_OBJETIVO);
    f.opciones(L"Estudio al día", L"Tu objetivo diario, para las gráficas y la racha", {{L"30 min", 30}, {L"1 h", 60}, {L"1 h 30 min", 90}, {L"2 h", 120}, {L"3 h", 180}, {L"Sin objetivo", 0}}, c.ajustes.objetivoDiario, P_OBJETIVO_DIA);
    std::wstring fechas;
    for (int k = 0; k < 2; ++k) {
        const Periodo q = plan::periodoDeClases(c, k + 1, hoy);
        fechas += std::wstring(k ? L". Segundo: del " : L"Primer cuatrimestre: del ") + std::to_wstring(q.desde.dia) + L" de " + gui::aW(Fecha::nombreMes(q.desde.mes)) + L" al " + std::to_wstring(q.hasta.dia) + L" de " + gui::aW(Fecha::nombreMes(q.hasta.mes)) + (c.periodos[k].puesto() ? L"" : L" (aproximadas)");
    }
    f.botones(L"Fechas de clase", fechas + L". Fuera de ellas y en Navidad no salen clases en tu semana", L"Cambiar", P_PERIODOS);
    return f.y;
}

// ================================================================= ajustes

int pintarAjustes(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const Curso& c = app::curso();
    const Ajustes& j = c.ajustes;
    const int y = a.y + cabecera(s, dc, a, L"Ajustes", L"Se guardan solos");
    a = indice(s, dc, a, y, {{L"Aspecto", "palette", Panel::AJUSTES_ASPECTO}, {L"Estudio", "timer", Panel::AJUSTES_ESTUDIO}, {L"Calendario y avisos", "calendar-days", Panel::AJUSTES_CALENDARIO}, {L"Tus datos", "database", Panel::AJUSTES_DATOS}, {L"Ayuda", "lightbulb", Panel::AJUSTES_AYUDA}}, p->ajustesEn, P_AJUSTES_EN);
    a.w = std::min(a.w, E(s, 860));
    Filas f(s, dc, a);
    if (p->ajustesEn == Panel::AJUSTES_ESTUDIO) {
        f.rotulo(L"Estudio");
        f.opciones(L"Cada bloque de concentración", L"Lo que dura un rato de estudio al empezarlo desde un tema o con el Profesor", {{L"15 min", 15}, {L"25 min", 25}, {L"30 min", 30}, {L"45 min", 45}, {L"60 min", 60}}, j.pomodoro, P_POMODORO);
        f.opciones(L"Cada descanso", L"", {{L"3 min", 3}, {L"5 min", 5}, {L"10 min", 10}, {L"15 min", 15}}, j.descanso, P_DESCANSO);
        f.llave(L"Música al empezar", L"Pone la última que elegiste: lluvia, olas, piano o la tuya", j.musicaAlConcentrarse, P_CON_MUSICA);
        f.llave(L"Campanilla al acabar", L"Al terminar cada bloque y cada descanso", j.campana, P_CAMPANA);
        f.llave(L"Respiración en los descansos", L"El Profesor te guía para soltar la vista de la pantalla", j.respiracion, P_RESPIRACION);
        f.llave(L"Efectos con la música", L"Lluvia, olas o brasas en el fondo del Profesor mientras suenan", j.efectosAmbiente, P_EFECTOS);
    } else if (p->ajustesEn == Panel::AJUSTES_CALENDARIO) {
        f.rotulo(L"Calendario y avisos");
        f.opciones(L"Resaltar las pruebas cercanas", L"Con cuántos días de margen se ponen en color", {{L"3 días", 3}, {L"7 días", 7}, {L"14 días", 14}, {L"30 días", 30}}, j.diasDeAviso, P_AVISO);
        f.opciones(L"La semana empieza en", L"", {{L"Lunes", 1}, {L"Domingo", 0}}, j.primerDiaLunes, P_LUNES);
        f.llave(L"Ver el fin de semana", L"Sábado y domingo en el calendario del mes", j.mostrarFinDeSemana, P_FINDE);
        f.llave(L"Ordenar por día de clase", L"Las asignaturas, de lunes a viernes, en vez de como las pusiste", j.ordenarPorDia, P_ORDENAR);
        f.llave(L"Preguntar antes de borrar", L"Asignaturas y pruebas. Siempre puedes deshacer con Ctrl+Z", j.confirmarBorrado, P_CONFIRMAR);
        f.botones(L"Otros calendarios", L"Trae el de la universidad, el de Google o el de Outlook en un archivo .ics, o llévate el tuyo", L"Importar o exportar", P_ICS_MENU);
    } else if (p->ajustesEn == Panel::AJUSTES_DATOS) {
        f.rotulo(L"Tus datos");
        f.botones(L"Copia de seguridad", L"Todo está en un solo archivo de este equipo. La copia se guarda en datos\\copias", L"Guardar una copia", P_COPIA);
        f.botones(L"Carpeta de datos", L"Asignaturas, notas, plan y lo que guarda el Profesor", L"Abrir", P_DATOS);
        f.botones(L"Carpeta del programa", L"Dentro está Asignaturas, con el temario de cada una", L"Abrir", P_CARPETA_PROGRAMA);
        f.botones(L"Informe del curso", L"Una página con tus notas y lo que te falta, para imprimir o enviar", L"Crear el informe", P_INFORME);
        f.botones(L"Accesos directos", L"Pone Universalis en el escritorio y en el menú Inicio", L"Crearlos", P_ACCESOS);
    } else if (p->ajustesEn == Panel::AJUSTES_AYUDA) {
        f.rotulo(L"Ayuda");
        return ayuda(s, dc, {a.x, f.y, a.w}, {
            {L"Empezar", L"En «Asignaturas» crea cada una y añade sus exámenes, prácticas y entregas, con su fecha y lo que pesan. Con eso Universalis ya sabe lo que llevas, la nota que necesitas y qué corre más prisa."},
            {L"La carta del cuatrimestre", L"Cada prueba es una estrella: más grande cuanto más pesa, llena si ya tiene nota y más arriba cuanto mejor ha salido. La línea vertical es hoy. Al pasar por una se ve cuál es, y al pulsarla se abre su asignatura."},
            {L"La semana", L"Di en tu perfil cuánto tiempo tienes cada día y pulsa «Repartir la semana». Los ratos se arrastran para moverlos y se estiran por abajo. Los que pongas o muevas tú no los toca nadie."},
            {L"El rato de estudio", L"«Empezar» pone el reloj en marcha y se enciende una estrella por minuto. Puedes seguir usando el programa: el reloj queda en la barra de arriba. Al acabar se apunta solo."},
            {L"Tareas en una línea", L"«" + tareaDeEjemplo() + L" 2h» queda con su asignatura, su día y lo que dura. Un «!» al final la marca como importante."},
            {L"Temario y repasos", L"En la ficha de cada asignatura, apunta los temas o tráelos de su carpeta. Al marcar uno como estudiado, vuelve a los 2, 5, 12, 28 y 60 días: es lo que hace falta para no olvidarlo."},
            {L"El Profesor", L"Hace tests, tarjetas y resúmenes con los apuntes de la carpeta Temario. Lo que estudies ahí también cuenta aquí. Tiene su propia ayuda con F1."},
            {L"Tus datos", L"Todo está en la carpeta «datos», junto al programa. No sale nada de este equipo; solo el Profesor usa la IA que tú elijas."}},
            {{L"Ctrl+1 a 9", L"Ir a cada pantalla, por orden"}, {L"Ctrl+F", L"Buscar o ir a cualquier sitio"}, {L"Ctrl+K", L"Escribir una tarea"}, {L"Ctrl+N", L"Nueva asignatura"}, {L"Ctrl+P", L"Nueva prueba"},
             {L"F2, Ctrl+D", L"Editar o duplicar la asignatura abierta"}, {L"Ctrl+Z, Ctrl+Y", L"Deshacer y rehacer"}, {L"Espacio", L"Pausar o seguir el rato de estudio"}, {L"F11", L"El rato de estudio a pantalla completa"},
             {L"Ctrl+E", L"Informe del curso"}, {L"Ctrl+T", L"Tema claro u oscuro"}, {L"Ctrl y +, −, 0", L"Letra más grande, más pequeña o normal"}, {L"Tab e Intro", L"Moverse y pulsar sin ratón"}});
    } else {
        f.rotulo(L"Aspecto");
        f.llave(L"Claro u oscuro como Windows", L"Cambia solo cuando cambia el sistema", j.temaSistema, P_WINDOWS);
        f.llave(L"Más contraste", L"Textos y bordes más marcados", j.contraste, P_CONTRASTE);
        f.opciones(L"Tamaño de la letra", L"También con Ctrl y + o −", {{L"Pequeña", 90}, {L"Normal", 100}, {L"Grande", 110}, {L"Muy grande", 120}, {L"Enorme", 130}}, j.tamTexto, P_LETRA);
        f.opciones(L"Tamaño de todo", L"Letra, botones y huecos a la vez", {{L"100 %", 100}, {L"115 %", 115}, {L"125 %", 125}, {L"150 %", 150}}, j.escalaInterfaz, P_ESCALA);
        f.llave(L"Animaciones", L"Barras que crecen y fundidos al cambiar de pantalla", j.animaciones, P_ANIMACIONES);
        return galeriaTemas(s, dc, {a.x, f.y + E(s, 24), a.w}, ajustes::estiloActual(c), P_ESTILO, ajustes::estiloDeNombre(L"Observatorio"));
    }
    return f.y;
}

// ================================================================ acciones

bool datosAccion(Panel* p, int accion, int dato) {
    Curso& c = app::curso();
    Ajustes& j = c.ajustes;
    const auto guardado = [](int) {
        app::guardar();
        return true;
    };
    const auto aspecto = [](int) {  // el estilo global lleva tambien lo del temporizador, que usa el Profesor
        app::guardar();
        app::aplicarTema();
        return true;
    };
    switch (accion) {
        case P_RANGO:
            p->rango = dato;
            animar(&p->ui);
            return true;
        case P_APUNTAR: app::apuntarSesion(); return true;
        case P_PERFIL_EDITAR: app::editarPerfil(); return true;
        case P_FOTO: app::elegirFoto(); return true;
        case P_FOTO_QUITAR: app::quitarFoto(); return true;
        case P_DIA_MAS:
        case P_DIA_MENOS: {
            int& m = c.perfil.minutosDia[std::max(0, std::min(6, dato))];
            m = std::max(0, std::min(12 * 60, m + (accion == P_DIA_MAS ? 30 : -30)));
            app::guardar();
            return true;
        }
        case P_HORA_ESTUDIO:
            c.perfil.horaEstudio = std::max(6 * 60, std::min(22 * 60, c.perfil.horaEstudio + dato));
            app::guardar();
            return true;
        case P_OBJETIVO:
            c.ajustes.notaObjetivo = dato;
            app::guardar();
            return true;
        case P_OBJETIVO_DIA:
            c.ajustes.objetivoDiario = dato;
            app::guardar();
            return true;
        case P_PERIODOS: app::editarPeriodos(); return true;
        case P_AJUSTES_EN:
            p->ajustesEn = dato;
            p->ui.scroll = 0;
            return true;
        case P_ESTILO: app::ponerTema(dato); return true;
        case P_WINDOWS: return aspecto(j.temaSistema = !j.temaSistema);
        case P_CONTRASTE: return aspecto(j.contraste = !j.contraste);
        case P_LETRA: return aspecto(j.tamTexto = dato);
        case P_ESCALA: return aspecto(j.escalaInterfaz = dato);
        case P_ANIMACIONES: return aspecto(j.animaciones = !j.animaciones);
        case P_LUNES: return guardado(j.primerDiaLunes = dato != 0);
        case P_FINDE: return guardado(j.mostrarFinDeSemana = !j.mostrarFinDeSemana);
        case P_AVISO: return guardado(j.diasDeAviso = dato);
        case P_ORDENAR: return guardado(j.ordenarPorDia = !j.ordenarPorDia);
        case P_CONFIRMAR: return guardado(j.confirmarBorrado = !j.confirmarBorrado);
        case P_POMODORO: return aspecto(j.pomodoro = dato);
        case P_DESCANSO: return aspecto(j.descanso = dato);
        case P_CON_MUSICA: return aspecto(j.musicaAlConcentrarse = !j.musicaAlConcentrarse);
        case P_CAMPANA: return aspecto(j.campana = !j.campana);
        case P_RESPIRACION: return aspecto(j.respiracion = !j.respiracion);
        case P_EFECTOS: return aspecto(j.efectosAmbiente = !j.efectosAmbiente);
        case P_COPIA: app::copiaDeSeguridad(); return true;
        case P_DATOS: app::abrirDatos(); return true;
        case P_CARPETA_PROGRAMA: app::abrirCarpetaPrograma(); return true;
        case P_ACCESOS: app::accesosDirectos(); return true;
        default: return false;
    }
}

}  // namespace panel
