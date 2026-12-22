// GuiPanel.cpp - Ventana principal: barra lateral, menus, teclado, temporizador y las pantallas
// Hoy, Tareas y Sesion de estudio.
//
// Toda la ventana se dibuja a mano con las piezas del Profesor (ProfesorUi.hpp), en un doble bufer. Cada
// pintado registra zonas pulsables; el raton y el teclado (Tab, Intro) se resuelven contra ellas. El unico
// control de Windows es el campo para escribir tareas. Los datos y formularios estan en GuiMain.cpp (app::).
#include "PanelUi.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>

#include "GuiAjustes.hpp"
#include "Musica.hpp"
#include "Rutas.hpp"

namespace panel {

const wchar_t* kClase = L"GestorAsignaturasPrincipal";

namespace {

const int ID_CAMPO = 6001;
const UINT_PTR TIMER_SEGUNDO = 101;   // temporizador de estudio, avisos y cambio de dia
const UINT_PTR TIMER_ENTRADA = 102;   // las graficas crecen al entrar

Panel g_p;

int altoBarra(Estado* s) { return E(s, 48); }
int anchoLado(Estado* s) { return E(s, 232); }

struct ItemLado {
    Seccion s;
    const wchar_t* nombre;
};
const ItemLado ITEMS[] = {{S_HOY, L"Hoy"}, {S_SEMANA, L"Semana"}, {S_TAREAS, L"Tareas"}, {S_CALENDARIO, L"Calendario"},
                          {S_ASIGNATURAS, L"Asignaturas"}, {S_NOTAS, L"Notas"}, {S_ESTADISTICAS, L"Estadísticas"}};
const int N_ITEMS = (int)(sizeof(ITEMS) / sizeof(ITEMS[0]));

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

std::wstring necesita(double n) { return num(std::ceil(n * 10 - 1e-6) / 10, 1); }

const wchar_t* nombreDia(int d) {
    static const wchar_t* DIAS[] = {L"lunes", L"martes", L"miércoles", L"jueves", L"viernes", L"sábado", L"domingo"};
    return DIAS[(d % 7 + 7) % 7];
}

std::wstring cuentaAtras(long dias) {
    if (dias == 0) return L"hoy";
    if (dias == 1) return L"mañana";
    if (dias == -1) return L"ayer";
    if (dias < 0) return L"hace " + std::to_wstring(-dias) + L" días";
    return L"en " + std::to_wstring(dias) + L" días";
}

std::wstring diaLargo(const Fecha& f) {
    return std::wstring(nombreDia(f.diaSemana())) + L", " + std::to_wstring(f.dia) + L" de " + gui::aW(Fecha::nombreMes(f.mes));
}

std::wstring diaCorto(const Fecha& f) {
    return std::wstring(nombreDia(f.diaSemana())).substr(0, 3) + L" " + std::to_wstring(f.dia) + L" " + gui::aW(Fecha::nombreMesCorto(f.mes));
}

std::wstring mayuscula(std::wstring t) {
    if (!t.empty()) CharUpperBuffW(&t[0], 1);
    return t;
}

COLORREF colorDe(std::size_t i) {
    const Curso& c = app::curso();
    return i < c.asignaturas.size() ? gui::colorDeAsignatura(c.asignaturas[i].color, i) : gui::tema().textoSuave;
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
    if (dias < 0) return tm.mal;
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

double crecer(Panel* p) {
    if (!p->entrada || !gui::estilo().animaciones) return 1.0;
    double t = (GetTickCount64() - p->entrada) / 420.0;
    if (t >= 1) return 1.0;
    return 1.0 - std::pow(1.0 - t, 3.0);
}

// =================================================================== piezas

void anadirPista(Panel* p, const RECT& r, const std::wstring& t) {
    p->pistas.push_back({r, t});
    accesible::pista(r, t);
}

void tarjeta(Panel* p, HDC dc, const RECT& r) { cristal(dc, r, E(&p->ui, 14)); }

int cabeceraPantalla(Panel* p, HDC dc, Area a, const std::wstring& titulo, const std::wstring& sub, int derecha) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    // Un nombre largo en una ventana estrecha, con letra algo menor antes que cortado
    const int libre = a.w - derecha;
    HFONT letra = anchoTexto(dc, s->f.titulo, titulo) <= libre ? s->f.titulo : anchoTexto(dc, s->f.pregunta, titulo) <= libre ? s->f.pregunta : s->f.subtitulo;
    texto(dc, letra, tm.texto, titulo, rect(a.x, a.y, a.w - derecha, E(s, 36)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (sub.empty()) return E(s, 52);
    texto(dc, s->f.texto, tm.textoSuave, sub, rect(a.x, a.y + E(s, 36), a.w - derecha, E(s, 22)),
          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    return E(s, 78);
}

void tituloTarjeta(Panel* p, HDC dc, RECT r, const std::wstring& t, const std::wstring& dato) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    int dw = dato.empty() ? 0 : anchoTexto(dc, s->f.peque, dato) + E(s, 4);
    texto(dc, s->f.subtitulo, tm.texto, t, rect(r.left, r.top, r.right - r.left - dw - E(s, 8), E(s, 26)),
          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (dw) texto(dc, s->f.peque, tm.textoSuave, dato, rect(r.right - dw, r.top, dw, E(s, 26)), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
}

void cifraSuelta(Panel* p, HDC dc, int x, int y, int w, const std::wstring& valor, const std::wstring& nombre, const std::wstring& sub) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    texto(dc, s->f.peque, tm.textoSuave, nombre, rect(x, y, w, E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    texto(dc, anchoTexto(dc, s->f.titulo, valor) > w ? s->f.pregunta : s->f.titulo, tm.texto, valor, rect(x, y + E(s, 20), w, E(s, 36)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    texto(dc, s->f.mini, tm.textoSuave, sub, rect(x, y + E(s, 57), w, E(s, 18)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

int anchoBoton(Panel* p, HDC dc, const std::wstring& t, bool conIcono) {
    Estado* s = &p->ui;
    return anchoTexto(dc, s->f.negrita, t) + E(s, conIcono ? 54 : 32);
}

void enlace(Panel* p, HDC dc, int derecha, int y, const std::wstring& t, int accion, int dato) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    int w = anchoTexto(dc, s->f.negrita, t);
    RECT r = rect(derecha - w, y, w, E(s, 26));
    bool h = encima(s, accion, dato);
    // El acento sobre el panel puede quedarse corto de contraste: se acerca un poco al texto
    texto(dc, s->f.negrita, mezcla(tm.acento, tm.texto, h ? 0.55 : 0.22), t, r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    zona(s, rect(r.left - E(s, 8), r.top - E(s, 4), w + E(s, 16), E(s, 34)), accion, dato);
}

int codigo(Panel* p, HDC dc, int x, int y, std::size_t asignatura) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    if (asignatura >= c.asignaturas.size()) return 0;
    std::wstring t = gui::aW(c.asignaturas[asignatura].codigo);
    COLORREF col = colorDe(asignatura);
    int w = std::min(anchoTexto(dc, s->f.mini, t), E(s, 90)) + E(s, 16);
    RECT r = rect(x, y, w, E(s, 20));
    redondeado(dc, r, E(s, 6), mezcla(tm.panel, col, tm.oscuro ? 0.24 : 0.15));
    texto(dc, s->f.mini, mezcla(col, tm.texto, tm.oscuro ? 0.35 : 0.45), t, r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    return w;
}

void barraNota(Panel* p, HDC dc, RECT r, std::size_t asignatura, double final, bool marca) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    if (asignatura >= c.asignaturas.size()) return;
    const plan::Reparto rep = plan::reparto(c.asignaturas[asignatura]);
    const COLORREF col = colorDe(asignatura);
    const int w = r.right - r.left, h = r.bottom - r.top;
    const double k = crecer(p);
    redondeado(dc, r, h / 2, tm.panelAlt);
    auto tramo = [&](double desde, double cuanto, COLORREF color) {
        int x1 = r.left + (int)std::lround(w * desde * k / 100.0), x2 = r.left + (int)std::lround(w * (desde + cuanto) * k / 100.0);
        if (cuanto <= 0.01 || x2 - x1 < 1) return;
        int hueco = desde > 0.01 ? std::max(1, E(s, 2)) : 0;
        redondeado(dc, rect(x1 + hueco, r.top, std::max(h / 2, x2 - x1 - hueco), h), std::min(h / 2, E(s, 5)), color);
    };
    tramo(0, rep.conseguido, col);
    tramo(rep.conseguido, rep.enJuego, mezcla(tm.panelAlt, col, tm.oscuro ? 0.34 : 0.30));
    tramo(rep.conseguido + rep.enJuego, rep.perdido, mezcla(tm.panelAlt, tm.textoSuave, tm.oscuro ? 0.22 : 0.28));
    if (final >= 0) {
        int x = r.left + (int)std::lround(w * std::min(10.0, final) / 10.0);
        circulo(dc, x, (r.top + r.bottom) / 2, h / 2 + E(s, 3), tm.panel, col, (float)E(s, 2));
    }
    if (marca) {
        int x = r.left + (int)std::lround(w * c.ajustes.notaObjetivo / 10.0);
        redondeado(dc, rect(x - E(s, 1), r.top - E(s, 4), std::max(2, E(s, 2)), h + E(s, 8)), 0, tm.texto);
    }
    wchar_t t[256];
    swprintf(t, 256, L"Conseguido %ls  ·  En juego %ls  ·  Perdido %ls", num(rep.conseguido / 10).c_str(),
             num(rep.enJuego / 10).c_str(), num(rep.perdido / 10).c_str());
    RECT zonaPista = r;
    InflateRect(&zonaPista, 0, E(s, 8));
    anadirPista(p, zonaPista, t);
}

void leyendaNota(Panel* p, HDC dc, int x, int y, std::size_t asignatura) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const plan::Reparto r = plan::reparto(app::curso().asignaturas[asignatura]);
    const COLORREF col = colorDe(asignatura);
    struct { std::wstring t; COLORREF c; } partes[] = {
        {L"Conseguido " + num(r.conseguido / 10), col},
        {L"En juego " + num(r.enJuego / 10), mezcla(tm.panelAlt, col, tm.oscuro ? 0.34 : 0.30)},
        {L"Perdido " + num(r.perdido / 10), mezcla(tm.panelAlt, tm.textoSuave, tm.oscuro ? 0.22 : 0.28)}};
    accesible::Callado callado;  // la barra ya dice estas tres cifras
    for (const auto& q : partes) {
        redondeado(dc, rect(x, y + E(s, 5), E(s, 10), E(s, 10)), E(s, 3), q.c);
        int w = anchoTexto(dc, s->f.peque, q.t);
        texto(dc, s->f.peque, tm.textoSuave, q.t, rect(x + E(s, 16), y, w + E(s, 2), E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        x += E(s, 16) + w + E(s, 18);
    }
}

void vacio(Panel* p, HDC dc, RECT r, const std::wstring& titulo, const std::wstring& t) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    int w = std::min((int)(r.right - r.left) - E(s, 32), E(s, 460));
    int x = (r.left + r.right - w) / 2, h = altoTexto(dc, s->f.texto, t, w);
    int y = (r.top + r.bottom - E(s, 30) - h) / 2;
    texto(dc, s->f.negrita, tm.texto, titulo, rect(x, y, w, E(s, 24)), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    texto(dc, s->f.texto, tm.textoSuave, t, rect(x, y + E(s, 28), w, h), DT_CENTER | DT_WORDBREAK);
}

void prepararFoto(Panel* p) {
    const std::string& ruta = app::curso().perfil.foto;
    if (ruta == p->fotoRuta && (p->foto || ruta.empty())) return;
    delete p->foto;
    p->foto = NULL;
    p->fotoRuta = ruta;
    if (ruta.empty()) return;
    std::string completa = rutas::esAbsoluta(ruta) ? ruta : rutas::unir(rutas::directorioDelEjecutable(), ruta);
    Gdiplus::Bitmap original(gui::aW(completa).c_str());
    if (original.GetLastStatus() != Gdiplus::Ok || !original.GetWidth() || !original.GetHeight()) return;
    // Copia propia: asi el fichero no se queda abierto y se puede cambiar la foto
    p->foto = new Gdiplus::Bitmap(256, 256, PixelFormat32bppPARGB);
    Gdiplus::Graphics g(p->foto);
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    int lado = (int)std::min(original.GetWidth(), original.GetHeight());
    g.DrawImage(&original, Gdiplus::Rect(0, 0, 256, 256), ((int)original.GetWidth() - lado) / 2, ((int)original.GetHeight() - lado) / 2, lado,
                lado, Gdiplus::UnitPixel);
}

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
        float k = radio * 2 / 256.0f;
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
    std::wstring nombre = gui::aW(pf.nombre);
    bool inicio = true;
    for (wchar_t c : nombre) {
        if (c == L' ') inicio = true;
        else if (inicio) { ini += c; inicio = false; }
    }
    if (ini.size() > 2) ini = ini.substr(0, 2);
    CharUpperBuffW(&ini[0], (DWORD)ini.size());
    HFONT f = radio >= E(s, 40) ? s->f.grande : radio >= E(s, 26) ? s->f.pregunta : s->f.negrita;
    texto(dc, f, pf.creado() ? gui::tintaSobre(fondo) : tm.textoSuave, ini.empty() ? L"?" : ini,
          rect(cx - radio, cy - radio, radio * 2, radio * 2), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void abrirMenu(Panel* p, POINT en, int de, const std::vector<OpcionMenu>& opciones) {
    p->menu = opciones;
    p->menuEn = en;
    p->menuDe = de;
    Estado* s = &p->ui;
    if (s->foco && !opciones.empty()) {  // con el teclado se entra directamente en la primera opcion
        p->vueltaAccion = s->focoAccion;
        p->vueltaDato = s->focoDato;
        s->focoAccion = opciones[0].accion;
        s->focoDato = opciones[0].dato;
        accesible::foco(s->ventana, s->focoAccion, s->focoDato);
    }
    InvalidateRect(p->ui.ventana, NULL, FALSE);
}

void avisar(const std::wstring& t, bool conDeshacer) {
    g_p.aviso = t;
    g_p.avisoDeshacer = conDeshacer;
    g_p.avisoDicho = false;
    g_p.avisoHasta = GetTickCount64() + (conDeshacer ? 9000 : 4500);  // con boton hay que dar tiempo a llegar
    InvalidateRect(g_p.ui.ventana, NULL, FALSE);
}

// ============================================================ sesion de estudio

namespace {

int minutosHechos(const SesionViva& v) { return (int)((v.hecho() + 20000) / 60000); }

std::wstring reloj(Panel* p) {
    ULONGLONG total = (ULONGLONG)p->sesion.minutos * 60000, h = p->sesion.hecho();
    return tiempo((int)((total > h ? total - h + 999 : 0) / 1000));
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
    if (app::curso().ajustes.musicaAlConcentrarse && musica::sonando() == musica::NADA && musica::ultimo() != musica::NADA)
        musica::tocar(musica::ultimo());
    irA(S_SESION);
}

// Apunta el tiempo y marca el bloque si se ha hecho casi entero.
void acabarSesion(Panel* p, bool completa) {
    if (!p->sesion.activa) return;
    int minutos = completa ? p->sesion.minutos : std::min(p->sesion.minutos, minutosHechos(p->sesion));
    Curso& c = app::curso();
    if (minutos > 0) {
        Sesion s;
        s.asignatura = p->sesion.asignatura;
        s.que = p->sesion.que;
        s.cuando = p->sesion.empezo;
        s.minutos = minutos;
        c.sesiones.push_back(s);
        for (Bloque& b : c.bloques)
            if (p->sesion.bloque && b.id == p->sesion.bloque && minutos * 10 >= b.minutos * 6) b.hecho = true;
        app::guardar();
    }
    p->sesion = SesionViva();
    if (p->seccion == S_SESION) irA(S_HOY);
    avisar(minutos > 0 ? gui::aW(plan::duracion(minutos)) + L" apuntados. Buen trabajo." : L"Sesión cerrada sin apuntar nada.", minutos > 0);
}

}  // namespace

bool cerrarSesionAlSalir() {
    if (!g_p.sesion.activa) return true;
    int minutos = std::min(g_p.sesion.minutos, minutosHechos(g_p.sesion));
    if (minutos < 1) return true;
    if (!gui::preguntar(g_p.ui.ventana, L"Hay un rato de estudio en marcha (" + gui::aW(plan::duracion(minutos)) +
                                            L").\n\n¿Apuntarlo y salir?"))
        return false;
    acabarSesion(&g_p, false);
    return true;
}

// ================================================================ hoy

namespace {

struct Actual {
    plan::Siguiente s;
    int minutos;
};

// Lo que se propone estudiar ahora, con lo que se haya elegido a mano.
Actual propuesta(Panel* p) {
    const Curso& c = app::curso();
    Actual a;
    a.s = plan::siguienteEstudio(c, Fecha::hoy());
    if (p->estudioElegido >= 0 && (std::size_t)p->estudioElegido < c.asignaturas.size() &&
        (!a.s.hay || a.s.asignatura != (std::size_t)p->estudioElegido)) {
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

std::wstring porQue(const plan::Siguiente& s) {
    const Curso& c = app::curso();
    const Asignatura& a = c.asignaturas[s.asignatura];
    std::wstring t;
    if (s.motivo.examen >= 0) {
        const Examen& e = a.examenes[(std::size_t)s.motivo.examen];
        t = (s.motivo.dias == 1 ? L"Es mañana" : L"Faltan " + std::to_wstring(s.motivo.dias) + L" días") +
            std::wstring(L" (") + diaCorto(e.fecha) + L") y vale el " + num(e.ponderacion, 0) + L" % de la nota. ";
        double n = a.notaNecesaria(c.ajustes.notaObjetivo);
        std::wstring obj = num(c.ajustes.notaObjetivo, c.ajustes.notaObjetivo == std::floor(c.ajustes.notaObjetivo) ? 0 : 1);
        const int faltan = sinPoner(a);
        if (faltan) t += faltanNotas(faltan) + L" por poner: hasta entonces no se sabe cuánto necesitas.";
        else if (n > 10) t += L"El " + obj + L" ya no sale solo con lo que queda: cada punto cuenta.";
        else if (n > 0) t += L"Necesitas un " + necesita(n) + L" en lo que queda para llegar al " + obj + L".";
        else t += L"Ya tienes el " + obj + L": lo que saques, sube la nota.";
    } else {
        t = L"No tiene pruebas a la vista: un buen momento para llevarla al día.";
    }
    return t;
}

// Lo que hay hoy, en orden: clases, bloques, pruebas y tareas.
int pintarDia(Panel* p, HDC dc, RECT r) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    Curso& c = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    struct Linea { int orden; std::wstring hora, t, sub; COLORREF c; int tipo, dato; bool hecho; };
    std::vector<Linea> l;
    for (const plan::Clase& k : plan::clasesDelDia(c, hoy)) {
        const Asignatura& a = c.asignaturas[k.asignatura];
        l.push_back({k.inicio < 0 ? 1 : k.inicio, k.inicio < 0 ? L"Clase" : gui::aW(plan::hora(k.inicio)), gui::aW(a.nombre),
                     k.inicio < 0 ? L"" : L"Clase hasta las " + gui::aW(plan::hora(k.fin)), colorDe(k.asignatura), 0, 0, false});
    }
    for (std::size_t i = 0; i < c.asignaturas.size(); ++i)
        for (const Examen& e : c.asignaturas[i].examenes)
            if (plan::mismoDia(e.fecha, hoy))
                l.push_back({0, L"Prueba", gui::aW(e.nombre) + L" de " + gui::aW(c.asignaturas[i].codigo),
                             L"Vale el " + num(e.ponderacion, 0) + L" %", colorDe(i), 0, 0, false});
    for (const Bloque& b : c.bloques)
        if (plan::mismoDia(b.dia, hoy))
            l.push_back({b.inicio, gui::aW(plan::hora(b.inicio)), gui::aW(b.asignatura.empty() ? b.que : b.asignatura + "  " + b.que),
                         gui::aW(plan::duracion(b.minutos)) + (b.hecho ? L", hecho" : L" de estudio"), colorDeCodigo(b.asignatura), 1, b.id, b.hecho});
    std::stable_sort(l.begin(), l.end(), [](const Linea& a, const Linea& b) { return a.orden < b.orden; });

    int x = r.left + E(s, 20), w = r.right - r.left - E(s, 40), y = r.top + E(s, 18);
    tituloTarjeta(p, dc, rect(x, y, w, E(s, 26)), L"Tu día");
    enlace(p, dc, x + w, y, L"Ver la semana", P_SECCION, S_SEMANA);
    y += E(s, 38);
    const int fila = E(s, 46);
    int caben = std::max(0, (int)(r.bottom - E(s, 14) - y) / fila);
    if (l.empty()) {
        RECT hueco = {x, y, x + w, r.bottom - E(s, 74)};
        vacio(p, dc, hueco, L"Día libre en tu plan", L"Reparte la semana y aquí verás qué toca y a qué hora.");
        boton(s, dc, rect(x, r.bottom - E(s, 58), w, E(s, 40)), L"Planificar la semana", P_REPARTIR, 1);
        return (int)l.size();
    }
    // Sin nada de estudio para hoy: el boton para planificarlo, al pie
    const bool conPlan = std::any_of(l.begin(), l.end(), [](const Linea& q) { return q.tipo == 1; });
    if (!conPlan && (int)l.size() * fila + E(s, 90) < r.bottom - y) {
        texto(dc, s->f.texto, tm.textoSuave, L"Aún no has puesto cuándo estudiar hoy.", rect(x, r.bottom - E(s, 88), w, E(s, 22)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        boton(s, dc, rect(x, r.bottom - E(s, 58), w, E(s, 40)), L"Planificar la semana", P_REPARTIR, 1);
    }
    if ((int)l.size() > caben && caben > 0) --caben;
    for (int i = 0; i < (int)l.size() && i < caben; ++i) {
        const Linea& q = l[(std::size_t)i];
        redondeado(dc, rect(x + E(s, 52), y + E(s, 3), E(s, 3), fila - E(s, 12)), E(s, 1), q.hecho ? mezcla(tm.panel, q.c, 0.4) : q.c);
        texto(dc, s->f.peque, tm.textoSuave, q.hora, rect(x, y + E(s, 2), E(s, 48), E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        int dw = q.tipo == 1 ? E(s, 34) : 0;
        texto(dc, s->f.negrita, q.hecho ? tm.textoSuave : tm.texto, q.t, rect(x + E(s, 66), y, w - E(s, 66) - dw, q.sub.empty() ? fila - E(s, 6) : E(s, 21)),
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (!q.sub.empty())
            texto(dc, s->f.peque, tm.textoSuave, q.sub, rect(x + E(s, 66), y + E(s, 20), w - E(s, 66) - dw, E(s, 18)),
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (q.tipo == 1) {
            RECT cz = rect(x + w - E(s, 22), y + E(s, 9), E(s, 20), E(s, 20));
            casilla(s, dc, cz, q.hecho);
            InflateRect(&cz, E(s, 10), E(s, 10));
            accesible::describir(accesible::CASILLA, L"Hecho: " + q.t + L", a las " + q.hora, q.hecho);
            zona(s, cz, P_BLOQUE_HECHO, q.dato);
            anadirPista(p, cz, q.hecho ? L"Marcar como pendiente" : L"Marcar como hecho");
        }
        y += fila;
    }
    if ((int)l.size() > caben)
        texto(dc, s->f.peque, tm.textoSuave, L"y " + std::to_wstring((int)l.size() - caben) + L" más", rect(x + E(s, 66), y, w, E(s, 24)),
              DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    return (int)l.size();
}

// Minutos de cada dia de esta semana, con la linea del objetivo.
void barrasSemana(Panel* p, HDC dc, RECT r, const plan::Actividad& act) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy()), lunes = plan::lunesDe(hoy);
    const int objetivo = c.ajustes.objetivoDiario;
    int tope = std::max(60, objetivo * 5 / 4);
    int mins[7];
    for (int i = 0; i < 7; ++i) {
        mins[i] = plan::suma(act, plan::sumarDias(lunes, i), plan::sumarDias(lunes, i)).minutos;
        tope = std::max(tope, mins[i]);
    }
    const int pie = E(s, 22), alto = r.bottom - r.top - pie, paso = (r.right - r.left) / 7, ancho = std::min(E(s, 26), paso * 6 / 10);
    if (objetivo > 0) {
        int y = r.top + alto - alto * objetivo / tope;
        for (int x = r.left; x < r.right; x += E(s, 8)) linea(dc, (float)x, (float)y, (float)std::min((int)r.right, x + E(s, 4)), (float)y, tm.textoSuave, 1.0f);
    }
    for (int i = 0; i < 7; ++i) {
        const Fecha d = plan::sumarDias(lunes, i);
        const bool es = plan::mismoDia(d, hoy);
        int cx = r.left + paso * i + paso / 2;
        int h = (int)(alto * mins[i] * crecer(p) / tope);
        redondeado(dc, rect(cx - ancho / 2, r.top + alto - std::max(E(s, 3), h), ancho, std::max(E(s, 3), h)), std::min(E(s, 4), std::max(1, h / 2)),
                   mins[i] ? tm.acento : tm.borde);
        wchar_t letra[2] = {(wchar_t)towupper(L"lmxjvsd"[i]), 0};
        accesible::Callado callado;  // el dia entero lo dice la pista
        texto(dc, es ? s->f.negrita : s->f.mini, es ? tm.texto : tm.textoSuave, letra, rect(cx - paso / 2, r.top + alto + E(s, 4), paso, pie - E(s, 4)),
              DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        anadirPista(p, rect(cx - paso / 2, r.top, paso, r.bottom - r.top),
                    mayuscula(diaCorto(d)) + L": " + (mins[i] ? gui::aW(plan::duracion(mins[i])) : L"sin tiempo de estudio"));
    }
}

// El campo de escribir tareas. Devuelve su alto. Debajo, lo que se ha entendido.
int campoTarea(Panel* p, HDC dc, int x, int y, int w) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    RECT r = rect(x, y, w, E(s, 42));
    const bool activo = GetFocus() == p->campo;
    redondeado(dc, r, E(s, 10), tm.panelAlt, activo ? tm.acento : tm.borde, activo ? 2 : 1);
    int largo = GetWindowTextLengthW(p->campo);
    const int bw = largo ? E(s, 92) : 0;
    p->rectCampo = rect(x + E(s, 14), y + E(s, 11), w - E(s, 28) - bw, E(s, 22));
    p->campoEn = s->zonas.size();
    if (!largo) return E(s, 42);
    boton(s, dc, rect(x + w - bw, y + E(s, 5), bw - E(s, 5), E(s, 32)), L"Añadir", P_TAREA_ANADIR, 0, PRIMARIO);
    std::vector<wchar_t> b((std::size_t)largo + 1);
    GetWindowTextW(p->campo, b.data(), largo + 1);
    const Curso& c = app::curso();
    Tarea t = plan::leerTarea(gui::aUtf8(b.data()), c, Fecha::hoy());
    if (t.texto.empty()) return E(s, 42);
    int px = x, py = y + E(s, 50);
    auto pieza = [&](const std::wstring& q, COLORREF col) {
        int ancho = anchoTexto(dc, s->f.peque, q) + E(s, 20);
        if (px + ancho > x + w) return;
        px += etiqueta(s, dc, px, py, q, col) + E(s, 6);
    };
    std::wstring corto = gui::aW(t.texto);
    if (corto.size() > 34) corto = corto.substr(0, 33) + L"…";
    pieza(corto, tm.texto);
    if (!t.asignatura.empty()) pieza(gui::aW(t.asignatura), colorDeCodigo(t.asignatura));
    if (t.tieneFecha()) pieza(diaCorto(t.fecha), tm.acento);
    if (t.minutos) pieza(gui::aW(plan::duracion(t.minutos)), tm.acento);
    if (t.importante) pieza(L"Importante", tm.medio);
    return E(s, 84);
}

}  // namespace

std::wstring cuandoTarea(const Tarea& t) {
    if (!t.tieneFecha()) return L"";
    long d = Fecha::hoy().diasHasta(t.fecha);
    if (d >= -1 && d <= 1) return cuentaAtras(d);
    if (d > 1 && d < 7) return L"el " + std::wstring(nombreDia(t.fecha.diaSemana()));
    return diaCorto(t.fecha);
}

void filaTarea(Panel* p, HDC dc, RECT r, const Tarea& t, bool conFecha) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    auto suya = [&](int accion, int dato) { return dato == t.id && (accion == P_TAREA || accion == P_TAREA_EDITAR || accion == P_TAREA_BORRAR); };
    const bool enc = suya(s->hoverAccion, s->hoverDato) || (s->foco && suya(s->focoAccion, s->focoDato));
    if (enc) redondeado(dc, r, E(s, 8), mezcla(tm.panel, tm.panelAlt, 0.7));
    const int cy = (r.top + r.bottom) / 2;
    RECT cz = rect(r.left + E(s, 8), cy - E(s, 10), E(s, 20), E(s, 20));
    casilla(s, dc, cz, t.hecha);
    int derecha = r.right - E(s, 10);
    if (enc) {  // la papelera solo sale al pasar por encima o al llegar con el teclado
        RECT b = rect(derecha - E(s, 26), cy - E(s, 14), E(s, 28), E(s, 28));
        gui::dibujarIcono(dc, gui::ICONO_BORRAR, (b.left + b.right) / 2, cy, E(s, 16), encima(s, P_TAREA_BORRAR, t.id) ? tm.mal : tm.textoSuave);
        derecha -= E(s, 32);
    }
    std::wstring datos = conFecha ? cuandoTarea(t) : L"";
    if (t.minutos) datos += (datos.empty() ? L"" : L"  ·  ") + gui::aW(plan::duracion(t.minutos));
    if (!datos.empty()) {
        long d = t.tieneFecha() ? Fecha::hoy().diasHasta(t.fecha) : 99;
        int w = anchoTexto(dc, s->f.peque, datos);
        texto(dc, s->f.peque, t.hecha || !conFecha || d > 1 ? tm.textoSuave : d == 1 ? tm.medio : tm.mal, datos, rect(derecha - w, r.top, w + 2, r.bottom - r.top),
              DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        derecha -= w + E(s, 12);
    }
    const Curso& c = app::curso();
    for (std::size_t i = 0; i < c.asignaturas.size(); ++i)
        if (!t.asignatura.empty() && c.asignaturas[i].codigo == t.asignatura) {
            int w = std::min(anchoTexto(dc, s->f.mini, gui::aW(t.asignatura)), E(s, 90)) + E(s, 16);
            codigo(p, dc, derecha - w, cy - E(s, 10), i);
            derecha -= w + E(s, 10);
            break;
        }
    int x = cz.right + E(s, 12);
    if (t.importante && !t.hecha) {
        redondeado(dc, rect(x, cy - E(s, 8), E(s, 3), E(s, 16)), E(s, 1), tm.medio);
        x += E(s, 10);
    }
    RECT rt = rect(x, r.top, derecha - x, r.bottom - r.top);
    texto(dc, t.importante && !t.hecha ? s->f.negrita : s->f.texto, t.hecha ? tm.textoSuave : tm.texto, gui::aW(t.texto), rt, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (t.hecha) {
        int w = std::min(anchoTexto(dc, s->f.texto, gui::aW(t.texto)), (int)(rt.right - rt.left));
        linea(dc, (float)x, (float)cy + 1, (float)(x + w), (float)cy + 1, tm.textoSuave, 1.0f);
    }
    const std::wstring nombre = gui::aW(t.texto);
    accesible::describir(accesible::CASILLA, nombre, t.hecha);
    zona(s, rect(r.left, r.top, E(s, 38), r.bottom - r.top), P_TAREA, t.id);
    accesible::describir(accesible::BOTON, L"Editar " + nombre + (t.asignatura.empty() ? L"" : L", " + gui::aW(t.asignatura)) +
                                               (t.importante ? L", importante" : L"") + (datos.empty() ? L"" : L", " + datos));
    zona(s, rect(r.left + E(s, 38), r.top, r.right - r.left - E(s, 38), r.bottom - r.top), P_TAREA_EDITAR, t.id);
    RECT papelera = rect(r.right - E(s, 40), r.top, E(s, 40), r.bottom - r.top);
    accesible::describir(accesible::BOTON, L"Borrar " + nombre);
    zona(s, papelera, P_TAREA_BORRAR, t.id);
    if (enc) p->pistas.push_back({papelera, L"Borrar la tarea"});
}

namespace {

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
    const int n = (int)(sizeof(pasos) / sizeof(pasos[0])), fila = E(s, 72);
    a.w = std::min(a.w, E(s, 860));
    RECT r = rect(a.x, a.y, a.w, E(s, 64) + n * fila + E(s, 10));
    tarjeta(p, dc, r);
    const int x = a.x + E(s, 26), w = a.w - E(s, 52);
    tituloTarjeta(p, dc, rect(x, a.y + E(s, 20), w, E(s, 26)), L"Primeros pasos");
    enlace(p, dc, x + w, a.y + E(s, 20), L"Ver la guía", P_GUIA);
    int y = a.y + E(s, 64);
    bool toca = true;  // el primero sin hacer es el que destaca
    for (int i = 0; i < n; ++i) {
        const auto& q = pasos[i];
        const bool este = !q.hecho && toca && q.puede;
        if (este) toca = false;
        redondeado(dc, rect(x, y, w, 1), 0, tm.borde);
        const int cy = y + fila / 2, radio = E(s, 15);
        circulo(dc, x + radio, cy, radio, q.hecho ? mezcla(tm.panel, tm.ok, 0.22) : este ? tm.acento : tm.panelAlt);
        if (q.hecho) icono(s, dc, I_CHECK, x + radio, cy, E(s, 15), tm.ok);
        else texto(dc, s->f.negrita, este ? gui::tintaSobre(tm.acento) : tm.textoSuave, std::to_wstring(i + 1), rect(x, cy - radio, radio * 2, radio * 2), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        const int bw = q.hecho || !q.puede ? E(s, 70) : anchoBoton(p, dc, q.boton) + E(s, 8), tx = x + E(s, 46), tw = w - E(s, 46) - bw - E(s, 16);
        texto(dc, s->f.negrita, q.hecho ? tm.textoSuave : tm.texto, q.t, rect(tx, cy - E(s, 22), tw, E(s, 22)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        texto(dc, s->f.peque, tm.textoSuave, q.sub, rect(tx, cy, tw, E(s, 36)), DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS | DT_EDITCONTROL);
        if (q.hecho) texto(dc, s->f.negrita, tm.ok, L"Hecho", rect(x + w - bw, cy - E(s, 12), bw, E(s, 24)), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        else if (q.puede) boton(s, dc, rect(x + w - bw, cy - E(s, 19), bw, E(s, 38)), q.boton, q.accion, q.dato, este ? PRIMARIO : SECUNDARIO);
        y += fila;
    }
    return r.bottom;
}

}  // namespace

int pintarHoy(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    Curso& c = app::curso();
    const Fecha ahora = Fecha::hoy(), hoy = plan::soloDia(ahora);
    const plan::Actividad act = plan::actividad(c, p->resumen);
    const std::vector<plan::Prueba> pruebas = plan::pruebasPorDelante(c, hoy);
    const std::vector<plan::Prueba> sinNota = plan::notasPorPoner(c, hoy);
    const int hueco = E(s, 16);

    // --- Cabecera
    std::wstring saludo = ahora.hora < 6 ? L"Buenas noches" : ahora.hora < 13 ? L"Buenos días" : ahora.hora < 21 ? L"Buenas tardes" : L"Buenas noches";
    if (c.perfil.creado()) {
        std::wstring n = gui::aW(c.perfil.nombre);
        saludo += L", " + n.substr(0, n.find(L' '));
    }
    int planificado = 0, hecho = 0;
    for (const Bloque& b : c.bloques)
        if (plan::mismoDia(b.dia, hoy)) (b.hecho ? hecho : planificado) += b.minutos;
    std::wstring sub = saludo + L". ";
    if (planificado + hecho == 0) sub += pruebas.empty() ? L"No tienes nada planificado para hoy." : L"Aún no hay plan de estudio para hoy.";
    else if (!planificado) sub += L"Has hecho todo lo de hoy.";
    else sub += L"Te quedan " + gui::aW(plan::duracion(planificado)) + L" de estudio en el plan.";
    a.y += cabeceraPantalla(p, dc, a, mayuscula(diaLargo(hoy)), sub);

    // Hasta que haya una prueba no hay nada que calcular ni que proponer
    if (std::none_of(c.asignaturas.begin(), c.asignaturas.end(), [](const Asignatura& q) { return !q.examenes.empty(); })) return pintarPrimerosPasos(p, dc, a);

    // --- Qué estudiar ahora y el día
    const bool dos = a.w >= E(s, 760);
    const int altoFoco = E(s, 318), wIzq = dos ? (a.w - hueco) * 61 / 100 : a.w;
    RECT foco = rect(a.x, a.y, wIzq, altoFoco);
    tarjeta(p, dc, foco);
    {
        int x = foco.left + E(s, 26), w = wIzq - E(s, 52), y = foco.top + E(s, 22);
        Actual q = propuesta(p);
        if (p->sesion.activa) {
            texto(dc, s->f.peque, tm.textoSuave, p->sesion.pausada ? L"En pausa" : L"Estudiando ahora", rect(x, y, w, E(s, 22)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            texto(dc, s->f.enorme, tm.texto, reloj(p), rect(x, y + E(s, 28), w, E(s, 76)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            texto(dc, s->f.subtitulo, tm.texto, gui::aW(p->sesion.asignatura.empty() ? p->sesion.que : p->sesion.asignatura + "  " + p->sesion.que),
                  rect(x, y + E(s, 112), w, E(s, 26)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            barra(dc, rect(x, y + E(s, 152), w, E(s, 8)), p->sesion.hecho() / (p->sesion.minutos * 60000.0), colorDeCodigo(p->sesion.asignatura));
            int by = foco.bottom - E(s, 66);
            boton(s, dc, rect(x, by, E(s, 150), E(s, 44)), L"Ver el reloj", P_SECCION, S_SESION, PRIMARIO);
            boton(s, dc, rect(x + E(s, 160), by, E(s, 120), E(s, 44)), p->sesion.pausada ? L"Seguir" : L"Pausar", P_PAUSA);
            boton(s, dc, rect(x + E(s, 290), by, E(s, 120), E(s, 44)), L"Terminar", P_TERMINAR);
        } else if (!q.s.hay) {
            vacio(p, dc, foco, L"Nada urgente", L"Añade las pruebas de tus asignaturas para saber qué conviene estudiar.");
        } else {
            const Asignatura& as = c.asignaturas[q.s.asignatura];
            const bool pasada = q.s.bloque && q.s.inicio + 15 < ahora.hora * 60 + ahora.minuto;
            std::wstring cuando = q.s.bloque ? (pasada ? L"Era a las " : L"Te toca a las ") + gui::aW(plan::hora(q.s.inicio)) + (pasada ? L". Aún estás a tiempo" : L"") : L"Lo que más te conviene ahora";
            texto(dc, s->f.peque, tm.textoSuave, cuando, rect(x, y, w, E(s, 22)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            enlace(p, dc, x + w, y - E(s, 2), L"Elegir otra", P_ELEGIR_ESTUDIO);
            y += E(s, 26);
            redondeado(dc, rect(foco.left, y + E(s, 4), E(s, 5), E(s, 56)), E(s, 2), colorDe(q.s.asignatura));
            texto(dc, s->f.titulo, tm.texto, gui::aW(as.nombre), rect(x, y, w, E(s, 36)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            texto(dc, s->f.subtitulo, mezcla(tm.texto, tm.textoSuave, 0.4), gui::aW(q.s.que), rect(x, y + E(s, 36), w, E(s, 26)),
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            y += E(s, 72);
            std::wstring motivo = porQue(q.s);
            texto(dc, s->f.texto, tm.textoSuave, motivo, rect(x, y, w, E(s, 42)), DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS | DT_EDITCONTROL);
            y += E(s, 54);
            if (!as.examenes.empty()) {
                barraNota(p, dc, rect(x, y, w, E(s, 12)), q.s.asignatura);
                leyendaNota(p, dc, x, y + E(s, 20), q.s.asignatura);
            } else {
                enlace(p, dc, x + anchoTexto(dc, s->f.negrita, L"Añadir sus pruebas"), y - E(s, 8), L"Añadir sus pruebas", P_PRUEBA_NUEVA, (int)q.s.asignatura);
            }
            int by = foco.bottom - E(s, 62), bx = x;
            std::wstring te = L"Empezar " + gui::aW(plan::duracion(q.minutos));
            int bw = anchoBoton(p, dc, te, true) + E(s, 12);
            botonIcono(s, dc, rect(bx, by, bw, E(s, 42)), I_JUGAR, te, P_EMPEZAR, 0, PRIMARIO);
            bx += bw + E(s, 10);
            for (int m : {25, 45, 60, 90}) {
                if (bx + E(s, 58) > x + w) break;
                bx += chip(s, dc, bx, by + E(s, 4), std::to_wstring(m) + L" min", q.minutos == m, P_MINUTOS, m) + E(s, 6);
            }
        }
    }
    RECT dia = dos ? rect(a.x + wIzq + hueco, a.y, a.w - wIzq - hueco, altoFoco) : rect(a.x, a.y + altoFoco + hueco, a.w, E(s, 260));
    tarjeta(p, dc, dia);
    pintarDia(p, dc, dia);
    a.y = dia.bottom + hueco;

    // --- La semana en cifras: un solo panel
    {
        const Fecha lunes = plan::lunesDe(hoy);
        const plan::Dia sem = plan::suma(act, lunes, hoy), previa = plan::suma(act, plan::sumarDias(lunes, -7), plan::sumarDias(lunes, -1));
        const plan::Dia deHoy = plan::suma(act, hoy, hoy), todo = plan::suma(act, plan::sumarDias(hoy, -20000), hoy);
        RECT r = rect(a.x, a.y, a.w, E(s, 142));
        tarjeta(p, dc, r);
        int wg = dos ? a.w * 36 / 100 : a.w * 42 / 100, y = r.top + E(s, 20);
        texto(dc, s->f.peque, tm.textoSuave, L"Estudio de esta semana", rect(a.x + E(s, 24), y - E(s, 4), wg, E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        barrasSemana(p, dc, rect(a.x + E(s, 20), y + E(s, 20), wg - E(s, 28), E(s, 86)), act);
        int x = a.x + wg + E(s, 20), n = 4, w = (a.x + a.w - E(s, 20) - x) / n;
        if (w < E(s, 118)) { n = 3; w = (a.x + a.w - E(s, 20) - x) / n; }
        const int objetivo = c.ajustes.objetivoDiario;
        std::wstring comparada = previa.minutos || sem.minutos
            ? (sem.minutos >= previa.minutos ? L"+" : L"−") + gui::aW(plan::duracion(std::abs(sem.minutos - previa.minutos))) + L" que la anterior"
            : L"Aún sin medir";
        cifraSuelta(p, dc, x, y + E(s, 8), w - E(s, 12), gui::aW(plan::duracion(deHoy.minutos)), L"Hoy",
                    objetivo ? L"de " + gui::aW(plan::duracion(objetivo)) + L" al día" : L"sin objetivo diario");
        cifraSuelta(p, dc, x + w, y + E(s, 8), w - E(s, 12), gui::aW(plan::duracion(sem.minutos)), L"Esta semana", comparada);
        int racha = plan::racha(act, hoy);
        cifraSuelta(p, dc, x + 2 * w, y + E(s, 8), w - E(s, 12), plural(racha, L"día", L"días"), L"Racha", L"La mejor: " + plural(plan::mejorRacha(act), L"día", L"días"));
        if (n == 4)
            cifraSuelta(p, dc, x + 3 * w, y + E(s, 8), w - E(s, 12), todo.respuestas ? std::to_wstring((int)std::lround(100.0 * todo.aciertos / todo.respuestas)) + L" %" : L"Sin datos",
                        L"Aciertos en tests", todo.respuestas ? plural(todo.respuestas, L"pregunta", L"preguntas") : L"Haz un test con el Profesor");
        for (int i = 0; i < n; ++i)
            redondeado(dc, rect(x + i * w - E(s, 16), y + E(s, 10), 1, E(s, 74)), 0, tm.borde);
        a.y = r.bottom + hueco;
    }

    // --- Tareas y próximas pruebas
    const int altoFila = E(s, 40), wt = dos ? (a.w - hueco) / 2 : a.w;
    std::vector<std::size_t> orden = plan::ordenTareas(c);
    int pend = 0;
    for (const Tarea& t : c.tareas) pend += !t.hecha;
    int verTareas = std::min(5, pend), verPruebas = std::min(5, (int)pruebas.size());
    int xt = a.x + E(s, 20), yt = a.y + E(s, 18);
    // La tarjeta se dibuja antes que el campo, y su alto depende de el
    const int extraCampo = GetWindowTextLengthW(p->campo) > 0 ? E(s, 84) : E(s, 42);
    int altoT = E(s, 18 + 38) + extraCampo + E(s, 10) + std::max(1, verTareas) * altoFila + E(s, 16);
    int altoP = E(s, 18 + 38) + std::max(2, verPruebas) * E(s, 50) + (sinNota.empty() ? 0 : E(s, 60)) + E(s, 12);
    if (dos) altoT = altoP = std::max(altoT, altoP);
    RECT rt = rect(a.x, a.y, wt, altoT);
    tarjeta(p, dc, rt);
    tituloTarjeta(p, dc, rect(xt, yt, wt - E(s, 40), E(s, 26)), L"Tareas");
    if (pend > verTareas || (int)c.tareas.size() > pend) enlace(p, dc, rt.right - E(s, 20), yt, pend > verTareas ? L"Ver las " + std::to_wstring(pend) : L"Ver todas", P_SECCION, S_TAREAS);
    yt += E(s, 38);
    yt += campoTarea(p, dc, xt, yt, wt - E(s, 40)) + E(s, 10);
    if (!verTareas)
        texto(dc, s->f.texto, tm.textoSuave, L"Escribe la primera, con su fecha: «memoria de CU el viernes».", rect(xt, yt, wt - E(s, 40), altoFila),
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    for (int i = 0; i < verTareas; ++i) {
        filaTarea(p, dc, rect(xt - E(s, 8), yt, wt - E(s, 24), altoFila - E(s, 2)), c.tareas[orden[(std::size_t)i]]);
        yt += altoFila;
    }

    RECT rp = dos ? rect(a.x + wt + hueco, a.y, a.w - wt - hueco, altoP) : rect(a.x, rt.bottom + hueco, a.w, altoP);
    tarjeta(p, dc, rp);
    int xp = rp.left + E(s, 20), wp = rp.right - rp.left - E(s, 40), yp = rp.top + E(s, 18);
    tituloTarjeta(p, dc, rect(xp, yp, wp, E(s, 26)), L"Próximas pruebas");
    enlace(p, dc, xp + wp, yp, L"Añadir", P_PRUEBA_NUEVA, -1);
    yp += E(s, 38);
    if (pruebas.empty()) texto(dc, s->f.texto, tm.textoSuave, L"No queda ninguna prueba con fecha.", rect(xp, yp, wp, altoFila), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    for (int i = 0; i < verPruebas; ++i) {
        const plan::Prueba& q = pruebas[(std::size_t)i];
        const Asignatura& as = c.asignaturas[q.asignatura];
        const Examen& e = as.examenes[q.examen];
        RECT fila = rect(xp - E(s, 8), yp, wp + E(s, 16), E(s, 48));
        if (encima(s, P_ASIG_VER, (int)q.asignatura * 100 + i)) redondeado(dc, fila, E(s, 8), mezcla(tm.panel, tm.panelAlt, 0.7));
        // Los dias que faltan mandan: es lo primero que se busca
        texto(dc, s->f.pregunta, q.dias <= c.ajustes.diasDeAviso ? colorDias(q.dias) : tm.texto, std::to_wstring(q.dias), rect(xp, yp + E(s, 2), E(s, 40), E(s, 28)), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s->f.mini, tm.textoSuave, q.dias == 1 ? L"día" : L"días", rect(xp, yp + E(s, 27), E(s, 40), E(s, 16)), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        redondeado(dc, rect(xp + E(s, 48), yp + E(s, 7), E(s, 3), E(s, 34)), E(s, 1), colorDe(q.asignatura));
        double nec = as.notaNecesaria(c.ajustes.notaObjetivo);
        const int faltan = sinPoner(as);  // sin esas notas, lo que «necesitas» seria mentira
        if (faltan) nec = 0;
        std::wstring der = faltan ? faltanNotas(faltan) : nec > 10 ? L"No llega al " + num(c.ajustes.notaObjetivo, 0) : nec > 0 ? L"Necesitas " + necesita(nec) : L"Objetivo cumplido";
        int dw = anchoTexto(dc, s->f.peque, der);
        texto(dc, s->f.peque, nec > 10 ? tm.mal : nec > 7 ? tm.medio : tm.textoSuave, der, rect(xp + wp - dw, yp, dw + 2, E(s, 48)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s->f.negrita, tm.texto, gui::aW(e.nombre) + L" de " + gui::aW(as.codigo), rect(xp + E(s, 62), yp + E(s, 4), wp - E(s, 72) - dw, E(s, 21)),
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        texto(dc, s->f.peque, tm.textoSuave, mayuscula(diaCorto(e.fecha)) + L"  ·  vale el " + num(e.ponderacion, 0) + L" %",
              rect(xp + E(s, 62), yp + E(s, 24), wp - E(s, 72) - dw, E(s, 18)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        accesible::describir(accesible::BOTON, gui::aW(e.nombre) + L" de " + gui::aW(as.nombre) + L", " + cuentaAtras(q.dias) + L", vale el " + num(e.ponderacion, 0) + L" %. " + der);
        zona(s, fila, P_ASIG_VER, (int)q.asignatura * 100 + i);
        yp += E(s, 50);
    }
    if (!sinNota.empty()) {
        RECT b = rect(xp, rp.bottom - E(s, 60), wp, E(s, 44));
        std::wstring t = sinNota.size() == 1 ? L"1 prueba hecha espera su nota" : std::to_wstring(sinNota.size()) + L" pruebas hechas esperan su nota";
        bool h = encima(s, P_NOTAS_TODAS, 0);
        redondeado(dc, b, E(s, 10), mezcla(tm.panel, tm.medio, h ? 0.20 : 0.12), mezcla(tm.panel, tm.medio, 0.4));
        texto(dc, s->f.negrita, tm.texto, t, rect(b.left + E(s, 14), b.top, wp - E(s, 110), E(s, 44)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        texto(dc, s->f.negrita, tm.texto, L"Ponerlas", rect(b.right - E(s, 90), b.top, E(s, 76), E(s, 44)), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        zona(s, b, P_NOTAS_TODAS, 0);
    }
    return std::max(rt.bottom, rp.bottom);
}

// ================================================================ tareas

namespace {
std::vector<std::wstring> ejemplosTarea() {
    const Curso& c = app::curso();
    const std::wstring de = c.asignaturas.empty() ? L"" : L" de " + gui::aW(c.asignaturas[0].codigo);
    return {L"Repasar el tema 1" + de + L" mañana 1h", L"Entregar la práctica" + de + L" el viernes !"};
}
}  // namespace

int pintarTareas(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    Curso& c = app::curso();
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
    if (minutos) sub += L". Unas " + gui::aW(plan::duracion(minutos)) + L" de trabajo en total.";
    a.w = std::min(a.w, E(s, 900));
    a.y += cabeceraPantalla(p, dc, a, L"Tareas", sub);
    a.y += campoTarea(p, dc, a.x, a.y, a.w) + E(s, 22);

    const wchar_t* GRUPOS[] = {L"Atrasadas", L"Hoy", L"Próximos 7 días", L"Más adelante", L"Sin fecha", L"Hechas"};
    std::vector<const Tarea*> grupos[6];
    for (std::size_t i : plan::ordenTareas(c)) {
        const Tarea& t = c.tareas[i];
        long d = t.tieneFecha() ? hoy.diasHasta(t.fecha) : 0;
        int g = t.hecha ? 5 : !t.tieneFecha() ? 4 : d < 0 ? 0 : d == 0 ? 1 : d <= 7 ? 2 : 3;
        grupos[g].push_back(&t);
    }
    if (c.tareas.empty()) {
        // Ejemplos que se pulsan: escriben la frase en el campo. En fila si caben; si no, uno debajo de otro.
        const std::vector<std::wstring> ej = ejemplosTarea();
        auto anchoChip = [&](const std::wstring& e) { return anchoTexto(dc, s->f.negrita, e) + E(s, 28); };
        int total = -E(s, 8);
        for (const std::wstring& e : ej) total += anchoChip(e) + E(s, 8);
        const bool fila = total <= a.w - E(s, 40);
        const int pie = fila ? E(s, 70) : E(s, 28) + (int)ej.size() * E(s, 42);
        RECT r = rect(a.x, a.y, a.w, E(s, 180) + pie);
        tarjeta(p, dc, r);
        vacio(p, dc, {r.left, r.top, r.right, r.bottom - pie}, L"Escríbelas como te salgan",
              L"Pon la asignatura, el día y lo que te llevará en la misma línea: se reconocen solos. Con «!» queda como importante, y si dices cuánto dura entra en el plan de la semana.");
        int bx = a.x + (a.w - total) / 2, by = r.bottom - pie + E(s, 8);
        for (std::size_t i = 0; i < ej.size(); ++i) {
            if (!fila) bx = a.x + (a.w - anchoChip(ej[i])) / 2;
            bx += chip(s, dc, bx, by, ej[i], false, P_EJEMPLO, (int)i) + E(s, 8);
            if (!fila) by += E(s, 42);
        }
        return r.bottom;
    }
    const int fila = E(s, 42);
    for (int g = 0; g < 6; ++g) {
        if (grupos[g].empty()) continue;
        int n = g == 5 ? std::min(12, (int)grupos[g].size()) : (int)grupos[g].size();
        texto(dc, s->f.negrita, g == 0 ? tm.mal : tm.textoSuave, std::wstring(GRUPOS[g]) + L"  " + std::to_wstring(grupos[g].size()), rect(a.x, a.y, a.w, E(s, 24)),
              DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        if (g == 5) enlace(p, dc, a.x + a.w, a.y, L"Borrar las hechas", P_TAREAS_LIMPIAR);
        a.y += E(s, 30);
        RECT r = rect(a.x, a.y, a.w, n * fila + E(s, 12));
        tarjeta(p, dc, r);
        for (int i = 0; i < n; ++i) {
            RECT f = rect(a.x + E(s, 6), a.y + E(s, 6) + i * fila, a.w - E(s, 12), fila);
            if (i) redondeado(dc, rect(f.left + E(s, 40), f.top, f.right - f.left - E(s, 50), 1), 0, mezcla(tm.panel, tm.borde, 0.7));
            filaTarea(p, dc, rect(f.left, f.top + 1, f.right - f.left, fila - 2), *grupos[g][(std::size_t)i], g != 1);
        }
        a.y = r.bottom + E(s, 22);
    }
    return a.y;
}

// ============================================================== sesion

int pintarSesion(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const SesionViva& v = p->sesion;
    int alto = std::max(E(s, 520), s->altoVisible - E(s, 60));
    if (!v.activa) return a.y;
    int cx = a.x + a.w / 2, radio = std::min(E(s, 168), alto / 3), cy = a.y + radio + E(s, 70);
    const COLORREF col = colorDeCodigo(v.asignatura);
    std::wstring nombre = gui::aW(v.que);
    if (const Asignatura* as = app::curso().buscarPorCodigo(v.asignatura)) nombre = gui::aW(as->nombre);
    texto(dc, s->f.titulo, tm.texto, nombre, rect(a.x, a.y, a.w, E(s, 36)), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (!v.asignatura.empty()) texto(dc, s->f.texto, tm.textoSuave, gui::aW(v.que), rect(a.x, a.y + E(s, 34), a.w, E(s, 24)), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    cy += E(s, 24);
    double k = std::min(1.0, v.hecho() / (v.minutos * 60000.0));
    arco(dc, cx, cy, radio, (float)E(s, 12), 0, 360, tm.panelAlt);
    if (k > 0.001) arco(dc, cx, cy, radio, (float)E(s, 12), -90, (float)(360 * k), v.pausada ? mezcla(tm.panelAlt, col, 0.5) : col);
    texto(dc, s->f.iniciales, v.pausada ? tm.textoSuave : tm.texto, reloj(p), rect(cx - radio, cy - E(s, 56), radio * 2, E(s, 92)), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    texto(dc, s->f.texto, tm.textoSuave, v.pausada ? L"En pausa" : L"de " + gui::aW(plan::duracion(v.minutos)), rect(cx - radio, cy + E(s, 36), radio * 2, E(s, 26)),
          DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    int y = cy + radio + E(s, 40), w = E(s, 150), h = E(s, 10);
    boton(s, dc, rect(cx - w * 3 / 2 - h, y, w, E(s, 44)), v.pausada ? L"Seguir" : L"Pausar", P_PAUSA, 0, PRIMARIO);
    boton(s, dc, rect(cx - w / 2, y, w, E(s, 44)), L"Terminar ya", P_TERMINAR);
    boton(s, dc, rect(cx + w / 2 + h, y, w, E(s, 44)), L"Descartar", P_DESCARTAR_SESION, 0, FANTASMA);
    y += E(s, 62);
    texto(dc, s->f.peque, tm.textoSuave, L"Puedes seguir usando el programa: el reloj queda en la barra de arriba.", rect(a.x, y, a.w, E(s, 22)),
          DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    return y + E(s, 24);
}

// =================================================================== marco

namespace {

int contadorDe(Panel*, Seccion sec, COLORREF& c) {
    const gui::Tema& tm = gui::tema();
    const Curso& cu = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    c = tm.textoSuave;
    if (sec == S_TAREAS) {
        int n = 0;
        for (const Tarea& t : cu.tareas)
            if (!t.hecha && t.tieneFecha() && hoy.diasHasta(t.fecha) <= 0) ++n;
        c = tm.mal;
        return n;
    }
    if (sec == S_NOTAS) {
        c = tm.medio;
        return (int)plan::notasPorPoner(cu, hoy).size();
    }
    return 0;
}

// Iconos de la barra lateral, todos de trazo y del mismo peso.
void iconoLado(Panel* p, HDC dc, Seccion sec, int cx, int cy, COLORREF c) {
    Estado* s = &p->ui;
    const int t = E(s, 17);
    const float g = std::max(1.2f, (float)s->factor * 1.35f);
    const int k = t / 2;
    switch (sec) {
        case S_HOY: icono(s, dc, I_DIANA, cx, cy, t, c); break;
        case S_SEMANA:  // tres columnas de distinta altura: el reparto de la semana
            for (int i = -1; i <= 1; ++i) {
                int h = i == 0 ? k * 2 : k * 5 / 4;
                contorno(dc, rect(cx + i * (k * 3 / 4) - E(s, 2), cy + k - h, E(s, 4), h), E(s, 1), c, g * 0.9f);
            }
            break;
        case S_TAREAS: icono(s, dc, I_CHECK, cx, cy, t, c); break;
        case S_CALENDARIO: icono(s, dc, I_CALENDARIO, cx, cy, t, c); break;
        case S_ASIGNATURAS: icono(s, dc, I_LIBRO, cx, cy, t, c); break;
        case S_NOTAS: icono(s, dc, I_RESULTADOS, cx, cy, t, c); break;
        case S_ESTADISTICAS: icono(s, dc, I_PROGRESO, cx, cy, t, c); break;
        default: break;
    }
}

void filaLado(Panel* p, HDC dc, RECT r, const std::wstring& nombre, bool activa, int accion, int dato, const std::function<void(int, int, COLORREF)>& dibujo,
              int cuenta = 0, COLORREF colorCuenta = 0) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    bool h = encima(s, accion, dato);
    if (activa) {
        redondeado(dc, r, E(s, 9), mezcla(tm.panel, tm.acento, tm.oscuro ? 0.22 : 0.14));
        redondeado(dc, rect(r.left, r.top + E(s, 9), E(s, 3), r.bottom - r.top - E(s, 18)), E(s, 1), tm.acento);
    } else if (h) {
        redondeado(dc, r, E(s, 9), tm.panelAlt);
    }
    int cy = (r.top + r.bottom) / 2, derecha = r.right - E(s, 10);
    dibujo(r.left + E(s, 21), cy, activa ? mezcla(tm.acento, tm.texto, 0.15) : h ? tm.texto : tm.textoSuave);
    if (cuenta > 0) {
        std::wstring n = std::to_wstring(cuenta);
        int w = std::max(E(s, 22), anchoTexto(dc, s->f.mini, n) + E(s, 12));
        RECT q = rect(derecha - w, cy - E(s, 10), w, E(s, 20));
        redondeado(dc, q, E(s, 10), mezcla(tm.panel, colorCuenta, 0.22));
        texto(dc, s->f.mini, mezcla(colorCuenta, tm.texto, 0.3), n, q, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        derecha -= w + E(s, 6);
    }
    texto(dc, activa ? s->f.negrita : s->f.texto, activa || h ? tm.texto : mezcla(tm.texto, tm.textoSuave, 0.35), nombre,
          rect(r.left + E(s, 42), r.top, derecha - r.left - E(s, 42), r.bottom - r.top), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    accesible::describir(accion == P_SECCION ? accesible::SECCION : accesible::BOTON, nombre + (cuenta > 0 ? L", " + std::to_wstring(cuenta) + L" pendientes" : L""), activa);
    zona(s, r, accion, dato);
}

void pintarLado(Panel* p, HDC dc, RECT lado) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    trozoDeFondo(s, dc, lado);
    velo(dc, lado, tm.panel, tm.oscuro ? 175 : 205);
    redondeado(dc, rect(lado.right - 1, lado.top, 1, lado.bottom - lado.top), 0, tm.borde);
    const int x = lado.left + E(s, 12), w = lado.right - lado.left - E(s, 24);

    // --- Perfil
    RECT rp = rect(x, lado.top + E(s, 12), w, E(s, 58));
    bool enPerfil = p->seccion == S_PERFIL, hp = encima(s, P_SECCION, S_PERFIL);
    if (enPerfil || hp) redondeado(dc, rp, E(s, 10), enPerfil ? mezcla(tm.panel, tm.acento, tm.oscuro ? 0.22 : 0.14) : tm.panelAlt);
    retrato(p, dc, x + E(s, 28), (rp.top + rp.bottom) / 2, E(s, 19));
    std::wstring nombre = c.perfil.creado() ? gui::aW(c.perfil.nombre) : L"Crea tu perfil";
    std::wstring sub = c.perfil.creado() ? gui::aW(!c.perfil.curso.empty() ? c.perfil.curso : c.perfil.carrera) : L"Nombre y horario";
    if (sub.empty()) sub = L"Ver mi perfil";
    texto(dc, s->f.negrita, tm.texto, nombre, rect(x + E(s, 58), rp.top + E(s, 9), w - E(s, 66), E(s, 21)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    texto(dc, s->f.peque, tm.textoSuave, sub, rect(x + E(s, 58), rp.top + E(s, 29), w - E(s, 66), E(s, 19)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    accesible::describir(accesible::SECCION, L"Perfil: " + nombre, enPerfil);
    zona(s, rp, P_SECCION, S_PERFIL);

    // --- Secciones. La altura de fila cede si la ventana es baja
    int y = rp.bottom + E(s, 14);
    const int filas = N_ITEMS + 5, libre = lado.bottom - y - E(s, 40);
    const int fila = std::max(E(s, 28), std::min(E(s, 38), libre / filas)), alto = fila - E(s, 3);
    for (const ItemLado& it : ITEMS) {
        COLORREF cc;
        int n = contadorDe(p, it.s, cc);
        bool activa = p->seccion == it.s || (it.s == S_HOY && p->seccion == S_SESION);
        filaLado(p, dc, rect(x, y, w, alto), it.nombre, activa, P_SECCION, it.s, [&](int cx, int cy, COLORREF q) { iconoLado(p, dc, it.s, cx, cy, q); }, n, cc);
        y += fila;
    }
    y += E(s, 6);
    redondeado(dc, rect(x + E(s, 10), y, w - E(s, 20), 1), 0, tm.borde);
    y += E(s, 8);
    filaLado(p, dc, rect(x, y, w, alto), L"Profesor", false, P_PROFESOR, -1, [&](int cx, int cy, COLORREF q) { gui::dibujarIcono(dc, gui::ICONO_BIRRETE, cx, cy, E(s, 18), q); });
    y += fila;
    filaLado(p, dc, rect(x, y, w, alto), L"Informe del curso", false, P_INFORME, 0, [&](int cx, int cy, COLORREF q) { icono(s, dc, I_EXPORTAR, cx, cy, E(s, 17), q); });

    // --- Abajo: aspecto y ajustes
    y = lado.bottom - E(s, 12) - 2 * fila;
    filaLado(p, dc, rect(x, y, w, alto), L"Temas", p->seccion == S_TEMAS, P_SECCION, S_TEMAS, [&](int cx, int cy, COLORREF q) { gui::dibujarIcono(dc, gui::ICONO_TEMA, cx, cy, E(s, 17), q); });
    y += fila;
    filaLado(p, dc, rect(x, y, w, alto), L"Ajustes", false, P_AJUSTES, 0, [&](int cx, int cy, COLORREF q) { gui::dibujarIcono(dc, gui::ICONO_AJUSTES, cx, cy, E(s, 17), q); });
}

void pintarBarraTitulo(Panel* p, HDC dc, RECT b) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const COLORREF fondo = gui::colorBarraSuperior(), tinta = gui::textoBarraSuperior();
    HBRUSH br = CreateSolidBrush(fondo);
    FillRect(dc, &b, br);
    DeleteObject(br);
    const int h = b.bottom - b.top, x = b.left + E(s, 16);
    RECT u = rect(x, (h - E(s, 26)) / 2, E(s, 26), E(s, 26));
    redondeado(dc, u, E(s, 7), tm.acento);
    {
        accesible::Callado callado;
        texto(dc, s->f.negrita, gui::tintaSobre(tm.acento), L"U", u, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    texto(dc, s->f.negrita, tinta, L"Universalis", rect(x + E(s, 36), 0, E(s, 150), h), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    int cx = b.left + anchoLado(s) + E(s, 22), limite = b.right - 3 * E(s, 46) - E(s, 60);
    cx += pintarCajaComandos(s, dc, cx, limite - (p->sesion.activa ? E(s, 220) : 0), h) + E(s, 20);
    // El nombre del curso, si cabe entero: a medias no dice nada
    const std::wstring curso = gui::aW(app::curso().titulo);
    const int libre = limite - cx - (p->sesion.activa ? E(s, 220) : 0);
    if (anchoTexto(dc, s->f.peque, curso) <= libre) texto(dc, s->f.peque, mezcla(tinta, fondo, 0.35), curso, rect(cx, 0, libre, h), DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    // Botones de ventana
    const int bw = E(s, 46);
    const int acciones[] = {A_CERRAR, A_MAXIMIZAR, A_MINIMIZAR};
    for (int i = 0; i < 3; ++i) {
        RECT r = rect(b.right - (i + 1) * bw, 0, bw, h);
        if (encima(s, acciones[i])) {
            HBRUSH hb = CreateSolidBrush(i == 0 ? RGB(196, 43, 28) : mezcla(fondo, RGB(255, 255, 255), 0.12));
            FillRect(dc, &r, hb);
            DeleteObject(hb);
        }
        iconoVentana(s, dc, r, acciones[i], tinta);
        zona(s, r, acciones[i]);
    }
    // Claro / oscuro
    RECT m = rect(b.right - 3 * bw - E(s, 44), (h - E(s, 32)) / 2, E(s, 36), E(s, 32));
    if (encima(s, P_MODO)) redondeado(dc, m, E(s, 8), mezcla(fondo, RGB(255, 255, 255), 0.12));
    gui::dibujarIcono(dc, gui::ICONO_TEMA, (m.left + m.right) / 2, (m.top + m.bottom) / 2, E(s, 17), mezcla(tinta, fondo, 0.15));
    zona(s, m, P_MODO);
    anadirPista(p, m, tm.oscuro ? L"Cambiar a claro (Ctrl+T)" : L"Cambiar a oscuro (Ctrl+T)");
    // Rato de estudio en marcha
    if (p->sesion.activa && p->seccion != S_SESION) {
        std::wstring t = (p->sesion.pausada ? L"En pausa  " : gui::aW(p->sesion.asignatura.empty() ? "Estudio" : p->sesion.asignatura) + L"  ") + reloj(p);
        int w = anchoTexto(dc, s->f.negrita, t) + E(s, 40);
        RECT r = rect(m.left - w - E(s, 10), (h - E(s, 32)) / 2, w, E(s, 32));
        redondeado(dc, r, E(s, 16), mezcla(fondo, tm.acento, encima(s, P_SECCION, S_SESION + 1000) ? 0.45 : 0.30));
        circulo(dc, r.left + E(s, 17), (r.top + r.bottom) / 2, E(s, 4), p->sesion.pausada ? tm.medio : tm.ok);
        texto(dc, s->f.negrita, tinta, t, rect(r.left + E(s, 28), r.top, w - E(s, 32), E(s, 32)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        zona(s, r, P_SECCION, S_SESION + 1000);
    }
}

void pintarMenu(Panel* p, HDC dc, RECT cliente) {
    if (p->menu.empty()) return;
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    int w = E(s, 150), fila = E(s, 36);
    for (const OpcionMenu& o : p->menu) w = std::max(w, anchoTexto(dc, s->f.texto, o.t) + E(s, 36));
    int h = (int)p->menu.size() * fila + E(s, 12);
    int x = std::max(E(s, 8), std::min((int)p->menuEn.x, (int)cliente.right - w - E(s, 8)));
    int y = std::max(altoBarra(s), std::min((int)p->menuEn.y, (int)cliente.bottom - h - E(s, 8)));
    s->zonas.clear();  // mientras esta abierto, lo demas solo lo cierra
    zona(s, cliente, P_CERRAR_MENU);
    RECT r = rect(x, y, w, h);
    for (int i = 4; i >= 1; --i) {
        RECT q = r;
        InflateRect(&q, i * 2, i * 2);
        OffsetRect(&q, 0, E(s, 3));
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::GraphicsPath c;
        caminoRedondeado(c, q, E(s, 12) + i * 2);
        Gdiplus::SolidBrush b(gc(RGB(0, 0, 0), tm.oscuro ? 34 : 12));
        g.FillPath(&b, &c);
    }
    redondeado(dc, r, E(s, 12), mezcla(tm.panel, tm.panelAlt, 0.5), mezcla(tm.borde, tm.textoSuave, 0.2));
    for (std::size_t i = 0; i < p->menu.size(); ++i) {
        const OpcionMenu& o = p->menu[i];
        RECT f = rect(x + E(s, 6), y + E(s, 6) + (int)i * fila, w - E(s, 12), fila);
        bool enc = encima(s, o.accion, o.dato);
        if (enc) redondeado(dc, f, E(s, 8), o.peligro ? mezcla(tm.panel, tm.mal, 0.22) : mezcla(tm.panelAlt, tm.acento, 0.20));
        texto(dc, s->f.texto, o.peligro ? tm.mal : tm.texto, o.t, rect(f.left + E(s, 12), f.top, f.right - f.left - E(s, 16), fila), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        accesible::describir(accesible::MENU);
        zona(s, f, o.accion, o.dato);
    }
    p->pista = -1;
}

void pintarPista(Panel* p, HDC dc, RECT cliente) {
    if (p->pista < 0 || (std::size_t)p->pista >= p->pistas.size() || p->arrastre) return;
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const std::wstring& t = p->pistas[(std::size_t)p->pista].t;
    accesible::Callado callado;
    int tw = std::min(anchoTexto(dc, s->f.peque, t), E(s, 360)), th = altoTexto(dc, s->f.peque, t, tw + 2);
    int w = tw + E(s, 22), h = th + E(s, 14);
    int x = std::min((int)p->raton.x + E(s, 14), (int)cliente.right - w - E(s, 6)), y = p->raton.y - h - E(s, 8);
    if (y < altoBarra(s)) y = p->raton.y + E(s, 22);
    COLORREF fondo = tm.oscuro ? mezcla(tm.panelAlt, RGB(255, 255, 255), 0.08) : RGB(28, 32, 42);
    redondeado(dc, rect(x, y, w, h), E(s, 8), fondo, tm.oscuro ? mezcla(fondo, RGB(255, 255, 255), 0.12) : fondo);
    texto(dc, s->f.peque, tm.oscuro ? tm.texto : RGB(242, 244, 248), t, rect(x + E(s, 11), y + E(s, 7), tw + 2, th));
}

// El aviso sale en la barra de titulo, junto al buscador: asi nunca tapa lo que haces.
void pintarAviso(Panel* p, HDC dc, RECT b) {
    if (p->aviso.empty() || GetTickCount64() > p->avisoHasta) return;
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const COLORREF barraT = gui::colorBarraSuperior();
    const int limite = b.right - 3 * E(s, 46) - E(s, p->sesion.activa && p->seccion != S_SESION ? 230 : 60);
    int x = b.left + anchoLado(s) + E(s, 22);
    if (limite - x > E(s, 320 + 14 + 340)) x += E(s, 320 + 14);  // al lado del buscador; si no cabe, encima
    const int bw = p->avisoDeshacer ? anchoTexto(dc, s->f.negrita, L"Deshacer") + E(s, 28) : 0;
    const int w = std::min(anchoTexto(dc, s->f.negrita, p->aviso) + E(s, 48) + bw, limite - x), h = E(s, 34), y = (b.bottom - b.top - h) / 2;
    if (w < E(s, 60)) return;
    HBRUSH br = CreateSolidBrush(barraT);
    RECT hueco = {x, b.top, limite, b.bottom};
    FillRect(dc, &hueco, br);
    DeleteObject(br);
    redondeado(dc, rect(x, y, w, h), h / 2, tm.acento);
    const COLORREF tinta = gui::tintaSobre(tm.acento);
    texto(dc, s->f.negrita, tinta, p->aviso, rect(x + E(s, 16), y, w - E(s, 28) - bw, h), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (!bw) return;
    RECT d = rect(x + w - bw - E(s, 4), y + E(s, 4), bw, h - E(s, 8));
    redondeado(dc, d, (h - E(s, 8)) / 2, mezcla(tm.acento, tinta, encima(s, P_DESHACER) ? 0.34 : 0.18));
    texto(dc, s->f.negrita, tinta, L"Deshacer", d, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    zona(s, d, P_DESHACER);
    p->pistas.push_back({d, L"También con Ctrl+Z"});
}

void colocarCampo(Panel* p) {
    RECT r = p->rectCampo, visible;
    bool ver = r.right > r.left && p->menu.empty() && !p->ui.comandos && IntersectRect(&visible, &r, &p->ui.cuerpo) && EqualRect(&visible, &r);
    if (ver) {
        RECT actual;
        GetWindowRect(p->campo, &actual);
        MapWindowPoints(NULL, p->ui.ventana, (POINT*)&actual, 2);
        if (!EqualRect(&actual, &r)) MoveWindow(p->campo, r.left, r.top, r.right - r.left, r.bottom - r.top, TRUE);
        if (!IsWindowVisible(p->campo)) ShowWindow(p->campo, SW_SHOWNA);
    } else if (IsWindowVisible(p->campo)) {
        if (GetFocus() == p->campo) SetFocus(p->ui.ventana);
        ShowWindow(p->campo, SW_HIDE);
    }
}

void pintar(Panel* p, HDC dc) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    RECT cliente;
    GetClientRect(s->ventana, &cliente);
    accesible::empezar(s->ventana);
    empezarZonas(s);
    p->campoEn = 0;
    p->pistas.clear();
    p->bloques.clear();
    p->deslizadores.clear();
    p->rectCampo = p->rejilla = RECT();
    prepararFondo(s, dc, cliente.right, cliente.bottom);
    trozoDeFondo(s, dc, cliente);
    RECT barraT = {0, 0, cliente.right, altoBarra(s)}, lado = {0, barraT.bottom, anchoLado(s), cliente.bottom};
    s->cuerpo = {lado.right, barraT.bottom, cliente.right, cliente.bottom};
    s->altoVisible = s->cuerpo.bottom - s->cuerpo.top;
    const int libre = s->cuerpo.right - s->cuerpo.left, margen = libre > E(s, 860) ? E(s, 36) : E(s, 22);
    Area a;
    a.w = std::min(libre - 2 * margen, (int)(E(s, 1180) * gui::anchuraEstilo()));
    a.x = s->cuerpo.left + (libre - a.w) / 2;
    a.y = s->cuerpo.top + E(s, 24) - s->scroll;
    int fin = a.y;
    switch (p->seccion) {
        case S_HOY: fin = pintarHoy(p, dc, a); break;
        case S_SEMANA: fin = pintarSemana(p, dc, a); break;
        case S_TAREAS: fin = pintarTareas(p, dc, a); break;
        case S_CALENDARIO: fin = pintarMes(p, dc, a); break;
        case S_ASIGNATURAS: fin = p->asignatura >= 0 ? pintarFicha(p, dc, a) : pintarAsignaturas(p, dc, a); break;
        case S_NOTAS: fin = pintarNotas(p, dc, a); break;
        case S_ESTADISTICAS: fin = pintarEstadisticas(p, dc, a); break;
        case S_PERFIL: fin = pintarPerfil(p, dc, a); break;
        case S_TEMAS: fin = pintarTemas(p, dc, a); break;
        case S_SESION: fin = pintarSesion(p, dc, a); break;
    }
    s->altoContenido = fin + s->scroll - s->cuerpo.top + E(s, 28);
    s->zonasTodas = s->zonas;
    for (Zona& z : s->zonasTodas)  // del calendario, Tab llega al dia elegido y las flechas lo mueven; la rejilla va con el raton
        if (z.accion == P_REJILLA || (z.accion == P_DIA && z.dato != (int)p->dia.numeroDeDia())) z.accion = A_NADA;
    for (Zona& z : s->zonas) {
        RECT v;
        if (!IntersectRect(&v, &z.r, &s->cuerpo)) z.accion = A_NADA;
        else z.r = v;
    }
    for (Pista& q : p->pistas) {
        RECT v;
        if (!IntersectRect(&v, &q.r, &s->cuerpo)) q.r = RECT();
        else q.r = v;
    }
    const int maximo = std::max(0, s->altoContenido - s->altoVisible);
    if (s->scroll > maximo) {
        s->scroll = maximo;
        InvalidateRect(s->ventana, NULL, FALSE);
    }
    s->barraCarril = s->barraPulgar = RECT();
    if (maximo > 0) {
        s->barraCarril = rect(s->cuerpo.right - E(s, 16), s->cuerpo.top, E(s, 16), s->altoVisible);
        int pista = s->altoVisible - E(s, 12), largo = std::max(E(s, 40), (int)((long long)pista * s->altoVisible / s->altoContenido));
        int ancho = s->barraEncima || s->barraArrastre ? E(s, 8) : E(s, 5);
        s->barraPulgar = rect(s->cuerpo.right - ancho - E(s, 4), s->cuerpo.top + E(s, 6) + (int)((long long)(pista - largo) * s->scroll / maximo), ancho, largo);
        redondeado(dc, s->barraPulgar, ancho / 2, mezcla(tm.fondo, tm.textoSuave, s->barraEncima || s->barraArrastre ? 0.7 : 0.4));
    }
    std::size_t delContenido = s->zonas.size();
    pintarLado(p, dc, lado);
    pintarBarraTitulo(p, dc, barraT);
    pintarAviso(p, dc, barraT);
    s->zonasTodas.insert(s->zonasTodas.end(), s->zonas.begin() + (std::ptrdiff_t)delContenido, s->zonas.end());
    s->delContenido = delContenido;
    if (p->rectCampo.right > p->rectCampo.left) {
        s->zonasTodas.insert(s->zonasTodas.begin() + (std::ptrdiff_t)p->campoEn, Zona{p->rectCampo, A_CAMPO, ID_CAMPO});
        ++s->delContenido;
    }
    pintarMenu(p, dc, cliente);
    pintarComandos(s, dc, cliente);
    if (hayCapaEncima(s)) {
        s->zonasTodas = s->zonas;
        s->delContenido = 0;
    }
    pintarFoco(s, dc);
    pintarPista(p, dc, cliente);
    colocarCampo(p);
    accesible::acabar(s->ventana);
    if (!p->aviso.empty() && !p->avisoDicho) {
        p->avisoDicho = true;
        accesible::decir(s->ventana, p->aviso + (p->avisoDeshacer ? L". Ctrl+Z para deshacer." : L""));
    }
}

// ================================================================ acciones

void anadirTarea(Panel* p) {
    int largo = GetWindowTextLengthW(p->campo);
    std::vector<wchar_t> b((std::size_t)largo + 1);
    GetWindowTextW(p->campo, b.data(), largo + 1);
    Curso& c = app::curso();
    Tarea t = plan::leerTarea(gui::aUtf8(b.data()), c, Fecha::hoy());
    if (t.texto.empty()) return;
    t.id = c.nuevoId();
    c.tareas.push_back(t);
    SetWindowTextW(p->campo, L"");
    const std::wstring cuando = cuandoTarea(t);
    app::guardar(L"Tarea añadida" + (cuando.empty() ? L"" : L" para " + cuando));
    InvalidateRect(p->ui.ventana, NULL, FALSE);
}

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

// Al cerrar un menu, el teclado vuelve al boton que lo abrio.
void cerrarMenu(Panel* p) {
    Estado* s = &p->ui;
    p->menu.clear();
    if (s->foco && p->vueltaAccion) {
        s->focoAccion = p->vueltaAccion;
        s->focoDato = p->vueltaDato;
        accesible::foco(s->ventana, s->focoAccion, s->focoDato);
    }
    p->vueltaAccion = 0;
    InvalidateRect(s->ventana, NULL, FALSE);
}

}  // namespace

void ejecutar(Panel* p, int accion, int dato) {
    Estado* s = &p->ui;
    Curso& c = app::curso();
    if (!p->menu.empty() && accion != P_CERRAR_MENU) cerrarMenu(p);
    if (comandosAccion(s, accion, dato)) return;
    InvalidateRect(s->ventana, NULL, FALSE);
    switch (accion) {
        case A_NADA: return;
        case P_CERRAR_MENU: cerrarMenu(p); return;
        case P_DESHACER: app::deshacer(); return;
        case P_REHACER: app::rehacer(); return;
        case P_TEXTO_MAS: app::tamanoTexto(1); return;
        case P_TEXTO_MENOS: app::tamanoTexto(-1); return;
        case P_TEXTO_NORMAL: app::tamanoTexto(0); return;
        case P_NOTAS_TODAS: app::ponerNotas(dato - 1); return;
        case P_EJEMPLO: {
            const std::vector<std::wstring> ej = ejemplosTarea();
            if (dato < 0 || dato >= (int)ej.size()) return;
            SetWindowTextW(p->campo, ej[(std::size_t)dato].c_str());
            SendMessageW(p->campo, EM_SETSEL, ej[(std::size_t)dato].size(), ej[(std::size_t)dato].size());
            quitarFoco(s);
            SetFocus(p->campo);
            return;
        }
        case A_CERRAR: PostMessageW(s->ventana, WM_CLOSE, 0, 0); return;
        case A_MINIMIZAR: ShowWindow(s->ventana, SW_MINIMIZE); return;
        case A_MAXIMIZAR: ShowWindow(s->ventana, IsZoomed(s->ventana) ? SW_RESTORE : SW_MAXIMIZE); return;
        case P_SECCION: irA((Seccion)(dato % 1000)); return;
        case P_PROFESOR: {
            if (dato < 0 && p->seccion == S_ASIGNATURAS && p->asignatura >= 0) dato = p->asignatura;
            if (dato >= 0) {
                app::abrirProfesor(dato);
                return;
            }
            // Con que asignatura: las que mas prisa tienen, primero
            std::vector<OpcionMenu> m;
            std::vector<bool> puesta(c.asignaturas.size(), false);
            auto poner = [&](std::size_t i) {
                if (puesta[i] || m.size() >= 12) return;
                puesta[i] = true;
                m.push_back({gui::aW(c.asignaturas[i].nombre), P_PROFESOR, (int)i, false});
            };
            for (const plan::Prioridad& q : plan::prioridades(c, plan::soloDia(Fecha::hoy()))) poner(q.asignatura);
            for (std::size_t i = 0; i < c.asignaturas.size(); ++i)
                if (c.asignaturas[i].cuatri == plan::cuatriActual(c, Fecha::hoy())) poner(i);
            for (std::size_t i = 0; i < c.asignaturas.size(); ++i) poner(i);
            if (m.empty()) {
                app::nuevaAsignatura();
                return;
            }
            abrirMenu(p, {anchoLado(s) + E(s, 6), p->raton.y - E(s, 20)}, -1, m);
            return;
        }
        case P_INFORME: app::informe(); return;
        case P_AJUSTES: app::ajustes(); return;
        case P_MODO: app::cambiarModo(); return;
        case P_GUIA: app::guia(); return;

        case P_ELEGIR_ESTUDIO: {
            std::vector<OpcionMenu> m;
            for (std::size_t i = 0; i < c.asignaturas.size() && m.size() < 14; ++i)
                m.push_back({gui::aW(c.asignaturas[i].codigo + "  " + c.asignaturas[i].nombre), P_ELEGIR_ESTUDIO + 100000, (int)i, false});
            abrirMenu(p, p->raton, 0, m);
            return;
        }
        case P_ELEGIR_ESTUDIO + 100000: p->estudioElegido = dato; p->minutosElegidos = 0; return;
        case P_MINUTOS: p->minutosElegidos = dato; return;
        case P_EMPEZAR: {
            if (p->sesion.activa) { irA(S_SESION); return; }
            Actual q = propuesta(p);
            if (!q.s.hay) return;
            p->minutosElegidos = 0;
            p->estudioElegido = -1;
            empezarSesion(p, c.asignaturas[q.s.asignatura].codigo, q.s.que, q.minutos, q.s.bloque);
            return;
        }
        case P_EMPEZAR_BLOQUE:
            if (p->sesion.activa) { avisar(L"Ya hay un rato de estudio en marcha."); return; }
            if (Bloque* b = bloquePorId(dato)) empezarSesion(p, b->asignatura, b->que, b->minutos, b->id);
            return;
        case P_PAUSA:
            if (!p->sesion.activa) return;
            if (p->sesion.pausada) {
                p->sesion.desde = GetTickCount64();
                p->sesion.pausada = false;
            } else {
                p->sesion.acumulado = p->sesion.hecho();
                p->sesion.pausada = true;
            }
            return;
        case P_TERMINAR: acabarSesion(p, false); return;
        case P_DESCARTAR_SESION:
            if (!gui::preguntar(s->ventana, L"¿Descartar este rato? No se apuntará en tus estadísticas.")) return;
            p->sesion = SesionViva();
            irA(S_HOY);
            return;
        case P_BLOQUE_HECHO:
            if (Bloque* b = bloquePorId(dato)) {
                b->hecho = !b->hecho;
                app::guardar(b->hecho ? L"Rato de estudio hecho" : L"");
            }
            return;

        case P_TAREA:
            if (Tarea* t = tareaPorId(dato)) {
                t->hecha = !t->hecha;
                t->hechaEl = t->hecha ? Fecha::hoy() : Fecha();
                app::guardar(t->hecha ? L"Tarea hecha" : L"Tarea pendiente otra vez");
            }
            return;
        case P_TAREA_EDITAR: app::editarTarea(dato); return;
        case P_TAREA_BORRAR: {
            Tarea* t = tareaPorId(dato);  // sin preguntar: se puede deshacer
            if (!t) return;
            c.tareas.erase(c.tareas.begin() + (t - &c.tareas[0]));
            app::guardar(L"Tarea borrada");
            return;
        }
        case P_TAREA_ANADIR: anadirTarea(p); return;
        case P_TAREAS_LIMPIAR:
            c.tareas.erase(std::remove_if(c.tareas.begin(), c.tareas.end(), [](const Tarea& t) { return t.hecha; }), c.tareas.end());
            app::guardar(L"Tareas hechas borradas");
            return;
        default: break;
    }
    if (semanaAccion(p, accion, dato) || notasAccion(p, accion, dato)) return;
    datosAccion(p, accion, dato);
}

// ================================================================= teclado

namespace {

void moverFoco(Panel* p, int paso) {
    Estado* s = &p->ui;
    moverFocoZonas(s, paso, [s](int d) { s->scroll = std::max(0, std::min(std::max(0, s->altoContenido - s->altoVisible), s->scroll + d)); });
}

// Las flechas en el calendario: el dia elegido y el foco van juntos.
void moverDia(Panel* p, int dias) {
    Estado* s = &p->ui;
    semanaAccion(p, P_DIA, (int)p->dia.numeroDeDia() + dias);
    s->foco = true;
    s->focoAccion = P_DIA;
    s->focoDato = (int)p->dia.numeroDeDia();
    accesible::foco(s->ventana, P_DIA, s->focoDato);
}

void tecla(Panel* p, WPARAM wp) {
    Estado* s = &p->ui;
    const int maximo = std::max(0, s->altoContenido - s->altoVisible);
    if (s->comandos) {
        comandosTecla(s, wp);
        return;
    }
    switch (wp) {
        case VK_TAB: moverFoco(p, GetKeyState(VK_SHIFT) & 0x8000 ? -1 : 1); return;
        case VK_RETURN:
        case VK_SPACE:
            if (s->foco) {
                Zona z;
                if (!zonaEnfocada(s, z)) return;
                p->raton = {(z.r.left + z.r.right) / 2, z.r.bottom};
                ejecutar(p, z.accion, z.dato);
                return;
            } else if (wp == VK_SPACE && p->sesion.activa) {
                ejecutar(p, P_PAUSA, 0);
            }
            return;
        case VK_ESCAPE:
            if (!p->menu.empty()) cerrarMenu(p);
            else if (s->foco) quitarFoco(s);
            else if (p->seccion == S_ASIGNATURAS && p->asignatura >= 0) irA(S_ASIGNATURAS);
            else if (p->seccion == S_SESION) irA(S_HOY);
            break;
        case VK_DOWN:
        case VK_UP:
            if (!p->menu.empty()) {
                moverFoco(p, wp == VK_DOWN ? 1 : -1);
                return;
            }
            if (p->seccion == S_CALENDARIO) {
                moverDia(p, wp == VK_DOWN ? 7 : -7);
                break;
            }
            s->scroll = std::max(0, std::min(maximo, s->scroll + (wp == VK_DOWN ? 1 : -1) * E(s, 60)));
            break;
        case VK_NEXT: s->scroll = std::min(maximo, s->scroll + s->altoVisible * 8 / 10); break;
        case VK_PRIOR: s->scroll = std::max(0, s->scroll - s->altoVisible * 8 / 10); break;
        case VK_HOME: s->scroll = 0; break;
        case VK_END: s->scroll = maximo; break;
        case VK_LEFT:
        case VK_RIGHT: {
            int d = wp == VK_RIGHT ? 1 : -1;
            if (s->foco && s->focoAccion == P_SIMULAR) {  // el deslizador de la nota
                notasAccion(p, P_SIMULAR_PASO, s->focoDato * 2 + (d > 0 ? 1 : 0));
                break;
            }
            if (p->seccion == S_SEMANA) semanaAccion(p, P_SEMANA_MOVER, d);
            else if (p->seccion == S_CALENDARIO) moverDia(p, d);
            break;
        }
        default: return;
    }
    InvalidateRect(s->ventana, NULL, FALSE);
}

LRESULT CALLBACK procCampo(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (msg == WM_KEYDOWN) {
        if (wp == VK_RETURN) { anadirTarea(&g_p); return 0; }
        if (wp == VK_ESCAPE) {
            SetWindowTextW(h, L"");
            SetFocus(g_p.ui.ventana);
            return 0;
        }
        if (wp == VK_TAB) {
            moverFoco(&g_p, GetKeyState(VK_SHIFT) & 0x8000 ? -1 : 1);
            return 0;
        }
        if (wp == 'A' && (GetKeyState(VK_CONTROL) & 0x8000)) { SendMessageW(h, EM_SETSEL, 0, -1); return 0; }
    }
    if (msg == WM_CHAR && (wp == VK_RETURN || wp == VK_ESCAPE || wp == VK_TAB)) return 0;  // sin pitido
    if (msg == WM_MOUSEWHEEL) return SendMessageW(GetParent(h), msg, wp, lp);
    if (msg == WM_SETFOCUS || msg == WM_KILLFOCUS) InvalidateRect(g_p.ui.ventana, NULL, FALSE);
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(h, procCampo, 1);
    LRESULT r = DefSubclassProc(h, msg, wp, lp);
    if (msg == WM_PAINT && GetWindowTextLengthW(h) == 0) {  // el ejemplo, tambien con el foco puesto
        HDC dc = GetDC(h);
        RECT c;
        GetClientRect(h, &c);
        texto(dc, g_p.ui.f.texto, gui::tema().textoSuave, L"Nueva tarea: «memoria de CU el viernes 2h»", c, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
        ReleaseDC(h, dc);
    }
    return r;
}

void soltarFondo(Estado* s) {
    if (s->fondo) DeleteObject(s->fondo);
    s->fondo = NULL;
}

void cadaSegundo(Panel* p) {
    bool repintar = false;
    if (p->sesion.activa && !p->sesion.pausada) {
        repintar = true;
        if (p->sesion.hecho() >= (ULONGLONG)p->sesion.minutos * 60000) {
            if (app::curso().ajustes.campana) musica::campana(0);
            acabarSesion(p, true);
            FLASHWINFO f = {sizeof(f), p->ui.ventana, FLASHW_TRAY | FLASHW_TIMERNOFG, 3, 0};
            FlashWindowEx(&f);
        }
    }
    if (!p->aviso.empty() && GetTickCount64() > p->avisoHasta) {
        p->aviso.clear();
        repintar = true;
    }
    long hoy = Fecha::hoy().numeroDeDia();
    if (hoy != p->hoy) {
        p->hoy = hoy;
        repintar = true;
    }
    if (repintar) InvalidateRect(p->ui.ventana, NULL, FALSE);
}

const Zona* zonaEn(Estado* s, POINT pt) {
    for (auto it = s->zonas.rbegin(); it != s->zonas.rend(); ++it)
        if (it->accion != A_NADA && PtInRect(&it->r, pt)) return &*it;
    return NULL;
}

}  // namespace

void refrescar(bool releer) {
    if (releer) g_p.resumen = leerResumen();
    if (g_p.asignatura >= (int)app::curso().asignaturas.size()) g_p.asignatura = -1;
    if (g_p.estudioElegido >= (int)app::curso().asignaturas.size()) g_p.estudioElegido = -1;
    if (g_p.ui.ventana) InvalidateRect(g_p.ui.ventana, NULL, FALSE);
}

static const wchar_t* nombreSeccion(Seccion sec) {
    for (const ItemLado& it : ITEMS)
        if (it.s == sec) return it.nombre;
    return sec == S_PERFIL ? L"Perfil" : sec == S_TEMAS ? L"Temas" : L"Estudiando";
}

void irA(Seccion sec, int asignatura) {
    Panel* p = &g_p;
    if (sec == S_SESION && !p->sesion.activa) sec = S_HOY;
    if (sec != p->seccion || asignatura != p->asignatura) {
        p->anterior = p->seccion;
        p->ui.scroll = 0;
        p->simuladas.clear();
        p->entrada = GetTickCount64();
        if (gui::estilo().animaciones) SetTimer(p->ui.ventana, TIMER_ENTRADA, 15, NULL);
        // Con el teclado en la barra lateral se sigue ahi, para poder pasar a la siguiente
        if (!(p->ui.foco && p->ui.focoAccion == P_SECCION && p->ui.focoDato == sec)) {
            quitarFoco(&p->ui);
            accesible::decir(p->ui.ventana, nombreSeccion(sec));
        }
        SetWindowTextW(p->ui.ventana, (std::wstring(nombreSeccion(sec)) + L" - Universalis").c_str());
    }
    p->seccion = sec;
    p->asignatura = sec == S_ASIGNATURAS ? asignatura : -1;
    p->menu.clear();
    p->pista = -1;
    p->ui.hoverAccion = A_NADA;
    InvalidateRect(p->ui.ventana, NULL, FALSE);
}

void aparienciaCambiada() {
    Estado* s = &g_p.ui;
    if (!s->ventana) return;
    borrarFuentes(s);
    crearFuentes(s);
    soltarFondo(s);
    SendMessageW(g_p.campo, WM_SETFONT, (WPARAM)s->f.texto, TRUE);
    RedrawWindow(s->ventana, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

LRESULT CALLBACK procPrincipal(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    Panel* p = &g_p;
    Estado* s = &p->ui;
    LRESULT accesibleR = 0;
    if (accesible::mensaje(w, msg, wp, lp, accesibleR)) return accesibleR;
    switch (msg) {
        case accesible::WM_PULSAR: {
            RECT r;  // los menus se abren junto a lo pulsado
            GetClientRect(w, &r);
            p->raton = {r.right / 2, r.bottom / 3};
            for (const Zona& z : s->zonas)
                if (z.accion == (int)wp && z.dato == (int)lp) p->raton = {(z.r.left + z.r.right) / 2, z.r.bottom};
            ejecutar(p, (int)wp, (int)lp);
            return 0;
        }
        case accesible::WM_ENFOCAR:
            s->foco = wp != 0;
            s->focoAccion = (int)wp;
            s->focoDato = (int)lp;
            SetFocus(w);
            accesible::foco(w, (int)wp, (int)lp);
            InvalidateRect(w, NULL, FALSE);
            return 0;
        case WM_NCCREATE:
            s->ventana = w;
            s->listaComandos = comandosPanel;
            s->comandosAtajo = L"Ctrl+F";
            s->comandosEjemplo = L"Escribe una asignatura, una prueba, una acción…";
            s->comandosMas = L"Escribe para ver también tus pruebas y tareas";
            crearFuentes(s);
            break;
        case WM_CREATE:
            p->campo = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, 0, 0, 10, 10, w, (HMENU)(INT_PTR)ID_CAMPO, GetModuleHandleW(NULL), NULL);
            SendMessageW(p->campo, WM_SETFONT, (WPARAM)s->f.texto, TRUE);
            SendMessageW(p->campo, EM_SETLIMITTEXT, 240, 0);
            SetWindowSubclass(p->campo, procCampo, 1, 0);
            accesible::nombrar(p->campo, L"Nueva tarea. Por ejemplo: memoria de CU el viernes 2h");
            p->dia = plan::soloDia(Fecha::hoy());
            p->hoy = p->dia.numeroDeDia();
            p->resumen = leerResumen();
            SetTimer(w, TIMER_SEGUNDO, 1000, NULL);
            return 0;
        case WM_NCCALCSIZE:  // sin la barra de titulo de Windows: la dibuja el programa
            if (wp) {
                NCCALCSIZE_PARAMS* n = (NCCALCSIZE_PARAMS*)lp;
                LONG arriba = n->rgrc[0].top;
                DefWindowProcW(w, msg, wp, lp);
                n->rgrc[0].top = arriba;
                if (IsZoomed(w)) n->rgrc[0].top += GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
                return 0;
            }
            break;
        case WM_NCHITTEST: {
            LRESULT r = DefWindowProcW(w, msg, wp, lp);
            if (r != HTCLIENT) return r;
            POINT pt = {(short)LOWORD(lp), (short)HIWORD(lp)};
            ScreenToClient(w, &pt);
            if (!IsZoomed(w) && pt.y < E(s, 5)) return HTTOP;
            if (pt.y < altoBarra(s) && p->menu.empty() && !zonaEn(s, pt)) return HTCAPTION;
            return HTCLIENT;
        }
        case WM_GETMINMAXINFO: {
            MINMAXINFO* mm = (MINMAXINFO*)lp;
            mm->ptMinTrackSize.x = std::min((int)(900 * std::max(1.0, s->factor)), GetSystemMetrics(SM_CXMAXTRACK));
            mm->ptMinTrackSize.y = std::min((int)(580 * std::max(1.0, s->factor)), GetSystemMetrics(SM_CYMAXTRACK));
            return 0;
        }
        case WM_SIZE: InvalidateRect(w, NULL, FALSE); return 0;
        case WM_TIMER:
            if (wp == TIMER_SEGUNDO) cadaSegundo(p);
            else if (wp == TIMER_ENTRADA) {
                if (GetTickCount64() - p->entrada > 440) KillTimer(w, TIMER_ENTRADA);
                InvalidateRect(w, NULL, FALSE);
            }
            return 0;
        case WM_MOUSEMOVE: {
            POINT pt = {(short)LOWORD(lp), (short)HIWORD(lp)};
            const bool seMueve = pt.x != p->raton.x || pt.y != p->raton.y;
            p->raton = pt;
            if (s->barraArrastre) {
                int maximo = std::max(1, s->altoContenido - s->altoVisible), pista = s->altoVisible - E(s, 12), largo = s->barraPulgar.bottom - s->barraPulgar.top;
                s->scroll = std::max(0, std::min(maximo, (int)((long long)(pt.y - s->barraAgarre - s->cuerpo.top - E(s, 6)) * maximo / std::max(1, pista - largo))));
                InvalidateRect(w, NULL, FALSE);
                return 0;
            }
            if (!s->comandos && (semanaRaton(p, msg, pt) || notasRaton(p, msg, pt))) return 0;
            const Zona* z = zonaEn(s, pt);
            int accion = z ? z->accion : A_NADA, dato = z ? z->dato : -1, pista = -1;
            if (p->menu.empty() && !s->comandos)
                for (std::size_t i = 0; i < p->pistas.size(); ++i)
                    if (PtInRect(&p->pistas[i].r, pt)) pista = (int)i;
            int enBarra = PtInRect(&s->barraCarril, pt) ? 1 : 0;
            if (seMueve && !p->menu.empty()) quitarFoco(s);
            if (accion != s->hoverAccion || dato != s->hoverDato || pista != p->pista || enBarra != s->barraEncima || (pista >= 0 && seMueve)) {
                s->hoverAccion = accion;
                s->hoverDato = dato;
                p->pista = pista;
                s->barraEncima = enBarra;
                InvalidateRect(w, NULL, FALSE);
            }
            TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, w, 0};
            TrackMouseEvent(&t);
            return 0;
        }
        case WM_MOUSELEAVE:
        case WM_NCMOUSEMOVE:
            if (s->hoverAccion != A_NADA || p->pista >= 0 || s->barraEncima) {
                s->hoverAccion = A_NADA;
                s->hoverDato = -1;
                p->pista = -1;
                s->barraEncima = 0;
                InvalidateRect(w, NULL, FALSE);
            }
            if (msg == WM_NCMOUSEMOVE) break;
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT && (HWND)wp == w) {
                POINT pt;
                GetCursorPos(&pt);
                ScreenToClient(w, &pt);
                if (!s->comandos && semanaRaton(p, WM_SETCURSOR, pt)) return TRUE;
                const int a = s->hoverAccion;
                bool mano = a != A_NADA && a != A_CERRAR && a != A_MINIMIZAR && a != A_MAXIMIZAR && a != P_CERRAR_MENU && a != P_REJILLA && a != A_BLOQUEO && a != A_CERRAR_COMANDOS;
                SetCursor(LoadCursorW(NULL, mano ? IDC_HAND : IDC_ARROW));
                return TRUE;
            }
            break;
        case WM_LBUTTONDOWN: {
            POINT pt = {(short)LOWORD(lp), (short)HIWORD(lp)};
            p->raton = pt;
            SetFocus(w);
            quitarFoco(s);
            if (p->menu.empty() && !s->comandos) {
                if (PtInRect(&s->barraPulgar, pt) || PtInRect(&s->barraCarril, pt)) {
                    s->barraArrastre = 1;
                    s->barraAgarre = PtInRect(&s->barraPulgar, pt) ? pt.y - s->barraPulgar.top : (s->barraPulgar.bottom - s->barraPulgar.top) / 2;
                    SetCapture(w);
                    SendMessageW(w, WM_MOUSEMOVE, 0, lp);
                    return 0;
                }
                if (semanaRaton(p, msg, pt) || notasRaton(p, msg, pt)) return 0;
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            POINT pt = {(short)LOWORD(lp), (short)HIWORD(lp)};
            p->raton = pt;
            if (s->barraArrastre) {
                s->barraArrastre = 0;
                ReleaseCapture();
                InvalidateRect(w, NULL, FALSE);
                return 0;
            }
            if (p->menu.empty() && !s->comandos && (semanaRaton(p, msg, pt) || notasRaton(p, msg, pt))) return 0;
            if (const Zona* z = zonaEn(s, pt)) ejecutar(p, z->accion, z->dato);
            return 0;
        }
        case WM_CAPTURECHANGED:
            s->barraArrastre = 0;
            p->arrastre = 0;
            p->simulando = -1;
            return 0;
        case WM_MOUSEWHEEL: {
            if (s->comandos) return 0;
            if (!p->menu.empty()) cerrarMenu(p);
            int maximo = std::max(0, s->altoContenido - s->altoVisible);
            s->scroll = std::max(0, std::min(maximo, s->scroll - GET_WHEEL_DELTA_WPARAM(wp) * E(s, 90) / WHEEL_DELTA));
            InvalidateRect(w, NULL, FALSE);
            return 0;
        }
        case WM_KEYDOWN: tecla(p, wp); return 0;
        case WM_CHAR: comandosCaracter(s, (wchar_t)wp); return 0;
        case WM_COMMAND:
            if (LOWORD(wp) == ID_CAMPO) {
                if (HIWORD(wp) == EN_CHANGE) InvalidateRect(w, NULL, FALSE);
                return 0;
            }
            if (lp == 0) {  // atajos (GuiMain.cpp los manda como acciones)
                const int id = LOWORD(wp) == P_BUSCAR ? (int)A_COMANDOS : LOWORD(wp);
                if (s->comandos && id != 97) {  // con el buscador abierto, su atajo lo cierra
                    comandosAccion(s, A_CERRAR_COMANDOS, 0);
                    if (id == A_COMANDOS) return 0;
                }
                if (id == A_COMANDOS) comandosAccion(s, id, 0);
                else if (id == P_DESHACER && GetFocus() == p->campo && SendMessageW(p->campo, EM_CANUNDO, 0, 0)) SendMessageW(p->campo, EM_UNDO, 0, 0);
                else if (id >= P_SECCION) {
                    ejecutar(p, id, id == P_PRUEBA_NUEVA ? p->asignatura : id == P_PROFESOR ? -1 : 0);
                    if (!p->menu.empty() && !s->foco) {  // un menu abierto con el teclado se sigue con el teclado
                        s->foco = true;
                        s->focoAccion = p->menu[0].accion;
                        s->focoDato = p->menu[0].dato;
                        accesible::foco(w, s->focoAccion, s->focoDato);
                    }
                }
                else if (id >= 100 && id < 100 + N_ITEMS) irA(ITEMS[id - 100].s);
                else if (id == 99) {  // Ctrl+K: escribir una tarea
                    if (p->seccion != S_HOY && p->seccion != S_TAREAS) irA(S_TAREAS);
                    UpdateWindow(w);
                    SetFocus(p->campo);
                } else if (id == 98) {
                    app::guardar();
                    avisar(L"Guardado");
                } else if (id == 97) refrescar(true);
                else if (id == 96 && p->asignatura >= 0) app::editarAsignatura(p->asignatura);
                else if (id == 95 && p->asignatura >= 0) app::duplicarAsignatura(p->asignatura);
            }
            return 0;
        case WM_CTLCOLOREDIT: {
            HDC dc = (HDC)wp;
            SetTextColor(dc, gui::tema().texto);
            SetBkColor(dc, gui::tema().panelAlt);
            return (LRESULT)gui::brochaAlt();
        }
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(w, &ps);
            RECT r;
            GetClientRect(w, &r);
            if (!s->marco || s->marcoAncho != r.right || s->marcoAlto != r.bottom) {
                if (s->marco) DeleteObject(s->marco);
                s->marco = CreateCompatibleBitmap(dc, std::max(1L, r.right), std::max(1L, r.bottom));
                s->marcoAncho = r.right;
                s->marcoAlto = r.bottom;
            }
            HDC mem = CreateCompatibleDC(dc);
            HGDIOBJ viejo = SelectObject(mem, s->marco);
            pintar(p, mem);
            BitBlt(dc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
            SelectObject(mem, viejo);
            DeleteDC(mem);
            EndPaint(w, &ps);
            return 0;
        }
        case WM_ACTIVATE:
            if (LOWORD(wp) != WA_INACTIVE) refrescar(true);  // el Profesor puede haber cambiado el resumen
            break;
        case WM_SETTINGCHANGE:
            // El tema de Windows, su contraste y sus animaciones se siguen al momento
            if (wp == SPI_SETHIGHCONTRAST || wp == SPI_SETCLIENTAREAANIMATION ||
                (lp && lstrcmpiW((LPCWSTR)lp, L"ImmersiveColorSet") == 0 && (app::curso().ajustes.temaSistema || gui::sistemaConContraste())))
                app::aplicarTema();
            break;
        case WM_CLOSE:
            if (!cerrarSesionAlSalir()) return 0;
            app::guardar();
            DestroyWindow(w);
            return 0;
        case WM_DESTROY:
            soltarFondo(s);
            if (s->marco) DeleteObject(s->marco);
            s->marco = NULL;
            borrarFuentes(s);
            delete p->foto;
            p->foto = NULL;
            s->ventana = NULL;
            PostQuitMessage(0);
            return 0;
        default: break;
    }
    return DefWindowProcW(w, msg, wp, lp);
}

}  // namespace panel
