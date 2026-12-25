// GuiPanelFoco.cpp - El rato de estudio en marcha: un cielo que se llena, una estrella por minuto.
//
// Es el mismo dibujo dentro de la ventana y a pantalla completa (F11). A pantalla completa los botones se
// esconden solos cuando el raton lleva un rato quieto.
#include "PanelUi.hpp"

#include <algorithm>
#include <cmath>

#include "Expediente.hpp"
#include "Musica.hpp"

namespace panel {

namespace {

int minutosHechos(const SesionViva& v) { return (int)((v.hecho() + 20000) / 60000); }

// Letras grandes propias, solo para el reloj.
HFONT letraReloj(int px) {
    static HFONT f = NULL;
    static int de = 0;
    if (de != px) {
        if (f) DeleteObject(f);
        f = CreateFontW(-px, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Universalis Aula");
        de = px;
    }
    return f;
}

unsigned semillaDe(const std::string& t) {
    unsigned h = 2166136261u;
    for (const char ch : t) h = (h ^ (unsigned char)ch) * 16777619u;
    return h ? h : 1;
}

double azar(unsigned& s) {  // 0..1, siempre igual para la misma asignatura: cada una tiene su cielo
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return (s % 100000) / 100000.0;
}

struct Punto { float x, y, r; };

// Un sitio para cada minuto. Van de cinco en cinco: cada grupo es una constelacion pequena en su trozo de cielo,
// alrededor del reloj y de los botones, que se quedan limpios.
std::vector<Punto> estrellasDe(const RECT& r, const std::string& asignatura, int n, double esc) {
    std::vector<Punto> v;
    unsigned s = semillaDe(asignatura + "cielo");
    const double w = r.right - r.left, h = r.bottom - r.top;
    const auto tapa = [&](double x, double y, double m) { return std::fabs(x - w / 2) < w * (y > h * 0.58 ? 0.37 : 0.27) + m && y > h * 0.20 - m && y < h * 0.80 + m; };
    const int grupos = std::max(1, (n + 4) / 5);
    // De que tamano: lo que deja el cielo libre entre todas
    const double radio = std::min(std::min(w, h) * 0.13, std::sqrt(w * h * 0.42 / grupos) * 0.40);
    std::vector<std::pair<double, double> > centros;
    for (int g = 0; g < grupos; ++g) {
        double bx = w * 0.1, by = h * 0.12, mejor = -1;
        for (int k = 0; k < 90; ++k) {
            const double x = radio + (w - 2 * radio) * azar(s), y = radio + (h * 0.84 - 2 * radio) * azar(s);
            if (tapa(x, y, radio * 0.75)) continue;
            double d = 1e9;
            for (const auto& q : centros) d = std::min(d, std::hypot(q.first - x, q.second - y));
            if (d > mejor) mejor = d, bx = x, by = y;
            if (centros.empty()) break;
        }
        centros.push_back({bx, by});
        // Cinco estrellas en un camino que gira poco: se lee como una figura, no como un garabato
        double x = 0, y = 0, rumbo = azar(s) * 6.283, gira = azar(s) < 0.5 ? 1 : -1, mx = 0, my = 0;
        double px[5], py[5];
        for (int k = 0; k < 5; ++k) {
            px[k] = x, py[k] = y;
            mx += x / 5, my += y / 5;
            const double paso = radio * (0.42 + 0.34 * azar(s));
            x += std::cos(rumbo) * paso, y += std::sin(rumbo) * paso;
            rumbo += gira * (0.35 + 0.85 * azar(s));
            if (azar(s) < 0.3) gira = -gira;
        }
        for (int k = 0; k < 5 && (int)v.size() < n; ++k) v.push_back({(float)(bx + px[k] - mx), (float)(by + py[k] - my), (float)(esc * (1.3 + 1.5 * azar(s)))});
    }
    return v;
}

const COLORREF NOCHE = RGB(10, 12, 30), CENIT = RGB(17, 20, 52), CLARO = RGB(236, 238, 252);

void botonCielo(Estado* s, HDC dc, RECT r, const char* ico, const std::wstring& t, int accion, bool primario, COLORREF col) {
    const bool h = encima(s, accion);
    const COLORREF fondo = primario ? mezcla(col, CLARO, h ? 0.25 : 0.0) : mezcla(CENIT, CLARO, h ? 0.20 : 0.10), tinta = primario ? gui::tintaSobre(fondo) : CLARO;
    redondeado(dc, r, E(s, 8), fondo);
    int x = r.left + (r.right - r.left - anchoTexto(dc, s->f.negrita, t) - (ico ? E(s, 24) : 0)) / 2;
    if (ico) {
        icono(s, dc, ico, x + E(s, 8), (r.top + r.bottom) / 2, E(s, 16), tinta, 2.0);
        x += E(s, 24);
    }
    texto(dc, s->f.negrita, tinta, t, rect(x, r.top, r.right - x, r.bottom - r.top), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    accesible::describir(accesible::BOTON, t);
    zona(s, r, accion);
}

// Todo el cielo: fondo, estrellas de lo hecho, reloj y, si se ven, los botones.
void pintarCielo(Panel* p, HDC dc, RECT r, int radio, bool botones) {
    Estado* s = &p->ui;
    const SesionViva& v = p->sesion;
    const COLORREF col = mezcla(colorDeCodigo(v.asignatura), CLARO, 0.12);
    const int w = r.right - r.left, h = r.bottom - r.top, cx = (r.left + r.right) / 2;
    const double esc = std::max(1.0, std::min(w / 900.0, h / 520.0)) * s->factor;
    const int guardado = SaveDC(dc);
    if (radio) {
        HRGN rg = CreateRoundRectRgn(r.left, r.top, r.right + 1, r.bottom + 1, radio * 2, radio * 2);
        ExtSelectClipRgn(dc, rg, RGN_AND);
        DeleteObject(rg);
    }
    degradado(dc, r, 0, NOCHE, mezcla(CENIT, col, 0.16));

    // El horizonte: lo que falta de rato es el camino hasta la derecha
    const double hecho = std::min(1.0, v.hecho() / (v.minutos * 60000.0));
    const int yh = r.top + h * 86 / 100;
    linea(dc, (float)r.left, (float)yh, (float)r.right, (float)yh, mezcla(CENIT, CLARO, 0.20), 1);
    linea(dc, (float)r.left, (float)yh, (float)(r.left + w * hecho), (float)yh, v.pausada ? mezcla(CENIT, col, 0.5) : col, (float)std::max(2.0, 2.2 * s->factor));
    const int paso = v.minutos <= 30 ? 5 : v.minutos <= 90 ? 15 : 30;
    {
        accesible::Callado callado;
        for (int m = paso; m < v.minutos; m += paso) {
            const int x = r.left + (int)((long long)w * m / v.minutos);
            linea(dc, (float)x, (float)yh - E(s, 4), (float)x, (float)yh, mezcla(CENIT, CLARO, 0.35), 1);
            texto(dc, s->f.mini, mezcla(CENIT, CLARO, 0.55), std::to_wstring(m), rect(x - E(s, 24), yh + E(s, 5), E(s, 48), E(s, 18)), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }

    // Una estrella por minuto; cada cinco, una constelacion
    const std::vector<Punto> estrellas = estrellasDe(r, v.asignatura + v.que, std::min(240, v.minutos), esc);
    const double minutos = v.hecho() / 60000.0;
    const int llenas = std::min((int)estrellas.size(), (int)minutos);
    for (int i = 1; i < llenas; ++i)
        if (i % 5) {
            const Punto &a = estrellas[(std::size_t)i - 1], &b = estrellas[(std::size_t)i];
            linea(dc, r.left + a.x, r.top + a.y, r.left + b.x, r.top + b.y, mezcla(CENIT, col, 0.42), (float)s->factor);
        }
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    for (std::size_t i = 0; i < estrellas.size(); ++i) {
        const Punto& q = estrellas[i];
        const bool llena = (int)i < llenas, esta = (int)i == llenas && !v.pausada;
        const double brillo = llena ? 1 : esta ? 0.25 + 0.75 * (minutos - (int)minutos) : 0.16;
        const float rr = llena || esta ? q.r * 1.35f : q.r * 0.7f;
        Gdiplus::SolidBrush br(gc(mezcla(CENIT, llena ? mezcla(CLARO, col, 0.25) : CLARO, brillo)));
        g.FillEllipse(&br, r.left + q.x - rr, r.top + q.y - rr, rr * 2, rr * 2);
    }

    // Que y cuanto queda
    std::wstring nombre = gui::aW(v.que), que;
    if (const Asignatura* as = app::curso().buscarPorCodigo(v.asignatura)) nombre = gui::aW(as->nombre), que = gui::aW(v.que);
    const int px = (int)std::min(w * 0.17, h * 0.27), cy = r.top + h * 46 / 100;
    const int wt = std::min(w - E(s, 40), E(s, 760));
    texto(dc, letraReloj(px), v.pausada ? mezcla(CENIT, CLARO, 0.55) : CLARO, reloj(p), rect(r.left, cy - px * 6 / 10, w, px * 12 / 10), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    const int hs = altoDeLetra(dc, s->f.subtitulo);
    texto(dc, s->f.subtitulo, CLARO, nombre, rect(cx - wt / 2, cy - px * 6 / 10 - hs - E(s, 4), wt, hs), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    const std::wstring debajo = (que.empty() ? L"" : que + L", ") + (v.pausada ? L"en pausa" : horas(v.minutos));
    texto(dc, s->f.texto, mezcla(CENIT, CLARO, 0.72), debajo, rect(cx - wt / 2, cy + px * 6 / 10 + E(s, 2), wt, E(s, 24)), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    if (botones) {
        const std::wstring t1 = v.pausada ? L"Seguir" : L"Pausar", t2 = L"Terminar ya", t3 = musica::sonando() ? musica::nombre(musica::sonando()) : L"Música", t4 = p->entera ? L"Salir (Esc)" : L"Pantalla completa";
        struct B { std::wstring t; const char* i; int accion; bool primario; };
        const B bs[] = {{t1, v.pausada ? "play" : "pause", P_PAUSA, true}, {t2, "check", P_TERMINAR, false}, {t3, "music", P_MUSICA, false}, {t4, p->entera ? "x" : "maximize-2", P_ENTERA, false}};
        int total = -E(s, 10);
        for (const B& b : bs) total += anchoTexto(dc, s->f.negrita, b.t) + E(s, 58) + E(s, 10);
        const bool cortos = total > w - E(s, 32);  // sin sitio: solo los dos primeros llevan nombre
        if (cortos) total = -E(s, 10);
        for (int i = 0; i < 4 && cortos; ++i) total += (i < 2 ? anchoTexto(dc, s->f.negrita, bs[i].t) + E(s, 58) : E(s, 44)) + E(s, 10);
        int x = cx - total / 2;
        const int y = r.top + h * 70 / 100;
        for (int i = 0; i < 4; ++i) {
            const bool solo = cortos && i >= 2;
            const int wb = solo ? E(s, 44) : anchoTexto(dc, s->f.negrita, bs[i].t) + E(s, 58);
            const RECT rb = rect(x, y, wb, E(s, 42));
            if (solo) {
                redondeado(dc, rb, E(s, 8), mezcla(CENIT, CLARO, encima(s, bs[i].accion) ? 0.20 : 0.10));
                icono(s, dc, bs[i].i, x + wb / 2, y + E(s, 21), E(s, 16), CLARO, 2.0);
                accesible::describir(accesible::BOTON, bs[i].t);
                zona(s, rb, bs[i].accion);
                anadirPista(s, rb, bs[i].t);
            } else {
                botonCielo(s, dc, rb, bs[i].i, bs[i].t, bs[i].accion, bs[i].primario, col);
            }
            x += wb + E(s, 10);
        }
    }
    RestoreDC(dc, guardado);
}

}  // namespace

std::wstring reloj(Panel* p) {
    const ULONGLONG total = (ULONGLONG)p->sesion.minutos * 60000, h = p->sesion.hecho();
    const int seg = (int)((total > h ? total - h + 999 : 0) / 1000);
    wchar_t t[24];
    if (seg >= 3600) _snwprintf(t, 23, L"%d:%02d:%02d", seg / 3600, seg / 60 % 60, seg % 60);
    else _snwprintf(t, 23, L"%d:%02d", seg / 60, seg % 60);
    t[23] = 0;
    return t;
}

void empezarSesion(Panel* p, const std::string& asignatura, const std::string& que, int minutos, int bloque) {
    SesionViva v;
    v.activa = true;
    v.asignatura = asignatura;
    v.que = que;
    v.minutos = std::max(5, minutos);
    v.bloque = bloque;
    v.empezo = Fecha::hoy();
    v.desde = GetTickCount64();
    p->sesion = v;
    if (app::curso().ajustes.musicaAlConcentrarse && musica::sonando() == musica::NADA && musica::ultimo() != musica::NADA) musica::tocar(musica::ultimo());
    irA(S_SESION);
}

// Apunta el tiempo y marca el bloque si se ha hecho casi entero.
void acabarSesion(Panel* p, bool completa) {
    if (!p->sesion.activa) return;
    const SesionViva v = p->sesion;
    const int minutos = completa ? v.minutos : std::min(v.minutos, minutosHechos(v));
    Curso& c = app::curso();
    ponerEntera(p, false);
    p->sesion = SesionViva();
    if (minutos > 0) {
        Sesion s;
        s.asignatura = v.asignatura;
        s.que = v.que;
        s.cuando = v.empezo;
        s.minutos = minutos;
        c.sesiones.push_back(s);
        for (Bloque& b : c.bloques)
            if (v.bloque && b.id == v.bloque && minutos * 10 >= b.minutos * 6) b.hecho = true;
        if (Asignatura* a = c.buscarPorCodigo(v.asignatura))  // lo estudiado era un tema: queda visto y con su repaso puesto
            for (Tema& t : a->temas)
                if (t.nombre == v.que && minutos * 10 >= v.minutos * 6) temario::estudiado(t, plan::soloDia(Fecha::hoy()));
        app::guardar();
    }
    if (p->ui.seccion == S_SESION) irA(S_HOY);
    avisar(minutos > 0 ? horas(minutos) + L" apuntados" : L"Sesión cerrada sin apuntar nada", minutos > 0);
    if (!completa) return;
    if (c.ajustes.campana) musica::campana(0);
    avisarFuera(&p->ui, L"Rato de estudio terminado", horas(minutos) + L" de " + gui::aW(v.asignatura.empty() ? v.que : v.asignatura) + L". Descansa " + std::to_wstring(c.ajustes.descanso) + L" minutos.");
}

bool Panel::cerrar() {
    if (!sesion.activa || !capturaEn.empty()) return true;
    const int minutos = std::min(sesion.minutos, minutosHechos(sesion));
    if (minutos < 1) return true;
    ponerEntera(this, false);
    if (!gui::preguntar(ui.ventana, L"Hay un rato de estudio en marcha (" + horas(minutos) + L").\n\n¿Apuntarlo y salir?")) return false;
    acabarSesion(this, false);
    return true;
}

void ponerEntera(Panel* p, bool si) {
    if (si == p->entera || (si && !p->sesion.activa)) return;
    HWND w = p->ui.ventana;
    if (si) {
        MONITORINFO mi = {};
        mi.cbSize = sizeof(mi);
        p->antesDeEntera.length = sizeof(p->antesDeEntera);
        if (!GetWindowPlacement(w, &p->antesDeEntera) || !GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &mi)) return;
        p->estiloVentana = GetWindowLongPtrW(w, GWL_STYLE);
        p->entera = true;
        SetWindowLongPtrW(w, GWL_STYLE, p->estiloVentana & ~(LONG_PTR)(WS_OVERLAPPEDWINDOW | WS_MAXIMIZE));
        SetWindowPos(w, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    } else {
        p->entera = false;
        SetWindowLongPtrW(w, GWL_STYLE, p->estiloVentana);
        SetWindowPlacement(w, &p->antesDeEntera);
        SetWindowPos(w, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
    p->ratonEn = GetTickCount64();
    p->ui.scroll = 0;
    repintar(&p->ui);
}

void pintarEntera(Panel* p, HDC dc, RECT cliente) { pintarCielo(p, dc, cliente, 0, GetTickCount64() - p->ratonEn < 3500 || p->ui.foco); }

int pintarSesion(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    if (!p->sesion.activa) return a.y;
    const int pie = E(s, 48), alto = std::max(E(s, 420), std::min(E(s, 760), s->altoVisible - pie - E(s, 56)));
    pintarCielo(p, dc, rect(a.x, a.y, a.w, alto), E(s, 10), true);
    const int y = a.y + alto + E(s, 12);
    texto(dc, s->f.texto, tm.textoSuave, L"Puedes seguir usando el programa: el reloj queda en la barra de arriba. Espacio lo pausa.", rect(a.x, y, a.w - E(s, 120), E(s, 28)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    enlace(s, dc, a.x + a.w, y, L"Descartar", P_DESCARTAR_SESION);
    return y + E(s, 28);
}

}  // namespace panel
