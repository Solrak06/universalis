// GuiMain.cpp - Programa principal: datos del curso, formularios, atajos y arranque.
//
// La ventana (barra lateral y pantallas) esta en GuiPanel*.cpp; aqui se implementa lo que le pide (app::).
#include "Gui.hpp"
#include "GuiAjustes.hpp"
#include "GuiProfesor.hpp"
#include "PanelUi.hpp"
#include <commdlg.h>
#include <shellapi.h>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "Almacen.hpp"
#include "ExportadorHtml.hpp"
#include "Modelo.hpp"
#include "Planificador.hpp"
#include "Historial.hpp"
#include "ProfesorMotor.hpp"
#include "Rutas.hpp"

namespace {

Curso g_curso;
Historial g_historial;
Almacen* g_almacen = NULL;
HWND g_principal = NULL;

void guardar() {
    if (g_almacen && !g_almacen->guardar(g_curso))
        gui::avisarError(g_principal, L"No se pudieron guardar los datos:\n" + gui::aW(g_almacen->ultimoError()));
}

std::wstring fechaCampo(const Fecha& f) {  // como la espera el formulario ("" = sin fecha)
    if (f.anio <= 0) return L"";
    wchar_t t[16];
    _snwprintf(t, 15, L"%04d-%02d-%02d", f.anio, f.mes, f.dia);
    t[15] = L'\0';
    return t;
}

Fecha deCampo(const std::wstring& t) {
    Fecha f;
    if (t.empty() || !Fecha::desdeTexto(gui::aUtf8(t), f)) return Fecha();
    return plan::soloDia(f);
}

double numero(const std::wstring& t) { return wcstod(t.c_str(), NULL); }

// --------------------------------------------------------------- listas
// Asignaturas para elegir, con una primera opcion para «ninguna» si hace falta.
gui::Campo campoAsignatura(const std::string& codigo, const wchar_t* ninguna) {
    gui::Campo c(L"Asignatura", L"", gui::Campo::Lista);
    if (ninguna) c.opciones.push_back(ninguna);
    for (const Asignatura& a : g_curso.asignaturas) {
        c.opciones.push_back(gui::aW(a.codigo + "  " + a.nombre));
        if (!codigo.empty() && a.codigo == codigo) c.valor = c.opciones.back();
    }
    if (c.valor.empty() && !c.opciones.empty()) c.valor = c.opciones[0];
    return c;
}

int asignaturaElegida(const gui::Campo& c, bool conNinguna) {  // -1 = ninguna
    for (std::size_t i = 0; i < c.opciones.size(); ++i)
        if (c.opciones[i] == c.valor) return (int)i - (conNinguna ? 1 : 0);
    return -1;
}

std::string codigoElegido(const gui::Campo& c) {
    const int i = asignaturaElegida(c, true);
    return i >= 0 && i < (int)g_curso.asignaturas.size() ? g_curso.asignaturas[(std::size_t)i].codigo : "";
}

const int DURACIONES[] = {15, 30, 45, 60, 75, 90, 105, 120, 150, 180, 240, 300};

gui::Campo campoDuracion(const wchar_t* nombre, int minutos, const wchar_t* ninguna) {
    gui::Campo c(nombre, L"", gui::Campo::Lista);
    if (ninguna) c.opciones.push_back(ninguna);
    bool puesta = minutos <= 0;
    for (int d : DURACIONES) {
        if (!puesta && minutos < d) {  // una duracion que no es de las de la lista
            c.opciones.push_back(gui::aW(plan::duracion(minutos)));
            puesta = true;
        }
        c.opciones.push_back(gui::aW(plan::duracion(d)));
        if (minutos == d) puesta = true;
    }
    if (!puesta) c.opciones.push_back(gui::aW(plan::duracion(minutos)));
    c.valor = minutos > 0 ? gui::aW(plan::duracion(minutos)) : c.opciones[0];
    return c;
}

int duracionElegida(const gui::Campo& c, int antes) {
    for (int d : DURACIONES)
        if (gui::aW(plan::duracion(d)) == c.valor) return d;
    return antes > 0 && gui::aW(plan::duracion(antes)) == c.valor ? antes : 0;
}

gui::Campo campoHora(const wchar_t* nombre, int minutos) {
    gui::Campo c(nombre, gui::aW(plan::hora(minutos)), gui::Campo::Lista);
    for (int m = 6 * 60; m < 24 * 60; m += 15) {
        if (minutos > m - 15 && minutos < m) c.opciones.push_back(gui::aW(plan::hora(minutos)));
        c.opciones.push_back(gui::aW(plan::hora(m)));
    }
    return c;
}

int horaElegida(const gui::Campo& c, int antes) {
    int h = 0, m = 0;
    return swscanf(c.valor.c_str(), L"%d:%d", &h, &m) == 2 ? h * 60 + m : antes;
}

bool valida(int i) { return i >= 0 && i < (int)g_curso.asignaturas.size(); }
bool valida(int i, int j) { return valida(i) && j >= 0 && j < (int)g_curso.asignaturas[(std::size_t)i].examenes.size(); }

// Con `que`, un aviso dice lo que se ha hecho y ofrece deshacerlo.
void hecho(const std::wstring& que = L"") {
    guardar();
    const bool cambio = g_historial.apuntar(g_curso, que.empty() ? L"Último cambio" : que);
    if (cambio && !que.empty()) panel::avisar(que, true);
    panel::refrescar();
}

void moverHistorial(bool atras) {
    std::wstring que;
    if (!(atras ? g_historial.deshacer(g_curso, que) : g_historial.rehacer(g_curso, que))) {
        panel::avisar(atras ? L"No hay nada que deshacer." : L"No hay nada que rehacer.");
        return;
    }
    if (!g_curso.perfil.foto.empty() && !rutas::existe(rutas::unir(rutas::directorioDelEjecutable(), g_curso.perfil.foto))) g_curso.perfil.foto.clear();
    guardar();
    panel::refrescar();
    panel::avisar((atras ? L"Deshecho: " : L"Rehecho: ") + que);
}

// --------------------------------------------------------- formularios
bool pedirDatosAsignatura(const std::wstring& titulo, Asignatura& a, std::size_t indiceColor) {
    const bool nueva = a.codigo.empty() && a.nombre.empty();
    std::vector<gui::Campo> campos;
    campos.push_back(gui::Campo(L"Código", gui::aW(a.codigo)));
    gui::pistaDelUltimo(campos, L"Ej.: SOA", L"Abreviatura corta para reconocerla");
    campos.push_back(gui::Campo(L"Nombre", gui::aW(a.nombre)));
    gui::pistaDelUltimo(campos, L"Ej.: Sistemas Operativos Avanzados");
    campos.push_back(gui::Campo(L"Profesor", gui::aW(a.profesor)));
    gui::pistaDelUltimo(campos, L"Opcional");
    campos.push_back(gui::Campo(L"Créditos ECTS", std::to_wstring(a.creditos), gui::Campo::Numero, 1, 60));
    gui::pistaDelUltimo(campos, L"Ej.: 6", L"Pesan en la media del expediente");
    campos.push_back(gui::Campo(L"Curso y grupo", gui::aW(a.cuatrimestre)));
    gui::pistaDelUltimo(campos, L"Ej.: 3.º curso, grupo A");
    campos.push_back(gui::Campo(L"Cuatrimestre", a.cuatri == 2 ? L"Segundo" : L"Primero", gui::Campo::Lista));
    campos.back().opciones = {L"Primero", L"Segundo"};
    campos.push_back(gui::Campo(L"Días de clase", gui::aW(a.diasClase)));
    gui::pistaDelUltimo(campos, L"Ej.: L X  (lunes y miércoles)", L"L M X J V, separados por espacios");
    campos.push_back(gui::Campo(L"Horario", gui::aW(a.horario)));
    gui::pistaDelUltimo(campos, L"Ej.: 15:00-17:00  o  L 15-17, X 9-11", L"Opcional: así ocupa su hueco en la semana");
    campos.push_back(gui::Campo(L"Color", gui::aW(a.color.empty() ? colorDePaleta(indiceColor) : a.color), gui::Campo::Color));
    gui::pistaDelUltimo(campos, L"", L"Para reconocerla en listas y gráficas");

    for (;;) {
        if (!gui::formulario(g_principal, titulo, campos,
                             nueva ? L"Solo hacen falta el código o el nombre; lo demás puedes rellenarlo luego."
                                   : L"Cambia lo que necesites: sus pruebas y notas no se tocan.",
                             gui::ICONO_LIBRO))
            return false;
        const std::string codigo = gui::aUtf8(campos[0].valor), nombre = gui::aUtf8(campos[1].valor);
        if (codigo.empty() && nombre.empty()) {
            gui::avisarError(g_principal, L"Necesitas al menos un código o un nombre.");
            continue;
        }
        const std::string dias = normalizarDiasClase(gui::aUtf8(campos[6].valor)), horario = gui::aUtf8(campos[7].valor);
        std::vector<plan::Tramo> tramos;
        if (!horario.empty() && !plan::leerHorario(horario, dias, tramos)) {
            gui::avisarError(g_principal, L"No entiendo el horario. Escríbelo como «15:00-17:00» si es igual todos los días, o como «L 15-17, X 9-11» si cambia.");
            continue;
        }
        a.codigo = codigo.empty() ? nombre : codigo;
        a.nombre = nombre.empty() ? codigo : nombre;
        a.profesor = gui::aUtf8(campos[2].valor);
        a.creditos = (int)numero(campos[3].valor);
        a.cuatrimestre = gui::aUtf8(campos[4].valor);
        a.cuatri = campos[5].valor == L"Segundo" ? 2 : 1;
        a.diasClase = dias;
        a.horario = horario;
        a.color = gui::aUtf8(campos[8].valor);
        return true;
    }
}

// Dos asignaturas con el mismo codigo compartirian carpeta, tareas y estadisticas.
void codigoUnico(Asignatura& a, int salvo) {
    const std::string base = a.codigo;
    for (int n = 2;; ++n) {
        bool repetido = false;
        for (std::size_t i = 0; i < g_curso.asignaturas.size(); ++i)
            if ((int)i != salvo && g_curso.asignaturas[i].codigo == a.codigo) repetido = true;
        if (!repetido) return;
        a.codigo = base + std::to_string(n);
    }
}

// `asignatura` -1 = se elige en el propio formulario.
bool pedirDatosExamen(const std::wstring& titulo, Examen& e, int& asignatura, bool esNuevo) {
    std::vector<gui::Campo> campos;
    const bool elegir = asignatura < 0;
    if (elegir) campos.push_back(campoAsignatura("", NULL));
    campos.push_back(gui::Campo(L"Nombre de la prueba", gui::aW(e.nombre)));
    gui::pistaDelUltimo(campos, L"Ej.: Parcial 1, Práctica 2, Final");
    campos.push_back(gui::Campo(L"Fecha", fechaCampo(e.fecha.valida() ? e.fecha : Fecha::hoy()), gui::Campo::Fecha));
    campos.push_back(gui::Campo(L"Peso en la nota (%)", panel::num(e.ponderacion), gui::Campo::Numero, 0, 100));
    gui::pistaDelUltimo(campos, L"Ej.: 25", L"Entre todas las pruebas deberían sumar 100");
    campos.push_back(gui::Campo(L"Qué entra / notas", gui::aW(e.apuntes)));
    gui::pistaDelUltimo(campos, L"Ej.: temas 1 a 4, con apuntes");
    campos.push_back(gui::Campo(L"Nota (0-10)", e.calificado ? panel::num(e.nota) : L"", gui::Campo::Numero, 0, 10));
    campos.back().opcional = true;
    gui::pistaDelUltimo(campos, L"Vacía si aún no la sabes", L"Bórrala para dejar la prueba sin nota");

    std::wstring sub = L"Un examen, práctica o entrega. Cuenta para la nota y para el plan de la semana.";
    if (esNuevo && !elegir) {
        const double restante = 100.0 - g_curso.asignaturas[(std::size_t)asignatura].ponderacionTotal();
        if (restante > 0.0 && restante < 100.0) sub += L" Queda un " + panel::num(restante, 0) + L" % de la nota por repartir.";
    }
    if (!gui::formulario(g_principal, titulo, campos, sub, gui::ICONO_NOTAS)) return false;
    std::size_t k = 0;
    if (elegir) asignatura = asignaturaElegida(campos[k++], false);
    e.nombre = gui::aUtf8(campos[k++].valor);
    if (e.nombre.empty()) e.nombre = "Prueba sin nombre";
    const Fecha f = deCampo(campos[k++].valor);
    if (f.anio > 0) e.fecha = f;
    e.fecha.hora = -1;
    e.ponderacion = numero(campos[k++].valor);
    e.apuntes = gui::aUtf8(campos[k++].valor);
    e.calificado = !campos[k].valor.empty();
    e.nota = e.calificado ? numero(campos[k].valor) : 0.0;
    return valida(asignatura);
}

// ------------------------------------------------------- acciones de ajustes

void abrirCarpetaPrograma(HWND ventana) {
    gui::abrirEnSistema(ventana, gui::aW(rutas::directorioDelEjecutable()));
}

void abrirCarpetaAsignaturas(HWND ventana) {
    std::string ruta = rutas::unir(rutas::directorioDelEjecutable(), "Asignaturas");
    rutas::crearDirectorios(ruta);
    gui::abrirEnSistema(ventana, gui::aW(ruta));
}

void abrirCarpetaDatos(HWND ventana) {
    std::string ruta = rutas::padre(g_almacen->ruta());
    if (ruta.empty()) ruta = rutas::directorioDelEjecutable();
    gui::abrirEnSistema(ventana, gui::aW(rutas::absoluta(ruta)));
}

void hacerCopiaDeSeguridad(HWND ventana) {
    guardar();
    std::string carpeta = rutas::unir(rutas::padre(g_almacen->ruta()), "copias");
    if (!rutas::crearDirectorios(carpeta)) {
        gui::avisarError(ventana, L"No se pudo crear la carpeta de copias.");
        return;
    }
    Fecha hoy = Fecha::hoy();
    char nombre[64];
    std::snprintf(nombre, sizeof(nombre), "asignaturas-%04d-%02d-%02d.json", hoy.anio, hoy.mes,
                  hoy.dia);
    std::string destino = rutas::unir(carpeta, nombre);

    std::ifstream origen(g_almacen->ruta().c_str(), std::ios::binary);
    std::ofstream copia(destino.c_str(), std::ios::binary | std::ios::trunc);
    if (!origen || !copia) {
        gui::avisarError(ventana, L"No se pudo copiar el fichero de datos.");
        return;
    }
    copia << origen.rdbuf();
    copia.close();
    gui::avisar(ventana, L"Copia guardada en:\n" + gui::aW(rutas::absoluta(destino)));
}


void mostrarAtajos(HWND ventana) {
    gui::avisar(ventana,
                L"Atajos de teclado\r\n\r\n"
                L"Ctrl + 1 a 7   Hoy, Semana, Tareas, Calendario…\r\n"
                L"Ctrl + F     Buscar o ir a cualquier sitio\r\n"
                L"Ctrl + K     Escribir una tarea\r\n"
                L"Ctrl + Z     Deshacer (Ctrl + Y, rehacer)\r\n"
                L"Ctrl + N     Nueva asignatura\r\n"
                L"Ctrl + P     Nueva prueba\r\n"
                L"F2               Editar la asignatura abierta\r\n"
                L"Ctrl + D     Duplicar la asignatura abierta\r\n"
                L"Ctrl + E     Informe del curso\r\n"
                L"Ctrl + T     Tema claro / oscuro\r\n"
                L"Ctrl y + o −   Letra más grande o más pequeña (Ctrl + 0, normal)\r\n"
                L"Ctrl + S     Guardar ahora\r\n"
                L"Tab e Intro  Moverse y pulsar sin ratón\r\n"
                L"Espacio      Pausar o seguir el reloj de estudio\r\n"
                L"F1               Guía rápida\r\n"
                L"F5               Recargar la vista\r\n\r\n"
                L"En el Profesor  (F1 los enseña todos)\r\n\r\n"
                L"Ctrl + K     Paleta de comandos: ir a cualquier sitio\r\n"
                L"F9               Modo enfoque (sin distracciones)\r\n"
                L"F11             Pantalla completa\r\n"
                L"Ctrl + M     Música sí / no\r\n"
                L"Ctrl + F     Buscar en los apuntes");
}

// ------------------------------------------------------------- guia rapida
// Ventana dibujada que explica el programa en cuatro pasos. Se abre con F1 o desde «Primeros pasos»,
// que es lo que ve quien empieza.

const wchar_t* kClaseGuia = L"UniversalisGuia";
bool g_guiaEncima = false;

struct PasoGuia {
    const wchar_t* dibujo;
    gui::Icono reserva;
    COLORREF color;
    const wchar_t* titulo;
    const wchar_t* texto;
};

const PasoGuia* pasosGuia(int& n) {
    static const PasoGuia pasos[] = {
        {L"asignaturas", gui::ICONO_LIBRO, RGB(96, 165, 250), L"Tus asignaturas y sus pruebas",
         L"En «Asignaturas», crea cada una y añade exámenes, prácticas y entregas con su fecha y cuánto pesan. "
         L"Universalis calcula lo que llevas y la nota que necesitas."},
        {L"calendario", gui::ICONO_CALENDARIO, RGB(251, 146, 60), L"Tu semana de estudio",
         L"Di en tu perfil cuánto tiempo tienes cada día y pulsa «Repartir la semana». Los bloques se arrastran, "
         L"y en «Hoy» ves qué toca con un botón para empezar."},
        {L"notas", gui::ICONO_NOTAS, RGB(45, 212, 191), L"Tareas en una línea",
         L"Escribe «memoria de CU el viernes 2h» y la tarea queda con su asignatura, su fecha y su duración. "
         L"Con Ctrl+K escribes una desde cualquier pantalla."},
        {L"estudiar", gui::ICONO_BIRRETE, RGB(167, 139, 250), L"Estudiar con el Profesor",
         L"Prepara tests, tarjetas y resúmenes con los apuntes de la carpeta Temario de cada asignatura. Lo que "
         L"estudies ahí también cuenta en tus estadísticas."},
    };
    n = (int)(sizeof(pasos) / sizeof(pasos[0]));
    return pasos;
}

RECT botonGuia(HWND h) {
    RECT c;
    GetClientRect(h, &c);
    const auto s = gui::escalar;
    RECT r = {c.right - s(28) - s(150), c.bottom - s(24) - s(42), c.right - s(28), c.bottom - s(24)};
    return r;
}

void pintarGuia(HWND h, HDC destino) {
    RECT c;
    GetClientRect(h, &c);
    HDC dc = CreateCompatibleDC(destino);
    HBITMAP lienzo = CreateCompatibleBitmap(destino, c.right, c.bottom);
    HGDIOBJ viejo = SelectObject(dc, lienzo);
    const gui::Tema& t = gui::tema();
    const auto s = gui::escalar;
    FillRect(dc, &c, gui::brochaFondo());
    SetBkMode(dc, TRANSPARENT);
    accesible::empezar(h);
    auto decir = [&](const wchar_t* q, RECT donde, UINT formato) {
        accesible::texto(donde, q);
        DrawTextW(dc, q, -1, &donde, formato);
    };

    // Cabecera
    RECT cab = {0, 0, c.right, s(112)};
    HBRUSH b = CreateSolidBrush(gui::mezclar(t.fondo, t.acento, t.oscuro ? 0.10 : 0.06));
    FillRect(dc, &cab, b);
    DeleteObject(b);
    RECT icono = {s(28), s(24), s(28) + s(64), s(24) + s(64)};
    gui::panelRedondeado(dc, icono, gui::mezclar(t.panel, t.acento, 0.18), gui::mezclar(t.panel, t.acento, 0.35), s(18));
    InflateRect(&icono, -s(10), -s(10));
    gui::decoracion(dc, L"bienvenida", icono, t.acento, 255, gui::ICONO_BIRRETE);
    HGDIOBJ fv = SelectObject(dc, gui::fuenteTitulo());
    SetTextColor(dc, t.texto);
    RECT r = {s(112), s(28), c.right - s(28), s(60)};
    decir(L"Cómo funciona Universalis", r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, gui::fuenteInterfaz());
    SetTextColor(dc, t.textoSuave);
    r.top = s(60);
    r.bottom = s(86);
    decir(L"Lo principal, en cuatro pasos.", r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    // Pasos
    int n = 0;
    const PasoGuia* pasos = pasosGuia(n);
    int y = s(134);
    const int lado = s(48);
    for (int i = 0; i < n; ++i) {
        RECT cuadro = {s(28), y, s(28) + lado, y + lado};
        COLORREF fondo = gui::mezclar(t.fondo, pasos[i].color, t.oscuro ? 0.20 : 0.14);
        gui::panelRedondeado(dc, cuadro, fondo, fondo, s(14));
        InflateRect(&cuadro, -s(11), -s(11));
        gui::decoracion(dc, pasos[i].dibujo, cuadro, pasos[i].color, 255, pasos[i].reserva);
        RECT rt = {s(28) + lado + s(18), y - s(2), c.right - s(28), y + s(22)};
        SelectObject(dc, gui::fuenteNegrita());
        SetTextColor(dc, t.texto);
        decir(pasos[i].titulo, rt, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        rt.top = rt.bottom + s(2);
        rt.bottom = rt.top + s(48);
        SelectObject(dc, gui::fuenteInterfaz());
        SetTextColor(dc, t.textoSuave);
        decir(pasos[i].texto, rt, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);
        y += s(84);
    }

    // Pie: atajos y boton
    HPEN lapiz = CreatePen(PS_SOLID, 1, t.borde);
    HGDIOBJ lv = SelectObject(dc, lapiz);
    MoveToEx(dc, s(28), c.bottom - s(90), NULL);
    LineTo(dc, c.right - s(28), c.bottom - s(90));
    SelectObject(dc, lv);
    DeleteObject(lapiz);
    RECT boton = botonGuia(h);
    RECT atajos = {s(28), boton.top, boton.left - s(16), boton.bottom};
    SetTextColor(dc, t.textoSuave);
    decir(L"Ctrl+F busca cualquier cosa. Ctrl+Z deshace lo último. F1 abre esta guía.", atajos, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    COLORREF fb = g_guiaEncima ? gui::mezclar(t.acento, RGB(255, 255, 255), 0.12) : t.acento;
    gui::panelRedondeado(dc, boton, fb, fb, s(12));
    SelectObject(dc, gui::fuenteNegrita());
    SetTextColor(dc, gui::tintaSobre(fb));
    decir(L"Entendido", boton, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    accesible::zona(boton, 1, 0, true);

    HPEN marco = CreatePen(PS_SOLID, 1, gui::mezclar(t.borde, t.acento, 0.3));
    lv = SelectObject(dc, marco);
    HGDIOBJ bv = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, 0, 0, c.right, c.bottom);
    SelectObject(dc, bv);
    SelectObject(dc, lv);
    DeleteObject(marco);

    SelectObject(dc, fv);
    BitBlt(destino, 0, 0, c.right, c.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, viejo);
    DeleteObject(lienzo);
    DeleteDC(dc);
    accesible::acabar(h);
}

LRESULT CALLBACK procGuia(HWND h, UINT mensaje, WPARAM wp, LPARAM lp) {
    LRESULT respuesta = 0;
    if (accesible::mensaje(h, mensaje, wp, lp, respuesta)) return respuesta;
    switch (mensaje) {
        case accesible::WM_PULSAR:
            DestroyWindow(h);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            pintarGuia(h, dc);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_NCHITTEST: {  // se arrastra desde la cabecera
            POINT pt = {(short)LOWORD(lp), (short)HIWORD(lp)};
            ScreenToClient(h, &pt);
            return pt.y < gui::escalar(112) ? HTCAPTION : HTCLIENT;
        }
        case WM_MOUSEMOVE: {
            POINT pt = {(short)LOWORD(lp), (short)HIWORD(lp)};
            RECT b = botonGuia(h);
            bool encima = PtInRect(&b, pt) != 0;
            if (encima != g_guiaEncima) {
                g_guiaEncima = encima;
                InvalidateRect(h, &b, FALSE);
                TRACKMOUSEEVENT te = {sizeof(te), TME_LEAVE, h, 0};
                TrackMouseEvent(&te);
            }
            SetCursor(LoadCursorW(NULL, encima ? IDC_HAND : IDC_ARROW));
            return 0;
        }
        case WM_MOUSELEAVE:
            g_guiaEncima = false;
            InvalidateRect(h, NULL, FALSE);
            return 0;
        case WM_LBUTTONUP: {
            POINT pt = {(short)LOWORD(lp), (short)HIWORD(lp)};
            RECT b = botonGuia(h);
            if (PtInRect(&b, pt)) DestroyWindow(h);
            return 0;
        }
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE || wp == VK_RETURN || wp == VK_SPACE) DestroyWindow(h);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(h, mensaje, wp, lp);
}

void abrirGuia(HWND padre) {
    static bool registrada = false;
    if (!registrada) {
        WNDCLASSEXW clase;
        ZeroMemory(&clase, sizeof(clase));
        clase.cbSize = sizeof(clase);
        clase.style = CS_DROPSHADOW;
        clase.lpfnWndProc = procGuia;
        clase.hInstance = GetModuleHandleW(NULL);
        clase.hCursor = LoadCursorW(NULL, IDC_ARROW);
        clase.lpszClassName = kClaseGuia;
        registrada = RegisterClassExW(&clase) != 0;
    }
    const int ancho = gui::escalar(760), alto = gui::escalar(668);
    RECT rp;
    GetWindowRect(padre, &rp);
    int x = rp.left + ((rp.right - rp.left) - ancho) / 2;
    int y = rp.top + ((rp.bottom - rp.top) - alto) / 2;
    if (y < rp.top) y = rp.top;
    g_guiaEncima = false;
    HWND h = CreateWindowExW(0, kClaseGuia, L"Guía rápida", WS_POPUP, x, y, ancho, alto, padre,
                             NULL, GetModuleHandleW(NULL), NULL);
    if (!h) return;
    EnableWindow(padre, FALSE);
    ShowWindow(h, SW_SHOW);
    SetFocus(h);
    UpdateWindow(h);
    accesible::foco(h, 1, 0);
    MSG msg;
    while (IsWindow(h) && GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    EnableWindow(padre, TRUE);
    SetForegroundWindow(padre);
}


// -------------------------------------------------------------- foto
bool codificadorPng(CLSID& id) {
    UINT n = 0, tam = 0;
    if (Gdiplus::GetImageEncodersSize(&n, &tam) != Gdiplus::Ok || !tam) return false;
    std::vector<BYTE> b(tam);
    Gdiplus::ImageCodecInfo* c = (Gdiplus::ImageCodecInfo*)b.data();
    if (Gdiplus::GetImageEncoders(n, tam, c) != Gdiplus::Ok) return false;
    for (UINT i = 0; i < n; ++i)
        if (std::wcscmp(c[i].MimeType, L"image/png") == 0) {
            id = c[i].Clsid;
            return true;
        }
    return false;
}

// Recorta el centro, lo deja en 512 x 512 y lo guarda como PNG (sin los datos de la camara).
bool guardarFoto(const std::wstring& origen, const std::wstring& destino) {
    Gdiplus::Bitmap im(origen.c_str());
    if (im.GetLastStatus() != Gdiplus::Ok || !im.GetWidth() || !im.GetHeight()) return false;
    const UINT tam = im.GetPropertyItemSize(PropertyTagOrientation);  // las del movil vienen giradas
    if (tam) {
        std::vector<BYTE> b(tam);
        Gdiplus::PropertyItem* q = (Gdiplus::PropertyItem*)b.data();
        if (im.GetPropertyItem(PropertyTagOrientation, tam, q) == Gdiplus::Ok && q->length >= 2) {
            const unsigned o = *(unsigned short*)q->value;
            if (o == 3) im.RotateFlip(Gdiplus::Rotate180FlipNone);
            else if (o == 6) im.RotateFlip(Gdiplus::Rotate90FlipNone);
            else if (o == 8) im.RotateFlip(Gdiplus::Rotate270FlipNone);
        }
    }
    const int w = (int)im.GetWidth(), h = (int)im.GetHeight(), lado = std::min(w, h);
    Gdiplus::Bitmap foto(512, 512, PixelFormat32bppARGB);
    {
        Gdiplus::Graphics g(&foto);
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        g.DrawImage(&im, Gdiplus::Rect(0, 0, 512, 512), (w - lado) / 2, (h - lado) / 3, lado, lado, Gdiplus::UnitPixel);
    }
    CLSID png;
    return codificadorPng(png) && foto.Save(destino.c_str(), &png, NULL) == Gdiplus::Ok;
}

// ------------------------------------------------ actividad del Profesor
// El Profesor guarda lo estudiado en su base de datos; actividad.py lo resume por dias en resumen.json
// (solo la lee). Se lanza oculto al abrir y, al acabar, la ventana vuelve a leerlo.
void leerActividadDelProfesor() {
    const std::string raiz = rutas::directorioDelEjecutable(), datos = rutas::unir(raiz, "datos/profesor");
    const std::string guion = rutas::unir(raiz, "profesor/actividad.py");
    if (!rutas::existe(datos) || !rutas::existe(guion)) return;
    const std::wstring python = profesor::Motor::buscarPython();
    if (python.empty()) return;
    std::wstring orden = L"\"" + python + L"\" \"" + gui::aW(guion) + L"\" \"" + gui::aW(datos) + L"\"";
    std::vector<wchar_t> linea(orden.begin(), orden.end());
    linea.push_back(L'\0');
    STARTUPINFOW si;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(pi));
    if (!CreateProcessW(NULL, linea.data(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, gui::aW(raiz).c_str(), &si, &pi)) return;
    CloseHandle(pi.hThread);
    const HANDLE proceso = pi.hProcess;
    const HWND ventana = g_principal;
    std::thread([proceso, ventana]() {
        WaitForSingleObject(proceso, 30000);
        CloseHandle(proceso);
        PostMessageW(ventana, WM_COMMAND, 97, 0);
    }).detach();
}

// ------------------------------------------------- posicion de la ventana
std::string ficheroVentana() { return rutas::unir(rutas::directorioDelEjecutable(), "datos/ventana.txt"); }

void recordarVentana(HWND w) {
    WINDOWPLACEMENT p;
    p.length = sizeof(p);
    if (!GetWindowPlacement(w, &p)) return;
    std::ofstream f(ficheroVentana().c_str());
    const RECT& r = p.rcNormalPosition;
    f << r.left << " " << r.top << " " << r.right << " " << r.bottom << " " << (p.showCmd == SW_SHOWMAXIMIZED || (p.flags & WPF_RESTORETOMAXIMIZED) ? 1 : 0) << "\n";
}

bool ventanaRecordada(RECT& r, bool& maximizada) {
    std::ifstream f(ficheroVentana().c_str());
    int m = 0;
    if (!(f >> r.left >> r.top >> r.right >> r.bottom >> m)) return false;
    maximizada = m != 0;
    return r.right - r.left >= 600 && r.bottom - r.top >= 400 && MonitorFromRect(&r, MONITOR_DEFAULTTONULL) != NULL;
}

LRESULT CALLBACK procConMemoria(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_DESTROY) recordarVentana(w);
    return panel::procPrincipal(w, msg, wp, lp);
}

HACCEL crearAtajos() {
    std::vector<ACCEL> a;
    auto poner = [&](BYTE extra, WORD tecla, int orden) {
        ACCEL q;
        q.fVirt = (BYTE)(FVIRTKEY | extra);
        q.key = tecla;
        q.cmd = (WORD)orden;
        a.push_back(q);
    };
    for (int i = 0; i < 7; ++i) poner(FCONTROL, (WORD)('1' + i), 100 + i);
    poner(FCONTROL, 'K', 99);
    poner(FCONTROL, 'F', panel::P_BUSCAR);
    poner(FCONTROL, 'Z', panel::P_DESHACER);
    poner(FCONTROL, 'Y', panel::P_REHACER);
    poner(FCONTROL, VK_ADD, panel::P_TEXTO_MAS);
    poner(FCONTROL, VK_OEM_PLUS, panel::P_TEXTO_MAS);
    poner(FCONTROL, VK_SUBTRACT, panel::P_TEXTO_MENOS);
    poner(FCONTROL, VK_OEM_MINUS, panel::P_TEXTO_MENOS);
    poner(FCONTROL, '0', panel::P_TEXTO_NORMAL);
    poner(FCONTROL, VK_NUMPAD0, panel::P_TEXTO_NORMAL);
    poner(FCONTROL, 'S', 98);
    poner(0, VK_F5, 97);
    poner(0, VK_F2, 96);
    poner(FCONTROL, 'D', 95);
    poner(FCONTROL, 'N', panel::P_ASIG_NUEVA);
    poner(FCONTROL, 'P', panel::P_PRUEBA_NUEVA);
    poner(FCONTROL, 'E', panel::P_INFORME);
    poner(FCONTROL, 'T', panel::P_MODO);
    poner(FCONTROL, VK_OEM_COMMA, panel::P_AJUSTES);
    poner(0, VK_F1, panel::P_GUIA);
    return CreateAcceleratorTableW(a.data(), (int)a.size());
}

}  // namespace

// ============================================================ lo que pide la ventana

namespace app {

Curso& curso() { return g_curso; }
void guardar(const std::wstring& que) { hecho(que); }
void deshacer() { moverHistorial(true); }
void rehacer() { moverHistorial(false); }

void tamanoTexto(int paso) {
    const int nuevo = paso ? std::max(90, std::min(130, g_curso.ajustes.tamTexto + paso * 10)) : 100;
    if (nuevo != g_curso.ajustes.tamTexto) {
        g_curso.ajustes.tamTexto = nuevo;
        aplicarTema();
        hecho();
    }
    panel::avisar(L"Letra al " + std::to_wstring(nuevo) + L" %" + (nuevo == 130 ? L", la más grande" : nuevo == 90 ? L", la más pequeña" : L""));
}

bool confirmar(const std::wstring& texto) { return !g_curso.ajustes.confirmarBorrado || gui::preguntar(g_principal, texto); }

// ------------------------------------------------------------- asignaturas
void nuevaAsignatura() {
    Asignatura a;
    a.cuatrimestre = g_curso.asignaturas.empty() ? std::string("1.er curso") : g_curso.asignaturas[0].cuatrimestre;
    a.cuatri = plan::cuatriActual(g_curso, Fecha::hoy());
    if (!pedirDatosAsignatura(L"Nueva asignatura", a, g_curso.asignaturas.size())) return;
    codigoUnico(a, -1);
    g_curso.asignaturas.push_back(a);
    prepararCarpetasDelCurso(g_curso);
    hecho();
    panel::irA(panel::S_ASIGNATURAS, (int)g_curso.asignaturas.size() - 1);
}

void editarAsignatura(int i) {
    if (!valida(i)) return;
    Asignatura copia = g_curso.asignaturas[(std::size_t)i];
    const std::string antes = copia.codigo;
    if (!pedirDatosAsignatura(L"Editar asignatura", copia, (std::size_t)i)) return;
    codigoUnico(copia, i);
    g_curso.asignaturas[(std::size_t)i] = copia;
    if (copia.codigo != antes) g_curso.cambiarCodigo(antes, copia.codigo);
    prepararCarpetasDelCurso(g_curso);
    hecho();
}

void duplicarAsignatura(int i) {
    if (!valida(i)) return;
    Asignatura copia = ::duplicarAsignatura(g_curso.asignaturas[(std::size_t)i]);
    if (!pedirDatosAsignatura(L"Duplicar asignatura", copia, g_curso.asignaturas.size())) return;
    codigoUnico(copia, -1);
    g_curso.asignaturas.push_back(copia);
    prepararCarpetasDelCurso(g_curso);
    hecho();
    panel::irA(panel::S_ASIGNATURAS, (int)g_curso.asignaturas.size() - 1);
}

void borrarAsignatura(int i) {
    if (!valida(i)) return;
    if (!confirmar(L"¿Borrar la asignatura «" + gui::aW(g_curso.asignaturas[(std::size_t)i].nombre) + L"» y todas sus pruebas?\n\n(su carpeta de apuntes no se toca)")) return;
    g_curso.asignaturas.erase(g_curso.asignaturas.begin() + (std::ptrdiff_t)i);
    panel::irA(panel::S_ASIGNATURAS);
    hecho(L"Asignatura borrada");
}

void abrirCarpeta(int i, int cual) {
    if (!valida(i)) return;
    const Asignatura& a = g_curso.asignaturas[(std::size_t)i];
    std::string ruta;
    if (cual == 0) {
        prepararCarpetaDeAsignatura(a, true);
        prepararCarpetaDeAsignatura(a, false);
        ruta = carpetaRaizDeAsignatura(a);
    } else {
        ruta = prepararCarpetaDeAsignatura(a, cual == 1);
    }
    if (ruta.empty() || !rutas::existe(ruta)) {
        gui::avisarError(g_principal, L"No se pudo crear la carpeta del material.");
        return;
    }
    gui::abrirEnSistema(g_principal, gui::aW(ruta));
}

// ----------------------------------------------------------------- pruebas
void nuevaPrueba(int i, const Fecha& dia) {
    if (g_curso.asignaturas.empty()) {
        gui::avisar(g_principal, L"Añade antes una asignatura: las pruebas van dentro de ella.");
        return;
    }
    Examen e;
    e.fecha = dia;
    e.ponderacion = 25.0;
    if (valida(i)) {  // sugerir lo que falta para llegar al 100 %
        const double restante = 100.0 - g_curso.asignaturas[(std::size_t)i].ponderacionTotal();
        if (restante > 0.0 && restante < 100.0) e.ponderacion = restante;
    }
    const std::wstring titulo = valida(i) ? L"Nueva prueba en " + gui::aW(g_curso.asignaturas[(std::size_t)i].codigo) : L"Nueva prueba";
    if (!pedirDatosExamen(titulo, e, i, true)) return;
    Asignatura& a = g_curso.asignaturas[(std::size_t)i];
    a.examenes.push_back(e);
    a.ordenarExamenes();
    hecho();
}

void editarPrueba(int i, int j) {
    if (!valida(i, j)) return;
    Asignatura& a = g_curso.asignaturas[(std::size_t)i];
    Examen copia = a.examenes[(std::size_t)j];
    if (!pedirDatosExamen(L"Editar prueba de " + gui::aW(a.codigo), copia, i, false)) return;
    a.examenes[(std::size_t)j] = copia;
    a.ordenarExamenes();
    hecho();
}

void duplicarPrueba(int i, int j) {
    if (!valida(i, j)) return;
    Asignatura& a = g_curso.asignaturas[(std::size_t)i];
    Examen copia = a.examenes[(std::size_t)j];
    copia.nombre += " (copia)";
    copia.calificado = false;
    copia.nota = 0.0;
    if (!pedirDatosExamen(L"Duplicar prueba", copia, i, false)) return;
    a.examenes.push_back(copia);
    a.ordenarExamenes();
    hecho();
}

void borrarPrueba(int i, int j) {
    if (!valida(i, j)) return;
    Asignatura& a = g_curso.asignaturas[(std::size_t)i];
    if (!confirmar(L"¿Borrar la prueba «" + gui::aW(a.examenes[(std::size_t)j].nombre) + L"»?")) return;
    a.examenes.erase(a.examenes.begin() + (std::ptrdiff_t)j);
    hecho(L"Prueba borrada");
}

void ponerNota(int i, int j) {
    if (!valida(i, j)) return;
    const Asignatura& a = g_curso.asignaturas[(std::size_t)i];
    Examen& e = g_curso.asignaturas[(std::size_t)i].examenes[(std::size_t)j];
    std::vector<gui::Campo> campos;
    campos.push_back(gui::Campo(L"Nota obtenida (0-10)", e.calificado ? panel::num(e.nota) : L"", gui::Campo::Numero, 0, 10));
    campos.back().opcional = true;
    gui::pistaDelUltimo(campos, L"Ej.: 7,5", L"Déjala vacía para quitar la nota");
    if (!gui::formulario(g_principal, L"Nota de " + gui::aW(e.nombre), campos,
                         L"Esta prueba vale un " + panel::num(e.ponderacion, 0) + L" % de " + gui::aW(a.codigo) + L". Al guardar se recalcula lo que llevas.", gui::ICONO_ESTRELLA))
        return;
    e.calificado = !campos[0].valor.empty();
    e.nota = e.calificado ? numero(campos[0].valor) : 0.0;
    hecho(e.calificado ? gui::aW(a.codigo) + L": llevas un " + panel::num(a.notaAcumulada()) + L" sobre 10" : L"Nota quitada");
}

void quitarNota(int i, int j) {
    if (!valida(i, j)) return;
    Examen& e = g_curso.asignaturas[(std::size_t)i].examenes[(std::size_t)j];
    e.calificado = false;
    e.nota = 0.0;
    hecho(L"Nota quitada");
}

// Todas las que faltan de una vez: lo normal es ponerse al dia con varias.
void ponerNotas(int asignatura) {
    std::vector<plan::Prueba> v;
    for (const plan::Prueba& q : plan::notasPorPoner(g_curso, plan::soloDia(Fecha::hoy())))
        if (asignatura < 0 || (int)q.asignatura == asignatura) v.push_back(q);
    if (v.empty()) return;
    std::vector<gui::Campo> campos;
    for (const plan::Prueba& q : v) {
        const Asignatura& a = g_curso.asignaturas[q.asignatura];
        const Examen& e = a.examenes[q.examen];
        campos.push_back(gui::Campo(gui::aW(e.nombre) + (asignatura < 0 ? L" de " + gui::aW(a.codigo) : L"") + L" (" + panel::diaCorto(e.fecha) + L")", L"", gui::Campo::Numero, 0, 10));
        campos.back().opcional = true;
        gui::pistaDelUltimo(campos, L"De 0 a 10. Vale el " + panel::num(e.ponderacion, 0) + L" %", L"");
    }
    if (!gui::formulario(g_principal, L"Notas que faltan", campos, L"Pon las que sepas y deja vacías las demás: seguirán en la lista.", gui::ICONO_ESTRELLA)) return;
    int n = 0;
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (campos[i].valor.empty()) continue;
        Examen& e = g_curso.asignaturas[v[i].asignatura].examenes[v[i].examen];
        e.calificado = true;
        e.nota = numero(campos[i].valor);
        ++n;
    }
    if (n) hecho(n == 1 ? L"1 nota puesta" : std::to_wstring(n) + L" notas puestas");
}

// -------------------------------------------------- tareas, bloques y tiempo
void editarTarea(int id) {
    Tarea t;
    const panel::Panel& p = panel::estado();
    if (id) {
        const Tarea* q = NULL;
        for (const Tarea& w : g_curso.tareas)
            if (w.id == id) q = &w;
        if (!q) return;
        t = *q;
    } else if (p.seccion == panel::S_CALENDARIO) {
        t.fecha = p.dia;
    }
    std::vector<gui::Campo> campos;
    campos.push_back(gui::Campo(L"Qué hay que hacer", gui::aW(t.texto)));
    gui::pistaDelUltimo(campos, L"Ej.: entregar la memoria");
    campos.push_back(campoAsignatura(t.asignatura, L"Ninguna"));
    campos.push_back(gui::Campo(L"Para cuándo", fechaCampo(t.fecha), gui::Campo::Fecha));
    campos.back().opcional = true;
    gui::pistaDelUltimo(campos, L"", L"Quita la marca si no tiene fecha");
    campos.push_back(campoDuracion(L"Cuánto te llevará", t.minutos, L"No lo sé"));
    campos.push_back(gui::Campo(L"Es importante", t.importante ? L"1" : L"0", gui::Campo::Casilla));
    if (!gui::formulario(g_principal, id ? L"Editar tarea" : L"Nueva tarea", campos, L"Con fecha y duración, entra en el plan de la semana.", gui::ICONO_AGENDA)) return;
    t.texto = gui::aUtf8(campos[0].valor);
    if (t.texto.empty()) return;
    t.asignatura = codigoElegido(campos[1]);
    t.fecha = deCampo(campos[2].valor);
    t.minutos = duracionElegida(campos[3], t.minutos);
    t.importante = campos[4].valor == L"1";
    if (id) {
        for (Tarea& w : g_curso.tareas)
            if (w.id == id) w = t;
    } else {
        t.id = g_curso.nuevoId();
        g_curso.tareas.push_back(t);
    }
    hecho();
}

static bool pedirBloque(const std::wstring& titulo, Bloque& b) {
    std::vector<gui::Campo> campos;
    campos.push_back(campoAsignatura(b.asignatura, L"Otra cosa"));
    campos.push_back(gui::Campo(L"Qué vas a hacer", gui::aW(b.que)));
    gui::pistaDelUltimo(campos, L"Ej.: temas 3 y 4, repaso, ejercicios");
    campos.push_back(gui::Campo(L"Día", fechaCampo(b.dia), gui::Campo::Fecha));
    campos.push_back(campoHora(L"Empieza a las", b.inicio));
    campos.push_back(campoDuracion(L"Dura", b.minutos, NULL));
    if (!gui::formulario(g_principal, titulo, campos, L"Lo que pones tú no lo mueve el reparto automático.", gui::ICONO_CALENDARIO)) return false;
    b.asignatura = codigoElegido(campos[0]);
    b.que = gui::aUtf8(campos[1].valor);
    if (b.que.empty()) b.que = "Estudio";
    const Fecha f = deCampo(campos[2].valor);
    if (f.anio > 0) b.dia = f;
    b.inicio = horaElegida(campos[3], b.inicio);
    b.minutos = duracionElegida(campos[4], b.minutos);
    b.minutos = std::max(15, std::min(b.minutos, 24 * 60 - b.inicio));
    b.fijo = true;
    return true;
}

static void avisarSiChoca(const Bloque& b) {
    if (plan::choca(g_curso, b.dia, b.inicio, b.minutos, b.id)) panel::avisar(L"Ojo: a esa hora ya tienes otra cosa.");
}

void nuevoBloque(const Fecha& dia, int inicio) {
    Bloque b;
    b.dia = dia;
    b.inicio = std::max(6 * 60, std::min(23 * 60, inicio));
    // Se propone lo que mas conviene estudiar ese dia
    const std::vector<plan::Prioridad> q = plan::prioridades(g_curso, dia);
    if (!q.empty()) {
        const Asignatura& a = g_curso.asignaturas[q[0].asignatura];
        b.asignatura = a.codigo;
        b.que = q[0].examen >= 0 ? a.examenes[(std::size_t)q[0].examen].nombre : "Repaso";
    }
    if (!pedirBloque(L"Nuevo rato de estudio", b)) return;
    b.id = g_curso.nuevoId();
    g_curso.bloques.push_back(b);
    hecho();
    avisarSiChoca(b);
}

void editarBloque(int id) {
    for (Bloque& q : g_curso.bloques) {
        if (q.id != id) continue;
        Bloque b = q;
        if (!pedirBloque(L"Editar rato de estudio", b)) return;
        q = b;
        hecho();
        avisarSiChoca(b);
        return;
    }
}

void apuntarSesion() {
    std::vector<gui::Campo> campos;
    campos.push_back(campoAsignatura("", L"Otra cosa"));
    if (campos[0].opciones.size() > 1) campos[0].valor = campos[0].opciones[1];
    campos.push_back(gui::Campo(L"Qué estudiaste", L""));
    gui::pistaDelUltimo(campos, L"Opcional");
    campos.push_back(gui::Campo(L"Día", fechaCampo(Fecha::hoy()), gui::Campo::Fecha));
    campos.push_back(campoDuracion(L"Cuánto tiempo", 60, NULL));
    if (!gui::formulario(g_principal, L"Apuntar tiempo de estudio", campos, L"Para lo que has hecho sin el reloj: biblioteca, academia, en papel…", gui::ICONO_AGENDA)) return;
    Sesion s;
    s.asignatura = codigoElegido(campos[0]);
    s.que = gui::aUtf8(campos[1].valor);
    s.cuando = deCampo(campos[2].valor);
    s.minutos = duracionElegida(campos[3], 60);
    if (Fecha::hoy().diasHasta(s.cuando) > 0) {
        gui::avisarError(g_principal, L"Ese día aún no ha llegado. Para planificarlo, ponlo en Semana.");
        return;
    }
    g_curso.sesiones.push_back(s);
    hecho(gui::aW(plan::duracion(s.minutos)) + L" apuntados");
}

// ------------------------------------------------------------------ perfil
void editarPerfil() {
    Perfil& pf = g_curso.perfil;
    std::vector<gui::Campo> campos;
    campos.push_back(gui::Campo(L"Nombre", gui::aW(pf.nombre)));
    gui::pistaDelUltimo(campos, L"Como quieres que te llame");
    campos.push_back(gui::Campo(L"Carrera", gui::aW(pf.carrera)));
    gui::pistaDelUltimo(campos, L"Ej.: Ingeniería Informática");
    campos.push_back(gui::Campo(L"Curso y grupo", gui::aW(pf.curso)));
    gui::pistaDelUltimo(campos, L"Ej.: 3.º, grupo A");
    campos.push_back(gui::Campo(L"Universidad", gui::aW(pf.centro)));
    gui::pistaDelUltimo(campos, L"Opcional");
    campos.push_back(gui::Campo(L"Tu meta este curso", gui::aW(pf.meta)));
    gui::pistaDelUltimo(campos, L"Ej.: aprobar todo en primera convocatoria");
    campos.push_back(gui::Campo(L"Color de tus iniciales", gui::aW(pf.color.empty() ? g_curso.ajustes.colorAcento : pf.color), gui::Campo::Color));
    if (!gui::formulario(g_principal, pf.creado() ? L"Editar perfil" : L"Crea tu perfil", campos, L"Se guarda solo en este equipo. No hay cuenta ni contraseña.", gui::ICONO_BIRRETE)) return;
    pf.nombre = gui::aUtf8(campos[0].valor);
    pf.carrera = gui::aUtf8(campos[1].valor);
    pf.curso = gui::aUtf8(campos[2].valor);
    pf.centro = gui::aUtf8(campos[3].valor);
    pf.meta = gui::aUtf8(campos[4].valor);
    pf.color = gui::aUtf8(campos[5].valor);
    if (pf.color == g_curso.ajustes.colorAcento) pf.color.clear();  // que siga al tema
    hecho();
}

void elegirFoto() {
    wchar_t ruta[MAX_PATH] = L"";
    OPENFILENAMEW o;
    ZeroMemory(&o, sizeof(o));
    o.lStructSize = sizeof(o);
    o.hwndOwner = g_principal;
    o.lpstrFilter = L"Imágenes\0*.jpg;*.jpeg;*.png;*.bmp;*.gif\0";
    o.lpstrFile = ruta;
    o.nMaxFile = MAX_PATH;
    o.lpstrTitle = L"Elige tu foto";
    o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&o)) return;
    const std::string carpeta = rutas::unir(rutas::directorioDelEjecutable(), "datos/perfil");
    if (!rutas::crearDirectorios(carpeta) || !guardarFoto(ruta, gui::aW(rutas::unir(carpeta, "foto.png")))) {
        gui::avisarError(g_principal, L"No se pudo usar esa imagen. Prueba con un JPG o un PNG.");
        return;
    }
    g_curso.perfil.foto = "datos/perfil/foto.png";
    panel::estado().fotoRuta.clear();  // que la vuelva a leer aunque la ruta sea la misma
    hecho();
}

void quitarFoto() {
    if (!gui::preguntar(g_principal, L"¿Quitar tu foto? Volverán a salir tus iniciales.")) return;
    DeleteFileW(gui::aW(rutas::unir(rutas::directorioDelEjecutable(), "datos/perfil/foto.png")).c_str());
    g_curso.perfil.foto.clear();
    hecho();
}

void editarPeriodos() {
    Periodo p[2];
    for (int i = 0; i < 2; ++i) p[i] = plan::periodoDeClases(g_curso, i + 1, Fecha::hoy());
    std::vector<gui::Campo> campos;
    campos.push_back(gui::Campo(L"Primer cuatrimestre: empieza", fechaCampo(p[0].desde), gui::Campo::Fecha));
    campos.push_back(gui::Campo(L"Primer cuatrimestre: acaba", fechaCampo(p[0].hasta), gui::Campo::Fecha));
    campos.push_back(gui::Campo(L"Segundo cuatrimestre: empieza", fechaCampo(p[1].desde), gui::Campo::Fecha));
    campos.push_back(gui::Campo(L"Segundo cuatrimestre: acaba", fechaCampo(p[1].hasta), gui::Campo::Fecha));
    for (;;) {
        if (!gui::formulario(g_principal, L"Fechas de clase", campos, L"Primer y último día de clase de cada cuatrimestre, sin contar los exámenes.", gui::ICONO_CALENDARIO)) return;
        for (int i = 0; i < 2; ++i) {
            p[i].desde = deCampo(campos[(std::size_t)i * 2].valor);
            p[i].hasta = deCampo(campos[(std::size_t)i * 2 + 1].valor);
        }
        if (p[0].desde.diasHasta(p[0].hasta) > 0 && p[1].desde.diasHasta(p[1].hasta) > 0) break;
        gui::avisarError(g_principal, L"Cada cuatrimestre tiene que acabar después de empezar.");
    }
    g_curso.periodos[0] = p[0];
    g_curso.periodos[1] = p[1];
    hecho();
}

// ------------------------------------------------------------------- resto
void abrirProfesor(int i) {
    if (!valida(i)) return;
    profesor::abrir(g_principal, g_curso.asignaturas[(std::size_t)i], g_curso.asignaturas);
    panel::refrescar(true);
}

void informe() {
    const std::string destino = rutas::absoluta(rutas::unir(rutas::padre(g_almacen->ruta()), "informe.html"));
    std::string error;
    if (!html::exportar(g_curso, destino, error)) {
        gui::avisarError(g_principal, L"No se pudo generar el informe:\n" + gui::aW(error));
        return;
    }
    if (gui::preguntar(g_principal, L"Informe generado en:\n" + gui::aW(destino) + L"\n\n¿Abrirlo ahora?")) gui::abrirEnSistema(g_principal, gui::aW(destino));
}

void aplicarTema() {
    ajustes::aplicarApariencia(g_curso);  // estilo global (paleta, letra, esquinas...) y tema
    gui::modoOscuroDelSistema(gui::tema().oscuro);
    gui::barraDeTituloOscura(g_principal);
    panel::aparienciaCambiada();
}

void cambiarModo() {
    g_curso.temaOscuro = !gui::tema().oscuro;
    g_curso.ajustes.temaSistema = false;  // cambiarlo a mano deja de seguir a Windows
    aplicarTema();
    hecho();
}

void ajustes() {
    const std::vector<::ajustes::AccionExtra> extra = {{L"Abrir la carpeta del programa", abrirCarpetaPrograma},
                                                       {L"Abrir la carpeta Asignaturas", abrirCarpetaAsignaturas},
                                                       {L"Abrir la carpeta de datos", abrirCarpetaDatos},
                                                       {L"Guardar copia de seguridad", hacerCopiaDeSeguridad},
                                                       {L"Ver la guía rápida", abrirGuia},
                                                       {L"Ver los atajos de teclado", mostrarAtajos}};
    if (::ajustes::abrir(g_principal, g_curso, extra)) hecho();
    aplicarTema();
}

void guia() { abrirGuia(g_principal); }

}  // namespace app

// ---------------------------------------------------------------------- main

int WINAPI WinMain(HINSTANCE instancia, HINSTANCE, LPSTR, int mostrar) {
    INITCOMMONCONTROLSEX icc;
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_DATE_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);
    Gdiplus::GdiplusStartupInput entradaGdi;
    ULONG_PTR fichaGdi = 0;
    Gdiplus::GdiplusStartup(&fichaGdi, &entradaGdi, NULL);

    Almacen almacen(rutas::unir(rutas::directorioDelEjecutable(), "datos/asignaturas.json"));
    g_almacen = &almacen;
    if (!almacen.cargar(g_curso)) {
        MessageBoxW(NULL, (L"No se pudo leer el fichero de datos:\n" + gui::aW(almacen.ultimoError()) + L"\n\nSe abrirá con los datos iniciales.").c_str(), L"Universalis",
                    MB_OK | MB_ICONWARNING);
        g_curso = Almacen::cursoDeEjemplo();
    }
    g_historial.empezar(g_curso);
    ajustes::aplicarApariencia(g_curso);
    gui::modoOscuroDelSistema(gui::tema().oscuro);
    prepararCarpetasDelCurso(g_curso);

    HICON icono = (HICON)LoadImageW(instancia, MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED);
    if (!icono) icono = LoadIconW(NULL, IDI_APPLICATION);
    WNDCLASSEXW clase;
    ZeroMemory(&clase, sizeof(clase));
    clase.cbSize = sizeof(clase);
    clase.lpfnWndProc = procConMemoria;
    clase.hInstance = instancia;
    clase.hIcon = icono;
    clase.hIconSm = icono;
    clase.hCursor = LoadCursorW(NULL, IDC_ARROW);
    clase.lpszClassName = panel::kClase;
    if (!RegisterClassExW(&clase)) {
        MessageBoxW(NULL, L"No se pudo registrar la ventana.", L"Universalis", MB_OK | MB_ICONERROR);
        return 1;
    }

    RECT trabajo = RECT(), r = RECT();
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &trabajo, 0);
    bool maximizada = false;
    if (!ventanaRecordada(r, maximizada)) {
        const int w = std::min(1500, (int)(trabajo.right - trabajo.left)), h = std::min(940, (int)(trabajo.bottom - trabajo.top));
        r.left = trabajo.left + (trabajo.right - trabajo.left - w) / 2;
        r.top = trabajo.top + (trabajo.bottom - trabajo.top - h) / 2;
        r.right = r.left + w;
        r.bottom = r.top + h;
    }
    g_principal = CreateWindowExW(0, panel::kClase, L"Hoy - Universalis", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, r.left, r.top, r.right - r.left, r.bottom - r.top, NULL, NULL,
                                  instancia, NULL);
    if (!g_principal) {
        MessageBoxW(NULL, L"No se pudo crear la ventana.", L"Universalis", MB_OK | MB_ICONERROR);
        return 1;
    }
    gui::barraDeTituloOscura(g_principal);
    SetWindowPos(g_principal, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    const HACCEL atajos = crearAtajos();
    ShowWindow(g_principal, maximizada && mostrar == SW_SHOWNORMAL ? SW_SHOWMAXIMIZED : mostrar);
    UpdateWindow(g_principal);
    leerActividadDelProfesor();

    int numArgs = 0;
    LPWSTR* args = CommandLineToArgvW(GetCommandLineW(), &numArgs);
    if (args) {
        for (int i = 1; i < numArgs; ++i) {
            const std::wstring a = args[i];
            if (a == L"--contraste") {  // como con un tema de contraste de Windows, para probarlo
                gui::forzarContraste(true);
                app::aplicarTema();
            }
            if (a == L"--ajustes") app::ajustes();  // abre directamente los ajustes
            if (i + 1 >= numArgs) continue;
            if (a == L"--seccion") panel::irA((panel::Seccion)std::max(0, std::min((int)panel::S_TEMAS, (int)wcstol(args[i + 1], NULL, 10))));
            if (a == L"--profesor") {  // --profesor CODIGO: abre el profesor de esa asignatura
                const std::string codigo = gui::aUtf8(args[i + 1]);
                for (std::size_t k = 0; k < g_curso.asignaturas.size(); ++k)
                    if (g_curso.asignaturas[k].codigo == codigo) {
                        app::abrirProfesor((int)k);
                        break;
                    }
            }
        }
        LocalFree(args);
    }

    MSG msg;
    ZeroMemory(&msg, sizeof(msg));
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (atajos && TranslateAcceleratorW(g_principal, atajos, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (atajos) DestroyAcceleratorTable(atajos);
    return (int)msg.wParam;
}
