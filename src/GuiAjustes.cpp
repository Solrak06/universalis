// GuiAjustes.cpp - De los ajustes guardados al aspecto del programa. La pantalla de Ajustes esta en GuiPanelDatos.cpp.
#include "GuiAjustes.hpp"

#include <algorithm>

#include "Colores.hpp"
#include "Lis.hpp"

namespace ajustes {

namespace {

gui::Estilo estiloDe(const Ajustes& a) {
    gui::Estilo e;
    e.paleta = a.paleta;
    e.fuente = gui::aW(a.fuente);
    e.texto = a.tamTexto;
    e.esquinas = a.esquinas;
    e.fondo = a.fondo;
    e.cristal = a.cristal;
    e.animaciones = a.animaciones;
    e.barra = a.barra;
    e.contraste = a.contraste;
    e.anchura = a.anchura;
    e.pomodoro = a.pomodoro;
    e.descanso = a.descanso;
    e.musicaAlConcentrarse = a.musicaAlConcentrarse;
    e.campana = a.campana;
    e.respiracion = a.respiracion;
    e.objetivoDiario = a.objetivoDiario;
    e.efectosAmbiente = a.efectosAmbiente;
    return e;
}

}  // namespace

bool temaOscuroEfectivo(const Curso& curso) { return curso.ajustes.temaSistema ? gui::sistemaEnOscuro() : curso.temaOscuro; }

void aplicarApariencia(const Curso& curso) {
    gui::ponerEstilo(estiloDe(curso.ajustes));
    gui::ponerTema(temaOscuroEfectivo(curso), lis::colorDe(curso.ajustes.colorAcento), curso.ajustes.escalaInterfaz);
}

int estiloActual(const Curso& curso) {
    const Ajustes& a = curso.ajustes;
    const std::wstring letra = gui::aW(a.fuente);
    for (int i = 0; i < lis::numEstilos(); ++i) {
        const lis::EstiloDeSerie& e = lis::estiloDeSerie(i);
        if (temaOscuroEfectivo(curso) == e.oscuro && a.paleta == e.paleta && lis::colorDe(a.colorAcento) == lis::colorDe(e.acento) && a.esquinas == e.esquinas && a.fondo == e.fondo && a.cristal == e.cristal && a.barra == e.barra &&
            (letra == e.fuente || letra.empty()))  // sin letra: la del tema no esta instalada
            return i;
    }
    return -1;
}

void ponerEstiloDeSerie(Curso& curso, int i) {
    const lis::EstiloDeSerie& e = lis::estiloDeSerie(i);
    Ajustes& a = curso.ajustes;
    curso.temaOscuro = e.oscuro;
    a.temaSistema = false;
    a.paleta = e.paleta;
    a.colorAcento = e.acento;
    a.fuente = gui::aUtf8(e.fuente);
    a.esquinas = e.esquinas;
    a.fondo = e.fondo;
    a.cristal = e.cristal;
    a.barra = e.barra;
}

int estiloDeNombre(const std::wstring& nombre) {
    for (int i = 0; i < lis::numEstilos(); ++i)
        if (nombre == lis::estiloDeSerie(i).nombre) return i;
    return 0;
}

// Cada tema con su pareja de dia o de noche: la de la misma paleta. Sin ella, el de la casa.
int pareja(int i) {
    const lis::EstiloDeSerie& e = lis::estiloDeSerie(i);
    for (int k = 0; k < lis::numEstilos(); ++k)
        if (lis::estiloDeSerie(k).paleta == e.paleta && lis::estiloDeSerie(k).oscuro != e.oscuro) return k;
    return estiloDeNombre(e.oscuro ? L"Mediodía" : L"Observatorio");
}

bool alDia(Curso& curso) {
    const int i = estiloActual(curso);
    if (i < 0) return false;  // retocado a mano: se respeta
    const std::wstring n = lis::estiloDeSerie(i).nombre;
    if (n != L"Universalis" && n != L"Pizarra") return false;
    const bool sistema = curso.ajustes.temaSistema;
    ponerEstiloDeSerie(curso, estiloDeNombre(L"Observatorio"));
    curso.ajustes.temaSistema = sistema;
    return true;
}

}  // namespace ajustes
