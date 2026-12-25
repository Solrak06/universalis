// GuiPanel.cpp - La ventana principal: menu, acciones, teclado y las piezas que se repiten en las pantallas.
//
// El marco (barra, menu lateral, buscador, avisos, lector de pantalla) es el de lis/. Cada pintado apunta
// las zonas pulsables; el raton y el teclado se resuelven contra ellas. Los datos y los formularios estan
// en GuiMain.cpp (app::).
#include "PanelUi.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

#include "Expediente.hpp"
#include "Rutas.hpp"

namespace panel {

namespace {

Panel g_p;

js::Valor leerResumen() {
    std::ifstream f(rutas::unir(rutas::directorioDelEjecutable(), "datos/profesor/resumen.json").c_str(), std::ios::binary);
    js::Valor todo;
    if (!f) return todo;
    std::string contenido((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::string error;
    if (!js::Valor::parsear(contenido, todo, error)) return js::Valor();
    return todo;
}

}  // namespace

Panel& estado() { return g_p; }

// =================================================================== textos

std::wstring num(double v, int decimales) {
    std::wstring t = gui::aW(formatearNota(v, decimales));
    std::replace(t.begin(), t.end(), L'.', L',');
    return t;
}

std::wstring metaCorta(double m) { return num(m, m == std::floor(m) ? 0 : 1); }
std::wstring necesita(double n) { return num(std::ceil(n * 10 - 1e-6) / 10, 1); }
std::wstring horas(int minutos) { return gui::aW(plan::duracion(minutos)); }

std::wstring cuentaAtras(long dias) {
    if (dias == 0) return L"hoy";
    if (dias == 1) return L"mañana";
    if (dias == -1) return L"ayer";
    if (dias < 0) return L"hace " + std::to_wstring(-dias) + L" días";
    return L"en " + std::to_wstring(dias) + L" días";
}

COLORREF colorDe(std::size_t i) {
    const Curso& c = app::curso();
    return i < c.asignaturas.size() ? gui::colorDeAsignatura(c.asignaturas[i].color, i) : gui::tema().textoSuave;
}

std::wstring tareaDeEjemplo() {
    const std::vector<Asignatura>& v = app::curso().asignaturas;
    return L"memoria de " + (v.empty() ? std::wstring(L"Química") : gui::aW(v.back().codigo)) + L" el viernes";
}

COLORREF colorDeCodigo(const std::string& codigo) {
    const Curso& c = app::curso();
    for (std::size_t i = 0; i < c.asignaturas.size(); ++i)
        if (!codigo.empty() && c.asignaturas[i].codigo == codigo) return colorDe(i);
    return mezcla(gui::tema().textoSuave, gui::tema().borde, 0.2);
}

COLORREF colorDias(long dias) {
    const gui::Tema& tm = gui::tema();
    const int aviso = app::curso().ajustes.diasDeAviso;
    if (dias <= std::max(1, aviso / 3)) return tm.mal;
    if (dias <= aviso) return tm.medio;
    return tm.textoSuave;
}

bool objetivoCumplido(const Asignatura& a, double objetivo) { return a.notaAcumulada() >= objetivo - 1e-9; }

int sinPoner(const Asignatura& a) {
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    int n = 0;
    for (const Examen& e : a.examenes) n += !e.calificado && hoy.diasHasta(e.fecha) < 0;
    return n;
}

std::wstring faltanNotas(int n) { return n == 1 ? L"Falta 1 nota" : L"Faltan " + std::to_wstring(n) + L" notas"; }

double crecer(Panel* p) { return lis::crecer(&p->ui); }

// =================================================================== piezas

int anchoBoton(Panel* p, HDC dc, const std::wstring& t, bool conIcono) { return lis::anchoBoton(&p->ui, dc, t, conIcono); }

int cabeceraPantalla(Panel* p, HDC dc, Area a, const std::wstring& titulo, const std::wstring& sub, int derecha) {
    return cabecera(&p->ui, dc, a, titulo, sub, derecha);
}

int cifraSuelta(Panel* p, HDC dc, int x, int y, int w, const std::wstring& valor, const std::wstring& nombre, const std::wstring& sub) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const int hn = altoDeLetra(dc, s->f.peque), hv = altoDeLetra(dc, s->f.titulo);
    texto(dc, s->f.peque, tm.textoSuave, nombre, rect(x, y, w, hn), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    texto(dc, anchoTexto(dc, s->f.titulo, valor) > w ? s->f.subtitulo : s->f.titulo, tm.texto, valor, rect(x, y + hn + E(s, 1), w, hv), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (sub.empty()) return hn + hv + E(s, 2);
    texto(dc, s->f.peque, tm.textoSuave, sub, rect(x, y + hn + hv + E(s, 2), w, hn), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    return 2 * hn + hv + E(s, 2);
}

int filaCifras(Panel* p, HDC dc, int x, int y, int w, const std::vector<Cifra>& v) {
    Estado* s = &p->ui;
    const int n = (int)v.size(), hueco = E(s, 24), porFila = std::max(1, std::min(n, (w + hueco) / (E(s, 132) + hueco))), ancho = (w - (porFila - 1) * hueco) / porFila;
    int alto = 0;
    for (int i = 0; i < n; ++i) {
        if (i && i % porFila == 0) {
            y += alto + E(s, 18);
            alto = 0;
        }
        const Cifra& q = v[(std::size_t)i];
        alto = std::max(alto, cifraSuelta(p, dc, x + i % porFila * (ancho + hueco), y, ancho, q.valor, q.nombre, q.sub));
    }
    return y + alto;
}

int codigo(Panel* p, HDC dc, int x, int y, std::size_t asignatura) {
    Estado* s = &p->ui;
    const Curso& c = app::curso();
    if (asignatura >= c.asignaturas.size()) return 0;
    const std::wstring t = gui::aW(c.asignaturas[asignatura].codigo);
    const int w = std::min(anchoTexto(dc, s->f.peque, t), E(s, 96));
    circulo(dc, x + E(s, 4), y + E(s, 10), E(s, 4), colorDe(asignatura));
    texto(dc, s->f.peque, gui::tema().textoSuave, t, rect(x + E(s, 13), y, w + 2, E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    return E(s, 13) + w;
}

void fila(Panel* p, HDC dc, int x, int y, int w, const Fila& f, int derecha) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const int alto = E(s, ALTO_FILA), hn = altoDeLetra(dc, s->f.negrita), hp = altoDeLetra(dc, s->f.peque), ty = f.sub.empty() ? y + (alto - hn) / 2 : y + (alto - hn - hp) / 2;
    if (f.accion) realce(s, dc, rect(x - E(s, 10), y + 1, w + E(s, 20) - derecha, alto - 1), f.accion, f.dato_);
    int xt = x;
    if (f.c != CLR_INVALID) {
        redondeado(dc, rect(x, y + E(s, 12), E(s, 3), alto - E(s, 24)), E(s, 1), f.c);
        xt += E(s, 15);
    }
    int fin = x + w - derecha;
    if (!f.dato.empty()) {
        const int wd = std::min(anchoTexto(dc, s->f.texto, f.dato) + 2, w / 2);
        texto(dc, s->f.texto, f.cDato != CLR_INVALID ? f.cDato : tm.textoSuave, f.dato, rect(fin - wd, y, wd, alto), DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        fin -= wd + E(s, 16);
    }
    texto(dc, s->f.negrita, tm.texto, f.t, rect(xt, ty, fin - xt, hn), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (!f.sub.empty()) texto(dc, s->f.peque, tm.textoSuave, f.sub, rect(xt, ty + hn, fin - xt, hp), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    raya(s, dc, x, y + alto, w);
    if (!f.accion) return;
    accesible::describir(accesible::BOTON, f.leida.empty() ? f.t + (f.sub.empty() ? L"" : L", " + f.sub) + (f.dato.empty() ? L"" : L", " + f.dato) : f.leida);
    zona(s, rect(x - E(s, 10), y, w + E(s, 20) - derecha, alto), f.accion, f.dato_);
}

void puntos(Panel* p, HDC dc, int cx, int cy, int accion, int dato, const std::wstring& de) {
    Estado* s = &p->ui;
    botonSolo(s, dc, rect(cx - E(s, 17), cy - E(s, 17), E(s, 34), E(s, 34)), "ellipsis", L"Más opciones de " + de, accion, dato);
}

void flecha(Panel* p, HDC dc, RECT r, int accion, int dato, const std::wstring& t) { botonSolo(&p->ui, dc, r, dato < 0 ? "chevron-left" : "chevron-right", t, accion, dato); }

void barraNota(Panel* p, HDC dc, RECT r, std::size_t asignatura, double final, bool marca) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    if (asignatura >= c.asignaturas.size()) return;
    const plan::Reparto rep = plan::reparto(c.asignaturas[asignatura]);
    const COLORREF col = colorDe(asignatura), base = mezcla(tm.fondo, tm.texto, tm.oscuro ? 0.10 : 0.08);
    const int w = r.right - r.left, h = r.bottom - r.top, radio = std::min(h / 2, E(s, 3));
    const double k = crecer(p);
    redondeado(dc, r, radio, base);
    auto tramo = [&](double desde, double cuanto, COLORREF color) {
        const int x1 = r.left + (int)std::lround(w * desde * k / 100.0), x2 = r.left + (int)std::lround(w * (desde + cuanto) * k / 100.0);
        if (cuanto <= 0.01 || x2 - x1 < 1) return;
        const int hueco = desde > 0.01 ? std::max(1, E(s, 2)) : 0;
        redondeado(dc, rect(x1 + hueco, r.top, std::max(h / 2, x2 - x1 - hueco), h), radio, color);
    };
    tramo(0, rep.conseguido, col);
    tramo(rep.conseguido, rep.enJuego, mezcla(tm.fondo, col, tm.oscuro ? 0.36 : 0.32));
    tramo(rep.conseguido + rep.enJuego, rep.perdido, mezcla(tm.fondo, tm.textoSuave, tm.oscuro ? 0.32 : 0.36));
    if (final >= 0) {
        const int x = r.left + (int)std::lround(w * std::min(10.0, final) / 10.0);
        circulo(dc, x, (r.top + r.bottom) / 2, h / 2 + E(s, 3), tm.fondo, col, (float)E(s, 2));
    }
    if (marca) {
        const int x = r.left + (int)std::lround(w * c.ajustes.notaObjetivo / 10.0);
        rellenar(dc, rect(x - E(s, 1), r.top - E(s, 4), std::max(2, E(s, 2)), h + E(s, 8)), tm.texto);
    }
    RECT zonaPista = r;
    InflateRect(&zonaPista, 0, E(s, 8));
    anadirPista(s, zonaPista, L"Conseguido " + num(rep.conseguido / 10) + L"  ·  En juego " + num(rep.enJuego / 10) + L"  ·  Perdido " + num(rep.perdido / 10));
}

void leyendaNota(Panel* p, HDC dc, int x, int y, std::size_t asignatura) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const plan::Reparto r = plan::reparto(app::curso().asignaturas[asignatura]);
    const COLORREF col = colorDe(asignatura);
    const struct { std::wstring t; COLORREF c; } partes[] = {
        {L"Conseguido " + num(r.conseguido / 10), col},
        {L"En juego " + num(r.enJuego / 10), mezcla(tm.fondo, col, tm.oscuro ? 0.36 : 0.32)},
        {L"Perdido " + num(r.perdido / 10), mezcla(tm.fondo, tm.textoSuave, tm.oscuro ? 0.32 : 0.36)}};
    accesible::Callado callado;  // la barra ya dice estas tres cifras
    for (const auto& q : partes) {
        redondeado(dc, rect(x, y + E(s, 5), E(s, 10), E(s, 10)), E(s, 2), q.c);
        const int w = anchoTexto(dc, s->f.peque, q.t);
        texto(dc, s->f.peque, tm.textoSuave, q.t, rect(x + E(s, 16), y, w + E(s, 2), E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        x += E(s, 16) + w + E(s, 18);
    }
}

int nada(Panel* p, HDC dc, Area a, const std::wstring& titulo, const std::wstring& t, const std::wstring& hacer, int accion) {
    return vacio(&p->ui, dc, a.x, a.y, std::min(a.w, E(&p->ui, 620)), titulo, t, hacer, accion);
}

namespace {
void prepararFoto(Panel* p) {
    const std::string& ruta = app::curso().perfil.foto;
    if (ruta == p->fotoRuta && (p->foto || ruta.empty())) return;
    delete p->foto;
    p->foto = NULL;
    p->fotoRuta = ruta;
    if (ruta.empty()) return;
    const std::string completa = rutas::esAbsoluta(ruta) ? ruta : rutas::unir(rutas::directorioDelEjecutable(), ruta);
    Gdiplus::Bitmap original(gui::aW(completa).c_str());
    if (original.GetLastStatus() != Gdiplus::Ok || !original.GetWidth() || !original.GetHeight()) return;
    // Copia propia: asi el fichero no se queda abierto y se puede cambiar la foto
    p->foto = new Gdiplus::Bitmap(256, 256, PixelFormat32bppPARGB);
    Gdiplus::Graphics g(p->foto);
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    const int lado = (int)std::min(original.GetWidth(), original.GetHeight());
    g.DrawImage(&original, Gdiplus::Rect(0, 0, 256, 256), ((int)original.GetWidth() - lado) / 2, ((int)original.GetHeight() - lado) / 2, lado, lado, Gdiplus::UnitPixel);
}
}  // namespace

void retrato(Panel* p, HDC dc, int cx, int cy, int radio) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Perfil& pf = app::curso().perfil;
    prepararFoto(p);
    if (p->foto) {
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        Gdiplus::TextureBrush b(p->foto, Gdiplus::WrapModeClamp);
        const float k = radio * 2 / 256.0f;
        b.TranslateTransform((float)(cx - radio), (float)(cy - radio));
        b.ScaleTransform(k, k);
        g.FillEllipse(&b, cx - radio, cy - radio, radio * 2, radio * 2);
        return;
    }
    unsigned long rgb = 0;
    COLORREF fondo = colorDesdeTexto(pf.color, rgb) ? RGB((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255) : tm.acento;
    if (!pf.creado()) fondo = tm.panelAlt;
    circulo(dc, cx, cy, radio, fondo);
    accesible::Callado callado;
    std::wstring ini;  // iniciales del primer y del ultimo nombre
    bool inicio = true;
    for (const wchar_t c : gui::aW(pf.nombre)) {
        if (c == L' ') inicio = true;
        else if (inicio) {
            ini += c;
            inicio = false;
        }
    }
    ini = ini.substr(0, 2);
    if (ini.empty()) {
        icono(s, dc, "users", cx, cy, radio, tm.textoSuave);
        return;
    }
    CharUpperBuffW(&ini[0], (DWORD)ini.size());
    texto(dc, radio >= E(s, 40) ? s->f.titulo : s->f.negrita, gui::tintaSobre(fondo), ini, rect(cx - radio, cy - radio, radio * 2, radio * 2), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void avisar(const std::wstring& t, bool conDeshacer) { lis::avisar(&g_p.ui, t, conDeshacer); }

// =================================================================== marco

std::vector<ItemLado> Panel::lado() const {
    return {{S_HOY, L"Hoy", "sun", false},
            {S_SEMANA, L"Semana", "calendar-clock", false},
            {S_CALENDARIO, L"Calendario", "calendar-days", false},
            {S_TAREAS, L"Tareas", "list-todo", false},
            {S_ASIGNATURAS, L"Asignaturas", "book-open", false, true},
            {S_NOTAS, L"Notas", "award", false},
            {S_EXPEDIENTE, L"Expediente", "graduation-cap", false},
            {S_PROFESOR, L"Profesor", "brain", false, true},
            {S_ESTADISTICAS, L"Estadísticas", "chart-column", false},
            {S_PERFIL, L"Perfil", "users", true},
            {S_AJUSTES, L"Ajustes", "settings", true}};
}

int Panel::contador(int sec) const {
    const Curso& c = app::curso();
    const Fecha hoyF = plan::soloDia(Fecha::hoy());
    if (sec == S_TAREAS) {
        int n = 0;
        for (const Tarea& t : c.tareas) n += !t.hecha && t.tieneFecha() && hoyF.diasHasta(t.fecha) <= 0;
        return n;
    }
    if (sec == S_NOTAS) return (int)plan::notasPorPoner(c, hoyF).size();
    return 0;
}

int Panel::enMenu(int sec) const { return sec == S_FICHA ? S_ASIGNATURAS : sec == S_SESION ? S_HOY : sec; }

std::wstring Panel::nombreDe(int sec) const {
    const Curso& c = app::curso();
    if (sec == S_SESION) return L"Estudiando";
    if (sec == S_FICHA && asignatura >= 0 && asignatura < (int)c.asignaturas.size()) return gui::aW(c.asignaturas[(std::size_t)asignatura].nombre);
    return L"";
}

int Panel::pintar(HDC dc, Area a) {
    Panel* p = this;
    bloques.clear();
    deslizadores.clear();
    if (ui.seccion != S_SEMANA) rejilla = RECT();
    switch (ui.seccion) {
        case S_SEMANA: return pintarSemana(p, dc, a);
        case S_CALENDARIO: return pintarMes(p, dc, a);
        case S_TAREAS: return pintarTareas(p, dc, a);
        case S_ASIGNATURAS: return pintarAsignaturas(p, dc, a);
        case S_NOTAS: return pintarNotas(p, dc, a);
        case S_EXPEDIENTE: return pintarExpediente(p, dc, a);
        case S_PROFESOR: return pintarProfesor(p, dc, a);
        case S_ESTADISTICAS: return pintarEstadisticas(p, dc, a);
        case S_PERFIL: return pintarPerfil(p, dc, a);
        case S_AJUSTES: return pintarAjustes(p, dc, a);
        case S_FICHA:
            if (asignatura >= 0 && asignatura < (int)app::curso().asignaturas.size()) return pintarFicha(p, dc, a);
            return pintarAsignaturas(p, dc, a);
        case S_SESION: return pintarSesion(p, dc, a);
        default: return pintarHoy(p, dc, a);
    }
}

// El reloj, a la vista en cualquier pantalla menos en la suya
int Panel::pintarEnBarra(HDC dc, RECT r) {
    if (!sesion.activa || ui.seccion == S_SESION) return 0;
    Estado* s = &ui;
    const COLORREF fondo = gui::colorBarraSuperior(), tinta = gui::textoBarraSuperior(), col = colorDeCodigo(sesion.asignatura);
    const std::wstring que = gui::aW(sesion.asignatura.empty() ? sesion.que : sesion.asignatura), t = reloj(this);
    const int h = E(s, 32), wq = std::min(anchoTexto(dc, s->f.texto, que), E(s, 120)), wt = anchoTexto(dc, s->f.negrita, L"00:00:00"), w = E(s, 34) + wq + E(s, 10) + wt + E(s, 40);
    const RECT q = rect(r.right - w, (r.top + r.bottom - h) / 2, w, h);
    if (q.left < r.left + E(s, 180)) return 0;
    const int y = q.top;
    redondeado(dc, q, E(s, 8), mezcla(fondo, tinta, encima(s, A_SECCION, S_SESION) ? 0.16 : 0.09));
    circulo(dc, q.left + E(s, 17), y + h / 2, E(s, 5), sesion.pausada ? mezcla(fondo, col, 0.4) : col);
    texto(dc, s->f.texto, tinta, que, rect(q.left + E(s, 30), y, wq + 2, h), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    texto(dc, s->f.negrita, tinta, t, rect(q.left + E(s, 30) + wq + E(s, 10), y, wt, h), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    accesible::describir(accesible::BOTON, L"Estudiando " + que + L", quedan " + t);
    zona(s, rect(q.left, y, w - E(s, 36), h), A_SECCION, S_SESION);
    const RECT b = rect(q.right - E(s, 34), y, E(s, 32), h);
    icono(s, dc, sesion.pausada ? "play" : "pause", (b.left + b.right) / 2, y + h / 2, E(s, 15), encima(s, P_PAUSA) ? tinta : mezcla(tinta, fondo, 0.25));
    accesible::describir(accesible::BOTON, sesion.pausada ? L"Seguir" : L"Pausar");
    zona(s, b, P_PAUSA);
    anadirPista(s, b, sesion.pausada ? L"Seguir" : L"Pausar");
    return w;
}

bool Panel::pantallaEntera(HDC dc, RECT cliente) {
    if (!entera) return false;
    pintarEntera(this, dc, cliente);
    return true;
}

// El mismo icono del .exe
bool Panel::marca(HDC dc, RECT r) {
    const int n = r.right - r.left;
    static HICON h = NULL;
    static int de = 0;
    if (de != n) {
        if (h) DestroyIcon(h);
        h = (HICON)LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(1), IMAGE_ICON, n, n, LR_DEFAULTCOLOR);
        de = n;
    }
    return h && DrawIconEx(dc, r.left, r.top, h, n, n, 0, NULL, DI_NORMAL);
}

void Panel::crear() {
    crearCampo(&ui, C_TAREA, false, L"Nueva tarea: «" + tareaDeEjemplo() + L" 2h»", L"Nueva tarea", 300);
    crearCampo(&ui, C_TEMA, false, L"Añade un tema y pulsa Intro", L"Tema nuevo", 200);
}

void Panel::seccionCambiada() {
    simuladas.clear();
    simulando = -1;
    if (ui.seccion != S_FICHA) asignatura = -1;
    if (ui.seccion == S_SESION && !sesion.activa) ui.seccion = S_HOY;
}

// ================================================================ acciones

void ejecutar(Panel* p, int accion, int dato) { lis::ejecutar(&p->ui, accion, dato); }

void Panel::ejecutar(int accion, int dato) {
    Estado* s = &ui;
    Curso& c = app::curso();
    if (accion >= 900 && accion < 909) {  // Ctrl+1 a Ctrl+9, por su puesto en el menu
        const std::vector<ItemLado> v = lado();
        lis::irA(s, v[(std::size_t)(accion - 900)].seccion);
        return;
    }
    switch (accion) {
        case A_DESHACER: app::deshacer(); return;
        case A_REHACER: app::rehacer(); return;
        case A_TEXTO_MAS: app::tamanoTexto(1); return;
        case A_TEXTO_MENOS: app::tamanoTexto(-1); return;
        case A_TEXTO_NORMAL: app::tamanoTexto(0); return;
        case A_MODO: app::cambiarModo(); return;
        case P_INFORME: app::informe(); return;
        case P_GUIA:
            ajustesEn = AJUSTES_AYUDA;
            return panel::irA(S_AJUSTES);
        case P_GUARDAR:
            app::guardar();
            avisar(L"Guardado. También se guarda solo con cada cambio");
            return;
        case P_RECARGAR: refrescar(true); return;
        case P_PROFESOR: {
            if (dato < 0 && ui.seccion == S_FICHA) dato = asignatura;
            if (dato >= 0) return app::abrirProfesor(dato);
            if (c.asignaturas.empty()) return app::nuevaAsignatura();
            irA(S_PROFESOR);
            return;
        }
        default: break;
    }
    Panel* p = this;
    if (hoyAccion(p, accion, dato) || semanaAccion(p, accion, dato) || notasAccion(p, accion, dato) || expedienteAccion(p, accion, dato)) return;
    datosAccion(p, accion, dato);
}

// ================================================================= teclado

namespace {
// Las flechas en el calendario: el dia elegido y el foco van juntos.
void moverDia(Panel* p, int dias) {
    semanaAccion(p, P_DIA, (int)p->dia.numeroDeDia() + dias);
    enfocar(&p->ui, P_DIA, (int)p->dia.numeroDeDia());
}
}  // namespace

bool Panel::tecla(WPARAM wp) {
    Estado* s = &ui;
    if (entera) {
        ratonEn = GetTickCount64();
        if (wp == VK_ESCAPE) ponerEntera(this, false);
        else if (wp == VK_SPACE) hoyAccion(this, P_PAUSA, 0);
        else return false;
        return true;
    }
    switch (wp) {
        case VK_SPACE:
            if (!sesion.activa) return false;
            hoyAccion(this, P_PAUSA, 0);
            return true;
        case VK_ESCAPE:
            if (s->foco) return false;
            if (s->seccion == S_FICHA) irA(S_ASIGNATURAS);
            else if (s->seccion == S_SESION) irA(S_HOY);
            else return false;
            return true;
        case VK_DOWN:
        case VK_UP:
            if (s->seccion != S_CALENDARIO) return false;
            moverDia(this, wp == VK_DOWN ? 7 : -7);
            return true;
        case VK_LEFT:
        case VK_RIGHT: {
            const int d = wp == VK_RIGHT ? 1 : -1;
            if (s->foco && s->focoAccion == P_SIMULAR) notasAccion(this, P_SIMULAR_PASO, s->focoDato * 2 + (d > 0 ? 1 : 0));  // el deslizador de la nota
            else if (s->foco && s->focoAccion == P_SUPUESTA) expedienteAccion(this, P_SUPUESTA, d);
            else if (s->seccion == S_SEMANA) semanaAccion(this, P_SEMANA_MOVER, d);
            else if (s->seccion == S_CALENDARIO) moverDia(this, d);
            else return false;
            return true;
        }
        default: return false;
    }
}

bool Panel::campoTecla(int id, WPARAM wp) {
    if (wp == VK_RETURN) {
        lis::ejecutar(&ui, id == C_TAREA ? P_TAREA_ANADIR : P_TEMA_ANADIR, 0);
        return true;
    }
    if (wp == VK_ESCAPE) {
        ponerTexto(&ui, id, L"");
        SetFocus(ui.ventana);
        return true;
    }
    return false;
}

bool Panel::enTab(int accion, int dato) {
    if (accion == P_REJILLA) return false;
    if (accion == P_ESTRELLA) return false;  // la carta se lee entera; cada prueba esta tambien en su lista
    return accion != P_DIA || dato == (int)dia.numeroDeDia();
}

void Panel::campoCambia(int) { repintar(&ui); }

bool Panel::raton(UINT msg, POINT pt) {
    if (entera) {
        if (msg == WM_MOUSEMOVE && (std::abs(pt.x - ratonPt.x) > 3 || std::abs(pt.y - ratonPt.y) > 3)) {
            ratonPt = pt;
            const bool estaban = GetTickCount64() - ratonEn < 3500;
            ratonEn = GetTickCount64();
            if (!estaban) repintar(&ui);
        }
        if (msg == WM_SETCURSOR && GetTickCount64() - ratonEn > 3500) {
            SetCursor(NULL);
            return true;
        }
        return false;
    }
    if (msg == WM_RBUTTONUP) {  // con el boton derecho, las mismas opciones que en «...»
        const Zona* z = zonaEn(&ui, pt);
        if (!z) return false;
        const int a = z->accion, d = z->dato;
        if (a == P_TAREA || a == P_TAREA_EDITAR) lis::ejecutar(&ui, P_TAREA_MENU, d);
        else if (a == P_ASIG_VER) lis::ejecutar(&ui, P_ASIG_MENU, d / 100);
        else if (a == P_PRUEBA_EDITAR || a == P_ESTRELLA) lis::ejecutar(&ui, P_PRUEBA_MENU, d);
        else if (a == P_TEMA_ESTUDIAR) lis::ejecutar(&ui, P_TEMA_MENU, d);
        else if (a == P_CURSADA) lis::ejecutar(&ui, P_CURSADA_MENU, d);
        else return false;
        return true;
    }
    return semanaRaton(this, msg, pt) || notasRaton(this, msg, pt);
}

bool Panel::recado(const std::wstring& t) {  // una tarea que llega de Lis con la ventana ya abierta
    std::string que;
    if (!plan::apuntarTarea(app::curso(), gui::aUtf8(t), Fecha::hoy(), que)) return false;
    app::guardar(L"Apuntado: " + gui::aW(que));
    return true;
}

void Panel::soltar(const std::vector<std::wstring>& rutas) {
    for (const std::wstring& r : rutas) {
        const std::wstring ext = r.size() > 4 ? sinTildes(r.substr(r.size() - 4)) : L"";
        if (ext == L".ics") return importarIcs(r);
    }
    avisar(L"Aquí se pueden soltar calendarios .ics");
}

void Panel::segundo() {
    if (!capturaEn.empty()) return pasoCaptura();
    if (sesion.activa && !sesion.pausada) {
        repintar(&ui);
        if (sesion.hecho() >= (ULONGLONG)sesion.minutos * 60000) acabarSesion(this, true);
    }
    const long n = Fecha::hoy().numeroDeDia();
    if (n != hoy) {
        hoy = n;
        repintar(&ui);
    }
}

bool Panel::mensaje(UINT msg, WPARAM, LPARAM lp) {
    if (msg == WM_RESUMEN) {
        refrescar(true);
        return true;
    }
    if (msg == WM_AVISO_FUERA) return avisoFuera(&ui, lp);
    return false;
}

void refrescar(bool releer) {
    const int n = (int)app::curso().asignaturas.size();
    if (releer) g_p.resumen = leerResumen();
    if (g_p.asignatura >= n) {
        g_p.asignatura = -1;
        if (g_p.ui.seccion == S_FICHA) g_p.ui.seccion = S_ASIGNATURAS;
    }
    if (g_p.estudioElegido >= n) g_p.estudioElegido = -1;
    if (g_p.ui.ventana) repintar(&g_p.ui);
}

void irA(Seccion sec, int asignatura) {
    if (sec == S_SESION && !g_p.sesion.activa) sec = S_HOY;
    if (sec == S_ASIGNATURAS && asignatura >= 0) sec = S_FICHA;
    if (sec == S_FICHA) {
        if (asignatura != g_p.asignatura) {
            g_p.ui.scroll = 0;
            g_p.pestana = F_NOTAS;
            animar(&g_p.ui);
        }
        g_p.asignatura = asignatura;
    }
    lis::irA(&g_p.ui, sec);
}

// ================================================================ capturas
// --vistas "hoy;ficha:0,1;escribe:texto;hacer:1005,2;baja:300": para mirar las pantallas sin abrir la ventana
void Panel::pasoCaptura() {
    std::vector<std::wstring> v;
    std::wstring una;
    for (const wchar_t c : capturaVistas + L";")
        if (c != L';') una += c;
        else if (!una.empty()) v.push_back(una), una.clear();
    if (capturaPaso >= (int)v.size()) return (void)PostMessageW(ui.ventana, WM_CLOSE, 0, 0);
    const std::wstring vista = v[(std::size_t)capturaPaso];
    const std::size_t dos = vista.find(L':'), coma = vista.find(L',');
    const std::wstring que = vista.substr(0, dos), con = dos == std::wstring::npos ? L"" : vista.substr(dos + 1);
    const int n = _wtoi(con.c_str()), m = coma == std::wstring::npos ? 0 : _wtoi(vista.c_str() + coma + 1);
    int baja = -1;
    ui.menu.clear();
    const std::pair<const wchar_t*, Seccion> SITIOS[] = {{L"hoy", S_HOY}, {L"semana", S_SEMANA}, {L"calendario", S_CALENDARIO}, {L"tareas", S_TAREAS}, {L"asignaturas", S_ASIGNATURAS}, {L"notas", S_NOTAS}, {L"expediente", S_EXPEDIENTE},
                                                         {L"profesor", S_PROFESOR}, {L"estadisticas", S_ESTADISTICAS}, {L"perfil", S_PERFIL}, {L"ajustes", S_AJUSTES}, {L"ficha", S_FICHA}, {L"sesion", S_SESION}};
    for (const auto& q : SITIOS)
        if (que == q.first) {
            ponerEntera(this, false);
            irA(q.second, q.second == S_FICHA ? n : -1);
            baja = 0;
            if (que == L"ajustes") ajustesEn = n;
            else if (que == L"ficha") pestana = m;
            else baja = n;
        }
    if (que == L"baja") baja = n;
    if (que == L"escribe") ponerTexto(&ui, ui.seccion == S_FICHA ? C_TEMA : C_TAREA, con);
    const int paso = capturaPaso;
    if (que == L"hacer") {  // si abre una ficha no vuelve hasta que se cierra: los pasos de dentro van corriendo
        ++capturaPaso;
        lis::ejecutar(&ui, n, m);
        if (capturaPaso != paso + 1) return;
        capturaPaso = paso;
    }
    if (que == L"entera") entera = sesion.activa, ratonEn = n ? 0 : GetTickCount64();
    if (que == L"reloj") sesion.acumulado += (ULONGLONG)n * 1000;  // adelanta el rato de estudio
    const std::wstring ruta = capturaEn + L"/" + (capturaPaso < 10 ? L"0" : L"") + std::to_wstring(capturaPaso) + L"-" + que + L".png";
    ui.entrada = 0;  // las barras, ya crecidas
    capturar(&ui, ruta);
    if (baja >= 0) {
        ui.scroll = std::max(0, std::min(std::max(0, ui.altoContenido - ui.altoVisible), baja));
        capturar(&ui, ruta);
    }
    ++capturaPaso;
}

}  // namespace panel
