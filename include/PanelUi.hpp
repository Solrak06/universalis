// PanelUi.hpp - Piezas internas de la ventana principal, compartidas por:
//   GuiPanel.cpp            el programa: menu, acciones, teclado y las piezas que se repiten
//   GuiPanelHoy.cpp         Hoy y Tareas
//   GuiPanelCarta.cpp       la carta del cuatrimestre: cada prueba, una estrella
//   GuiPanelFoco.cpp        el rato de estudio en marcha, tambien a pantalla completa
//   GuiPanelSemana.cpp      Semana (plan de estudio) y Calendario
//   GuiPanelNotas.cpp       Asignaturas, ficha de una asignatura y Notas
//   GuiPanelExpediente.cpp  Expediente
//   GuiPanelDatos.cpp       Estadisticas, Profesor, Perfil y Ajustes
//   GuiPanelBuscar.cpp      lo que se encuentra con Ctrl+F
//   Telefono.cpp            lo mismo, en pequeno, para el movil
//   GuiMain.cpp             datos, formularios y arranque (namespace app)
// La ventana, el menu, el buscador, los avisos y el teclado son los de lis/, la base que comparten los
// programas de LIS (lis/Lis.hpp).
#pragma once

#include "Lis.hpp"

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "Colores.hpp"
#include "Json.hpp"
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
void editarTarea(int id);                                 // 0 = una nueva, para el dia elegido
void nuevoBloque(const Fecha& dia, int inicio);
void editarBloque(int id);
void editarEvento(int id, const Fecha& dia);              // 0 = uno nuevo
void importarCalendario();                                // un .ics
void exportarCalendario();
void editarPerfil();
void elegirFoto();
void quitarFoto();
void editarPeriodos();
void apuntarSesion();                                     // tiempo estudiado sin el temporizador
void abrirProfesor(int asignatura);
void informe();
// Temario
void anadirTemas(int asignatura);                         // pegar una lista
void temasDeLaCarpeta(int asignatura);                    // los nombres de los archivos del temario
void renombrarTema(int asignatura, int tema);
// Expediente
void editarCursada(int i);                                // -1 = una nueva
void pegarExpediente();
void editarCarrera();                                     // creditos totales
// Ajustes
void aplicarTema();
void ponerTema(int estilo);
void cambiarModo();
void tamanoTexto(int paso);                               // -1, +1 o 0 (el normal)
void copiaDeSeguridad();
void abrirDatos();
void abrirCarpetaPrograma();
void accesosDirectos();
}  // namespace app

namespace panel {

using namespace lis;

enum Seccion {
    S_HOY, S_SEMANA, S_CALENDARIO, S_TAREAS, S_ASIGNATURAS, S_NOTAS, S_EXPEDIENTE, S_PROFESOR, S_ESTADISTICAS, S_PERFIL, S_AJUSTES,
    S_FICHA,   // una asignatura por dentro
    S_SESION   // estudiando
};

enum Pestana { F_NOTAS, F_TEMARIO, F_ASISTENCIA };

enum AccionPanel {
    P_PROFESOR = A_PROPIAS, P_INFORME, P_GUIA, P_GUARDAR, P_RECARGAR,
    // hoy y rato de estudio
    P_EMPEZAR, P_EMPEZAR_BLOQUE, P_PAUSA, P_TERMINAR, P_DESCARTAR_SESION, P_MINUTOS, P_BLOQUE_HECHO, P_ELEGIR_ESTUDIO, P_ELEGIDO,
    P_ENTERA, P_MUSICA, P_MUSICA_ES,
    // tareas
    P_TAREA, P_TAREA_EDITAR, P_TAREA_BORRAR, P_TAREA_ANADIR, P_TAREAS_LIMPIAR, P_EJEMPLO, P_TAREA_ESCRIBIR, P_TAREA_MENU, P_TAREA_MANANA,
    // semana y calendario
    P_REPARTIR, P_SEMANA_MOVER, P_BLOQUE_NUEVO, P_BLOQUE_MENU, P_BLOQUE_EDITAR, P_BLOQUE_BORRAR, P_VACIAR, P_MES_MOVER, P_DIA, P_NUEVO_EN_DIA,
    P_PRUEBA_EN_DIA, P_TAREA_EN_DIA, P_EVENTO_EN_DIA, P_REJILLA, P_EVENTO, P_EVENTO_BORRAR, P_ICS_MENU, P_ICS_IMPORTAR, P_ICS_EXPORTAR, P_ICS_QUITAR,
    // asignaturas y notas
    P_ASIG_NUEVA, P_ASIG_VER, P_ASIG_VOLVER, P_ASIG_MENU, P_ASIG_EDITAR, P_ASIG_DUPLICAR, P_ASIG_BORRAR, P_ASIG_ABIERTA_EDITAR, P_ASIG_ABIERTA_DUPLICAR, P_CARPETA,
    P_PRUEBA_NUEVA, P_PRUEBA_MENU, P_PRUEBA_EDITAR, P_PRUEBA_DUPLICAR, P_PRUEBA_BORRAR, P_NOTA, P_NOTA_QUITAR, P_NOTAS_TODAS,
    P_SIMULAR, P_SIMULAR_PASO, P_SIMULAR_LIMPIAR, P_CUATRI,  // PASO: medio punto con las flechas (dato * 2 + 1 = subir)
    P_FICHA, P_CORREO, P_ENLACE,
    P_ESTRELLA,                          // una prueba en la carta (dato = asignatura * 100 + prueba)
    // temario y asistencia
    P_TEMA_ANADIR, P_TEMAS_PEGAR, P_TEMAS_CARPETA, P_TEMA_BIEN, P_TEMA_MAL, P_TEMA_MENU, P_TEMA_NOMBRE, P_TEMA_OLVIDAR, P_TEMA_BORRAR, P_TEMA_SUBIR, P_TEMA_ESTUDIAR,
    P_FALTA, P_ASISTENCIA,
    // expediente
    P_CURSADA_NUEVA, P_CURSADA, P_CURSADA_MENU, P_CURSADA_BORRAR, P_CURSADAS_PEGAR, P_CARRERA, P_SUPUESTA, P_CERRAR_ASIG,
    // estadisticas, perfil y ajustes
    P_RANGO, P_APUNTAR, P_PERFIL_EDITAR, P_FOTO, P_FOTO_QUITAR, P_DIA_MAS, P_DIA_MENOS, P_HORA_ESTUDIO, P_OBJETIVO, P_OBJETIVO_DIA, P_PERIODOS,
    P_AJUSTES_EN, P_ESTILO, P_WINDOWS, P_CONTRASTE, P_LETRA, P_ESCALA, P_ANIMACIONES, P_LUNES, P_FINDE, P_AVISO, P_ORDENAR, P_CONFIRMAR,
    P_POMODORO, P_DESCANSO, P_CON_MUSICA, P_CAMPANA, P_RESPIRACION, P_EFECTOS, P_COPIA, P_DATOS, P_CARPETA_PROGRAMA, P_ACCESOS
};

enum Campos { C_TAREA = 1, C_TEMA };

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

struct Panel : lis::Programa {
    Estado ui;
    int asignatura = -1;                 // la de la ficha
    int pestana = F_NOTAS;
    enum { AJUSTES_ASPECTO, AJUSTES_ESTUDIO, AJUSTES_CALENDARIO, AJUSTES_DATOS, AJUSTES_AYUDA };
    int ajustesEn = AJUSTES_ASPECTO;
    js::Valor resumen;                   // datos/profesor/resumen.json
    SesionViva sesion;
    bool entera = false;                 // el rato de estudio, a pantalla completa
    LONG_PTR estiloVentana = 0;
    WINDOWPLACEMENT antesDeEntera = {};
    ULONGLONG ratonEn = 0;               // la ultima vez que se movio, para esconder los botones
    POINT ratonPt = POINT();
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
    int simulando = -1;                  // examen cuyo deslizador se arrastra (100 = la nota supuesta del expediente)
    std::vector<std::pair<int, RECT> > deslizadores;  // prueba -> carril
    double supuesta = 7;                 // la nota que se supone en lo que falta de carrera
    // Estadisticas
    int rango = -1;                      // 0 semana, 1 cuatro semanas, 2 cuatrimestre, 3 todo (-1 = sin elegir)
    Gdiplus::Bitmap* foto = NULL;
    std::string fotoRuta;
    long hoy = 0;                        // para repintar al pasar de dia
    // Capturas de las pantallas para las pruebas, con la ventana oculta
    std::wstring capturaEn, capturaVistas;
    int capturaPaso = 0;

    // --- lo que pide lis::Programa
    const wchar_t* nombre() const override { return L"Universalis"; }
    const wchar_t* letraPropia() const override { return L"Universalis Aula"; }
    const wchar_t* letraTitulos() const override { return L"Universalis Aula"; }
    std::vector<ItemLado> lado() const override;
    int contador(int sec) const override;
    int enMenu(int sec) const override;
    std::wstring nombreDe(int sec) const override;
    int pintar(HDC dc, Area a) override;
    int pintarEnBarra(HDC dc, RECT libre) override;
    bool pantallaEntera(HDC dc, RECT cliente) override;
    void ejecutar(int accion, int dato) override;
    void seccionCambiada() override;
    std::vector<Comando> comandos() override;
    void crear() override;
    bool tecla(WPARAM wp) override;
    bool campoTecla(int id, WPARAM wp) override;
    bool enTab(int accion, int dato) override;
    void campoCambia(int id) override;
    bool raton(UINT msg, POINT pt) override;
    void soltar(const std::vector<std::wstring>& rutas) override;
    bool recado(const std::wstring& t) override;
    bool hayMovil() const override { return true; }
    bool enMovil(EnMovil& e) override;    // Telefono.cpp
    bool marca(HDC dc, RECT r) override;
    void segundo() override;
    bool mensaje(UINT msg, WPARAM wp, LPARAM lp) override;
    void apariencia() override;
    bool cerrar() override;
    void colocacion(const WINDOWPLACEMENT& p) override;
    void pasoCaptura();
};

const UINT WM_RESUMEN = WM_APP + 41;     // el Profesor ha terminado de contar lo estudiado

// ------------------------------------------------------------------- ventana
Panel& estado();
void refrescar(bool releerResumen = false);
void irA(Seccion s, int asignatura = -1);
void avisar(const std::wstring& t, bool conDeshacer = false);  // unos segundos en la barra de titulo
void ejecutar(Panel* p, int accion, int dato);
void importarIcs(const std::wstring& ruta);

// ------------------------------------------------------------------- piezas
std::wstring num(double v, int decimales = 2);           // con coma
std::wstring metaCorta(double m);                        // «5» o «6,5»
std::wstring necesita(double n);                          // redondeada hacia arriba: con menos no se llega
std::wstring cuentaAtras(long dias);                     // «hoy», «mañana», «en 5 días»
std::wstring horas(int minutos);                         // «1 h 30 min»
COLORREF colorDe(std::size_t asignatura);
std::wstring tareaDeEjemplo();  // «memoria de ECO el viernes», con un codigo del curso
COLORREF colorDeCodigo(const std::string& codigo);       // gris si no es de ninguna
COLORREF colorDias(long dias);                           // rojo, ambar o texto suave segun la prisa
double crecer(Panel* p);                                 // 0 -> 1 al entrar en una pantalla
int anchoBoton(Panel* p, HDC dc, const std::wstring& t, bool conIcono = false);
// Titulo de pantalla y subtitulo. Devuelve el alto; las acciones van a la derecha, desde x + w.
int cabeceraPantalla(Panel* p, HDC dc, Area a, const std::wstring& titulo, const std::wstring& sub, int derecha = 0);
// Una cifra con su nombre encima y una aclaracion debajo (sin caja propia). Devuelve su alto.
int cifraSuelta(Panel* p, HDC dc, int x, int y, int w, const std::wstring& valor, const std::wstring& nombre, const std::wstring& sub);
// Una fila de cifras repartidas a lo ancho. Devuelve donde acaba.
struct Cifra {
    std::wstring valor, nombre, sub;
};
int filaCifras(Panel* p, HDC dc, int x, int y, int w, const std::vector<Cifra>& v);
// Punto de color y codigo de la asignatura. Devuelve su ancho.
int codigo(Panel* p, HDC dc, int x, int y, std::size_t asignatura);
// Fila de una lista plana: raya de color, titulo, detalle y un dato a la derecha.
struct Fila {
    std::wstring t, sub, dato;
    COLORREF c = CLR_INVALID, cDato = CLR_INVALID;
    int accion = 0, dato_ = 0;
    std::wstring leida;                  // lo que dice el lector de pantalla (vacio = todo junto)
};
const int ALTO_FILA = 56;
void fila(Panel* p, HDC dc, int x, int y, int w, const Fila& f, int derecha = 0);  // derecha: hueco que se deja para un boton
// Boton de tres puntos.
void puntos(Panel* p, HDC dc, int cx, int cy, int accion, int dato, const std::wstring& de);
void flecha(Panel* p, HDC dc, RECT r, int accion, int dato, const std::wstring& t);
// La barra de la nota: conseguido (color de la asignatura), en juego (tenue) y perdido (gris), de 0 a 10,
// con la marca del objetivo. `final` dibuja ademas la nota con la que acabaria (>= 0).
void barraNota(Panel* p, HDC dc, RECT r, std::size_t asignatura, double final = -1, bool marca = true);
void leyendaNota(Panel* p, HDC dc, int x, int y, std::size_t asignatura);
int nada(Panel* p, HDC dc, Area a, const std::wstring& titulo, const std::wstring& t, const std::wstring& hacer = L"", int accion = 0);
void retrato(Panel* p, HDC dc, int cx, int cy, int radio);
void filaTarea(Panel* p, HDC dc, RECT r, const Tarea& t, bool conFecha = true);
int campoTarea(Panel* p, HDC dc, int x, int y, int w);   // el campo de escribir tareas; devuelve su alto
std::wstring cuandoTarea(const Tarea& t);
bool objetivoCumplido(const Asignatura& a, double objetivo);
int sinPoner(const Asignatura& a);                       // pruebas ya hechas que esperan su nota
std::wstring faltanNotas(int n);                         // «Faltan 2 notas»
std::vector<std::wstring> ejemplosTarea();
// La carta del cuatrimestre. Devuelve donde acaba (y = a.y si no hay nada que dibujar).
int pintarCarta(Panel* p, HDC dc, Area a, int alto);
// Lo que se propone estudiar ahora, con lo que se haya elegido a mano.
struct Actual {
    plan::Siguiente s;
    int minutos = 60;
};
Actual propuesta(Panel* p);
std::wstring reloj(Panel* p);
void empezarSesion(Panel* p, const std::string& asignatura, const std::string& que, int minutos, int bloque);
void acabarSesion(Panel* p, bool completa);              // apunta el tiempo y marca el bloque si se ha hecho casi entero
void ponerEntera(Panel* p, bool si);

// ------------------------------------------------------------------ pantallas
// Devuelven donde acaba el contenido.
int pintarHoy(Panel* p, HDC dc, Area a);
int pintarTareas(Panel* p, HDC dc, Area a);
int pintarSesion(Panel* p, HDC dc, Area a);
void pintarEntera(Panel* p, HDC dc, RECT cliente);
int pintarSemana(Panel* p, HDC dc, Area a);
int pintarMes(Panel* p, HDC dc, Area a);
int pintarAsignaturas(Panel* p, HDC dc, Area a);
int pintarFicha(Panel* p, HDC dc, Area a);
int pintarNotas(Panel* p, HDC dc, Area a);
int pintarExpediente(Panel* p, HDC dc, Area a);
int pintarProfesor(Panel* p, HDC dc, Area a);
int pintarEstadisticas(Panel* p, HDC dc, Area a);
int pintarPerfil(Panel* p, HDC dc, Area a);
int pintarAjustes(Panel* p, HDC dc, Area a);

// true si la han atendido
bool hoyAccion(Panel* p, int accion, int dato);
bool semanaAccion(Panel* p, int accion, int dato);
bool notasAccion(Panel* p, int accion, int dato);
bool expedienteAccion(Panel* p, int accion, int dato);
bool datosAccion(Panel* p, int accion, int dato);
bool semanaRaton(Panel* p, UINT msg, POINT pt);
bool notasRaton(Panel* p, UINT msg, POINT pt);

}  // namespace panel
