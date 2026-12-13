// Spotify.cpp - Conector con Spotify (ver Spotify.hpp).
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

#include "Spotify.hpp"

#include <bcrypt.h>
#include <shellapi.h>
#include <winhttp.h>

#include <algorithm>
#include <cstdio>
#include <cwctype>
#include <ctime>

#include "Json.hpp"
#include "Rutas.hpp"

namespace spotify {

const wchar_t* const kRedireccion = L"http://127.0.0.1:8888/callback";

namespace {

const unsigned short kPuerto = 8888;
const char* kRedireccionA = "http://127.0.0.1:8888/callback";
const char* kPermisos = "user-read-playback-state user-modify-playback-state user-read-currently-playing";

// =================================================================== app de escritorio

struct Busqueda {
    HWND ventana = NULL;
    std::wstring titulo;
};

bool esSpotify(DWORD pid) {
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) return false;
    wchar_t ruta[MAX_PATH * 2];
    DWORD n = MAX_PATH * 2;
    bool si = false;
    if (QueryFullProcessImageNameW(p, 0, ruta, &n)) {
        std::wstring r(ruta, n);
        std::size_t barra = r.find_last_of(L"\\/");
        std::wstring nombre = barra == std::wstring::npos ? r : r.substr(barra + 1);
        si = lstrcmpiW(nombre.c_str(), L"Spotify.exe") == 0;
    }
    CloseHandle(p);
    return si;
}

BOOL CALLBACK porVentana(HWND h, LPARAM lp) {
    Busqueda* b = reinterpret_cast<Busqueda*>(lp);
    if (GetWindow(h, GW_OWNER) != NULL) return TRUE;
    int largo = GetWindowTextLengthW(h);
    if (largo <= 0) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (!pid || !esSpotify(pid)) return TRUE;
    std::wstring t((std::size_t)largo + 1, L'\0');
    GetWindowTextW(h, &t[0], largo + 1);
    t.resize((std::size_t)largo);
    if (t.find(L"IME") != std::wstring::npos || t.find(L"MSCTF") != std::wstring::npos) return TRUE;
    if (!b->ventana || IsWindowVisible(h)) {
        b->ventana = h;
        b->titulo = t;
    }
    return IsWindowVisible(h) ? FALSE : TRUE;
}

Busqueda buscarVentana() {
    Busqueda b;
    EnumWindows(porVentana, reinterpret_cast<LPARAM>(&b));
    return b;
}

bool hayProtocolo() {
    HKEY k = NULL;
    if (RegOpenKeyExW(HKEY_CLASSES_ROOT, L"spotify\\shell\\open\\command", 0, KEY_READ, &k) == ERROR_SUCCESS) {
        RegCloseKey(k);
        return true;
    }
    return false;
}

ULONGLONG g_abriendoHasta = 0;  // mientras, el panel dice «Abriendo Spotify…»

bool abrir(HWND padre, const std::wstring& que) {
    HINSTANCE r = ShellExecuteW(padre, L"open", que.c_str(), NULL, NULL, SW_SHOWNORMAL);
    bool ok = (INT_PTR)r > 32;
    if (ok && que.rfind(L"spotify:", 0) == 0) g_abriendoHasta = GetTickCount64() + 30000;
    return ok;
}

// La orden va directa a la ventana de Spotify (WM_APPCOMMAND): asi no la recoge otro reproductor
// (una pestaña de YouTube, por ejemplo). Sin ventana, se usa la tecla multimedia del sistema.
bool ordenVentana(int comando);

void tecla(BYTE vk) {
    INPUT e[2];
    ZeroMemory(e, sizeof(e));
    e[0].type = e[1].type = INPUT_KEYBOARD;
    e[0].ki.wVk = e[1].ki.wVk = vk;
    e[0].ki.dwFlags = KEYEVENTF_EXTENDEDKEY;
    e[1].ki.dwFlags = KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP;
    SendInput(2, e, sizeof(INPUT));
}

bool ordenVentana(int comando) {
    Busqueda b = buscarVentana();
    if (!b.ventana) return false;
    DWORD_PTR r = 0;
    return SendMessageTimeoutW(b.ventana, WM_APPCOMMAND, (WPARAM)b.ventana, MAKELPARAM(0, comando), SMTO_ABORTIFHUNG,
                               500, &r) != 0;
}

std::wstring aW(const std::string& s) { return gui::aW(s); }
std::string aU(const std::wstring& s) { return gui::aUtf8(s); }

// =================================================================== estado compartido

CRITICAL_SECTION g_cs;
bool g_csLista = false;
void bloquear() {
    if (!g_csLista) {
        InitializeCriticalSection(&g_cs);
        g_csLista = true;
    }
    EnterCriticalSection(&g_cs);
}
void soltar() { LeaveCriticalSection(&g_cs); }

struct Cuenta {
    std::string cliente, acceso, refresco;
    time_t caduca = 0;
    bool conectando = false;
    std::wstring error;
    // Ultimo estado leido de la API
    bool leido = false;
    ULONGLONG leidoEn = 0;
    bool sonando = false;
    std::wstring cancion, artista, dispositivo;
    int volumen = -1;
    ULONGLONG pedidoEn = 0;  // la ultima vez que alguien miro el estado (el sondeo para si nadie mira)
    bool hiloVivo = false;
    bool cargada = false;
};
Cuenta g_cuenta;

Estado g_cache;
ULONGLONG g_cacheEn = 0;
int g_instalado = -1;

std::string rutaCuenta() {
    return rutas::unir(rutas::unir(rutas::directorioDelEjecutable(), "datos"), "spotify.json");
}

void guardarCuenta() {  // con el bloqueo puesto
    js::Valor v = js::Valor::objeto();
    v["cliente"] = js::Valor(g_cuenta.cliente);
    v["refresco"] = js::Valor(g_cuenta.refresco);
    std::string texto = v.volcar(2) + "\n";
    FILE* f = _wfopen(aW(rutaCuenta()).c_str(), L"wb");
    if (!f) return;
    fwrite(texto.data(), 1, texto.size(), f);
    fclose(f);
}

void cargarCuenta() {  // con el bloqueo puesto
    if (g_cuenta.cargada) return;
    g_cuenta.cargada = true;
    FILE* f = _wfopen(aW(rutaCuenta()).c_str(), L"rb");
    if (!f) return;
    std::string texto;
    char b[1024];
    std::size_t n;
    while ((n = fread(b, 1, sizeof(b), f)) > 0) texto.append(b, n);
    fclose(f);
    js::Valor v;
    std::string error;
    if (!js::Valor::parsear(texto, v, error)) return;
    g_cuenta.cliente = v["cliente"].comoCadena();
    g_cuenta.refresco = v["refresco"].comoCadena();
}

// =================================================================== HTTP (WinHTTP)

struct Respuesta {
    int codigo = 0;
    std::string cuerpo;
};

Respuesta https(const wchar_t* metodo, const wchar_t* host, const std::wstring& ruta, const std::wstring& cabeceras,
                const std::string& cuerpo) {
    Respuesta r;
    HINTERNET s = WinHttpOpen(L"Universalis/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
                              WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) return r;
    WinHttpSetTimeouts(s, 8000, 8000, 10000, 10000);
    HINTERNET c = WinHttpConnect(s, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET q = c ? WinHttpOpenRequest(c, metodo, ruta.c_str(), NULL, WINHTTP_NO_REFERER,
                                         WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)
                    : NULL;
    if (q && WinHttpSendRequest(q, cabeceras.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : cabeceras.c_str(),
                                cabeceras.empty() ? 0 : (DWORD)-1L, cuerpo.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)cuerpo.data(),
                                (DWORD)cuerpo.size(), (DWORD)cuerpo.size(), 0) &&
        WinHttpReceiveResponse(q, NULL)) {
        DWORD codigo = 0, tam = sizeof(codigo);
        WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                            &codigo, &tam, WINHTTP_NO_HEADER_INDEX);
        r.codigo = (int)codigo;
        DWORD disponible = 0;
        while (WinHttpQueryDataAvailable(q, &disponible) && disponible > 0) {
            std::string trozo(disponible, '\0');
            DWORD leidos = 0;
            if (!WinHttpReadData(q, &trozo[0], disponible, &leidos) || leidos == 0) break;
            r.cuerpo.append(trozo.data(), leidos);
        }
    }
    if (q) WinHttpCloseHandle(q);
    if (c) WinHttpCloseHandle(c);
    WinHttpCloseHandle(s);
    return r;
}

std::string codificar(const std::string& t) {
    static const char* hex = "0123456789ABCDEF";
    std::string r;
    for (unsigned char c : t) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') r += (char)c;
        else {
            r += '%';
            r += hex[c >> 4];
            r += hex[c & 15];
        }
    }
    return r;
}

std::string base64url(const unsigned char* d, std::size_t n) {
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string r;
    for (std::size_t i = 0; i < n; i += 3) {
        unsigned v = d[i] << 16 | (i + 1 < n ? d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        r += t[(v >> 18) & 63];
        r += t[(v >> 12) & 63];
        if (i + 1 < n) r += t[(v >> 6) & 63];
        if (i + 2 < n) r += t[v & 63];
    }
    return r;
}

bool aleatorio(unsigned char* d, ULONG n) {
    return BCryptGenRandom(NULL, d, n, BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
}

bool sha256(const std::string& t, unsigned char salida[32]) {
    BCRYPT_ALG_HANDLE alg = NULL;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) != 0) return false;
    BCRYPT_HASH_HANDLE h = NULL;
    bool ok = BCryptCreateHash(alg, &h, NULL, 0, NULL, 0, 0) == 0 &&
              BCryptHashData(h, (PUCHAR)t.data(), (ULONG)t.size(), 0) == 0 && BCryptFinishHash(h, salida, 32, 0) == 0;
    if (h) BCryptDestroyHash(h);
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

// Pide (o renueva) el token. Sin bloqueo puesto: hace la llamada fuera y luego guarda.
bool pedirToken(const std::string& formulario) {
    Respuesta r = https(L"POST", L"accounts.spotify.com", L"/api/token",
                        L"Content-Type: application/x-www-form-urlencoded\r\n", formulario);
    js::Valor v;
    std::string error;
    if (r.codigo != 200 || !js::Valor::parsear(r.cuerpo, v, error)) {
        bloquear();
        std::string detalle;
        if (js::Valor::parsear(r.cuerpo, v, error)) detalle = v["error_description"].comoCadena(v["error"].comoCadena());
        if (r.codigo == 0) g_cuenta.error = L"Sin conexión con Spotify";
        else if (detalle.find("client") != std::string::npos || detalle.find("Client") != std::string::npos)
            g_cuenta.error = L"Spotify no reconoce ese Client ID: revísalo y vuelve a conectar";
        else if (detalle.find("redirect") != std::string::npos)
            g_cuenta.error = L"Falta la Redirect URI en tu app de Spotify (http://127.0.0.1:8888/callback)";
        else g_cuenta.error = L"Spotify no ha dado permiso (" + aW(detalle) + L")";
        if (r.codigo == 400 && detalle.find("revoked") != std::string::npos) g_cuenta.refresco.clear();
        soltar();
        return false;
    }
    bloquear();
    g_cuenta.acceso = v["access_token"].comoCadena();
    if (!v["refresh_token"].comoCadena().empty()) g_cuenta.refresco = v["refresh_token"].comoCadena();
    g_cuenta.caduca = time(nullptr) + v["expires_in"].comoEntero(3600) - 60;
    g_cuenta.error.clear();
    guardarCuenta();
    soltar();
    return true;
}

bool asegurarToken() {
    bloquear();
    cargarCuenta();
    bool vale = !g_cuenta.acceso.empty() && time(nullptr) < g_cuenta.caduca;
    std::string refresco = g_cuenta.refresco, cliente = g_cuenta.cliente;
    soltar();
    if (vale) return true;
    if (refresco.empty() || cliente.empty()) return false;
    return pedirToken("grant_type=refresh_token&refresh_token=" + codificar(refresco) + "&client_id=" + codificar(cliente));
}

// Llamada a la API web con el token (lo renueva una vez si ha caducado).
Respuesta api(const wchar_t* metodo, const std::wstring& ruta, const std::string& cuerpo = "") {
    for (int intento = 0; intento < 2; ++intento) {
        if (!asegurarToken()) return Respuesta();
        bloquear();
        std::wstring cab = L"Authorization: Bearer " + aW(g_cuenta.acceso) + L"\r\n";
        soltar();
        if (!cuerpo.empty() || wcscmp(metodo, L"GET") != 0) cab += L"Content-Type: application/json\r\n";
        Respuesta r = https(metodo, L"api.spotify.com", ruta, cab, cuerpo);
        if (r.codigo == 401 && intento == 0) {
            bloquear();
            g_cuenta.acceso.clear();
            soltar();
            continue;
        }
        return r;
    }
    return Respuesta();
}

bool hayCuenta() {
    bloquear();
    cargarCuenta();
    bool si = !g_cuenta.refresco.empty() && !g_cuenta.cliente.empty();
    soltar();
    return si;
}

// --- Lectura del reproductor (en un hilo: nunca en el hilo de la ventana)
void leerReproductor() {
    Respuesta r = api(L"GET", L"/v1/me/player");
    bloquear();
    g_cuenta.leido = r.codigo == 200 || r.codigo == 204;
    g_cuenta.leidoEn = GetTickCount64();
    if (r.codigo == 204) {  // nada abierto en ningun dispositivo
        g_cuenta.sonando = false;
        g_cuenta.cancion.clear();
        g_cuenta.artista.clear();
        g_cuenta.dispositivo.clear();
        g_cuenta.volumen = -1;
    } else if (r.codigo == 200) {
        js::Valor v;
        std::string error;
        if (js::Valor::parsear(r.cuerpo, v, error)) {
            g_cuenta.sonando = v["is_playing"].comoBool();
            const js::Valor& item = v["item"];
            g_cuenta.cancion = aW(item["name"].comoCadena());
            std::string artistas;
            const js::Valor& lista = item.contiene("artists") ? item["artists"] : item["show"]["publisher"];
            for (std::size_t i = 0; i < lista.tam() && i < 3; ++i)
                artistas += (i ? ", " : "") + lista[i]["name"].comoCadena();
            g_cuenta.artista = aW(artistas);
            g_cuenta.dispositivo = aW(v["device"]["name"].comoCadena());
            g_cuenta.volumen = v["device"]["volume_percent"].esNulo() ? -1 : v["device"]["volume_percent"].comoEntero(-1);
        }
    }
    soltar();
}

DWORD WINAPI hiloSondeo(LPVOID) {
    for (;;) {
        bloquear();
        bool seguir = GetTickCount64() - g_cuenta.pedidoEn < 6000 && !g_cuenta.refresco.empty();
        if (!seguir) g_cuenta.hiloVivo = false;
        soltar();
        if (!seguir) return 0;
        leerReproductor();
        Sleep(1500);
    }
}

void despertarSondeo() {  // con el bloqueo puesto
    g_cuenta.pedidoEn = GetTickCount64();
    if (!g_cuenta.hiloVivo && !g_cuenta.refresco.empty()) {
        g_cuenta.hiloVivo = true;
        HANDLE h = CreateThread(NULL, 0, hiloSondeo, NULL, 0, NULL);
        if (h) CloseHandle(h);
        else g_cuenta.hiloVivo = false;
    }
}

// --- Ordenes al reproductor: en su propio hilo
struct Orden {
    std::wstring metodo, ruta;
    std::string cuerpo;
    bool reproducirContexto = false;
};

// Elige un dispositivo donde sonar: el activo, o este ordenador, o el primero.
std::string elegirDispositivo() {
    Respuesta r = api(L"GET", L"/v1/me/player/devices");
    js::Valor v;
    std::string error;
    if (r.codigo != 200 || !js::Valor::parsear(r.cuerpo, v, error)) return "";
    const js::Valor& ds = v["devices"];
    std::string elegido;
    for (std::size_t i = 0; i < ds.tam(); ++i) {
        if (ds[i]["is_active"].comoBool()) return ds[i]["id"].comoCadena();
        if (elegido.empty() || ds[i]["type"].comoCadena() == "Computer") elegido = ds[i]["id"].comoCadena();
    }
    return elegido;
}

DWORD WINAPI hiloOrden(LPVOID p) {
    Orden* o = static_cast<Orden*>(p);
    Respuesta r = api(o->metodo.c_str(), o->ruta, o->cuerpo);
    if (r.codigo == 404) {
        // Ningun dispositivo activo: se elige uno (abriendo la app si hace falta) y se repite
        std::string id = elegirDispositivo();
        if (id.empty() && hayProtocolo()) {
            ShellExecuteW(NULL, L"open", L"spotify:", NULL, NULL, SW_SHOWMINNOACTIVE);
            for (int i = 0; i < 12 && id.empty(); ++i) {
                Sleep(1000);
                id = elegirDispositivo();
            }
        }
        if (!id.empty()) {
            std::wstring ruta = o->ruta + (o->ruta.find(L'?') == std::wstring::npos ? L"?" : L"&") + L"device_id=" + aW(id);
            r = api(o->metodo.c_str(), ruta, o->cuerpo);
        }
    }
    bloquear();
    if (r.codigo == 403) g_cuenta.error = L"Spotify no deja controlar la música desde fuera sin Premium";
    else if (r.codigo == 404) g_cuenta.error = L"Abre Spotify en algún dispositivo y vuelve a probar";
    else if (r.codigo >= 200 && r.codigo < 300) g_cuenta.error.clear();
    soltar();
    Sleep(350);  // que Spotify haya cambiado antes de volver a leer
    leerReproductor();
    delete o;
    return 0;
}

void enviarOrden(const wchar_t* metodo, const std::wstring& ruta, const std::string& cuerpo = "") {
    Orden* o = new Orden{metodo, ruta, cuerpo};
    bloquear();
    despertarSondeo();
    soltar();
    HANDLE h = CreateThread(NULL, 0, hiloOrden, o, 0, NULL);
    if (h) CloseHandle(h);
    else delete o;
}

// --- Conexion de la cuenta: servidor de un solo uso en 127.0.0.1:8888
struct Conexion {
    std::string cliente, verificador, estado;
};

void responderNavegador(SOCKET s, bool bien, const std::string& texto) {
    std::string html = "<!doctype html><html lang=\"es\"><meta charset=\"utf-8\"><title>Universalis</title>"
                       "<body style=\"font-family:Segoe UI,sans-serif;background:#12131a;color:#e8eaf2;display:flex;"
                       "align-items:center;justify-content:center;height:100vh;margin:0\"><div style=\"text-align:center\">"
                       "<div style=\"font-size:48px\">" + std::string(bien ? "&#10003;" : "&#9888;") + "</div><h2>" + texto +
                       "</h2><p style=\"color:#9aa0b4\">Ya puedes cerrar esta pestaña y volver a Universalis.</p></div></body></html>";
    std::string resp = "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\nContent-Length: " +
                       std::to_string(html.size()) + "\r\n\r\n" + html;
    send(s, resp.data(), (int)resp.size(), 0);
}

std::string parametro(const std::string& consulta, const std::string& nombre) {
    std::size_t p = 0;
    while (p < consulta.size()) {
        std::size_t fin = consulta.find('&', p);
        if (fin == std::string::npos) fin = consulta.size();
        std::string par = consulta.substr(p, fin - p);
        std::size_t igual = par.find('=');
        if (igual != std::string::npos && par.substr(0, igual) == nombre) return par.substr(igual + 1);
        p = fin + 1;
    }
    return "";
}

DWORD WINAPI hiloConexion(LPVOID p) {
    Conexion* c = static_cast<Conexion*>(p);
    std::wstring error;
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    SOCKET escucha = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in dir = {};
    dir.sin_family = AF_INET;
    dir.sin_port = htons(kPuerto);
    dir.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    std::string codigo;
    if (escucha == INVALID_SOCKET || bind(escucha, (sockaddr*)&dir, sizeof(dir)) != 0 || listen(escucha, 4) != 0) {
        error = L"El puerto 8888 está ocupado por otro programa";
    } else {
        ULONGLONG inicio = GetTickCount64();
        while (codigo.empty() && error.empty() && GetTickCount64() - inicio < 240000) {
            fd_set fds;
            FD_ZERO(&fds);
            FD_SET(escucha, &fds);
            timeval espera = {1, 0};
            if (select(0, &fds, NULL, NULL, &espera) <= 0) continue;
            SOCKET s = accept(escucha, NULL, NULL);
            if (s == INVALID_SOCKET) continue;
            // Los navegadores abren conexiones de precarga que no envian nada: no esperar por ellas
            DWORD limite = 2500;
            setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&limite, sizeof(limite));
            std::string pet;
            char buf[4096];
            while (pet.find("\r\n") == std::string::npos && pet.size() < 16384) {
                int n = recv(s, buf, sizeof(buf), 0);
                if (n <= 0) break;
                pet.append(buf, (std::size_t)n);
            }
            std::size_t a = pet.find("GET /callback?"), b = pet.find(' ', a + 5);
            if (a == std::string::npos || b == std::string::npos) {  // favicon u otra cosa
                closesocket(s);
                continue;
            }
            std::string consulta = pet.substr(a + 14, b - a - 14);
            if (parametro(consulta, "state") != c->estado) {
                responderNavegador(s, false, "Respuesta de Spotify no esperada");
                error = L"La respuesta de Spotify no coincide; vuelve a probar";
            } else if (!parametro(consulta, "error").empty()) {
                responderNavegador(s, false, "No has dado permiso a Universalis");
                error = L"No has dado permiso en Spotify";
            } else {
                codigo = parametro(consulta, "code");
                responderNavegador(s, true, "Spotify conectado con Universalis");
            }
            closesocket(s);
        }
        if (codigo.empty() && error.empty()) error = L"Se ha acabado el tiempo para aceptar en el navegador";
    }
    if (escucha != INVALID_SOCKET) closesocket(escucha);
    WSACleanup();
    if (!codigo.empty()) {
        bloquear();
        g_cuenta.cliente = c->cliente;
        soltar();
        if (pedirToken("grant_type=authorization_code&code=" + codificar(codigo) + "&redirect_uri=" +
                       codificar(kRedireccionA) + "&client_id=" + codificar(c->cliente) + "&code_verifier=" +
                       codificar(c->verificador))) {
            leerReproductor();
        }
    }
    bloquear();
    g_cuenta.conectando = false;
    if (!error.empty()) g_cuenta.error = error;
    if (!g_cuenta.refresco.empty()) despertarSondeo();
    soltar();
    delete c;
    return 0;
}

}  // namespace

// =================================================================== API publica

Estado estado() {
    ULONGLONG ahora = GetTickCount64();
    Estado e;
    if (g_cacheEn && ahora - g_cacheEn < 1000) {
        e = g_cache;
    } else {
        g_cacheEn = ahora;
        if (g_instalado < 0) g_instalado = hayProtocolo() ? 1 : 0;
        e.instalado = g_instalado == 1;
        Busqueda b = buscarVentana();
        e.abierto = b.ventana != NULL;
        if (e.abierto) g_abriendoHasta = 0;
        e.abriendo = !e.abierto && ahora < g_abriendoHasta;
        if (e.abierto) {
            // Pausada: «Spotify», «Spotify Free» o «Spotify Premium». Sonando: «Artista - Cancion».
            const std::wstring& t = b.titulo;
            std::size_t guion = t.find(L" - ");
            if (t.rfind(L"Spotify", 0) != 0 && guion != std::wstring::npos) {
                e.sonando = true;
                e.artista = t.substr(0, guion);
                e.cancion = t.substr(guion + 3);
            } else if (t.rfind(L"Spotify", 0) != 0 && !t.empty()) {
                e.sonando = true;  // anuncios o podcasts sin guion
                e.cancion = t;
            }
        }
        g_cache = e;
    }
    // Con la cuenta conectada, lo que dice Spotify manda (sirve aunque suene en el movil)
    bloquear();
    cargarCuenta();
    e.cuenta = !g_cuenta.refresco.empty() && !g_cuenta.cliente.empty();
    e.conectando = g_cuenta.conectando;
    e.errorCuenta = g_cuenta.error;
    if (e.cuenta) {
        despertarSondeo();
        if (g_cuenta.leido && ahora - g_cuenta.leidoEn < 8000) {
            e.sonando = g_cuenta.sonando;
            if (!g_cuenta.cancion.empty()) {
                e.cancion = g_cuenta.cancion;
                e.artista = g_cuenta.artista;
            }
            e.volumen = g_cuenta.volumen;
            e.dispositivo = g_cuenta.dispositivo;
            if (!g_cuenta.dispositivo.empty()) e.abierto = true;
        }
    }
    soltar();
    return e;
}

const std::vector<Lista>& listas() {
    static const std::vector<Lista> l = {
        {L"Deep Focus", L"Ambiental para concentrarte", L"37i9dQZF1DWZeKCadgRdKQ"},
        {L"Lofi Beats", L"Ritmos lofi tranquilos", L"37i9dQZF1DWWQRwui0ExPn"},
        {L"Peaceful Piano", L"Piano suave y relajado", L"37i9dQZF1DX4sWSpwq3LiO"},
        {L"Instrumental Study", L"Instrumental para estudiar", L"37i9dQZF1DX9sIqqvKsjG8"},
        {L"Brain Food", L"Electrónica suave", L"37i9dQZF1DWXLeA8Omikj7"},
        {L"Jazz in the Background", L"Jazz de fondo", L"37i9dQZF1DWV7EzJMK2FUI"},
    };
    return l;
}

bool conectar(HWND padre) {
    g_cacheEn = 0;
    if (estado().abierto && buscarVentana().ventana) return traerAlFrente();
    if (g_instalado == 1) return abrir(padre, L"spotify:");
    return abrir(padre, L"https://open.spotify.com/");
}

std::wstring aUri(const std::wstring& enlace) {
    std::wstring e = enlace;
    while (!e.empty() && iswspace(e.back())) e.pop_back();
    while (!e.empty() && iswspace(e.front())) e.erase(e.begin());
    if (e.rfind(L"spotify:", 0) == 0) return e;
    std::size_t p = e.find(L"open.spotify.com/");
    if (p == std::wstring::npos) return L"";
    std::wstring resto = e.substr(p + 17);
    std::size_t q = resto.find_first_of(L"?#");
    if (q != std::wstring::npos) resto = resto.substr(0, q);
    if (resto.rfind(L"intl-", 0) == 0) {  // prefijo de idioma (intl-es/)
        std::size_t b = resto.find(L'/');
        if (b == std::wstring::npos) return L"";
        resto = resto.substr(b + 1);
    }
    std::size_t b = resto.find(L'/');
    if (b == std::wstring::npos) return L"";
    std::wstring tipo = resto.substr(0, b), id = resto.substr(b + 1);
    std::size_t fin = id.find(L'/');
    if (fin != std::wstring::npos) id = id.substr(0, fin);
    static const wchar_t* tipos[] = {L"playlist", L"album", L"track", L"artist", L"show", L"episode"};
    bool valido = false;
    for (const wchar_t* t : tipos) valido = valido || tipo == t;
    if (!valido || id.empty()) return L"";
    for (wchar_t c : id)
        if (!iswalnum(c)) return L"";
    return L"spotify:" + tipo + L":" + id;
}

bool abrirEnlace(HWND padre, const std::wstring& enlace) {
    std::wstring uri = aUri(enlace);
    if (uri.empty()) return false;
    g_cacheEn = 0;
    if (hayCuenta()) {
        // Con cuenta: suena ya. Las canciones van como lista de una; lo demas, como contexto.
        std::string u = aU(uri), cuerpo;
        if (u.rfind("spotify:track:", 0) == 0 || u.rfind("spotify:episode:", 0) == 0) cuerpo = "{\"uris\":[\"" + u + "\"]}";
        else cuerpo = "{\"context_uri\":\"" + u + "\"}";
        enviarOrden(L"PUT", L"/v1/me/player/play", cuerpo);
        return true;
    }
    if (g_instalado < 0) g_instalado = hayProtocolo() ? 1 : 0;
    if (g_instalado == 1) return abrir(padre, uri);
    std::wstring web = uri.substr(8);  // sin app: la misma direccion en la web
    std::replace(web.begin(), web.end(), L':', L'/');
    return abrir(padre, L"https://open.spotify.com/" + web);
}

bool abrirLista(HWND padre, std::size_t indice) {
    if (indice >= listas().size()) return false;
    return abrirEnlace(padre, std::wstring(L"spotify:playlist:") + listas()[indice].id);
}

std::wstring enlaceDelPortapapeles() {
    std::wstring texto;
    if (!OpenClipboard(NULL)) return L"";
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (h) {
        const wchar_t* p = static_cast<const wchar_t*>(GlobalLock(h));
        if (p) {
            texto.assign(p, wcsnlen(p, 2048));
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return aUri(texto).empty() ? L"" : texto;
}

bool traerAlFrente() {
    Busqueda b = buscarVentana();
    if (!b.ventana) return false;
    if (IsIconic(b.ventana)) ShowWindow(b.ventana, SW_RESTORE);
    else ShowWindow(b.ventana, SW_SHOW);
    SetForegroundWindow(b.ventana);
    return true;
}

void reproducirPausar() {
    g_cacheEn = 0;
    if (hayCuenta()) {
        bloquear();
        bool sonando = g_cuenta.sonando;
        g_cuenta.sonando = !sonando;  // respuesta inmediata en pantalla; la lectura lo confirma
        g_cuenta.leidoEn = GetTickCount64();
        soltar();
        enviarOrden(L"PUT", sonando ? L"/v1/me/player/pause" : L"/v1/me/player/play");
        return;
    }
    if (!ordenVentana(APPCOMMAND_MEDIA_PLAY_PAUSE)) tecla(VK_MEDIA_PLAY_PAUSE);
}

void siguiente() {
    g_cacheEn = 0;
    if (hayCuenta()) enviarOrden(L"POST", L"/v1/me/player/next");
    else if (!ordenVentana(APPCOMMAND_MEDIA_NEXTTRACK)) tecla(VK_MEDIA_NEXT_TRACK);
}

void anterior() {
    g_cacheEn = 0;
    if (hayCuenta()) enviarOrden(L"POST", L"/v1/me/player/previous");
    else if (!ordenVentana(APPCOMMAND_MEDIA_PREVIOUSTRACK)) tecla(VK_MEDIA_PREV_TRACK);
}

void ponerVolumen(int v) {
    if (!hayCuenta()) return;
    v = std::max(0, std::min(100, v));
    bloquear();
    g_cuenta.volumen = v;
    soltar();
    enviarOrden(L"PUT", L"/v1/me/player/volume?volume_percent=" + std::to_wstring(v));
}

std::wstring clienteGuardado() {
    bloquear();
    cargarCuenta();
    std::wstring c = aW(g_cuenta.cliente);
    soltar();
    return c;
}

bool conectarCuenta(HWND padre, const std::wstring& clienteId) {
    std::string cliente = aU(clienteId);
    cliente.erase(std::remove_if(cliente.begin(), cliente.end(), [](char c) { return isspace((unsigned char)c); }),
                  cliente.end());
    if (cliente.empty()) return false;
    unsigned char azar[48], hash[32], azarEstado[16];
    if (!aleatorio(azar, sizeof(azar)) || !aleatorio(azarEstado, sizeof(azarEstado))) return false;
    Conexion* c = new Conexion();
    c->cliente = cliente;
    c->verificador = base64url(azar, sizeof(azar));
    c->estado = base64url(azarEstado, sizeof(azarEstado));
    if (!sha256(c->verificador, hash)) {
        delete c;
        return false;
    }
    std::string reto = base64url(hash, 32);
    const std::string estadoUrl = c->estado;  // copia: c pasa a ser del hilo
    bloquear();
    if (g_cuenta.conectando) {
        soltar();
        delete c;
        return false;
    }
    g_cuenta.conectando = true;
    g_cuenta.error.clear();
    soltar();
    HANDLE h = CreateThread(NULL, 0, hiloConexion, c, 0, NULL);
    if (!h) {
        bloquear();
        g_cuenta.conectando = false;
        soltar();
        delete c;
        return false;
    }
    CloseHandle(h);
    Sleep(150);  // que el servidor local este escuchando antes de que vuelva el navegador
    std::string url = "https://accounts.spotify.com/authorize?response_type=code&client_id=" + codificar(cliente) +
                      "&scope=" + codificar(kPermisos) + "&redirect_uri=" + codificar(kRedireccionA) +
                      "&code_challenge_method=S256&code_challenge=" + reto + "&state=" + estadoUrl;
    return abrir(padre, aW(url));
}

void desconectarCuenta() {
    bloquear();
    cargarCuenta();
    g_cuenta.acceso.clear();
    g_cuenta.refresco.clear();
    g_cuenta.leido = false;
    g_cuenta.error.clear();
    guardarCuenta();
    soltar();
}

}  // namespace spotify
