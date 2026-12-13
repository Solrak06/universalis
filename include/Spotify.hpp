// Spotify.hpp - Conector con Spotify.
//
// Dos niveles:
//  1. Sin configurar nada: se conecta a la app de escritorio de Spotify que ya tienes en el
//     ordenador. La abre, abre listas (spotify:playlist:...), lee la cancion que suena del
//     titulo de su ventana y la controla con las teclas multimedia. Las listas se abren, pero
//     hay que darle a reproducir en Spotify.
//  2. Con la cuenta conectada (API web oficial, hace falta Premium): las listas suenan al
//     pulsarlas, el volumen se controla desde Universalis y el estado llega de Spotify.
//     La conexion usa OAuth con PKCE: el navegador pide permiso, Spotify vuelve a
//     http://127.0.0.1:8888/callback (un servidor de un solo uso en este ordenador) y la
//     clave de refresco se guarda en datos/spotify.json. No hay servidores intermedios.
#pragma once

#include "Gui.hpp"

#include <string>
#include <vector>

namespace spotify {

extern const wchar_t* const kRedireccion;  // http://127.0.0.1:8888/callback

struct Estado {
    bool instalado = false;  // hay app de escritorio (protocolo spotify:)
    bool abierto = false;    // la app esta abierta
    bool abriendo = false;   // se acaba de pedir que se abra y aun no ha salido (tarda unos segundos)
    bool sonando = false;
    std::wstring cancion;
    std::wstring artista;
    // Cuenta conectada (API web)
    bool cuenta = false;         // hay cuenta conectada
    bool conectando = false;     // esperando a que aceptes en el navegador
    std::wstring errorCuenta;    // ultimo problema con la cuenta (vacio = ninguno)
    int volumen = -1;            // 0-100, -1 si no se sabe
    std::wstring dispositivo;    // donde suena («LAPTOP-…»)
};

struct Lista {
    const wchar_t* nombre;
    const wchar_t* descripcion;
    const wchar_t* id;  // id de la lista en Spotify
};

Estado estado();  // barato: la app se mira como mucho una vez por segundo; la cuenta, en segundo plano
const std::vector<Lista>& listas();

bool conectar(HWND padre);                 // abre la app (o la web)
bool abrirLista(HWND padre, std::size_t indice);   // con cuenta: suena ya; sin ella: se abre
bool abrirEnlace(HWND padre, const std::wstring& enlace);  // https://open.spotify.com/... o spotify:...
std::wstring enlaceDelPortapapeles();      // vacio si no hay un enlace de Spotify copiado
bool traerAlFrente();                      // muestra la ventana de Spotify

void reproducirPausar();
void siguiente();
void anterior();
void ponerVolumen(int v);                  // solo con cuenta conectada

// Cuenta (API web)
std::wstring clienteGuardado();                               // Client ID guardado
bool conectarCuenta(HWND padre, const std::wstring& clienteId);  // abre el navegador para dar permiso
void desconectarCuenta();

// Convierte un enlace de open.spotify.com en su URI spotify:tipo:id (vacio si no lo es).
std::wstring aUri(const std::wstring& enlace);

}  // namespace spotify
