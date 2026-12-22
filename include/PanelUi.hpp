// PanelUi.hpp - Piezas internas de la ventana principal, compartidas por:
//   GuiPanel.cpp         ventana, barra lateral, menus, temporizador y pantallas Hoy y Tareas
//   GuiPanelSemana.cpp   Semana (plan de estudio) y Calendario
//   GuiPanelNotas.cpp    Asignaturas, ficha de una asignatura y Notas
//   GuiPanelDatos.cpp    Estadisticas, Perfil y Temas
//   GuiPanelBuscar.cpp   lo que se encuentra con Ctrl+F
//   GuiMain.cpp          datos, formularios y arranque (namespace app)
// Se dibuja con las mismas piezas que el Profesor (ProfesorUi.hpp), asi que un tema los cambia a todos.
#pragma once

#include "ProfesorUi.hpp"

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "Planificador.hpp"

// Lo que la ventana necesita del programa. Los indices son posiciones en curso().asignaturas y en sus
// examenes. Todas guardan y repintan solas.
namespace app {
Curso& curso();
// `que`: lo que se acaba de hacer («Tarea borrada»); sale un aviso con el boton «Deshacer».
void guardar(const std::wstring& que = L"");
void deshacer();
void rehacer();
bool confirmar(const std::wstring& texto);
void nuevaAsignatura();
void editarAsignatura(int asignatura);
void duplicarAsignatura(int asignatura);
void borrarAsignatura(int asignatura);
void abrirCarpeta(int asignatura, int cual);              // 0 la suya, 1 temario, 2 practicas
void nuevaPrueba(int asignatura, const Fecha& dia);       // asignatura -1 = se elige en el formulario
void editarPrueba(int asignatura, int examen);
void duplicarPrueba(int asignatura, int examen);
void borrarPrueba(int asignatura, int examen);
void ponerNota(int asignatura, int examen);
void quitarNota(int asignatura, int examen);
void ponerNotas(int asignatura = -1);                     // todas las que faltan, en un solo formulario
void editarTarea(int id);
void nuevoBloque(const Fecha& dia, int inicio);
void editarBloque(int id);
void editarPerfil();
void elegirFoto();
void quitarFoto();
void editarPeriodos();
void apuntarSesion();                                     // tiempo estudiado sin el temporizador
void abrirProfesor(int asignatura);
void informe();
void ajustes();
void aplicarTema();
void cambiarModo();
void tamanoTexto(int paso);                               // -1, +1 o 0 (el normal)
void guia();
}  // namespace app

namespace panel {

using namespace profesor::ui;

enum Seccion {
    S_HOY, S_SEMANA, S_TAREAS, S_CALENDARIO, S_ASIGNATURAS, S_NOTAS, S_ESTADISTICAS, S_PERFIL, S_TEMAS, S_SESION
};

enum AccionPanel {
    P_SECCION = 5000, P_PROFESOR, P_INFORME, P_AJUSTES, P_MODO, P_GUIA, P_DESHACER, P_REHACER, P_TEXTO_MAS, P_TEXTO_MENOS, P_BUSCAR,
    P_TEXTO_NORMAL,
    // hoy y sesion de estudio
    P_EMPEZAR, P_EMPEZAR_BLOQUE, P_PAUSA, P_TERMINAR, P_DESCARTAR_SESION, P_MINUTOS, P_BLOQUE_HECHO,
    P_ELEGIR_ESTUDIO,
    // tareas
    P_TAREA, P_TAREA_EDITAR, P_TAREA_BORRAR, P_TAREA_ANADIR, P_TAREAS_LIMPIAR, P_EJEMPLO,
    // semana y calendario
    P_REPARTIR, P_SEMANA_MOVER, P_BLOQUE_NUEVO, P_BLOQUE_MENU, P_BLOQUE_EDITAR, P_BLOQUE_BORRAR,
    P_VACIAR, P_MES_MOVER, P_DIA, P_PRUEBA_EN_DIA, P_TAREA_EN_DIA, P_REJILLA,
    // asignaturas y notas
    P_ASIG_NUEVA, P_ASIG_VER, P_ASIG_VOLVER, P_ASIG_MENU, P_ASIG_EDITAR, P_ASIG_DUPLICAR, P_ASIG_BORRAR, P_CARPETA,
    P_PRUEBA_NUEVA, P_PRUEBA_MENU, P_PRUEBA_EDITAR, P_PRUEBA_DUPLICAR, P_PRUEBA_BORRAR, P_NOTA, P_NOTA_QUITAR, P_NOTAS_TODAS,
    P_SIMULAR, P_SIMULAR_PASO, P_SIMULAR_LIMPIAR, P_CUATRI,  // PASO: medio punto con las flechas (dato * 2 + 1 = subir)
    // estadisticas, perfil y temas
    P_RANGO, P_APUNTAR, P_PERFIL_EDITAR, P_FOTO, P_FOTO_QUITAR, P_DIA_MAS, P_DIA_MENOS, P_HORA_ESTUDIO, P_OBJETIVO,
    P_OBJETIVO_DIA, P_PERIODOS, P_ESTILO, P_ACENTO, P_WINDOWS,
    P_CERRAR_MENU
};

// Texto que aparece al dejar el raton encima (barras de las graficas, dias del mapa de actividad...).
struct Pista {
    RECT r;
    std::wstring t;
};

struct OpcionMenu {
    std::wstring t;
    int accion = 0, dato = 0;
    bool peligro = false;
};

// El rato de estudio en marcha.
struct SesionViva {
    bool activa = false, pausada = false;
    std::string asignatura, que;
    int minutos = 0;                     // lo previsto
    int bloque = 0;                      // id del bloque de la semana (0 = ninguno)
    Fecha empezo;
    ULONGLONG desde = 0, acumulado = 0;  // milisegundos
    ULONGLONG hecho() const { return acumulado + (activa && !pausada ? GetTickCount64() - desde : 0); }
};

struct BloqueVisto {
    RECT r;
    int id;
};

struct Panel {
    Estado ui;                           // fuentes, zonas y desplazamiento del kit
    Seccion seccion = S_HOY, anterior = S_HOY;
    int asignatura = -1;                 // ficha abierta en Asignaturas (-1 = la lista)
    js::Valor resumen;                   // datos/profesor/resumen.json
    HWND campo = NULL;                   // «memoria de CU el viernes»
    RECT rectCampo = RECT();             // donde va (vacio = oculto)
    std::vector<Pista> pistas;
    int pista = -1;
    POINT raton = POINT();
    std::vector<OpcionMenu> menu;
    POINT menuEn = POINT();
    int menuDe = 0;                      // sobre que se abrio (id del bloque, asignatura...)
    int vueltaAccion = 0, vueltaDato = -1;  // donde estaba el teclado antes de abrir el menu
    std::size_t campoEn = 0;             // tras que zona va el campo de escribir al moverse con Tab
    ULONGLONG entrada = 0;               // al cambiar de pantalla las graficas crecen un momento
    SesionViva sesion;
    int minutosElegidos = 0;             // duracion elegida en Hoy (0 = la del plan)
    int estudioElegido = -1;             // asignatura elegida a mano en Hoy
    // Semana
    int semana = 0;                      // 0 = la actual
    std::vector<BloqueVisto> bloques;
    RECT rejilla = RECT();
    int horaInicio = 9 * 60, horaFin = 23 * 60;
    int arrastre = 0;                    // 0 nada, 1 mover, 2 cambiar la duracion
    int arrastreId = 0, arrastreAgarre = 0;
    bool arrastreMovido = false;
    POINT arrastreInicio = POINT();
    Bloque arrastrado;
    // Calendario
    int mes = 0;                         // meses desde el actual
    Fecha dia;                           // elegido
    // Notas
    int cuatri = 0;                      // 0 = todas
    std::map<std::pair<int, int>, double> simuladas;  // (asignatura, prueba) -> nota supuesta
    int simulando = -1;                  // examen cuyo deslizador se arrastra
    std::vector<std::pair<int, RECT> > deslizadores;  // prueba -> carril
    // Estadisticas
    int rango = -1;                      // 0 semana, 1 cuatro semanas, 2 cuatrimestre, 3 todo (-1 = sin elegir)
    Gdiplus::Bitmap* foto = NULL;
    std::string fotoRuta;
    std::wstring aviso;
    ULONGLONG avisoHasta = 0;
    bool avisoDeshacer = false;          // el aviso lleva el boton «Deshacer»
    bool avisoDicho = false;
    long hoy = 0;                        // para repintar al pasar de dia
};

// ------------------------------------------------------------------- ventana
extern const wchar_t* kClase;
LRESULT CALLBACK procPrincipal(HWND h, UINT msg, WPARAM wp, LPARAM lp);
Panel& estado();
void refrescar(bool releerResumen = false);
void irA(Seccion s, int asignatura = -1);
void aparienciaCambiada();               // tras cambiar de tema: fuentes y fondo nuevos
void avisar(const std::wstring& t, bool conDeshacer = false);  // unos segundos en la barra de titulo
void ejecutar(Panel* p, int accion, int dato);
bool cerrarSesionAlSalir();              // guarda el tiempo si hay un rato de estudio en marcha
void prepararFoto(Panel* p);

// ------------------------------------------------------------------- piezas
std::wstring num(double v, int decimales = 2);           // con coma
std::wstring necesita(double n);                          // redondeada hacia arriba: con menos no se llega
std::wstring cuentaAtras(long dias);                     // «hoy», «mañana», «en 5 días»
std::wstring diaLargo(const Fecha& f);                   // «martes, 22 de diciembre»
std::wstring diaCorto(const Fecha& f);                   // «mar 22 dic»
const wchar_t* nombreDia(int d);
std::wstring mayuscula(std::wstring t);                  // la primera letra
COLORREF colorDe(std::size_t asignatura);
COLORREF colorDeCodigo(const std::string& codigo);       // gris si no es de ninguna
COLORREF colorDias(long dias);                           // rojo, ambar o texto suave segun la prisa
double crecer(Panel* p);                                 // 0 -> 1 al entrar en una pantalla
void tarjeta(Panel* p, HDC dc, const RECT& r);
// Titulo de pantalla y subtitulo. Devuelve el alto; las acciones van a la derecha, desde x + w.
int cabeceraPantalla(Panel* p, HDC dc, Area a, const std::wstring& titulo, const std::wstring& sub, int derecha = 0);
// Titulo de tarjeta con un dato opcional a la derecha.
void tituloTarjeta(Panel* p, HDC dc, RECT r, const std::wstring& t, const std::wstring& dato = L"");
// Una cifra con su nombre encima y una aclaracion debajo (sin caja propia).
void cifraSuelta(Panel* p, HDC dc, int x, int y, int w, const std::wstring& valor, const std::wstring& nombre, const std::wstring& sub);
int anchoBoton(Panel* p, HDC dc, const std::wstring& t, bool conIcono = false);
void enlace(Panel* p, HDC dc, int derecha, int y, const std::wstring& t, int accion, int dato = 0);
// Pastilla con el codigo de la asignatura en su color. Devuelve su ancho.
int codigo(Panel* p, HDC dc, int x, int y, std::size_t asignatura);
// La barra de la nota: conseguido (color de la asignatura), en juego (tenue) y perdido (gris), de 0 a 10,
// con la marca del objetivo. `final` dibuja ademas la nota con la que acabaria (>= 0).
void barraNota(Panel* p, HDC dc, RECT r, std::size_t asignatura, double final = -1, bool marca = true);
void leyendaNota(Panel* p, HDC dc, int x, int y, std::size_t asignatura);
void vacio(Panel* p, HDC dc, RECT r, const std::wstring& titulo, const std::wstring& t);
void retrato(Panel* p, HDC dc, int cx, int cy, int radio);
void abrirMenu(Panel* p, POINT en, int de, const std::vector<OpcionMenu>& opciones);
void anadirPista(Panel* p, const RECT& r, const std::wstring& t);
void filaTarea(Panel* p, HDC dc, RECT r, const Tarea& t, bool conFecha = true);
std::wstring cuandoTarea(const Tarea& t);
bool objetivoCumplido(const Asignatura& a, double objetivo);
int sinPoner(const Asignatura& a);                       // pruebas ya hechas que esperan su nota
std::wstring faltanNotas(int n);                         // «Faltan 2 notas»

std::vector<Comando> comandosPanel(Estado* s);           // lo que se encuentra con Ctrl+F (GuiPanelBuscar.cpp)

// ------------------------------------------------------------------ pantallas
// Devuelven donde acaba el contenido.
int pintarHoy(Panel* p, HDC dc, Area a);
int pintarTareas(Panel* p, HDC dc, Area a);
int pintarSesion(Panel* p, HDC dc, Area a);
int pintarSemana(Panel* p, HDC dc, Area a);
int pintarMes(Panel* p, HDC dc, Area a);
int pintarAsignaturas(Panel* p, HDC dc, Area a);
int pintarFicha(Panel* p, HDC dc, Area a);
int pintarNotas(Panel* p, HDC dc, Area a);
int pintarEstadisticas(Panel* p, HDC dc, Area a);
int pintarPerfil(Panel* p, HDC dc, Area a);
int pintarTemas(Panel* p, HDC dc, Area a);

// true si la han atendido
bool semanaAccion(Panel* p, int accion, int dato);
bool notasAccion(Panel* p, int accion, int dato);
bool datosAccion(Panel* p, int accion, int dato);
bool semanaRaton(Panel* p, UINT msg, POINT pt);
bool notasRaton(Panel* p, UINT msg, POINT pt);

}  // namespace panel
