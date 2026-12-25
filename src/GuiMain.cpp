// GuiMain.cpp - Programa principal: datos del curso, formularios, atajos y arranque.
//
// La ventana (barra lateral y pantallas) esta en GuiPanel*.cpp; aqui se implementa lo que le pide (app::).
#include "Gui.hpp"
#include "GuiAjustes.hpp"
#include "GuiProfesor.hpp"
#include "PanelUi.hpp"
#include <commdlg.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>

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
#include "Expediente.hpp"
#include "ExportadorHtml.hpp"
#include "Ics.hpp"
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

void dejarAgenda() { lis::dejarAgenda(rutas::unir(rutas::directorioDelEjecutable(), "datos"), plan::agendaDe(g_curso, Fecha::hoy())); }

void guardar() {
    if (!panel::estado().capturaEn.empty()) return;  // las capturas de prueba no tocan los datos
    if (g_almacen && !g_almacen->guardar(g_curso))
        gui::avisarError(g_principal, L"No se pudieron guardar los datos:\n" + gui::aW(g_almacen->ultimoError()));
    dejarAgenda();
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
        c.opciones.push_back(gui::aW(a.codigo));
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
    c.corto = true;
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
    c.corto = true;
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
    enum { NOMBRE, CODIGO, CREDITOS, PROFESOR, CORREO, DIAS, HORARIO, AULA, GRUPO, PAGINA, CUATRI, COLOR };
    std::vector<gui::Campo> campos;
    const auto corto = [&](const wchar_t* nombre, const std::string& valor, const wchar_t* ejemplo, const wchar_t* ayuda = L"") {
        campos.push_back(gui::Campo(nombre, gui::aW(valor)));
        campos.back().corto = true;
        gui::pistaDelUltimo(campos, ejemplo, ayuda);
    };
    campos.push_back(gui::Campo(L"Nombre", gui::aW(a.nombre)));
    gui::pistaDelUltimo(campos, L"Ej.: Sistemas Operativos Avanzados");
    corto(L"Código", a.codigo, L"Ej.: SOA");
    campos.push_back(gui::Campo(L"Créditos ECTS", std::to_wstring(a.creditos), gui::Campo::Numero, 1, 60));
    corto(L"Quién la da", a.profesor, L"Opcional");
    corto(L"Su correo", a.correo, L"Opcional");
    corto(L"Días de clase", a.diasClase, L"Ej.: L X", L"L M X J V, separados por espacios");
    corto(L"Horario", a.horario, L"Ej.: 15:00-17:00", L"Si cambia según el día: L 15-17, X 9-11");
    corto(L"Aula", a.aula, L"Opcional");
    corto(L"Curso y grupo", a.cuatrimestre, L"Ej.: 3.º, grupo A");
    corto(L"Su página", a.enlace, L"Ej.: su Moodle");
    campos.push_back(gui::Campo(L"Cuatrimestre", a.cuatri == 2 ? L"Segundo" : L"Primero", gui::Campo::Lista));
    campos.back().opciones = {L"Primero", L"Segundo"};
    campos.back().corto = true;
    campos.push_back(gui::Campo(L"Color", gui::aW(a.color.empty() ? colorDePaleta(indiceColor) : a.color), gui::Campo::Color));

    for (;;) {
        if (!gui::formulario(g_principal, titulo, campos, nueva ? L"Con el nombre basta. Lo demás puedes rellenarlo luego." : L"", gui::ICONO_LIBRO)) return false;
        const std::string codigo = gui::aUtf8(campos[CODIGO].valor), nombre = gui::aUtf8(campos[NOMBRE].valor);
        if (codigo.empty() && nombre.empty()) {
            campos[NOMBRE].mal = L"Hace falta el nombre o el código";
            continue;
        }
        const std::string dias = normalizarDiasClase(gui::aUtf8(campos[DIAS].valor)), horario = gui::aUtf8(campos[HORARIO].valor);
        std::vector<plan::Tramo> tramos;
        if (!horario.empty() && !plan::leerHorario(horario, dias, tramos)) {
            campos[HORARIO].mal = L"No se entiende. Prueba con 15:00-17:00, o con L 15-17, X 9-11";
            continue;
        }
        a.codigo = codigo.empty() ? nombre : codigo;
        a.nombre = nombre.empty() ? codigo : nombre;
        a.profesor = gui::aUtf8(campos[PROFESOR].valor);
        a.creditos = (int)numero(campos[CREDITOS].valor);
        a.cuatrimestre = gui::aUtf8(campos[GRUPO].valor);
        a.cuatri = campos[CUATRI].valor == L"Segundo" ? 2 : 1;
        a.diasClase = dias;
        a.horario = horario;
        a.aula = gui::aUtf8(campos[AULA].valor);
        a.correo = gui::aUtf8(campos[CORREO].valor);
        a.enlace = gui::aUtf8(campos[PAGINA].valor);
        a.color = gui::aUtf8(campos[COLOR].valor);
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
    gui::pistaDelUltimo(campos, L"Vacía si aún no la sabes", L"");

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
    panel::avisar(L"Copia guardada en datos\\copias");
    (void)ventana;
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
        PostMessageW(ventana, panel::WM_RESUMEN, 0, 0);
    }).detach();
}

// ------------------------------------------------- posicion de la ventana
std::string ficheroVentana() { return rutas::unir(rutas::directorioDelEjecutable(), "datos/ventana.txt"); }

bool ventanaRecordada(WINDOWPLACEMENT& p) {
    std::ifstream f(ficheroVentana().c_str());
    RECT r = RECT();
    int m = 0;
    if (!(f >> r.left >> r.top >> r.right >> r.bottom >> m)) return false;
    if (r.right - r.left < 600 || r.bottom - r.top < 400 || !MonitorFromRect(&r, MONITOR_DEFAULTTONULL)) return false;
    p.rcNormalPosition = r;
    p.showCmd = m ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
    return true;
}

HACCEL crearAtajos() {
    const BYTE C = FCONTROL | FVIRTKEY;
    std::vector<ACCEL> a = {
        {C, 'F', (WORD)lis::A_COMANDOS}, {C, 'Z', (WORD)lis::A_DESHACER}, {C, 'Y', (WORD)lis::A_REHACER}, {(BYTE)(C | FSHIFT), 'Z', (WORD)lis::A_REHACER}, {C, 'T', (WORD)lis::A_MODO},
        {C, VK_ADD, (WORD)lis::A_TEXTO_MAS}, {C, VK_OEM_PLUS, (WORD)lis::A_TEXTO_MAS}, {C, VK_SUBTRACT, (WORD)lis::A_TEXTO_MENOS}, {C, VK_OEM_MINUS, (WORD)lis::A_TEXTO_MENOS},
        {C, '0', (WORD)lis::A_TEXTO_NORMAL}, {C, VK_NUMPAD0, (WORD)lis::A_TEXTO_NORMAL}, {C, 'K', (WORD)panel::P_TAREA_ESCRIBIR}, {C, 'S', (WORD)panel::P_GUARDAR},
        {FVIRTKEY, VK_F5, (WORD)panel::P_RECARGAR}, {FVIRTKEY, VK_F2, (WORD)panel::P_ASIG_ABIERTA_EDITAR}, {C, 'D', (WORD)panel::P_ASIG_ABIERTA_DUPLICAR}, {C, 'N', (WORD)panel::P_ASIG_NUEVA},
        {C, 'P', (WORD)panel::P_PRUEBA_NUEVA}, {C, 'E', (WORD)panel::P_INFORME}, {FVIRTKEY, VK_F1, (WORD)panel::P_GUIA}, {FVIRTKEY, VK_F11, (WORD)panel::P_ENTERA}};
    for (int i = 0; i < 9; ++i) a.push_back({C, (WORD)('1' + i), (WORD)(900 + i)});
    return CreateAcceleratorTableW(a.data(), (int)a.size());
}

// ---------------------------------------------------------------- archivos
// Elegir un archivo para abrirlo o para guardarlo. "" = nada.
std::wstring elegirArchivo(const wchar_t* titulo, const wchar_t* filtro, const wchar_t* propuesto, const wchar_t* extension) {
    wchar_t ruta[1024] = L"";
    if (propuesto) lstrcpynW(ruta, propuesto, 1024);
    OPENFILENAMEW o;
    ZeroMemory(&o, sizeof(o));
    o.lStructSize = sizeof(o);
    o.hwndOwner = g_principal;
    o.lpstrFilter = filtro;
    o.lpstrFile = ruta;
    o.nMaxFile = 1024;
    o.lpstrTitle = titulo;
    o.lpstrDefExt = extension;
    o.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY | (propuesto ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (!(propuesto ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o))) return L"";
    return ruta;
}

std::wstring portapapeles() {
    std::wstring t;
    if (!OpenClipboard(g_principal)) return t;
    if (const HANDLE h = GetClipboardData(CF_UNICODETEXT))
        if (const wchar_t* p = (const wchar_t*)GlobalLock(h)) {
            t = p;
            GlobalUnlock(h);
        }
    CloseClipboard();
    return t;
}

std::string sinExtension(const std::wstring& ruta) {
    const std::size_t b = ruta.find_last_of(L"\\/"), p = ruta.rfind(L'.');
    return gui::aUtf8(ruta.substr(b == std::wstring::npos ? 0 : b + 1, p == std::wstring::npos ? p : p - (b == std::wstring::npos ? 0 : b + 1)));
}

bool accesoDirecto(int carpeta) {
    wchar_t sitio[MAX_PATH], exe[MAX_PATH];
    if (FAILED(SHGetFolderPathW(NULL, carpeta, NULL, 0, sitio)) || !GetModuleFileNameW(NULL, exe, MAX_PATH)) return false;
    IShellLinkW* e = NULL;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&e))) return false;
    e->SetPath(exe);
    e->SetWorkingDirectory(gui::aW(rutas::directorioDelEjecutable()).c_str());
    e->SetDescription(L"Tu curso: pruebas, notas y plan de estudio");
    IPersistFile* f = NULL;
    bool bien = false;
    if (SUCCEEDED(e->QueryInterface(IID_IPersistFile, (void**)&f))) {
        bien = SUCCEEDED(f->Save((std::wstring(sitio) + L"\\Universalis.lnk").c_str(), TRUE));
        f->Release();
    }
    e->Release();
    return bien;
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
    gui::pistaDelUltimo(campos, L"Ej.: 7,5", L"Vacía, se queda sin nota");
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
    } else if (p.ui.seccion == panel::S_CALENDARIO) {
        t.fecha = p.dia;
    }
    std::vector<gui::Campo> campos;
    campos.push_back(gui::Campo(L"Qué hay que hacer", gui::aW(t.texto)));
    gui::pistaDelUltimo(campos, L"Ej.: entregar la memoria");
    campos.push_back(campoAsignatura(t.asignatura, L"Ninguna"));
    campos.push_back(gui::Campo(L"Para cuándo", fechaCampo(t.fecha), gui::Campo::Fecha));
    campos.back().opcional = true;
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
    campos.back().corto = true;
    gui::pistaDelUltimo(campos, L"Ej.: 3.º, grupo A");
    campos.push_back(gui::Campo(L"Universidad", gui::aW(pf.centro)));
    campos.back().corto = true;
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
    campos.push_back(gui::Campo(L"Primer cuatrimestre, desde", fechaCampo(p[0].desde), gui::Campo::Fecha));
    campos.push_back(gui::Campo(L"Hasta", fechaCampo(p[0].hasta), gui::Campo::Fecha));
    campos.push_back(gui::Campo(L"Segundo cuatrimestre, desde", fechaCampo(p[1].desde), gui::Campo::Fecha));
    campos.push_back(gui::Campo(L"Hasta", fechaCampo(p[1].hasta), gui::Campo::Fecha));
    for (;;) {
        if (!gui::formulario(g_principal, L"Fechas de clase", campos, L"Primer y último día de clase de cada cuatrimestre, sin contar los exámenes.", gui::ICONO_CALENDARIO)) return;
        for (int i = 0; i < 2; ++i) {
            p[i].desde = deCampo(campos[(std::size_t)i * 2].valor);
            p[i].hasta = deCampo(campos[(std::size_t)i * 2 + 1].valor);
        }
        bool bien = true;
        for (int i = 0; i < 2; ++i)
            if (p[i].desde.diasHasta(p[i].hasta) <= 0) campos[(std::size_t)i * 2 + 1].mal = L"Tiene que acabar después de empezar", bien = false;
        if (bien) break;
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
    if (g_principal) lis::aparienciaCambiada(&panel::estado().ui);
}

void ponerTema(int estilo) {
    ajustes::ponerEstiloDeSerie(g_curso, estilo);
    aplicarTema();
    hecho();
}

// De noche a dia y al reves, con la pareja del tema que haya.
void cambiarModo() {
    const int i = ajustes::estiloActual(g_curso);
    if (i >= 0) return ponerTema(ajustes::pareja(i));
    g_curso.temaOscuro = !gui::tema().oscuro;
    g_curso.ajustes.temaSistema = false;  // cambiarlo a mano deja de seguir a Windows
    aplicarTema();
    hecho();
}

void copiaDeSeguridad() { hacerCopiaDeSeguridad(g_principal); }
void abrirDatos() { abrirCarpetaDatos(g_principal); }
void abrirCarpetaPrograma() { ::abrirCarpetaPrograma(g_principal); }

void accesosDirectos() {
    const bool a = accesoDirecto(CSIDL_DESKTOPDIRECTORY), b = accesoDirecto(CSIDL_PROGRAMS);
    panel::avisar(a && b ? L"Listo: en el escritorio y en el menú Inicio" : L"No se han podido crear los accesos directos");
}

// ----------------------------------------------------------------- eventos
void editarEvento(int id, const Fecha& dia) {
    Evento e;
    e.dia = dia;
    for (const Evento& q : g_curso.eventos)
        if (id && q.id == id) e = q;
    std::vector<gui::Campo> campos;
    campos.push_back(gui::Campo(L"Qué es", gui::aW(e.titulo)));
    gui::pistaDelUltimo(campos, L"Ej.: tutoría, excursión, dentista");
    campos.push_back(campoAsignatura(e.asignatura, L"Ninguna"));
    campos.push_back(gui::Campo(L"Día", fechaCampo(e.dia), gui::Campo::Fecha));
    campos.push_back(gui::Campo(L"Todo el día", e.inicio < 0 ? L"1" : L"0", gui::Campo::Casilla));
    campos.push_back(campoHora(L"Empieza a las", e.inicio < 0 ? 12 * 60 : e.inicio));
    campos.push_back(campoDuracion(L"Dura", e.minutos > 0 ? e.minutos : 60, NULL));
    campos.push_back(gui::Campo(L"Dónde", gui::aW(e.lugar)));
    gui::pistaDelUltimo(campos, L"Opcional");
    const int que = lis::fichaCon(&panel::estado().ui, id ? L"Editar evento" : L"Nuevo evento", campos, L"Ocupa su hueco en la semana y el reparto no pone estudio encima.", L"Guardar", id ? L"Borrar" : L"");
    if (!que) return;
    if (que == 2) {
        for (std::size_t i = 0; i < g_curso.eventos.size(); ++i)
            if (g_curso.eventos[i].id == id) {
                g_curso.eventos.erase(g_curso.eventos.begin() + (std::ptrdiff_t)i);
                break;
            }
        return hecho(L"Evento borrado");
    }
    e.titulo = gui::aUtf8(campos[0].valor);
    if (e.titulo.empty()) return;
    e.asignatura = codigoElegido(campos[1]);
    const Fecha f = deCampo(campos[2].valor);
    if (f.anio > 0) e.dia = f;
    e.inicio = campos[3].valor == L"1" ? -1 : horaElegida(campos[4], e.inicio < 0 ? 12 * 60 : e.inicio);
    e.minutos = e.inicio < 0 ? 0 : duracionElegida(campos[5], e.minutos > 0 ? e.minutos : 60);
    e.lugar = gui::aUtf8(campos[6].valor);
    if (id) {
        for (Evento& q : g_curso.eventos)
            if (q.id == id) q = e;
    } else {
        e.id = g_curso.nuevoId();
        g_curso.eventos.push_back(e);
    }
    hecho(id ? L"" : L"Evento añadido");
}

void importarCalendario() {
    const std::wstring ruta = elegirArchivo(L"Elige el calendario", L"Calendarios (.ics)\0*.ics;*.ical\0Todos los archivos\0*.*\0", NULL, NULL);
    if (!ruta.empty()) panel::importarIcs(ruta);
}

void exportarCalendario() {
    const std::string t = ics::escribir(g_curso, ics::TODO, Fecha::hoy());
    if (t.empty()) return panel::avisar(L"Aún no hay nada que exportar");
    const std::wstring ruta = elegirArchivo(L"Guardar tu calendario", L"Calendario (.ics)\0*.ics\0", L"Universalis.ics", L"ics");
    if (ruta.empty()) return;
    const HANDLE h = CreateFileW(ruta.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD n = 0;
    const bool bien = h != INVALID_HANDLE_VALUE && WriteFile(h, t.data(), (DWORD)t.size(), &n, NULL) && n == t.size();
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    panel::avisar(bien ? L"Guardado. Ábrelo en el móvil o impórtalo en Google o en Outlook" : L"No se ha podido guardar ahí");
}

// ----------------------------------------------------------------- temario
void anadirTemas(int i) {
    if (!valida(i)) return;
    const std::vector<std::string> v = temario::leerLista(gui::aUtf8(portapapeles()));
    if (v.empty()) {
        gui::avisar(g_principal, L"Copia primero la lista de temas (del índice, de la guía docente o de Moodle), con uno en cada línea, y vuelve a pulsar aquí.");
        return;
    }
    std::wstring muestra;
    for (std::size_t k = 0; k < v.size() && k < 8; ++k) muestra += L"\n" + gui::aW(v[k]);
    if (v.size() > 8) muestra += L"\ny " + std::to_wstring(v.size() - 8) + L" más";
    if (!gui::preguntar(g_principal, L"Esto es lo que has copiado:\n" + muestra + L"\n\n¿Añadirlo al temario?")) return;
    if (temario::anadir(g_curso.asignaturas[(std::size_t)i], v)) hecho(L"Temas añadidos");
    else panel::avisar(L"Esos temas ya estaban");
}

void temasDeLaCarpeta(int i) {
    if (!valida(i)) return;
    Asignatura& a = g_curso.asignaturas[(std::size_t)i];
    const std::wstring carpeta = gui::aW(prepararCarpetaDeAsignatura(a, true));
    std::string lista;
    WIN32_FIND_DATAW f;
    const HANDLE h = FindFirstFileW((carpeta + L"\\*").c_str(), &f);
    if (h != INVALID_HANDLE_VALUE) {
        do
            if (f.cFileName[0] != L'.' && !(f.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN)) lista += gui::aUtf8(f.cFileName) + "\n";
        while (FindNextFileW(h, &f));
        FindClose(h);
    }
    const std::vector<std::string> v = temario::leerLista(lista);
    if (v.empty()) {
        if (gui::preguntar(g_principal, L"La carpeta Temario de esta asignatura está vacía.\n\n¿Abrirla para poner dentro los apuntes?")) gui::abrirEnSistema(g_principal, carpeta);
        return;
    }
    if (temario::anadir(a, v)) hecho(L"Temas añadidos desde la carpeta");
    else panel::avisar(L"Esos temas ya estaban");
}

void renombrarTema(int i, int j) {
    if (!valida(i) || j < 0 || j >= (int)g_curso.asignaturas[(std::size_t)i].temas.size()) return;
    Tema& t = g_curso.asignaturas[(std::size_t)i].temas[(std::size_t)j];
    std::vector<gui::Campo> campos = {gui::Campo(L"Nombre", gui::aW(t.nombre))};
    if (!gui::formulario(g_principal, L"Cambiar el nombre", campos, L"Lo que llevas estudiado no se pierde.", gui::ICONO_LIBRO) || campos[0].valor.empty()) return;
    t.nombre = gui::aUtf8(campos[0].valor);
    hecho();
}

// -------------------------------------------------------------- expediente
static gui::Campo campoCurso(int anio) {
    gui::Campo c(L"Curso de la carrera", std::to_wstring(anio) + L".º", gui::Campo::Lista);
    for (int k = 1; k <= 6; ++k) c.opciones.push_back(std::to_wstring(k) + L".º");
    return c;
}

void editarCursada(int i) {
    const bool nueva = i < 0 || i >= (int)g_curso.cursadas.size();
    Cursada q;
    if (!nueva) q = g_curso.cursadas[(std::size_t)i];
    else if (!g_curso.cursadas.empty()) q.anio = g_curso.cursadas.back().anio;
    std::vector<gui::Campo> campos;
    campos.push_back(gui::Campo(L"Asignatura", gui::aW(q.nombre)));
    gui::pistaDelUltimo(campos, L"Ej.: Cálculo");
    campos.push_back(gui::Campo(L"Créditos ECTS", std::to_wstring(q.creditos), gui::Campo::Numero, 1, 60));
    campos.push_back(gui::Campo(L"Nota (0-10)", q.nota < 0 ? L"" : panel::num(q.nota), gui::Campo::Numero, 0, 10));
    campos.back().opcional = true;
    gui::pistaDelUltimo(campos, L"Vacía si no lleva nota", L"Vacía suma créditos, pero no media");
    campos.push_back(campoCurso(q.anio));
    campos.push_back(gui::Campo(L"Matrícula de honor", q.matricula ? L"1" : L"0", gui::Campo::Casilla));
    if (!gui::formulario(g_principal, nueva ? L"Añadir al expediente" : L"Editar asignatura superada", campos, L"Las de cursos anteriores. Lo de este curso se cuenta solo.", gui::ICONO_BIRRETE)) return;
    q.nombre = gui::aUtf8(campos[0].valor);
    if (q.nombre.empty()) return;
    q.creditos = (int)numero(campos[1].valor);
    q.nota = campos[2].valor.empty() ? -1 : numero(campos[2].valor);
    q.anio = std::max(1, _wtoi(campos[3].valor.c_str()));
    q.matricula = campos[4].valor == L"1";
    if (nueva) g_curso.cursadas.push_back(q);
    else g_curso.cursadas[(std::size_t)i] = q;
    hecho(nueva ? L"Añadida al expediente" : L"");
}

void pegarExpediente() {
    const std::string t = gui::aUtf8(portapapeles());
    std::vector<Cursada> v = expediente::leerTabla(t, 1);
    if (v.empty()) {
        gui::avisar(g_principal, L"Copia primero la tabla de tu expediente (desde la web de la universidad o una hoja de cálculo) y vuelve a pulsar aquí.\n\nEn cada línea hace falta el nombre, los créditos y la nota.");
        return;
    }
    std::wstring muestra;
    for (std::size_t k = 0; k < v.size() && k < 6; ++k) muestra += (k ? L". " : L"") + gui::aW(v[k].nombre) + (v[k].nota < 0 ? L" (sin nota)" : L", " + panel::num(v[k].nota));
    std::vector<gui::Campo> campos = {campoCurso(g_curso.cursadas.empty() ? 1 : g_curso.cursadas.back().anio)};
    if (!gui::formulario(g_principal, L"Añadir " + lis::plural((int)v.size(), L"asignatura", L"asignaturas"), campos, muestra + (v.size() > 6 ? L"…" : L"."), gui::ICONO_BIRRETE)) return;
    const int anio = std::max(1, _wtoi(campos[0].valor.c_str()));
    int n = 0;
    for (Cursada& q : v) {
        q.anio = anio;
        bool esta = false;
        for (Cursada& w : g_curso.cursadas)
            if (w.nombre == q.nombre) w = q, esta = true;
        if (!esta) g_curso.cursadas.push_back(q), ++n;
    }
    hecho(lis::plural(n, L"asignatura añadida", L"asignaturas añadidas"));
}

void editarCarrera() {
    std::vector<gui::Campo> campos = {gui::Campo(L"Créditos de toda la carrera", std::to_wstring(g_curso.creditosCarrera), gui::Campo::Numero, 30, 600)};
    gui::pistaDelUltimo(campos, L"Ej.: 240", L"Un grado suele tener 240; un máster, 60 o 120");
    if (!gui::formulario(g_principal, L"Tu carrera", campos, L"Con esto se calcula cuánto te queda y con qué nota puedes acabar.", gui::ICONO_BIRRETE)) return;
    g_curso.creditosCarrera = (int)numero(campos[0].valor);
    hecho();
}


}  // namespace app

namespace panel {

void importarIcs(const std::wstring& ruta) {
    std::string texto;
    const HANDLE h = CreateFileW(ruta.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    LARGE_INTEGER tam = LARGE_INTEGER();
    if (h == INVALID_HANDLE_VALUE || !GetFileSizeEx(h, &tam) || tam.QuadPart > 20 * 1024 * 1024) {
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        return avisar(L"No se ha podido leer ese calendario");
    }
    texto.resize((std::size_t)tam.QuadPart);
    DWORD n = 0;
    const bool leido = texto.empty() || (ReadFile(h, &texto[0], (DWORD)texto.size(), &n, NULL) && n == texto.size());
    CloseHandle(h);
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    std::vector<Evento> v;
    std::string error;
    if (!leido || !ics::leer(texto, plan::sumarDias(hoy, -120), plan::sumarDias(hoy, 400), v, error)) return gui::avisarError(g_principal, L"Ese archivo no es un calendario que se pueda leer." + (error.empty() ? L"" : L"\n\n" + gui::aW(error)));
    if (v.empty()) return avisar(L"Ese calendario no tiene nada en los próximos meses");
    const ics::Resultado r = ics::importar(g_curso, v, sinExtension(ruta));
    std::wstring t = plural(r.nuevos, L"evento nuevo", L"eventos nuevos");
    if (r.cambiados) t += L", " + plural(r.cambiados, L"cambiado", L"cambiados");
    if (r.quitados) t += L", " + plural(r.quitados, L"quitado", L"quitados");
    hecho(t);
    irA(S_CALENDARIO);
}

void Panel::apariencia() { app::aplicarTema(); }

void Panel::colocacion(const WINDOWPLACEMENT& p) {
    if (!capturaEn.empty()) return;
    std::ofstream f(ficheroVentana().c_str());
    const RECT& r = p.rcNormalPosition;
    f << r.left << " " << r.top << " " << r.right << " " << r.bottom << " " << (p.showCmd == SW_SHOWMAXIMIZED || (p.flags & WPF_RESTORETOMAXIMIZED) ? 1 : 0) << "\n";
}

}  // namespace panel

// ---------------------------------------------------------------------- main

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int mostrar) {
    if (HMODULE u = GetModuleHandleW(L"user32.dll")) {  // nitido en pantallas con escala
        typedef BOOL(WINAPI * F)();
        if (F f = (F)(void*)GetProcAddress(u, "SetProcessDPIAware")) f();
    }
    OleInitialize(NULL);
    INITCOMMONCONTROLSEX icc;
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_DATE_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);
    Gdiplus::GdiplusStartupInput entradaGdi;
    ULONG_PTR fichaGdi = 0;
    Gdiplus::GdiplusStartup(&fichaGdi, &entradaGdi, NULL);
    gui::nombrePrograma() = L"Universalis";
    lis::cargarLetra(10);

    panel::Panel& p = panel::estado();
    int seccion = -1, estilo = -1, letra = 0, tw = 0, th = 0, numArgs = 0;
    std::string profesorDe;
    std::vector<std::wstring> sueltos;
    std::wstring linea;  // --apuntar «memoria el viernes»: se apunta y se acaba, sin ventana (lo usa Lis)
    LPWSTR* args = CommandLineToArgvW(GetCommandLineW(), &numArgs);
    for (int i = 1; args && i < numArgs; ++i) {
        const std::wstring a = args[i];
        const bool mas = i + 1 < numArgs;
        if (a == L"--contraste") gui::forzarContraste(true);  // como con un tema de contraste de Windows, para probarlo
        else if (a == L"--apuntar" && mas) linea = args[++i];
        else if (a == L"--seccion" && mas) seccion = std::max(0, std::min((int)panel::S_AJUSTES, _wtoi(args[++i])));
        else if (a == L"--profesor" && mas) profesorDe = gui::aUtf8(args[++i]);  // abre el Profesor de esa asignatura
        else if (a == L"--captura" && mas) p.capturaEn = args[++i];
        else if (a == L"--vistas" && mas) p.capturaVistas = args[++i];
        else if (a == L"--estilo" && mas) estilo = _wtoi(args[++i]);
        else if (a == L"--letra" && mas) letra = _wtoi(args[++i]);
        else if (a == L"--tamano" && mas) swscanf(args[++i], L"%dx%d", &tw, &th);
        else {
            wchar_t entera[2048];
            const DWORD k = GetFullPathNameW(a.c_str(), 2048, entera, NULL);
            if (k && k < 2048 && GetFileAttributesW(entera) != INVALID_FILE_ATTRIBUTES) sueltos.push_back(entera);
        }
    }
    if (args) LocalFree(args);

    // Una sola ventana por carpeta de datos: abrirlo dos veces pisaria los cambios
    unsigned long long h = 1469598103934665603ULL;
    for (const char c : rutas::directorioDelEjecutable()) h = (h ^ (unsigned char)c) * 1099511628211ULL;
    const std::wstring clase = L"LisUniversalis" + std::to_wstring(h) + (p.capturaEn.empty() ? L"" : L"c" + std::to_wstring(GetCurrentProcessId()));
    const HANDLE unico = CreateMutexW(NULL, TRUE, clase.c_str());
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (const HWND w = FindWindowW(clase.c_str(), NULL)) {
            if (!linea.empty()) return lis::pasarRecado(w, linea);
            if (IsIconic(w)) ShowWindow(w, SW_RESTORE);
            SetForegroundWindow(w);
            lis::pasarArchivos(w, sueltos);
        }
        return 0;
    }

    Almacen almacen(rutas::unir(rutas::directorioDelEjecutable(), "datos/asignaturas.json"));
    g_almacen = &almacen;
    const bool habia = rutas::existe(almacen.ruta());
    const bool leido = almacen.cargar(g_curso);
    if (!linea.empty()) {  // 0, apuntado; 3, no se entiende; 4, no se puede guardar
        std::string que;
        if (!habia || !leido || !plan::apuntarTarea(g_curso, gui::aUtf8(linea), Fecha::hoy(), que)) return 3;
        if (!almacen.guardar(g_curso)) return 4;
        dejarAgenda();
        return 0;
    }
    if (!leido) {
        MessageBoxW(NULL, (L"No se pudo leer el fichero de datos:\n" + gui::aW(almacen.ultimoError()) + L"\n\nSe abrirá con los datos iniciales.").c_str(), L"Universalis",
                    MB_OK | MB_ICONWARNING);
        g_curso = Almacen::cursoDeEjemplo();
    }
    ajustes::alDia(g_curso);
    if (estilo >= 0) ajustes::ponerEstiloDeSerie(g_curso, estilo);
    if (letra) g_curso.ajustes.tamTexto = letra;
    g_historial.empezar(g_curso);
    app::aplicarTema();
    if (p.capturaEn.empty()) prepararCarpetasDelCurso(g_curso);
    p.dia = plan::soloDia(Fecha::hoy());
    p.hoy = p.dia.numeroDeDia();

    WINDOWPLACEMENT donde;
    ZeroMemory(&donde, sizeof(donde));
    donde.length = sizeof(donde);
    bool puesta = ventanaRecordada(donde);
    if (!p.capturaEn.empty()) {
        donde.rcNormalPosition = {0, 0, tw ? tw : 1360, th ? th : 860};
        donde.showCmd = mostrar = SW_HIDE;
        puesta = true;
    }
    if (!lis::abrirVentana(&p.ui, &p, clase.c_str(), 1, puesta ? &donde : NULL, mostrar)) {
        MessageBoxW(NULL, L"No se pudo crear la ventana.", L"Universalis", MB_OK | MB_ICONERROR);
        return 1;
    }
    g_principal = p.ui.ventana;
    p.ui.comandosEjemplo = L"Busca una asignatura, una tarea o qué hacer";
    p.ui.comandosMas = L"Escribe para buscar en todo";
    panel::refrescar(true);
    if (p.capturaEn.empty()) leerActividadDelProfesor(), dejarAgenda();
    if (seccion >= 0) panel::irA((panel::Seccion)seccion);
    if (!sueltos.empty()) p.soltar(sueltos);
    for (std::size_t k = 0; k < g_curso.asignaturas.size() && !profesorDe.empty(); ++k)
        if (g_curso.asignaturas[k].codigo == profesorDe) {
            app::abrirProfesor((int)k);
            break;
        }

    const HACCEL atajos = crearAtajos();
    const int r = lis::bucle(&p.ui, atajos);
    if (atajos) DestroyAcceleratorTable(atajos);
    delete p.foto;
    p.foto = NULL;
    Gdiplus::GdiplusShutdown(fichaGdi);
    if (unico) CloseHandle(unico);
    OleUninitialize();
    return r;
}
