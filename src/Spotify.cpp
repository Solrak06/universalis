// Spotify.cpp - Conector con la aplicacion de escritorio de Spotify (ver Spotify.hpp).
#include "Spotify.hpp"

#include <shellapi.h>

#include <algorithm>
#include <cwctype>

namespace spotify {

namespace {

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
    // La ventana principal: la que tiene titulo de verdad (las auxiliares suelen llamarse
    // «Default IME», «MSCTFIME UI»...)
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

bool abrir(HWND padre, const std::wstring& que) {
    HINSTANCE r = ShellExecuteW(padre, L"open", que.c_str(), NULL, NULL, SW_SHOWNORMAL);
    return (INT_PTR)r > 32;
}

void tecla(BYTE vk) {
    INPUT e[2];
    ZeroMemory(e, sizeof(e));
    e[0].type = e[1].type = INPUT_KEYBOARD;
    e[0].ki.wVk = e[1].ki.wVk = vk;
    e[0].ki.dwFlags = KEYEVENTF_EXTENDEDKEY;
    e[1].ki.dwFlags = KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP;
    SendInput(2, e, sizeof(INPUT));
}

Estado g_cache;
ULONGLONG g_cacheEn = 0;
int g_instalado = -1;

}  // namespace

Estado estado() {
    ULONGLONG ahora = GetTickCount64();
    if (g_cacheEn && ahora - g_cacheEn < 1000) return g_cache;
    g_cacheEn = ahora;
    if (g_instalado < 0) g_instalado = hayProtocolo() ? 1 : 0;
    Estado e;
    e.instalado = g_instalado == 1;
    Busqueda b = buscarVentana();
    e.abierto = b.ventana != NULL;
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
    if (estado().abierto) return traerAlFrente();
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
    // Quita el prefijo de idioma (intl-es/)
    if (resto.rfind(L"intl-", 0) == 0) {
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
    if (g_instalado < 0) g_instalado = hayProtocolo() ? 1 : 0;
    if (g_instalado == 1) return abrir(padre, uri);
    // Sin app: la misma direccion en la web
    std::wstring web = uri.substr(8);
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
    tecla(VK_MEDIA_PLAY_PAUSE);
    g_cacheEn = 0;
}
void siguiente() {
    tecla(VK_MEDIA_NEXT_TRACK);
    g_cacheEn = 0;
}
void anterior() {
    tecla(VK_MEDIA_PREV_TRACK);
    g_cacheEn = 0;
}

}  // namespace spotify
