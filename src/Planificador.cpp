#include "Planificador.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>

namespace plan {

// ------------------------------------------------------------------- fechas

Fecha soloDia(Fecha f) {
    f.hora = -1;
    f.minuto = 0;
    return f;
}

Fecha sumarDias(const Fecha& f, int dias) {
    Fecha r = soloDia(f);
    r.dia += dias;
    while (r.dia < 1) {
        if (--r.mes < 1) {
            r.mes = 12;
            --r.anio;
        }
        r.dia += Fecha::diasEnMes(r.anio, r.mes);
    }
    while (r.dia > Fecha::diasEnMes(r.anio, r.mes)) {
        r.dia -= Fecha::diasEnMes(r.anio, r.mes);
        if (++r.mes > 12) {
            r.mes = 1;
            ++r.anio;
        }
    }
    return r;
}

Fecha lunesDe(const Fecha& f) { return sumarDias(f, -f.diaSemana()); }

bool mismoDia(const Fecha& a, const Fecha& b) { return a.anio == b.anio && a.mes == b.mes && a.dia == b.dia; }

std::string hora(int minutos) {
    char b[16];
    std::snprintf(b, sizeof(b), "%d:%02d", (minutos / 60) % 24, minutos % 60);
    return b;
}

std::string duracion(int minutos) {
    if (minutos < 60) return std::to_string(minutos) + " min";
    std::string t = std::to_string(minutos / 60) + " h";
    if (minutos % 60) t += " " + std::to_string(minutos % 60) + " min";
    return t;
}

int ahoraEnMinutos(const Fecha& f) { return f.hora < 0 ? 0 : f.hora * 60 + f.minuto; }

// ------------------------------------------------------------------- texto

namespace {

// Minusculas sin tildes, para comparar («MAÑANA» -> «manana»).
std::string plana(const std::string& t) {
    std::string s;
    for (std::size_t i = 0; i < t.size(); ++i) {
        unsigned char c = (unsigned char)t[i];
        if (c == 0xC3 && i + 1 < t.size()) {
            unsigned char d = (unsigned char)t[++i];
            if (d >= 0x80 && d <= 0x9E) d = (unsigned char)(d + 0x20);  // a minuscula
            if (d >= 0xA0 && d <= 0xA5) s += 'a';
            else if (d >= 0xA8 && d <= 0xAB) s += 'e';
            else if (d >= 0xAC && d <= 0xAF) s += 'i';
            else if (d >= 0xB2 && d <= 0xB6) s += 'o';
            else if (d >= 0xB9 && d <= 0xBC) s += 'u';
            else if (d == 0xB1) s += 'n';
            else if (d == 0xA7) s += 'c';
            else { s += (char)c; s += (char)d; }
        } else {
            s += (char)std::tolower(c);
        }
    }
    return s;
}

std::string recortar(const std::string& t) {
    std::size_t a = t.find_first_not_of(" \t\r\n"), b = t.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : t.substr(a, b - a + 1);
}

std::vector<std::string> partir(const std::string& t, const char* separadores) {
    std::vector<std::string> v;
    std::string actual;
    for (char c : t) {
        if (std::string(separadores).find(c) != std::string::npos) {
            if (!actual.empty()) v.push_back(actual);
            actual.clear();
        } else {
            actual += c;
        }
    }
    if (!actual.empty()) v.push_back(actual);
    return v;
}

bool soloDigitos(const std::string& t) {
    if (t.empty()) return false;
    for (char c : t)
        if (!std::isdigit((unsigned char)c)) return false;
    return true;
}

// "15", "15:30", "9.30" -> minutos; -1 si no es una hora
int leerHora(const std::string& t) {
    std::vector<std::string> p = partir(t, ":.h");
    if (p.empty() || p.size() > 2 || !soloDigitos(p[0]) || p[0].size() > 2) return -1;
    int h = std::atoi(p[0].c_str()), m = 0;
    if (p.size() == 2) {
        if (!soloDigitos(p[1]) || p[1].size() > 2) return -1;
        m = std::atoi(p[1].c_str());
    }
    if (h > 23 || m > 59) return -1;
    return h * 60 + m;
}

int diaDesdeLetra(char c) {
    switch (std::toupper((unsigned char)c)) {
        case 'L': return 0;
        case 'M': return 1;
        case 'X': return 2;
        case 'J': return 3;
        case 'V': return 4;
        case 'S': return 5;
        case 'D': return 6;
        default: return -1;
    }
}

}  // namespace

// ------------------------------------------------------------------- clases

bool leerHorario(const std::string& texto, const std::string& diasClase, std::vector<Tramo>& tramos) {
    tramos.clear();
    bool bien = true;
    for (const std::string& parte : partir(texto, ",;")) {
        std::vector<int> dias;
        int inicio = -1, fin = -1;
        for (const std::string& palabra : partir(parte, " \t")) {
            std::size_t guion = palabra.find('-');
            if (guion != std::string::npos) {
                inicio = leerHora(palabra.substr(0, guion));
                fin = leerHora(palabra.substr(guion + 1));
                if (inicio < 0 || fin <= inicio) bien = false;
            } else {
                for (char c : palabra) {
                    int d = diaDesdeLetra(c);
                    if (d < 0) bien = false;
                    else dias.push_back(d);
                }
            }
        }
        if (inicio < 0 || fin <= inicio) {
            if (!dias.empty()) bien = false;
            continue;
        }
        if (dias.empty())
            for (char c : diasClase) {
                int d = diaDesdeLetra(c);
                if (d >= 0) dias.push_back(d);
            }
        for (int d : dias) {
            Tramo t;
            t.dia = d;
            t.inicio = inicio;
            t.fin = fin;
            tramos.push_back(t);
        }
    }
    if (!recortar(texto).empty() && tramos.empty()) bien = false;
    return bien;
}

Periodo periodoDeClases(const Curso& curso, int cuatri, const Fecha& ref) {
    const Periodo& puesto = curso.periodos[cuatri == 2 ? 1 : 0];
    if (puesto.puesto()) return puesto;
    int anio = ref.mes >= 8 ? ref.anio : ref.anio - 1;  // en que ano empezo el curso
    Periodo p;
    if (cuatri == 2) {
        p.desde.anio = p.hasta.anio = anio + 1;
        p.desde.mes = 2;
        p.desde.dia = 1;
        p.hasta.mes = 6;
        p.hasta.dia = 30;
    } else {
        p.desde.anio = anio;
        p.desde.mes = 9;
        p.desde.dia = 1;
        p.hasta.anio = anio + 1;
        p.hasta.mes = 1;
        p.hasta.dia = 31;
    }
    return p;
}

bool hayClasesDe(const Curso& curso, int cuatri, const Fecha& dia) {
    Periodo p = periodoDeClases(curso, cuatri, dia);
    long d = dia.numeroDeDia();
    return d >= p.desde.numeroDeDia() && d <= p.hasta.numeroDeDia();
}

int cuatriActual(const Curso& curso, const Fecha& dia) {
    if (hayClasesDe(curso, 1, dia)) return 1;
    if (hayClasesDe(curso, 2, dia)) return 2;
    // Entre medias (enero con las clases acabadas, verano): el primero hasta que empiece el segundo
    return dia.numeroDeDia() < periodoDeClases(curso, 2, dia).desde.numeroDeDia() ? 1 : 2;
}

std::string diaSinClase(const Fecha& f) {
    if ((f.mes == 12 && f.dia >= 24) || (f.mes == 1 && f.dia <= 6)) return "Vacaciones de Navidad";
    static const struct { int mes, dia; const char* nombre; } FIJOS[] = {
        {5, 1, "Día del Trabajo"}, {8, 15, "La Asunción"}, {10, 12, "Fiesta Nacional"}, {11, 1, "Todos los Santos"}, {12, 6, "Día de la Constitución"}, {12, 8, "La Inmaculada"}};
    for (const auto& q : FIJOS)
        if (f.mes == q.mes && f.dia == q.dia) return q.nombre;
    // Domingo de Pascua (calendario gregoriano, algoritmo de Meeus)
    const int a = f.anio % 19, b = f.anio / 100, c = f.anio % 100, h = (19 * a + b - b / 4 - (b - (b + 8) / 25 + 1) / 3 + 15) % 30, l = (32 + 2 * (b % 4) + 2 * (c / 4) - h - c % 4) % 7,
              m = (a + 11 * h + 22 * l) / 451;
    Fecha pascua;
    pascua.anio = f.anio;
    pascua.mes = (h + l - 7 * m + 114) / 31;
    pascua.dia = (h + l - 7 * m + 114) % 31 + 1;
    const long falta = f.numeroDeDia() - pascua.numeroDeDia();
    return falta >= -6 && falta <= 1 ? "Semana Santa" : "";
}

std::vector<Clase> clasesDelDia(const Curso& curso, const Fecha& dia) {
    std::vector<Clase> lista;
    if (!diaSinClase(dia).empty()) return lista;
    const int d = dia.diaSemana();
    for (std::size_t i = 0; i < curso.asignaturas.size(); ++i) {
        const Asignatura& a = curso.asignaturas[i];
        if (!hayClasesDe(curso, a.cuatri, dia)) continue;
        std::vector<Tramo> tramos;
        leerHorario(a.horario, a.diasClase, tramos);
        bool conHora = false;
        for (const Tramo& t : tramos) {
            if (t.dia != d) continue;
            Clase c;
            c.asignatura = i;
            c.inicio = t.inicio;
            c.fin = t.fin;
            lista.push_back(c);
            conHora = true;
        }
        if (!conHora && hayClase(a, d)) {
            Clase c;
            c.asignatura = i;
            lista.push_back(c);
        }
    }
    std::stable_sort(lista.begin(), lista.end(), [](const Clase& a, const Clase& b) { return a.inicio < b.inicio; });
    return lista;
}

// ------------------------------------------------------------------- tareas

namespace {

struct Palabra {
    std::string texto, n;  // tal cual y normalizada
    bool usada = false;
};

int diaDesdeNombre(const std::string& n) {
    static const char* DIAS[] = {"lunes", "martes", "miercoles", "jueves", "viernes", "sabado", "domingo"};
    for (int i = 0; i < 7; ++i)
        if (n == DIAS[i]) return i;
    return -1;
}

int mesDesdeNombre(const std::string& n) {
    static const char* MESES[] = {"enero", "febrero", "marzo", "abril", "mayo", "junio",
                                  "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre"};
    if (n == "sept") return 9;
    for (int i = 0; i < 12; ++i)
        if (n == MESES[i] || (n.size() == 3 && std::string(MESES[i]).compare(0, 3, n) == 0)) return i + 1;
    return 0;
}

// Dia y mes sin ano: el proximo que llegue.
bool ponerDiaMes(int dia, int mes, int anio, const Fecha& hoy, Fecha& salida) {
    Fecha f;
    f.anio = anio > 0 ? (anio < 100 ? 2000 + anio : anio) : hoy.anio;
    f.mes = mes;
    f.dia = dia;
    if (!f.valida()) return false;
    if (anio <= 0 && f.numeroDeDia() < hoy.numeroDeDia()) ++f.anio;
    if (!f.valida()) return false;
    salida = f;
    return true;
}

bool leerFechaEn(std::vector<Palabra>& p, std::size_t i, const Fecha& hoy, Fecha& salida, std::size_t& cuantas) {
    const std::string& n = p[i].n;
    auto sig = [&](std::size_t k) { return i + k < p.size() ? p[i + k].n : std::string(); };
    cuantas = 1;
    if (n == "hoy") { salida = soloDia(hoy); return true; }
    if (n == "manana") { salida = sumarDias(hoy, 1); return true; }
    if (n == "pasado" && sig(1) == "manana") { salida = sumarDias(hoy, 2); cuantas = 2; return true; }
    int d = diaDesdeNombre(n);
    if (d >= 0) {
        int faltan = (d - hoy.diaSemana() + 7) % 7;
        if (faltan == 0) faltan = 7;
        salida = sumarDias(hoy, faltan);
        if (sig(1) == "que" && sig(2) == "viene") cuantas = 3;
        return true;
    }
    if ((n == "en" || n == "dentro") && i + 2 < p.size()) {
        std::size_t k = n == "dentro" && sig(1) == "de" ? 2 : 1;
        std::string num = sig(k), que = sig(k + 1);
        int cuantos = soloDigitos(num) ? std::atoi(num.c_str()) : num == "un" || num == "una" ? 1 : 0;
        if (cuantos > 0 && cuantos < 1000) {
            int por = que == "dia" || que == "dias" ? 1 : que == "semana" || que == "semanas" ? 7 : 0;
            if (por) {
                salida = sumarDias(hoy, cuantos * por);
                cuantas = k + 2;
                return true;
            }
        }
    }
    std::vector<std::string> trozos = partir(n, "/");
    if (n.find('/') != std::string::npos && (trozos.size() == 2 || trozos.size() == 3)) {
        for (const std::string& t : trozos)
            if (!soloDigitos(t) || t.size() > 4) return false;
        return ponerDiaMes(std::atoi(trozos[0].c_str()), std::atoi(trozos[1].c_str()),
                           trozos.size() == 3 ? std::atoi(trozos[2].c_str()) : 0, hoy, salida);
    }
    if (soloDigitos(n) && n.size() <= 2) {
        std::size_t k = sig(1) == "de" ? 2 : 1;
        int mes = mesDesdeNombre(sig(k));
        if (mes) {
            int anio = 0;
            cuantas = k + 1;
            std::size_t ka = (sig(k + 1) == "de" || sig(k + 1) == "del") ? k + 2 : k + 1;
            if (sig(ka).size() == 4 && soloDigitos(sig(ka))) {
                anio = std::atoi(sig(ka).c_str());
                cuantas = ka + 1;
            }
            return ponerDiaMes(std::atoi(n.c_str()), mes, anio, hoy, salida);
        }
    }
    return false;
}

// "2h", "1h30", "1,5h", "45min", "2 horas", "30 minutos", "media hora"
int leerDuracionEn(const std::vector<Palabra>& p, std::size_t i, std::size_t& cuantas) {
    const std::string& n = p[i].n;
    std::string sig = i + 1 < p.size() ? p[i + 1].n : std::string();
    cuantas = 1;
    if (n == "media" && sig == "hora") { cuantas = 2; return 30; }
    if (n.empty() || !std::isdigit((unsigned char)n[0])) return 0;
    std::size_t j = 0;
    std::string num;
    while (j < n.size() && (std::isdigit((unsigned char)n[j]) || n[j] == ',' || n[j] == '.')) num += n[j] == ',' ? '.' : n[j], ++j;
    double v = std::atof(num.c_str());
    std::string unidad = n.substr(j);
    if (unidad.empty()) {
        if (sig == "h" || sig == "hora" || sig == "horas") { cuantas = 2; return (int)std::lround(v * 60); }
        if (sig == "min" || sig == "minutos") { cuantas = 2; return (int)std::lround(v); }
        return 0;
    }
    if (unidad == "min" || unidad == "m") return (int)std::lround(v);
    if (unidad == "h") return (int)std::lround(v * 60);
    if (unidad[0] == 'h' && soloDigitos(unidad.substr(1)) && unidad.size() <= 3) return (int)v * 60 + std::atoi(unidad.c_str() + 1);
    return 0;
}

}  // namespace

Tarea leerTarea(const std::string& texto, const Curso& curso, const Fecha& hoy) {
    Tarea t;
    std::vector<Palabra> p;
    for (const std::string& trozo : partir(texto, " \t\r\n")) {
        Palabra w;
        w.texto = trozo;
        w.n = plana(trozo);
        while (!w.n.empty() && std::string(",.;:!").find(w.n[w.n.size() - 1]) != std::string::npos) w.n.erase(w.n.size() - 1);
        while (!w.n.empty() && std::string("(#").find(w.n[0]) != std::string::npos) w.n.erase(0, 1);
        p.push_back(w);
    }

    // «!» al final o suelto: importante
    if (!p.empty()) {
        std::string& ultima = p.back().texto;
        while (!ultima.empty() && ultima[ultima.size() - 1] == '!') {
            t.importante = true;
            ultima.erase(ultima.size() - 1);
        }
        if (ultima.empty()) p.pop_back();
    }

    // Fecha: la primera que se entienda, con lo que la introduce («para el», «antes del»...)
    static const std::set<std::string> ENLACES = {"el", "para", "este", "antes", "hasta", "al", "proximo", "dia"};
    for (std::size_t i = 0; i < p.size() && !t.tieneFecha(); ++i) {
        Fecha f;
        std::size_t cuantas = 0;
        if (!leerFechaEn(p, i, hoy, f, cuantas)) continue;
        std::size_t antes = i;
        if (antes > 0 && (p[antes - 1].n == "del" || p[antes - 1].n == "de")) {
            // «antes del viernes» es un plazo; «apuntes del viernes», no
            if (antes < 2 || p[antes - 2].n != "antes") continue;
            --antes;
        }
        while (antes > 0 && ENLACES.count(p[antes - 1].n)) --antes;
        t.fecha = soloDia(f);
        for (std::size_t k = antes; k < i + cuantas && k < p.size(); ++k) p[k].usada = true;
    }

    // Duracion
    for (std::size_t i = 0; i < p.size() && !t.minutos; ++i) {
        std::size_t cuantas = 0;
        if (p[i].usada) continue;
        int m = leerDuracionEn(p, i, cuantas);
        if (m < 5 || m > 6000) continue;
        t.minutos = m;
        for (std::size_t k = i; k < i + cuantas; ++k) p[k].usada = true;
    }

    // Asignatura: su codigo (en mayusculas si tambien es una palabra corriente) o su nombre entero
    static const std::set<std::string> CORRIENTES = {"se", "la", "el", "de", "es", "en", "un", "si", "no", "a", "y", "o",
                                                     "lo", "me", "te", "su", "mi", "al", "ir", "ya", "por", "con", "que"};
    for (std::size_t i = 0; i < p.size() && t.asignatura.empty(); ++i) {
        if (p[i].usada) continue;
        for (const Asignatura& a : curso.asignaturas) {
            std::string codigo = plana(a.codigo);
            if (codigo.empty() || p[i].n != codigo) continue;
            bool mayusculas = p[i].texto.compare(0, a.codigo.size(), a.codigo) == 0 || p[i].texto[0] == '#';
            if (CORRIENTES.count(codigo) && !mayusculas) continue;
            t.asignatura = a.codigo;
            // Suelto al principio («CU: memoria») o con almohadilla: sobra en el texto
            if (p[i].texto[0] == '#' || (i == 0 && p[i].texto[p[i].texto.size() - 1] == ':')) p[i].usada = true;
            break;
        }
    }
    std::string final;
    for (const Palabra& w : p) {
        if (w.usada) continue;
        if (!final.empty()) final += " ";
        final += w.texto;
    }
    if (t.asignatura.empty()) {
        std::string todo = plana(final);
        for (const Asignatura& a : curso.asignaturas) {
            std::string nombre = plana(a.nombre);
            if (nombre.size() >= 5 && todo.find(nombre) != std::string::npos) {
                t.asignatura = a.codigo;
                break;
            }
        }
    }
    final = recortar(final);
    while (!final.empty() && std::string(",;:").find(final[final.size() - 1]) != std::string::npos) final.erase(final.size() - 1);
    if (final.empty()) final = recortar(texto);  // solo habia una fecha: se queda lo escrito
    if (!final.empty()) {
        unsigned char c = (unsigned char)final[0];
        if (c < 0x80) final[0] = (char)std::toupper(c);
        else if (c == 0xC3 && final.size() > 1 && (unsigned char)final[1] >= 0xA0) final[1] = (char)((unsigned char)final[1] - 0x20);
    }
    t.texto = final;
    return t;
}

std::vector<std::size_t> ordenTareas(const Curso& curso) {
    std::vector<std::size_t> orden;
    for (std::size_t i = 0; i < curso.tareas.size(); ++i) orden.push_back(i);
    std::stable_sort(orden.begin(), orden.end(), [&](std::size_t x, std::size_t y) {
        const Tarea &a = curso.tareas[x], &b = curso.tareas[y];
        if (a.hecha != b.hecha) return !a.hecha;
        if (a.hecha) return a.hechaEl.tieneHora() || b.hechaEl.tieneHora() ? b.hechaEl < a.hechaEl : false;
        if (a.tieneFecha() != b.tieneFecha()) return a.tieneFecha();
        if (a.tieneFecha() && !mismoDia(a.fecha, b.fecha)) return a.fecha < b.fecha;
        return a.importante && !b.importante;
    });
    return orden;
}

// ------------------------------------------------------------------- pruebas

namespace {
std::vector<Prueba> pruebas(const Curso& curso, const Fecha& hoy, bool pasadas) {
    std::vector<Prueba> v;
    for (std::size_t i = 0; i < curso.asignaturas.size(); ++i) {
        const Asignatura& a = curso.asignaturas[i];
        for (std::size_t j = 0; j < a.examenes.size(); ++j) {
            if (a.examenes[j].calificado || !a.examenes[j].fecha.valida()) continue;
            Prueba p;
            p.asignatura = i;
            p.examen = j;
            p.dias = hoy.diasHasta(a.examenes[j].fecha);
            if ((p.dias < 0) == pasadas) v.push_back(p);
        }
    }
    std::stable_sort(v.begin(), v.end(), [](const Prueba& a, const Prueba& b) { return a.dias < b.dias; });
    return v;
}
}  // namespace

std::vector<Prueba> pruebasPorDelante(const Curso& curso, const Fecha& hoy) { return pruebas(curso, hoy, false); }
std::vector<Prueba> notasPorPoner(const Curso& curso, const Fecha& hoy) { return pruebas(curso, hoy, true); }

Reparto reparto(const Asignatura& a) {
    Reparto r;
    double evaluado = a.ponderacionEvaluada(), total = a.ponderacionTotal();
    r.conseguido = std::max(0.0, std::min(100.0, a.notaAcumulada() * 10.0));
    r.perdido = std::max(0.0, evaluado - r.conseguido);
    r.enJuego = std::max(0.0, total - evaluado);
    r.sinPoner = std::max(0.0, 100.0 - total);
    return r;
}

// ------------------------------------------------------------------- semana

std::vector<Prioridad> prioridades(const Curso& curso, const Fecha& dia) {
    std::vector<Prioridad> v;
    const double objetivo = curso.ajustes.notaObjetivo;
    for (std::size_t i = 0; i < curso.asignaturas.size(); ++i) {
        const Asignatura& a = curso.asignaturas[i];
        const double necesaria = a.notaNecesaria(objetivo);
        for (std::size_t j = 0; j < a.examenes.size(); ++j) {
            const Examen& e = a.examenes[j];
            if (e.calificado || !e.fecha.valida()) continue;
            long dias = dia.diasHasta(e.fecha);
            if (dias < 1 || dias > 60) continue;  // el mismo dia ya no se estudia
            Prioridad p;
            p.asignatura = i;
            p.examen = (int)j;
            p.dias = dias;
            p.necesaria = necesaria;
            // Mas cuanto mas pesa, mas nota hace falta y menos falta
            double falta = necesaria <= 0 ? 0.35 : 0.5 + std::min(1.0, necesaria / 10.0);
            double peso = std::max(5.0, e.ponderacion) / 100.0;
            p.puntos = 100.0 * std::pow(peso, 0.7) * falta / std::pow((double)dias + 2.0, 0.75);
            v.push_back(p);
        }
    }
    if (v.empty()) {  // sin pruebas a la vista: repaso de las asignaturas del cuatrimestre
        int cuatri = cuatriActual(curso, dia);
        for (std::size_t i = 0; i < curso.asignaturas.size(); ++i) {
            if (curso.asignaturas[i].cuatri != cuatri) continue;
            Prioridad p;
            p.asignatura = i;
            p.puntos = 1.0;
            p.necesaria = curso.asignaturas[i].notaNecesaria(objetivo);
            v.push_back(p);
        }
    }
    std::stable_sort(v.begin(), v.end(), [](const Prioridad& a, const Prioridad& b) { return a.puntos > b.puntos; });
    return v;
}

bool choca(const Curso& curso, const Fecha& dia, int inicio, int minutos, int salvo) {
    int fin = inicio + minutos;
    for (const Bloque& b : curso.bloques)
        if (b.id != salvo && mismoDia(b.dia, dia) && b.inicio < fin && inicio < b.inicio + b.minutos) return true;
    for (const Clase& c : clasesDelDia(curso, dia))
        if (c.inicio >= 0 && c.inicio < fin && inicio < c.fin) return true;
    for (const Evento& e : curso.eventos)
        if (e.inicio >= 0 && e.minutos > 0 && mismoDia(e.dia, dia) && e.inicio < fin && inicio < e.inicio + e.minutos) return true;
    return false;
}

namespace {

const int DESCANSO = 10;          // entre bloque y bloque
const int FIN_DEL_DIA = 23 * 60 + 30;

// Primer hueco de `minutos` a partir de `desde` (-1 si ya no cabe ese dia).
int hueco(const Curso& curso, const Fecha& dia, int desde, int minutos) {
    for (int t = (desde + 4) / 5 * 5; t + minutos <= FIN_DEL_DIA; t += 5)
        if (!choca(curso, dia, t, minutos)) return t;
    return -1;
}

}  // namespace

ResultadoReparto repartirSemana(Curso& curso, const Fecha& lunes, const Fecha& ahora) {
    ResultadoReparto res;
    const Fecha hoy = soloDia(ahora);
    const long primero = std::max(lunes.numeroDeDia(), hoy.numeroDeDia());
    const long ultimo = lunes.numeroDeDia() + 6;

    curso.bloques.erase(std::remove_if(curso.bloques.begin(), curso.bloques.end(),
                                       [&](const Bloque& b) {
                                           long d = b.dia.numeroDeDia();
                                           return !b.fijo && !b.hecho && d >= primero && d <= ultimo;
                                       }),
                        curso.bloques.end());

    // Lo que ya tiene cada asignatura esta semana cuenta para que el reparto sea equilibrado
    std::map<std::string, int> dado;
    std::map<std::string, int> deTarea;
    for (const Bloque& b : curso.bloques) {
        long d = b.dia.numeroDeDia();
        if (d >= lunes.numeroDeDia() && d <= ultimo) dado[b.asignatura] += b.minutos;
        deTarea[b.que] += b.minutos;
    }

    for (long nd = primero; nd <= ultimo; ++nd) {
        const Fecha dia = sumarDias(lunes, (int)(nd - lunes.numeroDeDia()));
        int libre = curso.perfil.minutosDia[dia.diaSemana()];
        std::map<std::string, int> hoyDado;
        for (const Bloque& b : curso.bloques) {
            if (!mismoDia(b.dia, dia)) continue;
            libre -= b.minutos;
            hoyDado[b.asignatura] += b.minutos;
        }
        int cursor = curso.perfil.horaEstudio;
        if (mismoDia(dia, hoy)) cursor = std::max(cursor, (ahoraEnMinutos(ahora) + 14) / 15 * 15);

        auto poner = [&](const std::string& asignatura, const std::string& que, int minutos) {
            int inicio = hueco(curso, dia, cursor, minutos);
            if (inicio < 0) return false;
            Bloque b;
            b.id = curso.nuevoId();
            b.asignatura = asignatura;
            b.que = que;
            b.dia = dia;
            b.inicio = inicio;
            b.minutos = minutos;
            curso.bloques.push_back(b);
            cursor = inicio + minutos + DESCANSO;
            libre -= minutos;
            dado[asignatura] += minutos;
            hoyDado[asignatura] += minutos;
            ++res.bloques;
            res.minutos += minutos;
            return true;
        };

        // 1) Tareas con duracion que vencen en los proximos tres dias
        for (std::size_t i : ordenTareas(curso)) {
            const Tarea t = curso.tareas[i];
            if (t.hecha || !t.tieneFecha() || t.minutos <= 0) continue;
            long faltan = dia.diasHasta(t.fecha);
            if (faltan < 0 || faltan > 3) continue;
            int queda = t.minutos - deTarea[t.texto];
            if (queda < 15 || libre < 15) continue;
            int m = std::min(std::min(queda, libre), 120);
            if (poner(t.asignatura, t.texto, m)) deTarea[t.texto] += m;
        }

        // 2) Pruebas, por prioridad y sin cargar el dia con una sola asignatura
        std::vector<Prioridad> orden = prioridades(curso, dia);
        while (libre >= 25 && !orden.empty()) {
            int minutos = libre >= 90 ? 60 : libre;  // el ultimo se queda con lo que falte (25 a 89 min)
            double mejor = -1;
            const Prioridad* elegida = NULL;
            for (const Prioridad& p : orden) {
                const std::string& codigo = curso.asignaturas[p.asignatura].codigo;
                int tope = p.dias <= 2 ? 240 : 120;
                bool sola = true;
                for (const Prioridad& q : orden) sola = sola && q.asignatura == p.asignatura;
                if (!sola && hoyDado[codigo] >= tope) continue;
                double v = p.puntos / (dado[codigo] + 45.0);
                if (hoyDado[codigo] > 0 && !sola) v *= 0.45;  // mejor alternar dentro del mismo dia
                if (v > mejor) {
                    mejor = v;
                    elegida = &p;
                }
            }
            if (!elegida) break;
            const Asignatura& a = curso.asignaturas[elegida->asignatura];
            std::string que = elegida->examen >= 0 ? a.examenes[(std::size_t)elegida->examen].nombre : std::string("Repaso");
            if (!poner(a.codigo, que, minutos)) break;
        }
    }
    return res;
}

Siguiente siguienteEstudio(const Curso& curso, const Fecha& ahora) {
    Siguiente s;
    const Fecha hoy = soloDia(ahora);
    const int minuto = ahoraEnMinutos(ahora);
    std::vector<Prioridad> orden = prioridades(curso, hoy);
    // 1) El bloque de hoy que toca: el que esta en marcha o el siguiente; si no, el primero que quedo sin hacer
    const Bloque* elegido = NULL;
    for (int vuelta = 0; vuelta < 2 && !elegido; ++vuelta)
        for (const Bloque& b : curso.bloques) {
            if (b.hecho || !mismoDia(b.dia, hoy) || !curso.buscarPorCodigo(b.asignatura)) continue;
            if (vuelta == 0 && b.inicio + b.minutos <= minuto) continue;
            if (!elegido || b.inicio < elegido->inicio) elegido = &b;
        }
    if (elegido) {
        s.hay = true;
        s.bloque = elegido->id;
        s.que = elegido->que;
        s.minutos = elegido->minutos;
        s.inicio = elegido->inicio;
        for (std::size_t i = 0; i < curso.asignaturas.size(); ++i)
            if (curso.asignaturas[i].codigo == elegido->asignatura) s.asignatura = i;
        for (const Prioridad& p : orden)
            if (p.asignatura == s.asignatura) {
                s.motivo = p;
                break;
            }
        if (s.motivo.puntos == 0) s.motivo.asignatura = s.asignatura;
        return s;
    }
    // 2) Sin plan para hoy: lo mas prioritario
    if (orden.empty()) return s;
    s.hay = true;
    s.motivo = orden[0];
    s.asignatura = orden[0].asignatura;
    const Asignatura& a = curso.asignaturas[s.asignatura];
    s.que = orden[0].examen >= 0 ? a.examenes[(std::size_t)orden[0].examen].nombre : std::string("Repaso");
    s.minutos = 60;
    return s;
}

// ---------------------------------------------------------------- actividad

Actividad actividad(const Curso& curso, const js::Valor& resumen, const std::string& codigo) {
    Actividad a;
    for (const Sesion& s : curso.sesiones)
        if (codigo.empty() || s.asignatura == codigo) a[s.cuando.numeroDeDia()].minutos += s.minutos;
    if (!resumen.esObjeto()) return a;
    for (const Asignatura& as : curso.asignaturas) {
        if ((!codigo.empty() && as.codigo != codigo) || !resumen.contiene(as.codigo)) continue;
        const js::Valor& dias = resumen[as.codigo]["dias"];
        for (std::size_t i = 0; i < dias.tam(); ++i) {  // [["2026-10-11", minutos, respuestas, aciertos, tarjetas], ...]
            Fecha f;
            if (!Fecha::desdeTexto(dias[i][(std::size_t)0].comoCadena(), f)) continue;
            Dia& d = a[f.numeroDeDia()];
            d.minutos += dias[i][(std::size_t)1].comoEntero();
            d.respuestas += dias[i][(std::size_t)2].comoEntero();
            d.aciertos += dias[i][(std::size_t)3].comoEntero();
            if (dias[i].tam() > 4) d.tarjetas += dias[i][(std::size_t)4].comoEntero();
        }
    }
    return a;
}

int racha(const Actividad& a, const Fecha& hoy) {
    long d = hoy.numeroDeDia();
    auto hay = [&](long n) {
        Actividad::const_iterator i = a.find(n);
        return i != a.end() && i->second.algo();
    };
    if (!hay(d)) --d;  // hoy aun no se ha estudiado: la de ayer sigue viva
    int n = 0;
    while (hay(d)) {
        ++n;
        --d;
    }
    return n;
}

int mejorRacha(const Actividad& a) {
    int mejor = 0, actual = 0;
    long anterior = -10;
    for (const auto& par : a) {
        if (!par.second.algo()) continue;
        actual = par.first == anterior + 1 ? actual + 1 : 1;
        anterior = par.first;
        mejor = std::max(mejor, actual);
    }
    return mejor;
}

Dia suma(const Actividad& a, const Fecha& desde, const Fecha& hasta) {
    Dia t;
    for (Actividad::const_iterator i = a.lower_bound(desde.numeroDeDia()); i != a.end() && i->first <= hasta.numeroDeDia(); ++i) {
        t.minutos += i->second.minutos;
        t.respuestas += i->second.respuestas;
        t.aciertos += i->second.aciertos;
        t.tarjetas += i->second.tarjetas;
    }
    return t;
}

lis::Agenda agendaDe(const Curso& curso, const Fecha& hoy) {
    lis::Agenda a;
    const long n = hoy.numeroDeDia(), hasta = n + lis::DIAS_AGENDA;
    a.programa = "Universalis", a.dia = n;
    auto cabe = [&](const Fecha& f) { return f.anio > 0 && f.numeroDeDia() >= n && f.numeroDeDia() <= hasta; };
    auto nombre = [&](const std::string& codigo) {
        const Asignatura* s = curso.buscarPorCodigo(codigo);
        return s ? s->nombre : codigo;
    };
    auto poner = [&](long dia, const std::string& h, const std::string& fin, const std::string& texto, const std::string& sub, const char* clase, bool hecha = false,
                     bool importante = false) {
        lis::Cosa q;
        q.dia = dia, q.hora = h, q.fin = fin, q.texto = texto, q.sub = sub, q.clase = clase, q.hecha = hecha, q.importante = importante;
        a.cosas.push_back(q);
    };
    for (int i = 0; i <= lis::DIAS_AGENDA; ++i) {
        const Fecha f = sumarDias(soloDia(hoy), i);
        for (const Clase& c : clasesDelDia(curso, f)) {
            const Asignatura& s = curso.asignaturas[c.asignatura];
            poner(n + i, c.inicio < 0 ? "" : hora(c.inicio), c.fin < 0 ? "" : hora(c.fin), s.nombre, s.aula.empty() ? "Clase" : "Clase, " + s.aula, "clase");
        }
    }
    for (const Asignatura& s : curso.asignaturas)
        for (const Examen& e : s.examenes)
            if (cabe(e.fecha)) poner(e.fecha.numeroDeDia(), e.fecha.tieneHora() ? hora(ahoraEnMinutos(e.fecha)) : "", "", e.nombre, s.nombre, "prueba", false, true);
    for (const Tarea& t : curso.tareas) {
        const bool hechaHoy = t.hecha && t.hechaEl.anio > 0 && t.hechaEl.numeroDeDia() == n;
        if (!t.tieneFecha() || t.fecha.numeroDeDia() > hasta || (t.hecha && !hechaHoy)) continue;
        poner(t.fecha.numeroDeDia(), "", "", t.texto, t.asignatura.empty() ? "" : nombre(t.asignatura), "tarea", t.hecha, t.importante);
    }
    int porHacer = 0;
    for (const Bloque& b : curso.bloques)
        if (cabe(b.dia)) {
            const std::string s = nombre(b.asignatura);
            poner(b.dia.numeroDeDia(), hora(b.inicio), hora(b.inicio + b.minutos), s.empty() ? b.que : s, s.empty() || b.que.empty() ? "Estudio" : b.que, "estudio", b.hecho);
            if (b.dia.numeroDeDia() == n && !b.hecho) porHacer += b.minutos;
        }
    for (const Evento& e : curso.eventos)
        if (cabe(e.dia)) poner(e.dia.numeroDeDia(), e.inicio < 0 ? "" : hora(e.inicio), e.inicio < 0 || e.minutos <= 0 ? "" : hora(e.inicio + e.minutos), e.titulo, e.lugar, "fecha");
    std::stable_sort(a.cosas.begin(), a.cosas.end(), [](const lis::Cosa& x, const lis::Cosa& y) { return x.dia != y.dia ? x.dia < y.dia : x.hora < y.hora; });
    const std::vector<Prueba> v = pruebasPorDelante(curso, hoy);
    if (!v.empty()) {
        const Asignatura& s = curso.asignaturas[v[0].asignatura];
        a.cifra = v[0].dias == 0 ? "Examen hoy" : v[0].dias == 1 ? "Examen mañana" : "Examen en " + std::to_string(v[0].dias) + " días";
        a.sub = s.examenes[v[0].examen].nombre + " de " + s.nombre;
    }
    if (porHacer) a.sub += (a.sub.empty() ? "" : ". ") + ("Hoy, " + duracion(porHacer) + " de estudio");
    return a;
}

bool apuntarTarea(Curso& curso, const std::string& texto, const Fecha& hoy, std::string& que) {
    Tarea t = leerTarea(texto, curso, hoy);
    if (t.texto.empty()) return false;
    t.id = curso.nuevoId();
    curso.tareas.push_back(t);
    que = t.texto;
    if (t.tieneFecha()) {
        const long d = hoy.diasHasta(t.fecha);
        que += d == 0 ? ", hoy" : d == 1 ? ", mañana" : ", el " + std::to_string(t.fecha.dia) + " de " + Fecha::nombreMes(t.fecha.mes);
    }
    return true;
}

}  // namespace plan
