// GuiPanelSemana.cpp - Semana (plan de estudio con bloques que se arrastran) y Calendario.
#include "PanelUi.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace panel {

namespace {

const int PASO = 15;  // los bloques se mueven de cuarto en cuarto de hora

Fecha lunesVisto(Panel* p) { return plan::sumarDias(plan::lunesDe(Fecha::hoy()), p->semana * 7); }

std::wstring rangoSemana(const Fecha& lunes) {
    const Fecha d = plan::sumarDias(lunes, 6);
    if (lunes.mes == d.mes) return L"Del " + std::to_wstring(lunes.dia) + L" al " + std::to_wstring(d.dia) + L" de " + gui::aW(Fecha::nombreMes(d.mes));
    return L"Del " + std::to_wstring(lunes.dia) + L" de " + gui::aW(Fecha::nombreMes(lunes.mes)) + L" al " + std::to_wstring(d.dia) + L" de " + gui::aW(Fecha::nombreMes(d.mes));
}

Bloque* bloquePorId(int id) {
    for (Bloque& b : app::curso().bloques)
        if (b.id == id) return &b;
    return NULL;
}

Evento* eventoPorId(int id) {
    for (Evento& e : app::curso().eventos)
        if (e.id == id) return &e;
    return NULL;
}

std::wstring cuandoEvento(const Evento& e) {
    std::wstring t = e.inicio < 0 ? L"Todo el día" : gui::aW(plan::hora(e.inicio)) + (e.minutos ? L" a " + gui::aW(plan::hora(e.inicio + e.minutos)) : L"");
    if (!e.lugar.empty()) t += L", " + gui::aW(e.lugar);
    return t;
}

// Lo que ocurre un dia sin una hora fija: pruebas, clases sin horario y tareas que vencen.
struct Suelto {
    std::wstring t, pista;
    COLORREF c;
    int tipo;            // 0 prueba, 1 clase, 2 tarea, 3 evento
    int accion, dato;
    bool hecho;
};

std::vector<Suelto> sueltos(const Fecha& d, bool clases) {
    std::vector<Suelto> v;
    const Curso& c = app::curso();
    for (std::size_t i = 0; i < c.asignaturas.size(); ++i)
        for (const Examen& e : c.asignaturas[i].examenes)
            if (plan::mismoDia(e.fecha, d))
                v.push_back({gui::aW(c.asignaturas[i].codigo + " " + e.nombre),
                             gui::aW(e.nombre + " de " + c.asignaturas[i].nombre) + L". Vale el " + num(e.ponderacion, 0) + L" %" +
                                 (e.calificado ? L". Nota: " + num(e.nota) : L""),
                             colorDe(i), 0, P_ASIG_VER, (int)i * 100, e.calificado});
    for (const Tarea& t : c.tareas)
        if (t.tieneFecha() && plan::mismoDia(t.fecha, d))
            v.push_back({gui::aW(t.texto), gui::aW(t.texto) + (t.hecha ? L" (hecha)" : L""), colorDeCodigo(t.asignatura), 2, P_TAREA_EDITAR, t.id, t.hecha});
    for (const Evento& e : c.eventos)
        if (plan::mismoDia(e.dia, d) && (e.inicio < 0 || !clases))  // en la semana, los que tienen hora van en su hueco
            v.push_back({gui::aW(e.titulo), gui::aW(e.titulo) + L"\n" + cuandoEvento(e), colorDeCodigo(e.asignatura), 3, P_EVENTO, e.id, false});
    if (clases)
        for (const plan::Clase& k : plan::clasesDelDia(c, d))
            if (k.inicio < 0)
                v.push_back({gui::aW(c.asignaturas[k.asignatura].codigo + " clase"),
                             L"Clase de " + gui::aW(c.asignaturas[k.asignatura].nombre) + L". Pon su horario al editarla y ocupará su hueco.", colorDe(k.asignatura), 1,
                             P_ASIG_VER, (int)k.asignatura * 100, false});
    return v;
}

void dibujarSuelto(Panel* p, HDC dc, RECT r, const Suelto& q, const Fecha& dia) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const int hl = altoDeLetra(dc, s->f.mini);
    const bool h = encima(s, q.accion, q.dato), dos = r.bottom - r.top >= 2 * hl + E(s, 2);
    COLORREF tinta;
    const UINT modo = dos ? DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL | DT_END_ELLIPSIS : DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS;
    const RECT entera = r;
    if (dos) r.top += std::max(0, (int)(r.bottom - r.top) - 2 * hl) / 2;
    if (q.tipo == 3) {  // un evento ocupa sitio, pero no cuenta para la nota: contorno
        redondeado(dc, entera, E(s, 5), h ? mezcla(tm.fondo, tm.texto, 0.10) : tm.fondo, mezcla(tm.fondo, tm.texto, 0.32));
        texto(dc, s->f.mini, tm.texto, q.t, rect(r.left + E(s, 7), r.top, r.right - r.left - E(s, 10), r.bottom - r.top), modo);
    } else if (q.tipo == 0) {  // las pruebas, macizas: es lo que no se puede pasar por alto
        COLORREF fondo = q.hecho ? mezcla(tm.fondo, q.c, 0.35) : q.c;
        redondeado(dc, entera, E(s, 5), h ? mezcla(fondo, tm.texto, 0.15) : fondo);
        tinta = q.hecho ? tm.texto : gui::tintaSobre(q.c);
        texto(dc, s->f.mini, tinta, q.t, rect(r.left + E(s, 7), r.top, r.right - r.left - E(s, 10), r.bottom - r.top), modo);
    } else {
        if (h) redondeado(dc, entera, E(s, 5), mezcla(tm.fondo, tm.texto, 0.07));
        int cy = dos ? r.top + hl / 2 : (r.top + r.bottom) / 2;
        if (q.tipo == 2) contorno(dc, rect(r.left + E(s, 4), cy - E(s, 4), E(s, 8), E(s, 8)), E(s, 2), q.c, (float)std::max(1, E(s, 1)));
        else circulo(dc, r.left + E(s, 8), cy, E(s, 3), q.c);
        texto(dc, s->f.mini, q.hecho ? tm.textoSuave : tm.texto, q.t, rect(r.left + E(s, 16), r.top, r.right - r.left - E(s, 16), r.bottom - r.top), modo);
    }
    accesible::describir(accesible::BOTON, q.t + L", " + diaLargo(dia));
    zona(s, r, q.accion, q.dato);
    anadirPista(s, r, q.pista);
}

void dibujarBloque(Panel* p, HDC dc, RECT r, const Bloque& b, bool levantado) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    const COLORREF col = colorDeCodigo(b.asignatura);
    const bool h = levantado || encima(s, P_BLOQUE_MENU, b.id);
    COLORREF fondo = mezcla(tm.fondo, col, b.hecho ? 0.13 : h ? 0.42 : 0.30);
    if (levantado) velo(dc, rect(r.left + E(s, 2), r.top + E(s, 4), r.right - r.left, r.bottom - r.top), RGB(0, 0, 0), 70);
    redondeado(dc, r, E(s, 7), fondo, h ? col : CLR_INVALID);
    redondeado(dc, rect(r.left, r.top + E(s, 3), E(s, 3), r.bottom - r.top - E(s, 6)), E(s, 1), b.hecho ? mezcla(tm.fondo, col, 0.5) : col);
    const bool fino = r.right - r.left < E(s, 54);
    const int alto = r.bottom - r.top, x = r.left + E(s, fino ? 6 : 10), w = r.right - r.left - E(s, fino ? 7 : 14);
    const COLORREF tinta = b.hecho ? tm.textoSuave : tm.texto;
    std::wstring cod = gui::aW(b.asignatura.empty() ? b.que : b.asignatura), hora = gui::aW(plan::hora(b.inicio) + "–" + plan::hora(b.inicio + b.minutos));
    if (anchoTexto(dc, s->f.mini, hora) > w) hora = gui::aW(plan::hora(b.inicio));  // entera o nada: «17:00–1…» no dice cuando acaba
    const COLORREF suave = mezcla(tm.texto, fondo, b.hecho ? 0.34 : 0.18);           // sobre el color del bloque, no sobre el panel
    const bool cabeHora = anchoTexto(dc, s->f.mini, hora) <= w;  // en los bloques que comparten hueco puede no caber ni eso
    int cw = w;
    if (b.hecho) {
        cw -= E(s, 18);
        icono(s, dc, "check", r.right - E(s, 13), r.top + E(s, 14), E(s, 13), tm.ok, 2.4);
    }
    if (alto < E(s, 34)) {
        texto(dc, s->f.mini, tinta, cod + L"  " + gui::aW(plan::hora(b.inicio)), rect(x, r.top, cw, alto), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else {
        texto(dc, anchoTexto(dc, s->f.negrita, cod) > cw ? s->f.mini : s->f.negrita, tinta, cod, rect(x, r.top + E(s, 4), cw + E(s, 3), E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        int y = r.top + E(s, 23);
        if (!b.asignatura.empty() && y + E(s, 16) <= r.bottom) {
            const bool que = alto >= E(s, 56);
            if (que || cabeHora) texto(dc, s->f.mini, suave, que ? gui::aW(b.que) : hora, rect(x, y, w, E(s, 16)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            y += E(s, 16);
        }
        if (cabeHora && alto >= E(s, 56) && y + E(s, 16) <= r.bottom)
            texto(dc, s->f.mini, suave, hora, rect(x, y, w, E(s, 16)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
}

int repartir(Panel* p) {
    Curso& c = app::curso();
    int libres = 0;
    for (int m : c.perfil.minutosDia) libres += m;
    if (!libres) {
        avisar(L"Di primero cuánto tiempo tienes cada día.");
        irA(S_PERFIL);
        return 0;
    }
    if (c.asignaturas.empty()) {
        avisar(L"Añade antes tus asignaturas.");
        return 0;
    }
    plan::ResultadoReparto r = plan::repartirSemana(c, lunesVisto(p), Fecha::hoy());
    app::guardar(r.bloques ? plural(r.bloques, L"rato de estudio", L"ratos de estudio") + L", " + gui::aW(plan::duracion(r.minutos)) + L" en total" : L"");
    if (!r.bloques) avisar(lunesVisto(p).numeroDeDia() + 6 < Fecha::hoy().numeroDeDia() ? L"Esa semana ya ha pasado." : L"No queda tiempo libre esta semana. Prueba con la siguiente.");
    return r.bloques;
}

}  // namespace

// ================================================================= semana

int pintarSemana(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    Curso& c = app::curso();
    const Fecha lunes = lunesVisto(p), ahora = Fecha::hoy(), hoy = plan::soloDia(ahora);
    const long primero = lunes.numeroDeDia();

    int previsto = 0, hecho = 0, libres = 0;
    std::map<std::string, int> porAsig;
    for (const Bloque& b : c.bloques) {
        long d = b.dia.numeroDeDia() - primero;
        if (d < 0 || d > 6) continue;
        previsto += b.minutos;
        if (b.hecho) hecho += b.minutos;
        porAsig[b.asignatura] += b.minutos;
    }
    for (int m : c.perfil.minutosDia) libres += m;

    // --- Cabecera y acciones
    std::wstring sub = previsto ? gui::aW(plan::duracion(previsto)) + L" de estudio en el plan, " + (hecho ? L"llevas " + gui::aW(plan::duracion(hecho)) : L"nada hecho todavía") + L"."
                                : L"Sin plan todavía. Tienes " + gui::aW(plan::duracion(libres)) + L" libres según tu perfil.";
    const int hb = E(s, 38);
    int bx = a.x + a.w;
    std::wstring tr = L"Repartir la semana";
    int w = previsto ? anchoBoton(p, dc, tr, true) : -E(s, 8);  // sin plan, el boton esta en medio de la semana
    bx -= w;
    if (previsto) botonIcono(s, dc, rect(bx, a.y + E(s, 2), w, hb), "sparkles", tr, P_REPARTIR, 0, PRIMARIO);
    if (previsto) anadirPista(s, rect(bx, a.y + E(s, 2), w, hb), L"Reparte tus horas libres entre las pruebas que vienen. No toca lo hecho ni lo que has puesto o movido tú.");
    const wchar_t* tn = a.w > E(s, 780) ? L"Añadir un rato" : L"Añadir";
    w = anchoBoton(p, dc, tn);
    bx -= w + E(s, 8);
    boton(s, dc, rect(bx, a.y + E(s, 2), w, hb), tn, P_BLOQUE_NUEVO);
    anadirPista(s, rect(bx, a.y + E(s, 2), w, hb), L"Un rato de estudio a la hora que quieras. También vale pulsar un hueco de la semana.");
    bx -= hb + E(s, 12);
    flecha(p, dc, rect(bx, a.y + E(s, 2), hb, hb), P_SEMANA_MOVER, 1, L"Semana siguiente");
    bx -= hb;
    flecha(p, dc, rect(bx, a.y + E(s, 2), hb, hb), P_SEMANA_MOVER, -1, L"Semana anterior");
    if (p->semana != 0) {
        w = anchoBoton(p, dc, L"Hoy");
        bx -= w + E(s, 6);
        boton(s, dc, rect(bx, a.y + E(s, 2), w, hb), L"Hoy", P_SEMANA_MOVER, 0);
    }
    // En una ventana estrecha, la version corta entera antes que la larga cortada
    std::wstring titulo = rangoSemana(lunes);
    const int hueco = bx - E(s, 12) - a.x;
    if (anchoTexto(dc, s->f.titulo, titulo) > hueco) {
        const Fecha d = plan::sumarDias(lunes, 6);
        titulo = std::to_wstring(lunes.dia) + (lunes.mes == d.mes ? L"" : L" " + gui::aW(Fecha::nombreMes(lunes.mes)).substr(0, 3)) + L" – " + std::to_wstring(d.dia) + L" " +
                 gui::aW(Fecha::nombreMes(d.mes)).substr(0, 3);
    }
    a.y += cabeceraPantalla(p, dc, a, titulo, sub, a.x + a.w - bx + E(s, 12));

    // --- A que se va el tiempo: una barra por asignaturas
    if (previsto) {
        int x = a.x, alto = E(s, 6);
        std::vector<std::pair<std::string, int> > orden(porAsig.begin(), porAsig.end());
        std::stable_sort(orden.begin(), orden.end(), [](const std::pair<std::string, int>& q, const std::pair<std::string, int>& r) { return q.second > r.second; });
        for (std::size_t i = 0; i < orden.size(); ++i) {
            int ancho = i + 1 == orden.size() ? a.x + a.w - x : (int)((long long)a.w * orden[i].second / previsto);
            rellenar(dc, rect(x, a.y, std::max(2, ancho - E(s, 2)), alto), colorDeCodigo(orden[i].first));
            x += ancho;
        }
        x = a.x;
        for (const auto& q : orden) {
            std::wstring t = gui::aW((q.first.empty() ? std::string("Otros") : q.first) + "  " + plan::duracion(q.second));
            int tw = anchoTexto(dc, s->f.peque, t);
            if (x + tw + E(s, 20) > a.x + a.w - E(s, 150)) break;
            circulo(dc, x + E(s, 5), a.y + E(s, 27), E(s, 4), colorDeCodigo(q.first));
            texto(dc, s->f.peque, tm.textoSuave, t, rect(x + E(s, 15), a.y + E(s, 16), tw + 2, E(s, 22)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            x += tw + E(s, 34);
        }
        if (previsto > hecho) enlace(s, dc, a.x + a.w, a.y + E(s, 13), L"Vaciar la semana", P_VACIAR);
        a.y += E(s, 50);
    }

    // --- Rejilla
    const int canal = E(s, 46), anchoDia = (a.w - canal - E(s, 12)) / 7, x0 = a.x + canal;
    std::vector<Suelto> arriba[7];
    std::size_t masSueltos = 0;
    int desde = std::min(16 * 60, c.perfil.horaEstudio), hasta = 22 * 60;
    for (int i = 0; i < 7; ++i) {
        const Fecha d = plan::sumarDias(lunes, i);
        arriba[i] = sueltos(d, true);
        masSueltos = std::max(masSueltos, arriba[i].size());
        for (const plan::Clase& k : plan::clasesDelDia(c, d))
            if (k.inicio >= 0) {
                desde = std::min(desde, k.inicio);
                hasta = std::max(hasta, k.fin);
            }
        for (const Evento& e : c.eventos)
            if (e.inicio >= 0 && plan::mismoDia(e.dia, d)) {
                desde = std::min(desde, e.inicio);
                hasta = std::max(hasta, std::min(24 * 60, e.inicio + std::max(30, e.minutos)));
            }
        for (const Bloque& b : c.bloques)
            if (plan::mismoDia(b.dia, d)) {
                desde = std::min(desde, b.inicio);
                hasta = std::max(hasta, b.inicio + b.minutos);
            }
    }
    if (p->arrastre) {  // que la rejilla no cambie de escala mientras se arrastra
        desde = p->horaInicio;
        hasta = p->horaFin;
    } else {
        desde = std::max(0, desde / 60 * 60 - 60);
        hasta = std::min(24 * 60, (hasta + 59) / 60 * 60);
    }
    const int verSueltos = (int)std::min<std::size_t>(3, masSueltos), altoSueltos = verSueltos ? verSueltos * E(s, 22) + E(s, 10) : 0;
    const int altoCab = E(s, 52), horas = (hasta - desde) / 60;
    const int quedan = s->cuerpo.bottom - E(s, 28) - (a.y + s->scroll) - altoCab - altoSueltos - E(s, 14);
    const int altoHora = std::max(E(s, 42), std::min(E(s, 76), quedan / std::max(1, horas)));
    RECT caja = rect(a.x, a.y, a.w, altoCab + altoSueltos + horas * altoHora + E(s, 14));
    int y = a.y;
    for (int i = 0; i < 7; ++i) {
        const Fecha d = plan::sumarDias(lunes, i);
        const bool es = plan::mismoDia(d, hoy), pasado = d.numeroDeDia() < hoy.numeroDeDia();
        int x = x0 + i * anchoDia, min = 0;
        for (const Bloque& b : c.bloques)
            if (plan::mismoDia(b.dia, d)) min += b.minutos;
        if (es) rellenar(dc, rect(x + E(s, 2), y + altoCab - E(s, 3), anchoDia - E(s, 4), E(s, 3)), tm.acento);
        std::wstring nd = std::wstring(nombreDia(i)).substr(0, 3) + L" " + std::to_wstring(d.dia);
        texto(dc, s->f.negrita, pasado ? tm.textoSuave : tm.texto, mayuscula(nd), rect(x, y + E(s, 8), anchoDia, E(s, 20)), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        texto(dc, s->f.mini, tm.textoSuave, min ? gui::aW(plan::duracion(min)) : L"–", rect(x, y + E(s, 27), anchoDia, E(s, 16)), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    y += altoCab;
    for (int i = 0; i < 7; ++i) {
        int x = x0 + i * anchoDia;
        int n = (int)arriba[i].size(), ver = n > verSueltos ? verSueltos - 1 : n;
        for (int k = 0; k < ver; ++k) dibujarSuelto(p, dc, rect(x + E(s, 3), y + k * E(s, 22), anchoDia - E(s, 6), E(s, 20)), arriba[i][(std::size_t)k], plan::sumarDias(lunes, i));
        if (n > ver) {
            RECT r = rect(x + E(s, 3), y + ver * E(s, 22), anchoDia - E(s, 6), E(s, 20));
            texto(dc, s->f.mini, tm.textoSuave, std::to_wstring(n - ver) + L" más", rect(r.left + E(s, 7), r.top, r.right - r.left, E(s, 20)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            std::wstring t;
            for (int k = ver; k < n; ++k) t += (t.empty() ? L"" : L"\n") + arriba[i][(std::size_t)k].t;
            anadirPista(s, r, t);
        }
    }
    y += altoSueltos;

    p->rejilla = rect(x0, y, anchoDia * 7, horas * altoHora);
    p->horaInicio = desde;
    p->horaFin = hasta;
    auto yDe = [&](int minuto) { return y + (int)((long long)(minuto - desde) * altoHora / 60); };
    for (int h = 0; h <= horas; ++h) {
        rellenar(dc, rect(x0, y + h * altoHora, anchoDia * 7, 1), mezcla(tm.fondo, tm.texto, h == 0 ? 0.30 : 0.10));
        accesible::Callado callado;  // cada rato ya dice su hora
        if (h < horas)
            texto(dc, s->f.mini, tm.textoSuave, gui::aW(plan::hora(desde + h * 60)), rect(a.x + E(s, 4), y + h * altoHora - E(s, 1), canal - E(s, 12), E(s, 16)), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
    for (int i = 1; i < 7; ++i) rellenar(dc, rect(x0 + i * anchoDia, y, 1, horas * altoHora), mezcla(tm.fondo, tm.texto, 0.08));
    accesible::describir(accesible::NADA);
    zona(s, p->rejilla, P_REJILLA);

    for (int i = 0; i < 7; ++i) {
        const Fecha d = plan::sumarDias(lunes, i);
        int x = x0 + i * anchoDia;
        for (const plan::Clase& k : plan::clasesDelDia(c, d)) {
            if (k.inicio < 0) continue;
            RECT r = rect(x + E(s, 3), yDe(k.inicio) + 1, anchoDia - E(s, 6), yDe(k.fin) - yDe(k.inicio) - 2);
            redondeado(dc, r, E(s, 7), mezcla(tm.fondo, tm.texto, 0.06), mezcla(tm.fondo, tm.texto, 0.16));
            texto(dc, s->f.negrita, tm.textoSuave, gui::aW(c.asignaturas[k.asignatura].codigo), rect(r.left + E(s, 10), r.top + E(s, 4), r.right - r.left - E(s, 14), E(s, 20)),
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            if (r.bottom - r.top > E(s, 42)) texto(dc, s->f.mini, tm.textoSuave, c.asignaturas[k.asignatura].aula.empty() ? std::wstring(L"Clase") : gui::aW(c.asignaturas[k.asignatura].aula), rect(r.left + E(s, 10), r.top + E(s, 23), r.right - r.left - E(s, 14), E(s, 16)), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            anadirPista(s, r, L"Clase de " + gui::aW(c.asignaturas[k.asignatura].nombre + ", " + plan::hora(k.inicio) + "–" + plan::hora(k.fin)));
        }
        for (const Evento& e : c.eventos) {
            if (e.inicio < 0 || !plan::mismoDia(e.dia, d)) continue;
            const int fin = std::min(hasta, e.inicio + std::max(30, e.minutos));
            RECT r = rect(x + E(s, 3), yDe(e.inicio) + 1, anchoDia - E(s, 6), yDe(fin) - yDe(e.inicio) - 2);
            const bool h = encima(s, P_EVENTO, e.id);
            redondeado(dc, r, E(s, 7), mezcla(tm.fondo, tm.texto, h ? 0.10 : 0.03), mezcla(tm.fondo, tm.texto, 0.34));
            const int xt = r.left + E(s, 9), wt = r.right - r.left - E(s, 13);
            texto(dc, s->f.peque, tm.texto, gui::aW(e.titulo), rect(xt, r.top + E(s, 4), wt, std::min(E(s, 36), (int)(r.bottom - r.top) - E(s, 6))), DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS | DT_EDITCONTROL);
            accesible::describir(accesible::BOTON, gui::aW(e.titulo) + L", " + diaLargo(e.dia) + L", " + cuandoEvento(e));
            zona(s, r, P_EVENTO, e.id);
            anadirPista(s, r, gui::aW(e.titulo) + L"\n" + cuandoEvento(e));
        }
    }
    for (int dia = 0; dia < 7; ++dia) {
        // Los que se pisan se ponen uno al lado del otro
        std::vector<const Bloque*> v;
        for (const Bloque& b : c.bloques)
            if (b.dia.numeroDeDia() - primero == dia && !(p->arrastre && b.id == p->arrastreId && p->arrastreMovido)) v.push_back(&b);
        std::stable_sort(v.begin(), v.end(), [](const Bloque* q, const Bloque* w) { return q->inicio < w->inicio; });
        std::vector<int> col(v.size(), 0), de(v.size(), 1);
        for (std::size_t i = 0; i < v.size();) {
            std::vector<int> finDe;  // cuando acaba lo ultimo de cada columna
            int fin = v[i]->inicio;
            std::size_t j = i;
            for (; j < v.size() && (j == i || v[j]->inicio < fin); ++j) {
                std::size_t k = 0;
                while (k < finDe.size() && finDe[k] > v[j]->inicio) ++k;
                if (k == finDe.size()) finDe.push_back(0);
                finDe[k] = v[j]->inicio + v[j]->minutos;
                col[j] = (int)k;
                fin = std::max(fin, finDe[k]);
            }
            for (std::size_t k = i; k < j; ++k) de[k] = (int)finDe.size();
            i = j;
        }
        for (std::size_t i = 0; i < v.size(); ++i) {
            const Bloque& b = *v[i];
            const int util = anchoDia - E(s, 6), w = util / de[i];
            RECT r = rect(x0 + dia * anchoDia + E(s, 3) + col[i] * w, yDe(b.inicio) + 1, w - (col[i] + 1 < de[i] ? E(s, 2) : 0), std::max(E(s, 18), yDe(b.inicio + b.minutos) - yDe(b.inicio) - 2));
            dibujarBloque(p, dc, r, b, false);
            accesible::describir(accesible::BOTON, gui::aW(b.asignatura.empty() ? b.que : b.asignatura + ", " + b.que) + L", " + diaLargo(b.dia) + L", de " + gui::aW(plan::hora(b.inicio)) + L" a " +
                                                       gui::aW(plan::hora(b.inicio + b.minutos)) + (b.hecho ? L", hecho" : L""));
            zona(s, r, P_BLOQUE_MENU, b.id);
            p->bloques.push_back({r, b.id});
        }
    }
    if (p->arrastre && p->arrastreMovido) {
        const Bloque& b = p->arrastrado;
        long d = b.dia.numeroDeDia() - primero;
        dibujarBloque(p, dc, rect(x0 + (int)d * anchoDia + E(s, 3), yDe(b.inicio) + 1, anchoDia - E(s, 6), std::max(E(s, 18), yDe(b.inicio + b.minutos) - yDe(b.inicio) - 2)), b, true);
    }
    // La hora que es
    long d = hoy.numeroDeDia() - primero;
    int m = plan::ahoraEnMinutos(ahora);
    if (d >= 0 && d <= 6 && m >= desde && m <= hasta) {
        int x = x0 + (int)d * anchoDia, yy = yDe(m);
        rellenar(dc, rect(x, yy - E(s, 1), anchoDia, std::max(2, E(s, 2))), tm.mal);
        circulo(dc, x, yy, E(s, 4), tm.mal);
    }
    if (!previsto) {
        const bool sin = c.asignaturas.empty();  // sin asignaturas no hay nada que repartir: se empieza por ahi
        const std::wstring titulo = sin ? L"Primero, tus asignaturas" : L"Aún no hay plan para esta semana";
        const std::wstring q = sin ? L"Añádelas con sus pruebas y aquí tendrás un plan de estudio hecho para tus horas libres."
                                   : L"«Repartir la semana» da más tiempo a lo que antes llega, más pesa y más nota necesita. Después puedes mover cada rato.";
        const int wr = std::min(E(s, 460), (int)(p->rejilla.right - p->rejilla.left) - E(s, 40)), wt = wr - E(s, 48);
        const int hr = altoTexto(dc, s->f.subtitulo, titulo, wt) + altoTexto(dc, s->f.texto, q, wt) + E(s, 52 + 58);
        const RECT r = rect((p->rejilla.left + p->rejilla.right - wr) / 2, p->rejilla.top + E(s, 40), wr, hr);
        redondeado(dc, r, E(s, 8), tm.panel, tm.borde);
        zona(s, r, A_BLOQUEO);  // que pulsar el cartel no cree un rato debajo
        const int yv = r.top + E(s, 22), ht = altoTexto(dc, s->f.subtitulo, titulo, wt);
        texto(dc, s->f.subtitulo, tm.texto, titulo, rect(r.left + E(s, 24), yv, wt, ht));
        parrafo(s, dc, s->f.texto, tm.textoSuave, q, r.left + E(s, 24), yv + ht + E(s, 6), wt);
        const std::wstring b = sin ? L"Nueva asignatura" : L"Repartir la semana";
        boton(s, dc, rect(r.left + E(s, 24), r.bottom - E(s, 60), anchoBoton(p, dc, b), E(s, 40)), b, sin ? P_ASIG_NUEVA : P_REPARTIR, 0, PRIMARIO);
    }
    return caja.bottom;
}

// ============================================================== calendario

int pintarMes(Panel* p, HDC dc, Area a) {
    Estado* s = &p->ui;
    const gui::Tema& tm = gui::tema();
    Curso& c = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    Fecha primero = hoy;
    primero.dia = 1;
    int indice = primero.anio * 12 + primero.mes - 1 + p->mes;
    primero.anio = indice / 12;
    primero.mes = indice % 12 + 1;
    const int dias = Fecha::diasEnMes(primero.anio, primero.mes);

    int pruebas = 0, tareas = 0;
    for (const Asignatura& q : c.asignaturas)
        for (const Examen& e : q.examenes) pruebas += e.fecha.anio == primero.anio && e.fecha.mes == primero.mes;
    for (const Tarea& t : c.tareas) tareas += !t.hecha && t.fecha.anio == primero.anio && t.fecha.mes == primero.mes;
    const int hb = E(s, 38);
    const std::wstring tc = L"Importar o exportar";
    const int wc = anchoBoton(p, dc, tc, true);
    int bx = a.x + a.w - wc;
    botonIcono(s, dc, rect(bx, a.y + E(s, 2), wc, hb), "calendar-days", tc, P_ICS_MENU);
    anadirPista(s, rect(bx, a.y + E(s, 2), wc, hb), L"Trae el calendario de la universidad, de Google o de Outlook (.ics) o llévate el tuyo al móvil");
    bx -= hb + E(s, 12);
    flecha(p, dc, rect(bx, a.y + E(s, 2), hb, hb), P_MES_MOVER, 1, L"Mes siguiente");
    bx -= hb;
    flecha(p, dc, rect(bx, a.y + E(s, 2), hb, hb), P_MES_MOVER, -1, L"Mes anterior");
    if (p->mes) {
        int w = anchoBoton(p, dc, L"Hoy");
        bx -= w + E(s, 6);
        boton(s, dc, rect(bx, a.y + E(s, 2), w, hb), L"Hoy", P_MES_MOVER, 0);
    }
    std::wstring titulo = mayuscula(gui::aW(Fecha::nombreMes(primero.mes))) + L" de " + std::to_wstring(primero.anio);
    std::wstring sub = pruebas ? plural(pruebas, L"prueba", L"pruebas") : L"Ninguna prueba";
    sub += tareas ? L" y " + plural(tareas, L"tarea pendiente", L"tareas pendientes") + L" este mes." : L" este mes.";
    a.y += cabeceraPantalla(p, dc, a, titulo, sub, a.x + a.w - bx + E(s, 12));

    const bool lado = a.w >= E(s, 840);
    const int hueco = E(s, 28), wd = lado ? E(s, 256) : a.w, wm = lado ? a.w - wd - hueco : a.w;
    // Columnas: de lunes a domingo (o empezando en domingo), con o sin fin de semana
    std::vector<int> cols;
    for (int i = 0; i < 7; ++i) {
        int d = c.ajustes.primerDiaLunes ? i : (i + 6) % 7;
        if (d >= 5 && !c.ajustes.mostrarFinDeSemana) continue;
        cols.push_back(d);
    }
    const int n = (int)cols.size(), anchoCol = wm / n;
    auto filaDe = [&](int dia) {
        Fecha f = primero;
        int d0 = f.diaSemana(), off = c.ajustes.primerDiaLunes ? d0 : (d0 + 1) % 7;
        return (off + dia - 1) / 7;
    };
    const int filas = filaDe(dias) + 1, cab = E(s, 38);
    const int quedan = s->cuerpo.bottom - E(s, 28) - (a.y + s->scroll) - cab - E(s, 8) - E(s, 30);  // 30 de la leyenda
    const int alto = std::max(E(s, 84), std::min(E(s, 128), quedan / filas));
    RECT caja = rect(a.x, a.y, wm, cab + filas * alto + E(s, 8));
    for (int k = 0; k < n; ++k)
        texto(dc, s->f.peque, tm.textoSuave, mayuscula(std::wstring(nombreDia(cols[(std::size_t)k])).substr(0, 3)), rect(a.x + E(s, 7) + k * anchoCol, a.y, anchoCol, E(s, 32)),
              DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    for (int k = 0; k <= filas; ++k) rellenar(dc, rect(a.x, a.y + cab + k * alto, n * anchoCol, 1), mezcla(tm.fondo, tm.texto, k ? 0.12 : 0.45));
    for (int dia = 1; dia <= dias; ++dia) {
        Fecha f = primero;
        f.dia = dia;
        int col = -1;
        for (int k = 0; k < n; ++k)
            if (cols[(std::size_t)k] == f.diaSemana()) col = k;
        if (col < 0) continue;
        RECT r = rect(a.x + col * anchoCol, a.y + cab + filaDe(dia) * alto, anchoCol, alto);
        const bool es = plan::mismoDia(f, hoy), elegido = plan::mismoDia(f, p->dia), pasado = f.numeroDeDia() < hoy.numeroDeDia();
        RECT dentro = {r.left + E(s, 1), r.top + E(s, 3), r.right - E(s, 1), r.bottom - E(s, 2)};
        if (elegido) redondeado(dc, dentro, E(s, 6), mezcla(tm.fondo, tm.acento, tm.oscuro ? 0.16 : 0.10));
        else if (encima(s, P_DIA, (int)f.numeroDeDia())) redondeado(dc, dentro, E(s, 6), mezcla(tm.fondo, tm.texto, 0.05));
        std::vector<Suelto> v = sueltos(f, false);
        std::wstring leido = diaLargo(f) + (es ? L", hoy" : L"");
        for (const Suelto& q : v) leido += L", " + q.t;
        accesible::describir(accesible::CELDA, leido, elegido);
        zona(s, r, P_DIA, (int)f.numeroDeDia());
        RECT rn = rect(r.left + E(s, 7), r.top + E(s, 7), E(s, 26), E(s, 24));
        if (es) redondeado(dc, rn, E(s, 12), tm.acento);
        texto(dc, es ? s->f.negrita : s->f.peque, es ? gui::tintaSobre(tm.acento) : pasado ? tm.textoSuave : tm.texto, std::to_wstring(dia), rn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        int min = 0;
        for (const Bloque& b : c.bloques) min += plan::mismoDia(b.dia, f) ? b.minutos : 0;
        if (min) {
            RECT rm = rect(r.left + E(s, 34), r.top + E(s, 7), anchoCol - E(s, 42), E(s, 24));
            std::wstring t = gui::aW(plan::duracion(min));
            if (anchoTexto(dc, s->f.mini, t) > rm.right - rm.left) t = std::to_wstring((min + 30) / 60) + L" h";
            texto(dc, s->f.mini, tm.textoSuave, t, rm, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            anadirPista(s, rm, gui::aW(plan::duracion(min)) + L" de estudio en el plan");
        }
        const int paso = std::max(E(s, 21), altoDeLetra(dc, s->f.mini) + E(s, 4));
        int y = r.top + E(s, 34), caben = std::max(0, (int)(r.bottom - E(s, 2) - y) / paso), ver = (int)v.size() > caben ? caben - 1 : (int)v.size();
        // Si sobra sitio, los rotulos que no caben en un renglon usan dos
        int libres = (int)v.size() > ver ? 0 : caben - ver, usados = 0;
        for (int k = 0; k < ver; ++k) {
            const Suelto& q = v[(std::size_t)k];
            const int hay = anchoCol - E(s, q.tipo == 0 || q.tipo == 3 ? 20 : 26);
            bool dos = libres > 0 && anchoTexto(dc, s->f.mini, q.t) > hay;
            std::wstring palabra;
            for (const wchar_t ch : q.t + L" ")  // una palabra que no cabe entera se partiria: mejor un renglon con puntos
                if (ch != L' ') palabra += ch;
                else dos = dos && anchoTexto(dc, s->f.mini, palabra) <= hay, palabra.clear();
            dibujarSuelto(p, dc, rect(r.left + E(s, 5), y + usados * paso, anchoCol - E(s, 10), (dos ? 2 * paso : paso) - E(s, dos ? 4 : 2)), q, f);
            usados += dos ? 2 : 1, libres -= dos;
        }
        if ((int)v.size() > ver) texto(dc, s->f.mini, tm.textoSuave, std::to_wstring((int)v.size() - ver) + L" más", rect(r.left + E(s, 12), y + usados * paso, anchoCol, paso - E(s, 2)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }

    // --- Que es cada marca
    {
        int lx = caja.left + E(s, 8);
        const int ly = caja.bottom + E(s, 10), lh = E(s, 18);
        auto clave = [&](const std::wstring& t, const std::function<void(int, int)>& dibujo) {
            dibujo(lx, ly + lh / 2);
            const int w = anchoTexto(dc, s->f.peque, t);
            texto(dc, s->f.peque, tm.textoSuave, t, rect(lx + E(s, 20), ly, w + 2, lh), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            lx += E(s, 20) + w + E(s, 22);
        };
        clave(L"Prueba pendiente", [&](int x, int cy) { redondeado(dc, rect(x, cy - E(s, 5), E(s, 14), E(s, 10)), E(s, 3), tm.acento); });
        clave(L"Prueba con nota", [&](int x, int cy) { redondeado(dc, rect(x, cy - E(s, 5), E(s, 14), E(s, 10)), E(s, 3), mezcla(tm.fondo, tm.acento, 0.35)); });
        clave(L"Evento", [&](int x, int cy) { redondeado(dc, rect(x, cy - E(s, 5), E(s, 14), E(s, 10)), E(s, 3), tm.fondo, mezcla(tm.fondo, tm.texto, 0.45)); });
        clave(L"Tarea", [&](int x, int cy) { contorno(dc, rect(x + E(s, 3), cy - E(s, 4), E(s, 8), E(s, 8)), E(s, 2), tm.textoSuave, (float)std::max(1, E(s, 1))); });
    }

    // --- El dia elegido
    int yd = lado ? a.y : caja.bottom + E(s, 30) + hueco, xd = lado ? a.x + wm + hueco : a.x;
    struct Linea { std::wstring t, sub; COLORREF c; int accion, dato; };
    std::vector<Linea> l;
    for (std::size_t i = 0; i < c.asignaturas.size(); ++i)
        for (const Examen& e : c.asignaturas[i].examenes)
            if (plan::mismoDia(e.fecha, p->dia)) {
                std::wstring det = L"Vale el " + num(e.ponderacion, 0) + L" %";
                if (e.calificado) det += L"  ·  nota " + num(e.nota);
                if (!e.apuntes.empty()) det += L"  ·  " + gui::aW(e.apuntes);
                l.push_back({gui::aW(e.nombre + " de " + c.asignaturas[i].codigo), det, colorDe(i), P_ASIG_VER, (int)i * 100});
            }
    for (const Tarea& t : c.tareas)
        if (t.tieneFecha() && plan::mismoDia(t.fecha, p->dia))
            l.push_back({gui::aW(t.texto), t.hecha ? L"Tarea hecha" : t.minutos ? L"Tarea, " + gui::aW(plan::duracion(t.minutos)) : L"Tarea", colorDeCodigo(t.asignatura), P_TAREA_EDITAR, t.id});
    for (const Evento& e : c.eventos)
        if (plan::mismoDia(e.dia, p->dia)) l.push_back({gui::aW(e.titulo), cuandoEvento(e), colorDeCodigo(e.asignatura), P_EVENTO, e.id});
    for (const plan::Clase& k : plan::clasesDelDia(c, p->dia))
        l.push_back({gui::aW(c.asignaturas[k.asignatura].nombre), k.inicio < 0 ? L"Clase" : L"Clase, " + gui::aW(plan::hora(k.inicio) + "–" + plan::hora(k.fin)), colorDe(k.asignatura), P_ASIG_VER, (int)k.asignatura * 100});
    for (const Bloque& b : c.bloques)
        if (plan::mismoDia(b.dia, p->dia))
            l.push_back({gui::aW(b.asignatura.empty() ? b.que : b.asignatura + "  " + b.que), L"Estudio, " + gui::aW(plan::hora(b.inicio) + "–" + plan::hora(b.inicio + b.minutos)) + (b.hecho ? L", hecho" : L""),
                         colorDeCodigo(b.asignatura), P_BLOQUE_EDITAR, b.id});
    const int altoCab = altoDeLetra(dc, s->f.subtitulo);
    texto(dc, s->f.subtitulo, tm.texto, mayuscula(diaLargo(p->dia)), rect(xd, yd, wd, altoCab), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    const int altoP = altoDeLetra(dc, s->f.peque);
    texto(dc, s->f.peque, tm.textoSuave, mayuscula(cuentaAtras(hoy.diasHasta(p->dia))), rect(xd, yd + altoCab + E(s, 2), wd, altoP), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    int y = yd + altoCab + altoP + E(s, 12);
    rellenar(dc, rect(xd, y, wd, 1), mezcla(tm.fondo, tm.texto, 0.45));
    ++y;
    if (l.empty()) {
        texto(dc, s->f.texto, tm.textoSuave, L"Nada apuntado este día.", rect(xd, y, wd, E(s, 52)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        y += E(s, 52);
    }
    for (const Linea& q : l) {
        Fila f;
        f.t = q.t;
        f.sub = q.sub;
        f.c = q.c;
        f.accion = q.accion;
        f.dato_ = q.dato;
        panel::fila(p, dc, xd, y, wd, f);
        y += E(s, ALTO_FILA);
    }
    y += E(s, 16);
    boton(s, dc, rect(xd, y, wd, hb), L"Añadir a este día", P_NUEVO_EN_DIA);
    return std::max((int)caja.bottom + E(s, 30), y + hb);
}

// ================================================================ acciones

bool semanaAccion(Panel* p, int accion, int dato) {
    Curso& c = app::curso();
    Estado* s = &p->ui;
    switch (accion) {
        case P_REPARTIR:
            if (dato == 1) p->semana = 0;
            if (repartir(p) && dato == 1) irA(S_SEMANA);
            return true;
        case P_SEMANA_MOVER:
            p->semana = dato ? std::max(-104, std::min(104, p->semana + dato)) : 0;
            repintar(s);
            return true;
        case P_VACIAR: {
            const long primero = lunesVisto(p).numeroDeDia();
            c.bloques.erase(std::remove_if(c.bloques.begin(), c.bloques.end(), [&](const Bloque& b) {
                                long d = b.dia.numeroDeDia() - primero;
                                return !b.hecho && d >= 0 && d <= 6;
                            }), c.bloques.end());
            app::guardar(L"Semana vaciada");
            return true;
        }
        case P_BLOQUE_NUEVO: {
            Fecha d = lunesVisto(p), hoy = plan::soloDia(Fecha::hoy());
            if (d.numeroDeDia() < hoy.numeroDeDia() && p->semana == 0) d = hoy;
            app::nuevoBloque(d, c.perfil.horaEstudio);
            return true;
        }
        case P_REJILLA: {
            const RECT& r = p->rejilla;
            if (!PtInRect(&r, s->raton)) return true;
            int d = std::min(6, (int)((s->raton.x - r.left) * 7 / std::max(1L, r.right - r.left)));
            int m = p->horaInicio + (int)((long long)(s->raton.y - r.top) * (p->horaFin - p->horaInicio) / std::max(1L, r.bottom - r.top));
            app::nuevoBloque(plan::sumarDias(lunesVisto(p), d), m / 30 * 30);
            return true;
        }
        case P_BLOQUE_MENU: {
            Bloque* b = bloquePorId(dato);
            if (!b) return true;
            std::vector<OpcionMenu> m;
            if (!b->hecho) m.push_back({L"Empezar ahora", P_EMPEZAR_BLOQUE, dato, false});
            m.push_back({b->hecho ? L"Marcar como pendiente" : L"Marcar como hecho", P_BLOQUE_HECHO, dato, false});
            m.push_back({L"Editar", P_BLOQUE_EDITAR, dato, false});
            m.push_back({L"Quitar", P_BLOQUE_BORRAR, dato, true});
            abrirMenu(s, m);
            return true;
        }
        case P_BLOQUE_EDITAR: app::editarBloque(dato); return true;
        case P_BLOQUE_BORRAR:
            c.bloques.erase(std::remove_if(c.bloques.begin(), c.bloques.end(), [&](const Bloque& b) { return b.id == dato; }), c.bloques.end());
            app::guardar(L"Rato de estudio quitado");
            return true;
        case P_MES_MOVER:
            p->mes = dato ? p->mes + dato : 0;
            if (!dato) p->dia = plan::soloDia(Fecha::hoy());
            repintar(s);
            return true;
        case P_DIA: {
            p->dia = desdeNumero(dato);
            const Fecha hoy = Fecha::hoy();
            p->mes = (p->dia.anio * 12 + p->dia.mes) - (hoy.anio * 12 + hoy.mes);
            repintar(s);
            return true;
        }
        case P_NUEVO_EN_DIA:
            abrirMenu(s, {{L"Una tarea", P_TAREA_EN_DIA, 0, false}, {L"Una prueba", P_PRUEBA_EN_DIA, 0, false}, {L"Un evento", P_EVENTO_EN_DIA, 0, false}});
            return true;
        case P_PRUEBA_EN_DIA: app::nuevaPrueba(-1, p->dia); return true;
        case P_TAREA_EN_DIA: app::editarTarea(0); return true;  // 0 = nueva, para el dia elegido
        case P_EVENTO_EN_DIA: app::editarEvento(0, s->seccion == S_CALENDARIO ? p->dia : plan::soloDia(Fecha::hoy())); return true;
        case P_EVENTO:
            if (const Evento* e = eventoPorId(dato)) app::editarEvento(dato, e->dia);
            return true;
        case P_EVENTO_BORRAR:
            c.eventos.erase(std::remove_if(c.eventos.begin(), c.eventos.end(), [&](const Evento& e) { return e.id == dato; }), c.eventos.end());
            app::guardar(L"Evento quitado");
            return true;
        case P_ICS_MENU: {
            std::vector<OpcionMenu> m = {{L"Importar un calendario (.ics)", P_ICS_IMPORTAR, 0, false}, {L"Exportar el mío (.ics)", P_ICS_EXPORTAR, 0, false}};
            std::vector<std::string> de;
            for (const Evento& e : c.eventos)
                if (!e.origen.empty() && std::find(de.begin(), de.end(), e.origen) == de.end()) de.push_back(e.origen);
            for (std::size_t i = 0; i < de.size() && i < 6; ++i) m.push_back({L"Quitar «" + gui::aW(de[i]) + L"»", P_ICS_QUITAR, (int)i, true});
            abrirMenu(s, m);
            return true;
        }
        case P_ICS_IMPORTAR: app::importarCalendario(); return true;
        case P_ICS_EXPORTAR: app::exportarCalendario(); return true;
        case P_ICS_QUITAR: {
            std::vector<std::string> de;
            for (const Evento& e : c.eventos)
                if (!e.origen.empty() && std::find(de.begin(), de.end(), e.origen) == de.end()) de.push_back(e.origen);
            if (dato < 0 || dato >= (int)de.size()) return true;
            const std::string cual = de[(std::size_t)dato];
            c.eventos.erase(std::remove_if(c.eventos.begin(), c.eventos.end(), [&](const Evento& e) { return e.origen == cual; }), c.eventos.end());
            app::guardar(L"Calendario quitado");
            return true;
        }
        default: return false;
    }
}

// Arrastrar bloques: moverlos de dia y de hora, o cambiar su duracion desde el borde de abajo.
bool semanaRaton(Panel* p, UINT msg, POINT pt) {
    Estado* s = &p->ui;
    if (s->seccion != S_SEMANA || s->comandos) return false;
    const RECT& r = p->rejilla;
    const int minutosVista = std::max(60, p->horaFin - p->horaInicio), altoR = std::max(1L, r.bottom - r.top), anchoR = std::max(1L, r.right - r.left);
    auto minutoEn = [&](int y) { return p->horaInicio + (int)((long long)(y - r.top) * minutosVista / altoR); };
    auto bloqueEn = [&]() -> const BloqueVisto* {
        if (!PtInRect(&s->cuerpo, pt)) return NULL;
        for (auto it = p->bloques.rbegin(); it != p->bloques.rend(); ++it)
            if (PtInRect(&it->r, pt)) return &*it;
        return NULL;
    };
    switch (msg) {
        case WM_SETCURSOR: {
            if (p->arrastre) {
                SetCursor(LoadCursorW(NULL, p->arrastre == 2 ? IDC_SIZENS : IDC_SIZEALL));
                return true;
            }
            const BloqueVisto* b = s->menu.empty() ? bloqueEn() : NULL;
            if (b && pt.y > b->r.bottom - E(s, 7)) {
                SetCursor(LoadCursorW(NULL, IDC_SIZENS));
                return true;
            }
            return false;
        }
        case WM_LBUTTONDOWN: {
            const BloqueVisto* b = s->menu.empty() ? bloqueEn() : NULL;
            Bloque* m = b ? bloquePorId(b->id) : NULL;
            if (!m) return false;
            p->arrastre = pt.y > b->r.bottom - E(s, 7) ? 2 : 1;
            p->arrastreId = b->id;
            p->arrastreAgarre = minutoEn(pt.y) - m->inicio;
            p->arrastreMovido = false;
            p->arrastreInicio = pt;
            p->arrastrado = *m;
            SetCapture(s->ventana);
            return true;
        }
        case WM_MOUSEMOVE: {
            if (!p->arrastre) return false;
            if (!p->arrastreMovido && std::abs(pt.x - p->arrastreInicio.x) + std::abs(pt.y - p->arrastreInicio.y) < E(s, 5)) return true;
            p->arrastreMovido = true;
            Bloque& b = p->arrastrado;
            if (p->arrastre == 1) {
                int d = std::max(0, std::min(6, (int)((pt.x - r.left) * 7 / anchoR)));
                int m = minutoEn(pt.y) - p->arrastreAgarre;
                m = (int)std::floor((m + PASO / 2.0) / PASO) * PASO;
                b.dia = plan::sumarDias(lunesVisto(p), d);
                b.inicio = std::max(p->horaInicio, std::min(p->horaFin - b.minutos, m));
            } else {
                int fin = (minutoEn(pt.y) + PASO / 2) / PASO * PASO;
                b.minutos = std::max(PASO, std::min(p->horaFin, fin) - b.inicio);
            }
            repintar(s);
            return true;
        }
        case WM_LBUTTONUP: {
            if (!p->arrastre) return false;
            const bool movido = p->arrastreMovido;
            const int id = p->arrastreId;
            const Bloque nuevo = p->arrastrado;
            p->arrastre = 0;
            ReleaseCapture();
            if (!movido) {
                s->raton = pt;
                lis::ejecutar(s, P_BLOQUE_MENU, id);
                return true;
            }
            if (Bloque* b = bloquePorId(id)) {
                const bool cambia = !plan::mismoDia(b->dia, nuevo.dia) || b->inicio != nuevo.inicio || b->minutos != nuevo.minutos;
                if (cambia) {
                    *b = nuevo;
                    b->fijo = true;  // lo que mueves tu ya no lo cambia el reparto
                    if (plan::choca(app::curso(), b->dia, b->inicio, b->minutos, b->id)) app::guardar(L"Movido. Se pisa con otra cosa");
                    else app::guardar(mayuscula(diaCorto(nuevo.dia)) + L", de " + gui::aW(plan::hora(nuevo.inicio)) + L" a " + gui::aW(plan::hora(nuevo.inicio + nuevo.minutos)));
                }
            }
            repintar(s);
            return true;
        }
        default: return false;
    }
}

}  // namespace panel
