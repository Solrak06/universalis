// Spotify.hpp - Conector con la aplicacion de escritorio de Spotify.
//
// No necesita cuenta de desarrollador ni claves: se conecta a la app de Spotify que ya
// tienes en el ordenador. La abre, abre listas (spotify:playlist:...), lee la cancion
// que suena del titulo de su ventana y la controla con las teclas multimedia
// (reproducir/pausar, siguiente, anterior). Funciona con cuentas gratuitas y Premium.
// Si la app no esta instalada, abre Spotify en el navegador.
#pragma once


#include "Gui.hpp"

#include <string>
#include <vector>

namespace spotify {

struct Estado {
    bool instalado = false;  // hay app de escritorio (protocolo spotify:)
    bool abierto = false;    // la app esta abierta
    bool sonando = false;    // su ventana muestra «Artista - Cancion»
    std::wstring cancion;
    std::wstring artista;
};

struct Lista {
    const wchar_t* nombre;
    const wchar_t* descripcion;
    const wchar_t* id;  // id de la lista en Spotify
};

Estado estado();  // se consulta como mucho una vez por segundo (barato al pintar)
const std::vector<Lista>& listas();

bool conectar(HWND padre);                 // abre la app (o la web)
bool abrirLista(HWND padre, std::size_t indice);
bool abrirEnlace(HWND padre, const std::wstring& enlace);  // https://open.spotify.com/... o spotify:...
std::wstring enlaceDelPortapapeles();      // vacio si no hay un enlace de Spotify copiado
bool traerAlFrente();                      // muestra la ventana de Spotify

void reproducirPausar();
void siguiente();
void anterior();

// Convierte un enlace de open.spotify.com en su URI spotify:tipo:id (vacio si no lo es).
std::wstring aUri(const std::wstring& enlace);

}  // namespace spotify
