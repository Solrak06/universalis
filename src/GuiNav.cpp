// GuiNav.cpp - Barra de navegacion de la ventana principal (ver GuiNav.hpp).
#include "GuiNav.hpp"

#include <commctrl.h>
#include <gdiplus.h>

#include <algorithm>
#include <cmath>

namespace nav {

namespace {

const wchar_t* kClase = L"UniversalisNav";
const UINT_PTR TIMER_ANIM = 1;

struct Estado {
    std::vector<Opcion> opciones;
    std::vector<bool> activas;
    std::vector<RECT> zonas;     // donde quedo cada opcion en el ultimo pintado
    int encima = -1;             // opcion bajo el raton
    int pulsada = -1;            // opcion con el boton del raton apretado
    bool siguiendo = false;      // TrackMouseEvent activo
    // Resalte deslizante (posicion actual y destino, en pixeles)
    double rx = 0, rw = 0, ra = 0;  // x, ancho y opacidad 0..1
    double dx = 0, dw = 0, da = 0;
    // Pulso al pulsar (0..1, baja solo)
    double pulso = 0;
    int pulsoOpcion = -1;
    // Brillo del texto de cada opcion (0 = reposo, 1 = bajo el raton): se funde, no salta
    std::vector<double> brillo;
    ULONGLONG ultimoTic = 0;     // para animar por tiempo real, no por tics
    HWND ayuda = NULL;
    int ayudaDe = -2;
};

Estado* estadoDe(HWND h) { return reinterpret_cast<Estado*>(GetWindowLongPtrW(h, GWLP_USERDATA)); }

Gdiplus::Color gc(COLORREF c, int a = 255) {
    return Gdiplus::Color((BYTE)a, GetRValue(c), GetGValue(c), GetBValue(c));
}

void capsula(Gdiplus::GraphicsPath& p, float x, float y, float w, float h) {
    float d = std::min(w, h);
    if (d < 1) return;
    p.AddArc(x, y, d, d, 90.0f, 180.0f);
    p.AddArc(x + w - d, y, d, d, 270.0f, 180.0f);
    p.CloseFigure();
}

int anchoTexto(HDC dc, HFONT f, const std::wstring& t) {
    if (t.empty()) return 0;
    HGDIOBJ v = SelectObject(dc, f);
    SIZE m = {0, 0};
    GetTextExtentPoint32W(dc, t.c_str(), (int)t.size(), &m);
    SelectObject(dc, v);
    return m.cx;
}

// Ancho de cada opcion: icono + texto + relleno.
std::vector<int> anchos(HDC dc, const Estado* s) {
    std::vector<int> r;
    for (const Opcion& o : s->opciones) {
        int w = gui::escalar(18);  // icono
        if (!o.texto.empty())
            w += gui::escalar(8) + anchoTexto(dc, o.destacada ? gui::fuenteNegrita() : gui::fuenteInterfaz(), o.texto);
        w += o.texto.empty() ? gui::escalar(22) : gui::escalar(30);
        r.push_back(w);
    }
    return r;
}

void colocarOpciones(HWND h, Estado* s) {
    RECT c;
    GetClientRect(h, &c);
    HDC dc = GetDC(h);
    std::vector<int> w = anchos(dc, s);
    ReleaseDC(h, dc);
    const int margen = gui::escalar(4), hueco = gui::escalar(2);
    int total = 2 * margen;
    for (int x : w) total += x + hueco;
    total -= hueco;
    // La capsula se pega a la derecha del espacio que le dan
    int x = c.right - total + margen;
    s->zonas.assign(s->opciones.size(), RECT());
    for (std::size_t i = 0; i < s->opciones.size(); ++i) {
        s->zonas[i] = {x, c.top + margen, x + w[i], c.bottom - margen};
        x += w[i] + hueco;
    }
}

bool animando(const Estado* s) {
    for (std::size_t i = 0; i < s->brillo.size(); ++i)
        if (std::fabs(s->brillo[i] - ((int)i == s->encima ? 1.0 : 0.0)) > 0.01) return true;
    return std::fabs(s->rx - s->dx) > 0.5 || std::fabs(s->rw - s->dw) > 0.5 || std::fabs(s->ra - s->da) > 0.01 ||
           s->pulso > 0.01;
}

void apuntarResalte(HWND h, Estado* s) {
    int i = s->encima;
    bool valida = i >= 0 && (std::size_t)i < s->zonas.size() && !s->opciones[(std::size_t)i].destacada &&
                  s->activas[(std::size_t)i];
    if (valida) {
        const RECT& z = s->zonas[(std::size_t)i];
        // Si no se veia, aparece ya en su sitio (sin venir deslizandose desde lejos)
        if (s->ra < 0.05) {
            s->rx = z.left;
            s->rw = z.right - z.left;
        }
        s->dx = z.left;
        s->dw = z.right - z.left;
        s->da = 1.0;
    } else {
        s->da = 0.0;
    }
    s->brillo.resize(s->opciones.size(), 0.0);
    if (!gui::estilo().animaciones) {
        s->rx = s->dx; s->rw = s->dw; s->ra = s->da; s->pulso = 0;
        for (std::size_t k = 0; k < s->brillo.size(); ++k) s->brillo[k] = (int)k == s->encima ? 1.0 : 0.0;
    }
    if (!s->ultimoTic) s->ultimoTic = GetTickCount64();
    SetTimer(h, TIMER_ANIM, 15, NULL);
    InvalidateRect(h, NULL, FALSE);
}

void actualizarAyuda(HWND h, Estado* s) {
    if (!s->ayuda || s->ayudaDe == s->encima) return;
    s->ayudaDe = s->encima;
    std::wstring texto;
    if (s->encima >= 0 && (std::size_t)s->encima < s->opciones.size()) texto = s->opciones[(std::size_t)s->encima].ayuda;
    TOOLINFOW ti;
    ZeroMemory(&ti, sizeof(ti));
    ti.cbSize = sizeof(ti);
    ti.hwnd = h;
    ti.uId = 1;
    ti.lpszText = texto.empty() ? (LPWSTR)L"" : (LPWSTR)texto.c_str();
    SendMessageW(s->ayuda, TTM_POP, 0, 0);
    SendMessageW(s->ayuda, TTM_UPDATETIPTEXTW, 0, (LPARAM)&ti);
    SendMessageW(s->ayuda, TTM_ACTIVATE, texto.empty() ? FALSE : TRUE, 0);
}

void pintar(HWND h, HDC destino) {
    Estado* s = estadoDe(h);
    RECT c;
    GetClientRect(h, &c);
    if (c.right <= 0 || c.bottom <= 0) return;
    HDC dc = CreateCompatibleDC(destino);
    HBITMAP lienzo = CreateCompatibleBitmap(destino, c.right, c.bottom);
    HGDIOBJ viejo = SelectObject(dc, lienzo);

    const COLORREF barra = gui::colorBarraSuperior();
    const COLORREF tinta = gui::textoBarraSuperior();
    const gui::Tema& t = gui::tema();
    HBRUSH b = CreateSolidBrush(barra);
    FillRect(dc, &c, b);
    DeleteObject(b);

    if (s && !s->zonas.empty()) {
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);

        // Capsula contenedora
        const RECT& primera = s->zonas.front();
        const RECT& ultima = s->zonas.back();
        const float m = (float)gui::escalar(4);
        float cx = primera.left - m, cy = (float)c.top + 0.5f, cw = ultima.right + m - cx, ch = (float)c.bottom - 1.0f;
        {
            Gdiplus::GraphicsPath p;
            capsula(p, cx, cy, cw, ch);
            Gdiplus::SolidBrush relleno(gc(gui::mezclar(barra, RGB(255, 255, 255), 0.055)));
            g.FillPath(&relleno, &p);
            Gdiplus::Pen borde(gc(gui::mezclar(barra, RGB(255, 255, 255), 0.13)), 1.0f);
            g.DrawPath(&borde, &p);
        }

        // Resalte deslizante (debajo de las opciones normales)
        if (s->ra > 0.01) {
            Gdiplus::GraphicsPath p;
            capsula(p, (float)s->rx, (float)primera.top, (float)s->rw, (float)(primera.bottom - primera.top));
            Gdiplus::SolidBrush relleno(gc(RGB(255, 255, 255), (int)(28 * s->ra)));
            g.FillPath(&relleno, &p);
        }

        for (std::size_t i = 0; i < s->opciones.size(); ++i) {
            const Opcion& o = s->opciones[i];
            const RECT& z = s->zonas[i];
            const bool activa = s->activas[i];
            const bool encima = (int)i == s->encima && activa;
            const bool apretada = (int)i == s->pulsada && encima;
            COLORREF color = tinta;
            int alfaTexto = 255;
            if (o.destacada) {
                // Boton principal: relleno de acento con un brillo arriba
                float zx = (float)z.left, zy = (float)z.top, zw = (float)(z.right - z.left), zh = (float)(z.bottom - z.top);
                if (apretada) { zx += 1; zy += 1; zw -= 2; zh -= 2; }
                Gdiplus::GraphicsPath p;
                capsula(p, zx, zy, zw, zh);
                COLORREF base = activa ? t.acento : gui::mezclar(barra, RGB(255, 255, 255), 0.12);
                if (encima) base = gui::mezclar(base, RGB(255, 255, 255), apretada ? 0.0 : 0.12);
                if (apretada) base = gui::mezclar(base, RGB(0, 0, 0), 0.12);
                Gdiplus::LinearGradientBrush degradado(Gdiplus::PointF(0, zy), Gdiplus::PointF(0, zy + zh),
                                                       gc(gui::mezclar(base, RGB(255, 255, 255), 0.10)),
                                                       gc(gui::mezclar(base, RGB(0, 0, 0), 0.06)));
                g.FillPath(&degradado, &p);
                if (activa) {
                    Gdiplus::Pen brillo(gc(RGB(255, 255, 255), encima ? 70 : 45), 1.0f);
                    g.DrawPath(&brillo, &p);
                }
                color = RGB(255, 255, 255);
                if (!activa) alfaTexto = 110;
            } else {
                if (!activa) alfaTexto = 90;
                else alfaTexto = 200 + (int)(55 * (i < s->brillo.size() ? s->brillo[i] : (encima ? 1.0 : 0.0)));
                if (apretada) {
                    Gdiplus::GraphicsPath p;
                    capsula(p, (float)z.left, (float)z.top, (float)(z.right - z.left), (float)(z.bottom - z.top));
                    Gdiplus::SolidBrush sombra(gc(RGB(0, 0, 0), 40));
                    g.FillPath(&sombra, &p);
                }
            }

            const int altoZ = z.bottom - z.top;
            int x = z.left + (o.texto.empty() ? gui::escalar(11) : gui::escalar(15));
            int iconoTam = gui::escalar(18);
            // Pulso: el icono crece un poco y vuelve al pulsar
            if ((int)i == s->pulsoOpcion && s->pulso > 0.01)
                iconoTam = (int)std::lround(iconoTam * (1.0 + 0.18 * std::sin(s->pulso * 3.14159)));
            COLORREF tintaIcono = alfaTexto >= 255 ? color : gui::mezclar(barra, color, alfaTexto / 255.0);
            gui::dibujarIcono(dc, o.icono, x + gui::escalar(9), z.top + altoZ / 2, iconoTam, tintaIcono);
            if (!o.texto.empty()) {
                RECT rt = {x + gui::escalar(26), z.top, z.right - gui::escalar(8), z.bottom};
                SetBkMode(dc, TRANSPARENT);
                SetTextColor(dc, tintaIcono);
                HGDIOBJ fv = SelectObject(dc, o.destacada ? gui::fuenteNegrita() : gui::fuenteInterfaz());
                DrawTextW(dc, o.texto.c_str(), -1, &rt, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                SelectObject(dc, fv);
            }
        }
    }

    BitBlt(destino, 0, 0, c.right, c.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, viejo);
    DeleteObject(lienzo);
    DeleteDC(dc);
}

int opcionEn(Estado* s, POINT p) {
    for (std::size_t i = 0; i < s->zonas.size(); ++i)
        if (PtInRect(&s->zonas[i], p)) return (int)i;
    return -1;
}

LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    Estado* s = estadoDe(h);
    switch (msg) {
        case WM_NCCREATE: {
            Estado* nuevo = new Estado();
            SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)nuevo);
            break;
        }
        case WM_CREATE: {
            s->ayuda = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
                                       CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, h, NULL,
                                       GetModuleHandleW(NULL), NULL);
            if (s->ayuda) {
                TOOLINFOW ti;
                ZeroMemory(&ti, sizeof(ti));
                ti.cbSize = sizeof(ti);
                ti.uFlags = TTF_SUBCLASS;
                ti.hwnd = h;
                ti.uId = 1;
                ti.lpszText = (LPWSTR)L"";
                GetClientRect(h, &ti.rect);
                SendMessageW(s->ayuda, TTM_ADDTOOLW, 0, (LPARAM)&ti);
                SendMessageW(s->ayuda, TTM_SETMAXTIPWIDTH, 0, 360);
                SendMessageW(s->ayuda, TTM_ACTIVATE, FALSE, 0);
            }
            return 0;
        }
        case WM_SIZE:
            if (s) {
                colocarOpciones(h, s);
                if (s->ayuda) {
                    TOOLINFOW ti;
                    ZeroMemory(&ti, sizeof(ti));
                    ti.cbSize = sizeof(ti);
                    ti.hwnd = h;
                    ti.uId = 1;
                    GetClientRect(h, &ti.rect);
                    SendMessageW(s->ayuda, TTM_NEWTOOLRECTW, 0, (LPARAM)&ti);
                }
                apuntarResalte(h, s);
            }
            return 0;
        case WM_MOUSEMOVE: {
            if (!s->siguiendo) {
                TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, h, 0};
                TrackMouseEvent(&tme);
                s->siguiendo = true;
            }
            POINT p = {(short)LOWORD(lp), (short)HIWORD(lp)};
            int i = opcionEn(s, p);
            if (i != s->encima) {
                s->encima = i;
                apuntarResalte(h, s);
                actualizarAyuda(h, s);
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            s->siguiendo = false;
            s->encima = -1;
            s->pulsada = -1;
            apuntarResalte(h, s);
            actualizarAyuda(h, s);
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT && s->encima >= 0 && s->activas[(std::size_t)s->encima]) {
                SetCursor(LoadCursorW(NULL, IDC_HAND));
                return TRUE;
            }
            break;
        case WM_LBUTTONDOWN: {
            POINT p = {(short)LOWORD(lp), (short)HIWORD(lp)};
            s->pulsada = opcionEn(s, p);
            if (s->pulsada >= 0) SetCapture(h);
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        case WM_LBUTTONUP: {
            POINT p = {(short)LOWORD(lp), (short)HIWORD(lp)};
            int i = opcionEn(s, p);
            int antes = s->pulsada;
            s->pulsada = -1;
            if (GetCapture() == h) ReleaseCapture();
            InvalidateRect(h, NULL, FALSE);
            if (i >= 0 && i == antes && s->activas[(std::size_t)i]) {
                if (gui::estilo().animaciones) {
                    s->pulso = 1.0;
                    s->pulsoOpcion = i;
                    if (!s->ultimoTic) s->ultimoTic = GetTickCount64();
                    SetTimer(h, TIMER_ANIM, 15, NULL);
                }
                SendMessageW(GetParent(h), WM_COMMAND, MAKEWPARAM(s->opciones[(std::size_t)i].id, BN_CLICKED), (LPARAM)h);
            }
            return 0;
        }
        case WM_TIMER:
            if (wp == TIMER_ANIM && s) {
                // Seguimiento suave (exponencial) medido en tiempo real: va igual aunque Windows
                // agrupe los tics del temporizador. tau = tiempo para recorrer ~63 % del camino.
                ULONGLONG ahora = GetTickCount64();
                double dt = s->ultimoTic ? (double)(ahora - s->ultimoTic) : 15.0;
                dt = std::max(1.0, std::min(dt, 50.0));  // tras un parón, no saltar de golpe
                s->ultimoTic = ahora;
                auto paso = [dt](double tau) { return 1.0 - std::exp(-dt / tau); };
                const double kMov = paso(42.0);
                s->rx += (s->dx - s->rx) * kMov;
                s->rw += (s->dw - s->rw) * kMov;
                s->ra += (s->da - s->ra) * paso(s->da > s->ra ? 32.0 : 60.0);
                s->brillo.resize(s->opciones.size(), 0.0);
                for (std::size_t k = 0; k < s->brillo.size(); ++k) {
                    double meta = (int)k == s->encima ? 1.0 : 0.0;
                    s->brillo[k] += (meta - s->brillo[k]) * paso(meta > s->brillo[k] ? 30.0 : 70.0);
                }
                s->pulso = std::max(0.0, s->pulso - dt / 220.0);  // el pulso dura 220 ms
                if (!animando(s)) {
                    s->rx = s->dx; s->rw = s->dw; s->ra = s->da; s->pulso = 0;
                    for (std::size_t k = 0; k < s->brillo.size(); ++k) s->brillo[k] = (int)k == s->encima ? 1.0 : 0.0;
                    s->ultimoTic = 0;
                    KillTimer(h, TIMER_ANIM);
                }
                InvalidateRect(h, NULL, FALSE);
            }
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            pintar(h, dc);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_NCDESTROY:
            KillTimer(h, TIMER_ANIM);
            if (s && s->ayuda) DestroyWindow(s->ayuda);
            delete s;
            SetWindowLongPtrW(h, GWLP_USERDATA, 0);
            break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

int buscar(Estado* s, int id) {
    for (std::size_t i = 0; i < s->opciones.size(); ++i)
        if (s->opciones[i].id == id) return (int)i;
    return -1;
}

}  // namespace

HWND crear(HWND padre, int id) {
    static bool registrada = false;
    if (!registrada) {
        WNDCLASSEXW wc;
        ZeroMemory(&wc, sizeof(wc));
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = proc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.lpszClassName = kClase;
        RegisterClassExW(&wc);
        registrada = true;
    }
    return CreateWindowExW(0, kClase, L"", WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, padre, (HMENU)(INT_PTR)id,
                           GetModuleHandleW(NULL), NULL);
}

void ponerOpciones(HWND barra, const std::vector<Opcion>& opciones) {
    Estado* s = estadoDe(barra);
    if (!s) return;
    s->opciones = opciones;
    s->activas.assign(opciones.size(), true);
    colocarOpciones(barra, s);
    InvalidateRect(barra, NULL, FALSE);
}

void ponerTexto(HWND barra, int id, const std::wstring& texto) {
    Estado* s = estadoDe(barra);
    if (!s) return;
    int i = buscar(s, id);
    if (i < 0 || s->opciones[(std::size_t)i].texto == texto) return;
    s->opciones[(std::size_t)i].texto = texto;
    colocarOpciones(barra, s);
    apuntarResalte(barra, s);
}

void ponerIcono(HWND barra, int id, gui::Icono icono) {
    Estado* s = estadoDe(barra);
    if (!s) return;
    int i = buscar(s, id);
    if (i < 0) return;
    s->opciones[(std::size_t)i].icono = icono;
    InvalidateRect(barra, NULL, FALSE);
}

void habilitar(HWND barra, int id, bool si) {
    Estado* s = estadoDe(barra);
    if (!s) return;
    int i = buscar(s, id);
    if (i < 0 || s->activas[(std::size_t)i] == si) return;
    s->activas[(std::size_t)i] = si;
    InvalidateRect(barra, NULL, FALSE);
}

int anchoIdeal(HWND barra) {
    Estado* s = estadoDe(barra);
    if (!s) return 0;
    HDC dc = GetDC(barra);
    std::vector<int> w = anchos(dc, s);
    ReleaseDC(barra, dc);
    int total = 2 * gui::escalar(4);
    for (int x : w) total += x + gui::escalar(2);
    return total - gui::escalar(2);
}

}  // namespace nav
