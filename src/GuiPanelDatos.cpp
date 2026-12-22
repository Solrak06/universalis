// GuiPanelDatos.cpp - Estadisticas, Perfil y Temas.
#include "PanelUi.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "GuiAjustes.hpp"

namespace panel {

namespace {

const char* ACENTOS[] = {"#6366f1", "#3b82f6", "#0ea5e9", "#14b8a6", "#22c55e", "#eab308", "#f97316", "#ef4444", "#ec4899", "#a855f7"};
const int N_ACENTOS = (int)(sizeof(ACENTOS) / sizeof(ACENTOS[0]));

COLORREF deTexto(const std::string& t) {
    unsigned long v = 0;
    return colorDesdeTexto(t, v) ? RGB((v >> 16) & 255, (v >> 8) & 255, v & 255) : gui::tema().acento;
}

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
        redondeado(dc, rect(x0, y, w, 1), 0, mezcla(tm.panel, tm.borde, k ? 0.6 : 1.0));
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
        const bool sobre = PtInRect(&zonaB, p->raton) && p->menu.empty();
        if (sobre) redondeado(dc, rect(zonaB.left, r.top, w / n, alto), E(s, 4), mezcla(tm.panel, tm.panelAlt, 0.8));
        if (b.minutos) redondeado(dc, rect(cx - ancho / 2, r.top + alto - std::max(E(s, 3), h), ancho, std::max(E(s, 3), h)), std::min(E(s, 4), std::max(1, h / 2)), sobre ? mezcla(tm.acento, tm.texto, 0.2) : tm.acento);
        if ((n - 1 - i) % cada == 0) {
            accesible::Callado callado;  // el dia y su tiempo los dice la pista
            texto(dc, b.actual ? s->f.negrita : s->f.mini, b.actual ? tm.texto : tm.textoSuave, b.etiqueta, rect(cx - E(s, 40), r.top + alto + E(s, 6), E(s, 80), E(s, 18)), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        anadirPista(p, zonaB, b.pista);
    }
    if (objetivo > 0) {
        const int y = r.top + alto - alto * objetivo / tope;
        for (int x = x0; x < r.right; x += E(s, 9)) linea(dc, (float)x, (float)y, (float)std::min((int)r.right, x + E(s, 5)), (float)y, tm.texto, 1.0f);
        texto(dc, s->f.mini, tm.texto, L"Tu objetivo", rect(r.right - E(s, 90), y - E(s, 18), E(s, 90), E(s, 16)), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
}

COLORREF nivelMapa(int valor) {
    const gui::Tema& tm = gui::tema();
    const COLORREF base = mezcla(tm.panel, tm.panelAlt, 0.9);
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
            redondeado(dc, r, E(s, 4), nivelMapa(peso(q)), plan::mismoDia(f, hoy) ? tm.texto : CLR_INVALID);
            anadirPista(p, rect(cx, r.top, paso, paso), mayuscula(diaCorto(f)) + L": " + detalle(q));
        }
    }
    for (int d = 0; d < 7; d += 2)
        texto(dc, s->f.mini, tm.textoSuave, mayuscula(std::wstring(nombreDia(d)).substr(0, 3)), rect(x, y + E(s, 20) + d * paso - E(s, 1), etiquetas - E(s, 6), lado + E(s, 2)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    int yy = y + E(s, 20) + 7 * paso + E(s, 8), xx = x + etiquetas;
    texto(dc, s->f.mini, tm.textoSuave, L"Menos", rect(xx, yy, E(s, 44), lado), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    xx += E(s, 46);
    for (int v : {0, 10, 30, 60, 120}) {
        redondeado(dc, rect(xx, yy, lado, lado), E(s, 4), nivelMapa(v));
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
    const int hueco = E(s, 16);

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
    anadirPista(p, rect(a.x + a.w - wb, a.y + E(s, 2), wb, E(s, 38)), L"Para lo que has estudiado sin el temporizador");
    a.y += cabeceraPantalla(p, dc, a, L"Estadísticas", mayuscula(diaCorto(desde)) + L" – " + diaCorto(hoy), wb + E(s, 16));
    {
        const wchar_t* t[] = {L"Esta semana", L"4 semanas", L"Cuatrimestre", L"Todo"};
        int x = a.x;
        for (int i = 0; i < 4; ++i) x += chip(s, dc, x, a.y, t[i], p->rango == i, P_RANGO, i) + E(s, 6);
        a.y += E(s, 48);
    }

    // --- Cifras
    const int x = a.x + E(s, 24), wi = a.w - E(s, 48);
    RECT r = rect(a.x, a.y, a.w, E(s, 112));
    tarjeta(p, dc, r);
    {
        const int col = wi / 5, y = a.y + E(s, 18);
        cifraSuelta(p, dc, x, y, col - E(s, 10), gui::aW(plan::duracion(total.minutos)), L"Tiempo", gui::aW(plan::duracion((int)std::lround(total.minutos * 7.0 / std::max(7, dias)))) + L" a la semana");
        cifraSuelta(p, dc, x + col, y, col - E(s, 10), std::to_wstring(activos) + L" de " + std::to_wstring(dias), L"Días con estudio", std::to_wstring((int)std::lround(100.0 * activos / std::max(1, dias))) + L" % de los días");
        cifraSuelta(p, dc, x + 2 * col, y, col - E(s, 10), plural(plan::racha(act, hoy), L"día", L"días"), L"Racha actual", L"La mejor: " + plural(plan::mejorRacha(act), L"día", L"días"));
        cifraSuelta(p, dc, x + 3 * col, y, col - E(s, 10), std::to_wstring(total.respuestas), L"Preguntas", total.tarjetas ? L"y " + plural(total.tarjetas, L"tarjeta", L"tarjetas") : L"respondidas en tests");
        cifraSuelta(p, dc, x + 4 * col, y, col - E(s, 10), total.respuestas ? std::to_wstring((int)std::lround(100.0 * total.aciertos / total.respuestas)) + L" %" : L"–", L"Aciertos",
                    total.respuestas ? std::to_wstring(total.aciertos) + L" bien" : L"Haz un test para verlo");
        for (int i = 1; i < 5; ++i) redondeado(dc, rect(x + i * col - E(s, 14), y + E(s, 2), 1, E(s, 70)), 0, tm.borde);
    }
    a.y = r.bottom + hueco;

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
    r = rect(a.x, a.y, a.w, E(s, 288));
    tarjeta(p, dc, r);
    tituloTarjeta(p, dc, rect(x, a.y + E(s, 16), wi, E(s, 26)), porSemana ? L"Tiempo de estudio por semana" : L"Tiempo de estudio por día");
    if (total.minutos) graficaTiempo(p, dc, rect(x, a.y + E(s, 60), wi, E(s, 212)), v, porSemana ? 0 : c.ajustes.objetivoDiario);
    else {
        RECT rv = {r.left, r.top + E(s, 30), r.right, r.bottom};
        vacio(p, dc, rv, L"Sin tiempo medido en estas fechas", L"Pulsa «Empezar» en Hoy al ponerte a estudiar, o apunta aquí el rato que hayas hecho por tu cuenta.");
    }
    a.y = r.bottom + hueco;

    // --- Por asignatura
    struct Fila { std::size_t i; plan::Dia d; };
    std::vector<Fila> f;
    int maximo = 1;
    for (std::size_t i = 0; i < c.asignaturas.size(); ++i) {
        const plan::Dia q = plan::suma(plan::actividad(c, p->resumen, c.asignaturas[i].codigo), desde, hoy);
        if (!q.algo()) continue;
        f.push_back({i, q});
        maximo = std::max(maximo, q.minutos);
    }
    std::stable_sort(f.begin(), f.end(), [](const Fila& q, const Fila& w) { return q.d.minutos != w.d.minutos ? q.d.minutos > w.d.minutos : q.d.respuestas > w.d.respuestas; });
    const int fila = E(s, 44);
    r = rect(a.x, a.y, a.w, E(s, 82) + std::max(1, (int)f.size()) * fila + E(s, 8));
    tarjeta(p, dc, r);
    tituloTarjeta(p, dc, rect(x, a.y + E(s, 16), wi, E(s, 26)), L"Por asignatura");
    const int wn = std::min(E(s, 260), wi * 32 / 100), wt = E(s, 96), wp = E(s, 90), wa = E(s, 80), xb = x + wn, wbarra = wi - wn - wt - wp - wa - E(s, 10);
    auto titulo = [&](int xx, int w, const std::wstring& t, UINT al) { texto(dc, s->f.mini, tm.textoSuave, t, rect(xx, a.y + E(s, 52), w, E(s, 20)), al | DT_VCENTER | DT_SINGLELINE); };
    titulo(xb, E(s, 160), L"Tiempo de estudio", DT_LEFT);
    titulo(x + wi - wa - wp, wp, L"Preguntas", DT_RIGHT);
    titulo(x + wi - wa, wa, L"Aciertos", DT_RIGHT);
    a.y += E(s, 76);
    if (f.empty()) texto(dc, s->f.texto, tm.textoSuave, L"Nada en estas fechas.", rect(x, a.y, wi, fila), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    for (const Fila& q : f) {
        const int cy = a.y + fila / 2;
        redondeado(dc, rect(x, a.y, wi, 1), 0, mezcla(tm.panel, tm.borde, 0.8));
        const int wc = codigo(p, dc, x, cy - E(s, 10), q.i);
        texto(dc, s->f.texto, tm.texto, gui::aW(c.asignaturas[q.i].nombre), rect(x + wc + E(s, 10), a.y, wn - wc - E(s, 24), fila), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        const int w = (int)(wbarra * (double)q.d.minutos / maximo * crecer(p));
        if (q.d.minutos) redondeado(dc, rect(xb, cy - E(s, 5), std::max(E(s, 6), w), E(s, 10)), E(s, 4), colorDe(q.i));
        texto(dc, s->f.negrita, q.d.minutos ? tm.texto : tm.textoSuave, q.d.minutos ? gui::aW(plan::duracion(q.d.minutos)) : L"–", rect(xb + (q.d.minutos ? std::max(E(s, 6), w) + E(s, 10) : 0), a.y, wt, fila),
              DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s->f.texto, tm.texto, q.d.respuestas ? std::to_wstring(q.d.respuestas) : L"–", rect(x + wi - wa - wp, a.y, wp, fila), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s->f.texto, tm.texto, q.d.respuestas ? std::to_wstring((int)std::lround(100.0 * q.d.aciertos / q.d.respuestas)) + L" %" : L"–", rect(x + wi - wa, a.y, wa, fila), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        zona(s, rect(x, a.y, wi, fila), P_ASIG_VER, (int)q.i * 100);
        a.y += fila;
    }
    a.y = r.bottom + hueco;

    // --- Mapa de actividad
    r = rect(a.x, a.y, a.w, E(s, 232));
    tarjeta(p, dc, r);
    tituloTarjeta(p, dc, rect(x, a.y + E(s, 16), wi, E(s, 26)), L"Mapa de actividad");
    mapa(p, dc, x, a.y + E(s, 54), wi, act);
    return r.bottom;
}

// ================================================================== perfil

namespace {

// Valor con − y + a los lados.
void ajustador(Panel* p, HDC dc, int x, int y, int w, const std::wstring& t, int menos, int dMenos, int mas, int dMas, const std::wstring& que) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const int l = E(s, 32);
    for (int k = 0; k < 2; ++k) {
        const int ac = k ? mas : menos, da = k ? dMas : dMenos;
        RECT r = rect(k ? x + w - l : x, y, l, l);
        const bool h = encima(s, ac, da);
        redondeado(dc, r, E(s, 8), h ? mezcla(tm.panelAlt, tm.acento, 0.2) : tm.panelAlt, h ? mezcla(tm.borde, tm.acento, 0.5) : tm.borde);
        const float cx = (r.left + r.right) / 2.0f, cy = (r.top + r.bottom) / 2.0f, q = (float)E(s, 5), g = std::max(1.4f, (float)s->factor * 1.5f);
        linea(dc, cx - q, cy, cx + q, cy, tm.texto, g);
        if (k) linea(dc, cx, cy - q, cx, cy + q, tm.texto, g);
        accesible::describir(accesible::BOTON, que + (k ? L", media hora más" : L", media hora menos"));
        zona(s, r, ac, da);
        p->pistas.push_back({r, k ? L"Media hora más" : L"Media hora menos"});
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
    const int hueco = E(s, 16);
    a.y += cabeceraPantalla(p, dc, a, L"Tu perfil", L"Se guarda solo en este equipo. Con tu horario y tus objetivos se calcula el plan de la semana.");

    // --- Quien eres
    const int x = a.x + E(s, 26), wi = a.w - E(s, 52);
    RECT r = rect(a.x, a.y, a.w, E(s, 164));
    tarjeta(p, dc, r);
    const int radio = E(s, 52), cy = (r.top + r.bottom) / 2, xt = x + 2 * radio + E(s, 26);
    retrato(p, dc, x + radio, cy, radio);
    RECT rf = rect(x, cy - radio, 2 * radio, 2 * radio);
    if (encima(s, P_FOTO)) arco(dc, x + radio, cy, radio, (float)E(s, 3), 0, 360, tm.acento);
    zona(s, rf, P_FOTO);
    anadirPista(p, rf, pf.foto.empty() ? L"Poner una foto" : L"Cambiar la foto");
    const std::wstring te = pf.creado() ? L"Editar" : L"Crear mi perfil";
    const int wb = anchoBoton(p, dc, te);
    boton(s, dc, rect(x + wi - wb, r.top + E(s, 24), wb, E(s, 38)), te, P_PERFIL_EDITAR, 0, pf.creado() ? SECUNDARIO : PRIMARIO);
    const int wt = x + wi - xt - wb - E(s, 20);
    if (pf.creado()) {
        int y = r.top + E(s, 24);
        texto(dc, s->f.titulo, tm.texto, gui::aW(pf.nombre), rect(xt, y, wt, E(s, 36)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        std::wstring l;
        for (const std::string* q : {&pf.carrera, &pf.curso, &pf.centro})
            if (!q->empty()) l += (l.empty() ? L"" : L"  ·  ") + gui::aW(*q);
        texto(dc, s->f.texto, tm.textoSuave, l.empty() ? L"Añade tu carrera y tu curso" : l, rect(xt, y + E(s, 38), wt, E(s, 22)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (!pf.meta.empty()) texto(dc, s->f.texto, tm.texto, L"Este curso: " + gui::aW(pf.meta), rect(xt, y + E(s, 68), x + wi - xt, E(s, 44)), DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS | DT_EDITCONTROL);
        if (!pf.foto.empty()) enlace(p, dc, x + wi, r.bottom - E(s, 40), L"Quitar la foto", P_FOTO_QUITAR);
    } else {
        texto(dc, s->f.titulo, tm.texto, L"¿Quién estudia aquí?", rect(xt, cy - E(s, 40), wt, E(s, 36)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        texto(dc, s->f.texto, tm.textoSuave, L"Pon tu nombre, tu carrera y una foto. Sin cuenta ni contraseña.", rect(xt, cy, wt, E(s, 44)), DT_LEFT | DT_WORDBREAK);
    }
    a.y = r.bottom + hueco;

    // --- Tiempo para estudiar
    int total = 0;
    for (int m : pf.minutosDia) total += m;
    r = rect(a.x, a.y, a.w, E(s, 232));
    tarjeta(p, dc, r);
    tituloTarjeta(p, dc, rect(x, a.y + E(s, 18), wi, E(s, 26)), L"Tiempo para estudiar", gui::aW(plan::duracion(total)) + L" a la semana");
    texto(dc, s->f.peque, tm.textoSuave, L"Lo que sueles tener libre cada día. «Repartir la semana» usa estas horas.", rect(x, a.y + E(s, 44), wi, E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    const int col = wi / 7;
    for (int i = 0; i < 7; ++i) {
        const int cx = x + i * col, y = a.y + E(s, 78);
        texto(dc, s->f.peque, tm.textoSuave, mayuscula(std::wstring(nombreDia(i)).substr(0, 3)), rect(cx, y, col - E(s, 12), E(s, 20)), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s->f.negrita, pf.minutosDia[i] ? tm.texto : tm.textoSuave, pf.minutosDia[i] ? gui::aW(plan::duracion(pf.minutosDia[i])) : L"Nada", rect(cx, y + E(s, 20), col - E(s, 12), E(s, 24)), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        const int wa = std::min(col - E(s, 12), E(s, 78));
        ajustador(p, dc, cx + (col - E(s, 12) - wa) / 2, y + E(s, 48), wa, L"", P_DIA_MENOS, i, P_DIA_MAS, i,
                   mayuscula(nombreDia(i)) + L": " + (pf.minutosDia[i] ? gui::aW(plan::duracion(pf.minutosDia[i])) : L"nada"));
    }
    texto(dc, s->f.texto, tm.texto, L"Empiezo a estudiar sobre las", rect(x, a.y + E(s, 180), E(s, 220), E(s, 32)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    ajustador(p, dc, x + anchoTexto(dc, s->f.texto, L"Empiezo a estudiar sobre las") + E(s, 16), a.y + E(s, 180), E(s, 140), gui::aW(plan::hora(pf.horaEstudio)), P_HORA_ESTUDIO, -30, P_HORA_ESTUDIO, 30, L"Empiezo a las " + gui::aW(plan::hora(pf.horaEstudio)));
    a.y = r.bottom + hueco;

    // --- Objetivos y fechas de clase
    const bool dos = a.w >= E(s, 760);
    const int w1 = dos ? (a.w - hueco) / 2 : a.w;
    r = rect(a.x, a.y, w1, E(s, 206));
    tarjeta(p, dc, r);
    int y = a.y + E(s, 18);
    tituloTarjeta(p, dc, rect(x, y, w1 - E(s, 52), E(s, 26)), L"Objetivos");
    texto(dc, s->f.peque, tm.textoSuave, L"Nota que quiero en cada asignatura", rect(x, y + E(s, 36), w1 - E(s, 52), E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    int xx = x;
    for (int k = 5; k <= 9; ++k) xx += chip(s, dc, xx, y + E(s, 58), std::to_wstring(k), std::fabs(c.ajustes.notaObjetivo - k) < 0.01, P_OBJETIVO, k) + E(s, 6);
    texto(dc, s->f.peque, tm.textoSuave, L"Estudio al día", rect(x, y + E(s, 104), w1 - E(s, 52), E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    xx = x;
    for (int k : {30, 60, 90, 120, 180}) {
        if (xx + E(s, 70) > a.x + w1) break;
        xx += chip(s, dc, xx, y + E(s, 126), gui::aW(plan::duracion(k)), c.ajustes.objetivoDiario == k, P_OBJETIVO_DIA, k) + E(s, 6);
    }
    RECT r2 = dos ? rect(a.x + w1 + hueco, a.y, a.w - w1 - hueco, E(s, 206)) : rect(a.x, r.bottom + hueco, a.w, E(s, 206));
    tarjeta(p, dc, r2);
    const int x2 = r2.left + E(s, 26), w2 = r2.right - r2.left - E(s, 52);
    y = r2.top + E(s, 18);
    tituloTarjeta(p, dc, rect(x2, y, w2 - E(s, 80), E(s, 26)), L"Fechas de clase");
    enlace(p, dc, x2 + w2, y, L"Cambiar", P_PERIODOS);
    texto(dc, s->f.peque, tm.textoSuave, L"Fuera de ellas y en Navidad no salen clases en tu semana.", rect(x2, y + E(s, 28), w2, E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    for (int k = 0; k < 2; ++k) {
        const Periodo q = plan::periodoDeClases(c, k + 1, hoy);
        const int yy = y + E(s, 64) + k * E(s, 54);
        texto(dc, s->f.negrita, tm.texto, k ? L"Segundo cuatrimestre" : L"Primer cuatrimestre", rect(x2, yy, w2, E(s, 22)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s->f.texto, tm.textoSuave, L"Del " + std::to_wstring(q.desde.dia) + L" de " + gui::aW(Fecha::nombreMes(q.desde.mes)) + L" al " + std::to_wstring(q.hasta.dia) + L" de " + gui::aW(Fecha::nombreMes(q.hasta.mes)) +
                  (c.periodos[k].puesto() ? L"" : L" (aproximadas)"), rect(x2, yy + E(s, 22), w2, E(s, 22)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    a.y = std::max(r.bottom, r2.bottom) + hueco;

    // --- El curso en cifras
    int creditos = 0, hechas = 0, aprobadas = 0;
    for (const Asignatura& q : c.asignaturas) {
        creditos += q.creditos;
        aprobadas += q.notaAcumulada() >= 5 - 1e-9;
        for (const Examen& e : q.examenes) hechas += e.calificado;
    }
    const plan::Actividad act = plan::actividad(c, p->resumen);
    const plan::Dia todo = plan::suma(act, plan::sumarDias(hoy, -20000), hoy);
    r = rect(a.x, a.y, a.w, E(s, 118));
    tarjeta(p, dc, r);
    const int cl = wi / 5;
    y = a.y + E(s, 20);
    cifraSuelta(p, dc, x, y, cl - E(s, 10), std::to_wstring(creditos), L"Créditos", plural((int)c.asignaturas.size(), L"asignatura", L"asignaturas"));
    cifraSuelta(p, dc, x + cl, y, cl - E(s, 10), c.creditosConNota() ? num(c.mediaExpediente()) : L"–", L"Media acumulada", L"de lo evaluado hasta hoy");
    cifraSuelta(p, dc, x + 2 * cl, y, cl - E(s, 10), std::to_wstring(hechas), L"Pruebas con nota", plural(pruebasPendientes(c), L"queda", L"quedan"));
    cifraSuelta(p, dc, x + 3 * cl, y, cl - E(s, 10), std::to_wstring(aprobadas), L"Ya aprobadas", L"con un 5 asegurado");
    cifraSuelta(p, dc, x + 4 * cl, y, cl - E(s, 10), gui::aW(plan::duracion(todo.minutos)), L"Tiempo de estudio", L"medido en total");
    return r.bottom;
}

// =================================================================== temas

namespace {

// El panel en pequeno, con los colores del tema.
void miniatura(Panel* p, HDC dc, RECT r, int estilo) {
    Estado* s = &p->ui;
    const gui::Tema t = ajustes::temaDeEstilo(estilo);
    const ajustes::EstiloDeSerie& e = ajustes::estiloDeSerie(estilo);
    const int w = r.right - r.left, h = r.bottom - r.top, u = std::max(1, h / 28), radio = std::max(0, E(s, 6) * e.esquinas / 100);
    redondeado(dc, r, E(s, 9), t.fondo, t.borde);
    const int lado = w * 23 / 100;
    redondeado(dc, rect(r.left + 1, r.top + 1, lado, h - 2), E(s, 8), t.panel);
    redondeado(dc, rect(r.left + lado - E(s, 8), r.top + 1, E(s, 8), h - 2), 0, t.panel);
    circulo(dc, r.left + 4 * u, r.top + 4 * u, 3 * u / 2, t.acento);
    redondeado(dc, rect(r.left + 6 * u, r.top + 7 * u / 2, lado - 8 * u, u), u, mezcla(t.panel, t.texto, 0.7));
    for (int i = 0; i < 5; ++i) {
        const int y = r.top + (9 + i * 3) * u;
        if (i == 0) redondeado(dc, rect(r.left + 2 * u, y - u, lado - 4 * u, 3 * u), u, mezcla(t.panel, t.acento, t.oscuro ? 0.32 : 0.20));
        redondeado(dc, rect(r.left + 4 * u, y, (lado - 8 * u) * (i == 1 || i == 3 ? 70 : 90) / 100, u), 0, mezcla(t.panel, i ? t.textoSuave : t.texto, 0.75));
    }
    const int x = r.left + lado + 3 * u, wc = r.right - 3 * u - x;
    redondeado(dc, rect(x, r.top + 3 * u, wc * 45 / 100, 2 * u), u, t.texto);
    // Tarjeta principal con la barra de la nota
    RECT c1 = rect(x, r.top + 8 * u, wc * 60 / 100, 9 * u), c2 = rect(x + wc * 60 / 100 + 2 * u, r.top + 8 * u, wc * 40 / 100 - 2 * u, 9 * u);
    redondeado(dc, c1, radio, t.panel, t.borde);
    const int xb = c1.left + 2 * u, wb = c1.right - c1.left - 4 * u;
    redondeado(dc, rect(xb, c1.top + 2 * u, wb * 6 / 10, u), 0, mezcla(t.panel, t.texto, 0.8));
    redondeado(dc, rect(xb, c1.top + 4 * u, wb * 45 / 100, 3 * u / 2), u / 2, t.acento);
    redondeado(dc, rect(xb + wb * 45 / 100 + u / 2, c1.top + 4 * u, wb * 30 / 100, 3 * u / 2), u / 2, mezcla(t.panel, t.acento, 0.35));
    redondeado(dc, rect(xb + wb * 75 / 100 + u, c1.top + 4 * u, wb * 25 / 100 - u, 3 * u / 2), u / 2, mezcla(t.panel, t.textoSuave, 0.3));
    redondeado(dc, c2, radio, t.panel, t.borde);
    for (int i = 0; i < 3; ++i) redondeado(dc, rect(c2.left + 2 * u, c2.top + (2 + 2 * i) * u, (c2.right - c2.left - 4 * u) * (90 - 20 * i) / 100, u), 0, mezcla(t.panel, t.textoSuave, 0.6));
    // Grafica
    RECT c3 = rect(x, r.top + 19 * u, wc, h - 22 * u);
    redondeado(dc, c3, radio, t.panel, t.borde);
    const int alturas[] = {30, 55, 40, 80, 65, 95, 50, 70, 35, 60}, n = 10, paso = (c3.right - c3.left - 3 * u) / n, alto = c3.bottom - c3.top - 2 * u;
    for (int i = 0; i < n; ++i) {
        const int hb = alto * alturas[i] / 100;
        redondeado(dc, rect(c3.left + 2 * u + i * paso, c3.bottom - u - hb, std::max(2, paso - std::max(2, u / 2)), hb), std::max(1, u / 4), i == 5 ? t.acento : mezcla(t.panel, t.acento, 0.5));
    }
}

}  // namespace

int pintarTemas(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const int actual = ajustes::estiloActual(c), n = ajustes::numEstilos();
    const std::wstring tb = L"Ajustar a mano";
    const int wb = anchoBoton(p, dc, tb);
    boton(s, dc, rect(a.x + a.w - wb, a.y + E(s, 2), wb, E(s, 38)), tb, P_AJUSTES);
    a.y += cabeceraPantalla(p, dc, a, L"Temas", actual >= 0 ? L"Ahora usas " + std::wstring(ajustes::estiloDeSerie(actual).nombre) + L". Pulsa otro y cambia todo, también el Profesor." : L"Ahora usas uno retocado a tu gusto. Pulsa otro y cambia todo, también el Profesor.",
                            wb + E(s, 16));

    // --- Color de acento
    const COLORREF ac = deTexto(c.ajustes.colorAcento);
    texto(dc, s->f.texto, tm.texto, L"Color de acento", rect(a.x, a.y, E(s, 130), E(s, 32)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    int x = a.x + E(s, 146);
    for (int i = 0; i < N_ACENTOS; ++i) {
        const COLORREF q = deTexto(ACENTOS[i]);
        const int cx = x + E(s, 12), cy = a.y + E(s, 16);
        circulo(dc, cx, cy, E(s, 11), q);
        if (q == ac || encima(s, P_ACENTO, i)) arco(dc, cx, cy, E(s, 15), (float)std::max(1, E(s, 2)), 0, 360, q == ac ? tm.texto : tm.textoSuave);
        const RECT rq = rect(x - E(s, 5), a.y - E(s, 1), E(s, 34), E(s, 34));
        const std::wstring nombre = mayuscula(gui::nombreDeColor(q));
        accesible::describir(accesible::OPCION, L"Color de acento: " + nombre, q == ac);
        zona(s, rq, P_ACENTO, i);
        p->pistas.push_back({rq, nombre});
        x += E(s, 36);
    }
    const std::wstring tw = L"Claro u oscuro como Windows";
    interruptor(s, dc, a.x + a.w - anchoTexto(dc, s->f.texto, tw) - E(s, 56), a.y - E(s, 2), c.ajustes.temaSistema, tw, P_WINDOWS);
    a.y += E(s, 52);

    // --- Los estilos, primero los oscuros
    const int minimo = E(s, 250), hueco = E(s, 18), cols = std::max(2, (a.w + hueco) / (minimo + hueco)), w = (a.w - (cols - 1) * hueco) / cols, hm = w * 56 / 100, h = hm + E(s, 58);
    for (int modo = 0; modo < 2; ++modo) {
        texto(dc, s->f.subtitulo, tm.texto, modo ? L"Claros" : L"Oscuros", rect(a.x, a.y, a.w, E(s, 26)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        a.y += E(s, 38);
        int k = 0;
        for (int i = 0; i < n; ++i) {
            const ajustes::EstiloDeSerie& e = ajustes::estiloDeSerie(i);
            if (e.oscuro != (modo == 0)) continue;
            const int cx = a.x + (k % cols) * (w + hueco), cy = a.y + k / cols * (h + hueco);
            ++k;
            RECT r = rect(cx, cy, w, hm);
            miniatura(p, dc, r, i);
            const bool sel = i == actual, enc = encima(s, P_ESTILO, i);
            if (sel || enc) {
                RECT m = r;
                InflateRect(&m, E(s, 4), E(s, 4));
                contorno(dc, m, E(s, 12), sel ? tm.acento : tm.textoSuave, (float)E(s, sel ? 3 : 2));
            }
            texto(dc, s->f.negrita, tm.texto, e.nombre, rect(cx + E(s, 2), cy + hm + E(s, 10), w - E(s, 70), E(s, 22)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            if (sel) texto(dc, s->f.peque, tm.textoSuave, L"En uso", rect(cx + w - E(s, 70), cy + hm + E(s, 10), E(s, 68), E(s, 22)), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            texto(dc, s->f.peque, tm.textoSuave, e.lema, rect(cx + E(s, 2), cy + hm + E(s, 32), w - E(s, 4), E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            accesible::describir(accesible::OPCION, std::wstring(L"Tema ") + e.nombre + L", " + e.lema + (e.oscuro ? L", oscuro" : L", claro"), sel);
            zona(s, rect(cx, cy, w, h), P_ESTILO, i);
        }
        a.y += (k + cols - 1) / cols * (h + hueco) + E(s, 12);
    }
    return a.y;
}

// ================================================================ acciones

bool datosAccion(Panel* p, int accion, int dato) {
    Curso& c = app::curso();
    switch (accion) {
        case P_RANGO:
            p->rango = dato;
            p->entrada = GetTickCount64();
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
            c.ajustes.objetivoDiario = c.ajustes.objetivoDiario == dato ? 0 : dato;
            app::guardar();
            return true;
        case P_PERIODOS: app::editarPeriodos(); return true;
        case P_ESTILO:
            if (dato < 0 || dato >= ajustes::numEstilos()) return true;
            ajustes::ponerEstiloDeSerie(c, dato);
            app::guardar();
            app::aplicarTema();
            return true;
        case P_ACENTO:
            if (dato < 0 || dato >= N_ACENTOS) return true;
            c.ajustes.colorAcento = ACENTOS[dato];
            app::guardar();
            app::aplicarTema();
            return true;
        case P_WINDOWS:
            c.ajustes.temaSistema = !c.ajustes.temaSistema;
            app::guardar();
            app::aplicarTema();
            return true;
        default: return false;
    }
}

}  // namespace panel
