// Ics.cpp - Lee y escribe calendarios iCalendar (RFC 5545), lo justo para los que se usan de verdad.
#include "Ics.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <map>
#include <set>

#include "Planificador.hpp"

namespace {

struct Linea {
    std::string nombre, valor;
    std::map<std::string, std::string> p;  // parametros: TZID, VALUE...
};

std::string mayusculas(std::string t) {
    for (char& c : t)
        if ((unsigned char)c < 128) c = (char)std::toupper((unsigned char)c);
    return t;
}

// Las lineas largas siguen en la siguiente, que empieza por un espacio
std::vector<std::string> desplegar(const std::string& t) {
    std::vector<std::string> v;
    std::string l;
    for (std::size_t i = 0; i <= t.size(); ++i) {
        const char c = i < t.size() ? t[i] : '\n';
        if (c == '\r') continue;
        if (c != '\n') {
            l += c;
            continue;
        }
        if (!v.empty() && !l.empty() && (l[0] == ' ' || l[0] == '\t')) v.back() += l.substr(1);
        else v.push_back(l);
        l.clear();
    }
    return v;
}

bool separar(const std::string& t, Linea& l) {
    bool comillas = false;
    std::size_t dos = std::string::npos;
    std::vector<std::size_t> cortes;
    for (std::size_t i = 0; i < t.size(); ++i) {
        if (t[i] == '"') comillas = !comillas;
        else if (!comillas && t[i] == ';') cortes.push_back(i);
        else if (!comillas && t[i] == ':') {
            dos = i;
            break;
        }
    }
    if (dos == std::string::npos) return false;
    l = Linea();
    l.valor = t.substr(dos + 1);
    cortes.push_back(dos);
    l.nombre = mayusculas(t.substr(0, cortes[0]));
    for (std::size_t k = 0; k + 1 < cortes.size(); ++k) {
        const std::string q = t.substr(cortes[k] + 1, cortes[k + 1] - cortes[k] - 1);
        const std::size_t e = q.find('=');
        if (e != std::string::npos) l.p[mayusculas(q.substr(0, e))] = q.substr(e + 1);
    }
    return true;
}

std::string sinEscapar(const std::string& t) {
    std::string r;
    for (std::size_t i = 0; i < t.size(); ++i) {
        if (t[i] != '\\' || i + 1 >= t.size()) {
            r += t[i];
            continue;
        }
        const char c = t[++i];
        r += c == 'n' || c == 'N' ? ' ' : c;
    }
    const std::size_t a = r.find_first_not_of(" \t"), b = r.find_last_not_of(" \t");
    return a == std::string::npos ? std::string() : r.substr(a, b - a + 1);
}

// «20261014», «20261014T093000» o «20261014T073000Z». hora = -1 si es un dia entero.
bool leerFecha(const std::string& t, Fecha& f) {
    if (t.size() < 8 || t.substr(0, 8).find_first_not_of("0123456789") != std::string::npos) return false;
    f = Fecha();
    f.anio = std::atoi(t.substr(0, 4).c_str());
    f.mes = std::atoi(t.substr(4, 2).c_str());
    f.dia = std::atoi(t.substr(6, 2).c_str());
    f.hora = -1;
    if (f.anio < 1971 || f.anio > 2200 || !f.valida()) return false;
    if (t.size() < 13 || (t[8] != 'T' && t[8] != 't')) return true;
    if (t.substr(9, 4).find_first_not_of("0123456789") != std::string::npos) return false;
    f.hora = std::atoi(t.substr(9, 2).c_str());
    f.minuto = std::atoi(t.substr(11, 2).c_str());
    if (f.hora > 23 || f.minuto > 59) return false;
    if (mayusculas(t).find('Z') == std::string::npos) return true;
    std::tm utc = std::tm();
    utc.tm_year = f.anio - 1900;
    utc.tm_mon = f.mes - 1;
    utc.tm_mday = f.dia;
    utc.tm_hour = f.hora;
    utc.tm_min = f.minuto;
    const __time64_t s = _mkgmtime64(&utc);
    std::tm local = std::tm();
    if (s < 0 || _localtime64_s(&local, &s)) return true;
    f.anio = local.tm_year + 1900;
    f.mes = local.tm_mon + 1;
    f.dia = local.tm_mday;
    f.hora = local.tm_hour;
    f.minuto = local.tm_min;
    return true;
}

// «PT1H30M», «P1D» -> minutos
int leerDuracion(const std::string& t) {
    int total = 0, n = 0;
    for (const char c : t) {
        if (std::isdigit((unsigned char)c)) n = std::min(100000, n * 10 + (c - '0'));
        else {
            const char m = (char)std::toupper((unsigned char)c);
            if (m == 'W') total += n * 7 * 1440;
            else if (m == 'D') total += n * 1440;
            else if (m == 'H') total += n * 60;
            else if (m == 'M') total += n;
            n = 0;
        }
    }
    return total;
}

struct Regla {
    std::string cada;                    // DAILY, WEEKLY, MONTHLY, YEARLY
    int intervalo = 1, veces = 0;
    Fecha hasta;
    std::set<int> dias;                  // 0 = lunes
};

Regla leerRegla(const std::string& t) {
    Regla r;
    std::string q;
    for (const char c : t + ";") {
        if (c != ';') {
            q += c;
            continue;
        }
        const std::size_t e = q.find('=');
        const std::string k = mayusculas(q.substr(0, e)), v = e == std::string::npos ? "" : mayusculas(q.substr(e + 1));
        if (k == "FREQ") r.cada = v;
        else if (k == "INTERVAL") r.intervalo = std::max(1, std::atoi(v.c_str()));
        else if (k == "COUNT") r.veces = std::max(0, std::atoi(v.c_str()));
        else if (k == "UNTIL") leerFecha(v, r.hasta);
        else if (k == "BYDAY") {
            static const char* D[] = {"MO", "TU", "WE", "TH", "FR", "SA", "SU"};
            for (int d = 0; d < 7; ++d)
                if (v.find(D[d]) != std::string::npos) r.dias.insert(d);
        }
        q.clear();
    }
    return r;
}

std::string escapar(const std::string& t) {
    std::string r;
    for (const char c : t) {
        if (c == '\\' || c == ';' || c == ',') r += '\\';
        if (c == '\n') r += "\\n";
        else if (c != '\r') r += c;
    }
    return r;
}

// Como mucho 75 bytes por linea, sin partir una letra con tilde
void linea(std::string& out, const std::string& t) {
    std::size_t i = 0, cabe = 75;
    while (t.size() - i > cabe) {
        std::size_t n = cabe;
        while (n > 1 && ((unsigned char)t[i + n] & 0xC0) == 0x80) --n;
        out += t.substr(i, n) + "\r\n ";
        i += n;
        cabe = 74;
    }
    out += t.substr(i) + "\r\n";
}

std::string dia(const Fecha& f) {
    char b[48];
    std::snprintf(b, sizeof(b), "%04d%02d%02d", f.anio, f.mes, f.dia);
    return b;
}

std::string momento(const Fecha& f, int minutos) {
    const Fecha d = plan::sumarDias(f, minutos / 1440);
    char b[24];
    std::snprintf(b, sizeof(b), "T%02d%02d00", minutos % 1440 / 60, minutos % 60);
    return dia(d) + b;
}

}  // namespace

namespace ics {

bool leer(const std::string& texto, const Fecha& desde, const Fecha& hasta, std::vector<Evento>& eventos, std::string& error) {
    eventos.clear();
    error.clear();
    if (mayusculas(texto.substr(0, 4000)).find("BEGIN:VCALENDAR") == std::string::npos) {
        error = "No es un calendario .ics";
        return false;
    }
    const long primero = desde.numeroDeDia(), ultimo = hasta.numeroDeDia();
    bool dentro = false;
    int otros = 0;  // VALARM y demas, metidos dentro del evento
    Fecha ini, fin;
    int duracion = -1;
    bool hayFin = false, cancelado = false;
    std::string titulo, lugar, regla, categoria;
    std::set<long> fuera;
    for (const std::string& t : desplegar(texto)) {
        Linea l;
        if (!separar(t, l)) continue;
        if (l.nombre == "BEGIN") {
            if (mayusculas(l.valor) == "VEVENT") {
                dentro = true;
                otros = 0;
                ini = fin = Fecha();
                duracion = -1;
                hayFin = cancelado = false;
                titulo = lugar = regla = categoria = "";
                fuera.clear();
            } else if (dentro) ++otros;
            continue;
        }
        if (l.nombre == "END" && mayusculas(l.valor) != "VEVENT") {
            if (dentro && otros) --otros;
            continue;
        }
        if (l.nombre != "END") {
            if (!dentro || otros) continue;
            if (l.nombre == "DTSTART") leerFecha(l.valor, ini);
            else if (l.nombre == "DTEND") hayFin = leerFecha(l.valor, fin);
            else if (l.nombre == "DURATION") duracion = leerDuracion(l.valor);
            else if (l.nombre == "SUMMARY") titulo = sinEscapar(l.valor);
            else if (l.nombre == "LOCATION") lugar = sinEscapar(l.valor);
            else if (l.nombre == "CATEGORIES") categoria = sinEscapar(l.valor);  // Moodle pone aqui el curso
            else if (l.nombre == "RRULE") regla = l.valor;
            else if (l.nombre == "STATUS") cancelado = mayusculas(l.valor) == "CANCELLED";
            else if (l.nombre == "EXDATE") {
                std::string q;
                for (const char c : l.valor + ",") {
                    if (c != ',') q += c;
                    else {
                        Fecha f;
                        if (leerFecha(q, f)) fuera.insert(f.numeroDeDia());
                        q.clear();
                    }
                }
            }
            continue;
        }
        dentro = false;
        if (cancelado || ini.anio <= 0) continue;
        Evento e;
        e.titulo = titulo.empty() ? "Sin título" : titulo;
        if (!categoria.empty() && titulo.find(categoria) == std::string::npos) e.titulo += " (" + categoria + ")";
        e.lugar = lugar;
        e.dia = plan::soloDia(ini);
        int seguidos = 1;  // un dia entero puede durar varios
        if (ini.hora >= 0) {
            e.inicio = ini.hora * 60 + ini.minuto;
            int m = duracion;
            if (m < 0 && hayFin) m = (int)(ini.diasHasta(fin) * 1440 + (fin.hora < 0 ? 0 : fin.hora * 60 + fin.minuto) - e.inicio);
            e.minutos = std::max(0, std::min(m < 0 ? 60 : m, 1440 - e.inicio));
        } else if (hayFin) seguidos = (int)std::max(1L, std::min(60L, ini.diasHasta(fin)));  // el fin no cuenta
        else if (duracion >= 1440) seguidos = std::min(60, duracion / 1440);

        const auto poner = [&](const Fecha& d) {
            for (int k = 0; k < seguidos; ++k) {
                Evento q = e;
                q.dia = plan::soloDia(plan::sumarDias(d, k));
                const long n = q.dia.numeroDeDia();
                if (n >= primero && n <= ultimo && eventos.size() < 5000) eventos.push_back(q);
            }
        };
        const Regla r = regla.empty() ? Regla() : leerRegla(regla);
        if (r.cada != "DAILY" && r.cada != "WEEKLY" && r.cada != "MONTHLY" && r.cada != "YEARLY") {
            poner(e.dia);
            continue;
        }
        const long tope = r.hasta.anio > 0 ? std::min(ultimo, r.hasta.numeroDeDia()) : ultimo;
        const long base = e.dia.numeroDeDia(), semana0 = base - e.dia.diaSemana();
        int puestas = 0;
        for (long n = base; n <= tope && n - base < 20000; ++n) {
            const Fecha d = plan::sumarDias(e.dia, (int)(n - base));
            bool toca = false;
            if (r.cada == "DAILY") toca = (n - base) % r.intervalo == 0 && (r.dias.empty() || r.dias.count(d.diaSemana()));
            else if (r.cada == "WEEKLY") toca = (n - semana0) / 7 % r.intervalo == 0 && (r.dias.empty() ? d.diaSemana() == e.dia.diaSemana() : r.dias.count(d.diaSemana()) > 0);
            else if (r.cada == "MONTHLY") toca = d.dia == e.dia.dia && ((d.anio - e.dia.anio) * 12 + d.mes - e.dia.mes) % r.intervalo == 0;
            else toca = d.dia == e.dia.dia && d.mes == e.dia.mes && (d.anio - e.dia.anio) % r.intervalo == 0;
            if (!toca) continue;
            ++puestas;  // las quitadas con EXDATE tambien cuentan
            if (!fuera.count(n)) poner(d);
            if (r.veces && puestas >= r.veces) break;
        }
    }
    std::stable_sort(eventos.begin(), eventos.end(), [](const Evento& a, const Evento& b) {
        const long x = a.dia.numeroDeDia(), y = b.dia.numeroDeDia();
        return x != y ? x < y : a.inicio < b.inicio;
    });
    return true;
}

Resultado importar(Curso& c, const std::vector<Evento>& eventos, const std::string& origen) {
    Resultado r;
    const auto clave = [](const Evento& e) { return e.titulo + "\n" + dia(e.dia) + "\n" + std::to_string(e.inicio); };
    std::map<std::string, Evento> antes;
    for (const Evento& e : c.eventos)
        if (e.origen == origen) antes[clave(e)] = e;
    c.eventos.erase(std::remove_if(c.eventos.begin(), c.eventos.end(), [&](const Evento& e) { return e.origen == origen; }), c.eventos.end());
    std::set<std::string> puestos;
    int id = c.nuevoId();
    for (const auto& q : antes) id = std::max(id, q.second.id + 1);
    for (Evento e : eventos) {
        const std::string k = clave(e);
        if (!puestos.insert(k).second) continue;  // repetido dentro del mismo archivo
        e.origen = origen;
        const auto a = antes.find(k);
        if (a != antes.end()) {
            e.id = a->second.id;
            e.asignatura = a->second.asignatura;  // lo que se le haya puesto a mano se respeta
            r.cambiados += a->second.lugar != e.lugar || a->second.minutos != e.minutos;
            antes.erase(a);
        } else {
            e.id = id++;
            ++r.nuevos;
        }
        c.eventos.push_back(e);
    }
    r.quitados = (int)antes.size();
    return r;
}

std::string escribir(const Curso& c, int que, const Fecha& ahora) {
    std::string o;
    linea(o, "BEGIN:VCALENDAR");
    linea(o, "VERSION:2.0");
    linea(o, "PRODID:-//LIS//Universalis//ES");
    linea(o, "CALSCALE:GREGORIAN");
    linea(o, "X-WR-CALNAME:" + escapar(c.titulo));
    const std::string sello = momento(ahora, plan::ahoraEnMinutos(ahora));
    int n = 0;
    const auto evento = [&](const std::string& id, const std::string& titulo, const std::string& lugar, const std::string& nota, const std::string& cuando) {
        linea(o, "BEGIN:VEVENT");
        linea(o, "UID:" + id + "@universalis");
        linea(o, "DTSTAMP:" + sello);
        o += cuando;
        linea(o, "SUMMARY:" + escapar(titulo));
        if (!lugar.empty()) linea(o, "LOCATION:" + escapar(lugar));
        if (!nota.empty()) linea(o, "DESCRIPTION:" + escapar(nota));
        linea(o, "END:VEVENT");
        ++n;
    };
    const auto entero = [](const Fecha& f) { return "DTSTART;VALUE=DATE:" + dia(f) + "\r\nDTEND;VALUE=DATE:" + dia(plan::sumarDias(f, 1)) + "\r\n"; };
    const auto rato = [](const Fecha& f, int inicio, int minutos) { return "DTSTART:" + momento(f, inicio) + "\r\nDTEND:" + momento(f, inicio + minutos) + "\r\n"; };

    if (que & PRUEBAS)
        for (const Asignatura& a : c.asignaturas)
            for (std::size_t j = 0; j < a.examenes.size(); ++j) {
                const Examen& e = a.examenes[j];
                if (!e.fecha.valida()) continue;
                evento("prueba-" + a.codigo + "-" + std::to_string(j), e.nombre + " · " + a.codigo, a.aula, a.nombre + ". Vale el " + formatearNota(e.ponderacion, 0) + " % de la nota." + (e.apuntes.empty() ? "" : "\n" + e.apuntes), entero(e.fecha));
            }
    if (que & CLASES)
        for (const Asignatura& a : c.asignaturas) {
            std::vector<plan::Tramo> tramos;
            plan::leerHorario(a.horario, a.diasClase, tramos);
            const Periodo p = plan::periodoDeClases(c, a.cuatri, ahora);
            for (std::size_t k = 0; k < tramos.size(); ++k) {
                Fecha d = p.desde;
                while (d.diaSemana() != tramos[k].dia) d = plan::sumarDias(d, 1);
                evento("clase-" + a.codigo + "-" + std::to_string(k), a.nombre, a.aula, a.profesor, rato(d, tramos[k].inicio, tramos[k].fin - tramos[k].inicio) + "RRULE:FREQ=WEEKLY;UNTIL=" + dia(p.hasta) + "T235959\r\n");
            }
        }
    if (que & ESTUDIO)
        for (const Bloque& b : c.bloques) evento("estudio-" + std::to_string(b.id), (b.asignatura.empty() ? "" : b.asignatura + " · ") + b.que, "", "Estudio", rato(b.dia, b.inicio, b.minutos));
    if (que & EVENTOS)
        for (const Evento& e : c.eventos)
            if (e.origen.empty()) evento("evento-" + std::to_string(e.id), e.titulo, e.lugar, "", e.inicio < 0 ? entero(e.dia) : rato(e.dia, e.inicio, e.minutos));
    linea(o, "END:VCALENDAR");
    return n ? o : std::string();
}

}  // namespace ics
