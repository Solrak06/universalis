// Expediente.cpp - Temario con repasos espaciados, asistencia y expediente de la carrera.
#include "Expediente.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>

#include "Planificador.hpp"

namespace {

std::string recortar(const std::string& t) {
    const std::size_t a = t.find_first_not_of(" \t\r\n"), b = t.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : t.substr(a, b - a + 1);
}

std::vector<std::string> lineas(const std::string& t) {
    std::vector<std::string> v;
    std::string l;
    for (const char c : t + "\n") {
        if (c != '\n') {
            l += c;
            continue;
        }
        l = recortar(l);
        if (!l.empty()) v.push_back(l);
        l.clear();
    }
    return v;
}

std::string minusculas(std::string t) {
    for (char& c : t)
        if ((unsigned char)c < 128) c = (char)std::tolower((unsigned char)c);
    return t;
}

// «7,5» o «7.5». false si no es un numero entero de principio a fin.
bool numero(const std::string& t, double& n) {
    std::string q = recortar(t);
    std::replace(q.begin(), q.end(), ',', '.');
    if (q.empty() || q.find_first_not_of("0123456789.") != std::string::npos) return false;
    char* fin = NULL;
    n = std::strtod(q.c_str(), &fin);
    return fin && !*fin;
}

}  // namespace

namespace temario {

int diasHastaRepaso(int nivel) {
    static const int DIAS[] = {0, 2, 5, 12, 28, 60};
    return DIAS[std::max(0, std::min(5, nivel))];
}

void estudiado(Tema& t, const Fecha& hoy, bool bien) {
    t.nivel = bien ? std::min(9, t.nivel + 1) : 1;
    t.visto = plan::soloDia(hoy);
    t.repaso = plan::sumarDias(t.visto, bien ? diasHastaRepaso(t.nivel) : 1);
}

void olvidar(Tema& t) {
    t.nivel = 0;
    t.visto = t.repaso = Fecha();
}

std::vector<Repaso> paraHoy(const Curso& c, const Fecha& hoy) {
    std::vector<Repaso> v;
    const long n = hoy.numeroDeDia();
    for (std::size_t i = 0; i < c.asignaturas.size(); ++i) {
        const Asignatura& a = c.asignaturas[i];
        if (expediente::cerrada(a)) continue;  // la asignatura ya esta cerrada: no hay nada que repasar
        for (std::size_t j = 0; j < a.temas.size(); ++j) {
            const Tema& t = a.temas[j];
            if (!t.empezado() || t.repaso.anio <= 0 || t.repaso.numeroDeDia() > n) continue;
            v.push_back({i, j, n - t.repaso.numeroDeDia()});
        }
    }
    std::stable_sort(v.begin(), v.end(), [](const Repaso& a, const Repaso& b) { return a.dias > b.dias; });
    return v;
}

Marcha marcha(const Asignatura& a, const Fecha& hoy) {
    Marcha m;
    const long n = hoy.numeroDeDia();
    m.temas = (int)a.temas.size();
    for (std::size_t i = 0; i < a.temas.size(); ++i) {
        const Tema& t = a.temas[i];
        if (!t.empezado()) {
            if (m.primero < 0) m.primero = (int)i;
            continue;
        }
        ++m.empezados;
        m.fijados += t.nivel >= NIVEL_FIJADO;
        m.porRepasar += t.repaso.anio > 0 && t.repaso.numeroDeDia() <= n;
    }
    for (const Examen& e : a.examenes) {
        if (e.calificado || !e.fecha.valida()) continue;
        const long d = e.fecha.numeroDeDia() - n;
        if (d >= 0 && (m.diasExamen < 0 || d < m.diasExamen)) m.diasExamen = d;
    }
    const int faltan = m.temas - m.empezados;
    if (faltan > 0 && m.diasExamen >= 0) m.diasPorTema = std::max(0.5, (double)(m.diasExamen - 2)) / faltan;
    return m;
}

std::string limpiarNombre(std::string t) {
    t = recortar(t);
    const std::size_t punto = t.rfind('.');
    if (punto != std::string::npos && punto > 0) {
        static const std::set<std::string> EXT = {"pdf", "ppt", "pptx", "doc", "docx", "odp", "odt", "txt", "md", "html", "ipynb", "key"};
        if (EXT.count(minusculas(t.substr(punto + 1)))) t = t.substr(0, punto);
    }
    std::replace(t.begin(), t.end(), '_', ' ');
    std::string r;
    for (const char c : t) {
        if ((c == ' ' || c == '\t') && (r.empty() || r.back() == ' ')) continue;
        r += c == '\t' ? ' ' : c;
    }
    // «- Tema 1» o «* Tema 1», como en una lista
    while (!r.empty() && (r[0] == '-' || r[0] == '*' || r[0] == ' ')) r.erase(0, 1);
    return recortar(r);
}

std::vector<std::string> leerLista(const std::string& texto) {
    std::vector<std::string> v;
    std::set<std::string> vistos;
    for (const std::string& l : lineas(texto)) {
        const std::string n = limpiarNombre(l);
        if (!n.empty() && vistos.insert(minusculas(n)).second) v.push_back(n);
    }
    return v;
}

bool anadir(Asignatura& a, const std::vector<std::string>& nombres) {
    std::set<std::string> hay;
    for (const Tema& t : a.temas) hay.insert(minusculas(t.nombre));
    bool nuevo = false;
    for (const std::string& n : nombres) {
        if (n.empty() || !hay.insert(minusculas(n)).second) continue;
        Tema t;
        t.nombre = n;
        a.temas.push_back(t);
        nuevo = true;
    }
    return nuevo;
}

}  // namespace temario

namespace asistencia {

namespace {
bool vacaciones(const Fecha& d) { return (d.mes == 12 && d.dia >= 24) || (d.mes == 1 && d.dia <= 6); }

// Los dias de la semana en que hay clase: los de las horas y los marcados a mano
bool tocaClase(const Asignatura& a, int diaSemana) {
    if (hayClase(a, diaSemana)) return true;
    std::vector<plan::Tramo> tramos;
    plan::leerHorario(a.horario, a.diasClase, tramos);
    for (const plan::Tramo& t : tramos)
        if (t.dia == diaSemana) return true;
    return false;
}
}  // namespace

Cuenta cuenta(const Curso& c, std::size_t i, const Fecha& hoy) {
    Cuenta r;
    if (i >= c.asignaturas.size()) return r;
    const Asignatura& a = c.asignaturas[i];
    const Periodo p = plan::periodoDeClases(c, a.cuatri, hoy);
    const long n = hoy.numeroDeDia();
    for (Fecha d = p.desde; d.numeroDeDia() <= p.hasta.numeroDeDia(); d = plan::sumarDias(d, 1)) {
        if (vacaciones(d) || !tocaClase(a, d.diaSemana())) continue;
        ++r.total;
        r.dadas += d.numeroDeDia() <= n;
    }
    for (const Fecha& f : a.faltas) r.faltas += f.numeroDeDia() >= p.desde.numeroDeDia() && f.numeroDeDia() <= p.hasta.numeroDeDia();
    if (a.asistencia > 0) r.permitidas = (int)std::floor(r.total * (100 - a.asistencia) / 100.0 + 1e-9);
    return r;
}

bool falto(const Asignatura& a, const Fecha& dia) {
    return std::any_of(a.faltas.begin(), a.faltas.end(), [&](const Fecha& f) { return plan::mismoDia(f, dia); });
}

void cambiar(Asignatura& a, const Fecha& dia) {
    const std::size_t antes = a.faltas.size();
    a.faltas.erase(std::remove_if(a.faltas.begin(), a.faltas.end(), [&](const Fecha& f) { return plan::mismoDia(f, dia); }), a.faltas.end());
    if (a.faltas.size() == antes) a.faltas.push_back(plan::soloDia(dia));
    std::sort(a.faltas.begin(), a.faltas.end());
}

std::vector<Fecha> diasDeClase(const Curso& c, std::size_t i, const Fecha& hoy) {
    std::vector<Fecha> v;
    if (i >= c.asignaturas.size()) return v;
    const Asignatura& a = c.asignaturas[i];
    const Periodo p = plan::periodoDeClases(c, a.cuatri, hoy);
    for (Fecha d = plan::soloDia(hoy.numeroDeDia() < p.hasta.numeroDeDia() ? hoy : p.hasta); d.numeroDeDia() >= p.desde.numeroDeDia(); d = plan::sumarDias(d, -1))
        if (!vacaciones(d) && tocaClase(a, d.diaSemana())) v.push_back(d);
    return v;
}

}  // namespace asistencia

namespace expediente {

bool cerrada(const Asignatura& a) { return a.ponderacionEvaluada() >= 100 - 1e-6; }

Resumen resumen(const Curso& c) {
    Resumen r;
    struct Suma {
        int creditos = 0, conNota = 0;
        double puntos = 0;
    };
    std::map<int, Suma> cursos;
    double puntos = 0, puntos4 = 0;
    int ultimo = 0;
    const auto poner = [&](int anio, int creditos, double nota, bool matricula) {
        Suma& s = cursos[anio];
        s.creditos += creditos;
        r.superados += creditos;
        r.matriculas += matricula;
        if (nota < 0) return;
        s.conNota += creditos;
        s.puntos += nota * creditos;
        r.conNota += creditos;
        puntos += nota * creditos;
        puntos4 += (matricula ? 4 : nota >= 9 ? 3 : nota >= 7 ? 2 : 1) * creditos;
    };
    for (const Cursada& q : c.cursadas) {
        ultimo = std::max(ultimo, q.anio);
        if (q.nota >= 0 && q.nota < 5) continue;  // suspensa: aun no da creditos
        poner(q.anio, q.creditos, q.nota, q.matricula);
    }
    for (const Asignatura& a : c.asignaturas) {
        const double n = a.notaAcumulada();
        if (cerrada(a) && n >= 5 - 1e-9) poner(ultimo + 1, a.creditos, n, false);
    }
    if (r.conNota) {
        r.media = puntos / r.conNota;
        r.media4 = puntos4 / r.conNota;
    }
    for (const auto& q : cursos) {
        Curso1 x;
        x.anio = q.first;
        x.creditos = q.second.creditos;
        if (q.second.conNota) x.media = q.second.puntos / q.second.conNota;
        r.cursos.push_back(x);
    }
    return r;
}

double mediaFinal(const Curso& c, double nota) {
    const Resumen r = resumen(c);
    const int quedan = std::max(0, c.creditosCarrera - r.superados), todos = r.conNota + quedan;
    if (!todos) return -1;
    return ((r.media < 0 ? 0 : r.media * r.conNota) + nota * quedan) / todos;
}

double hacenFalta(const Curso& c, double media) {
    const Resumen r = resumen(c);
    const int quedan = c.creditosCarrera - r.superados;
    if (quedan <= 0) return r.media >= media ? 0 : 11;
    return std::max(0.0, (media * (r.conNota + quedan) - (r.media < 0 ? 0 : r.media * r.conNota)) / quedan);
}

std::vector<Cursada> leerTabla(const std::string& texto, int anio) {
    std::vector<Cursada> v;
    for (const std::string& l : lineas(texto)) {
        const char sep = l.find('\t') != std::string::npos ? '\t' : ';';
        std::vector<std::string> p;
        std::string q;
        for (const char ch : l + sep) {
            if (ch != sep) q += ch;
            else {
                p.push_back(recortar(q));
                q.clear();
            }
        }
        Cursada x;
        x.anio = anio;
        double creditos = 0;
        if (p.size() < 2 || p[0].empty() || !numero(p[1], creditos)) continue;  // una cabecera o algo que no se entiende
        if (creditos < 0 || creditos > 60) continue;
        x.nombre = p[0];
        x.creditos = (int)std::lround(creditos);
        if (p.size() > 2 && !p[2].empty()) {
            const std::string n = minusculas(p[2]);
            double nota = 0;
            if (numero(p[2], nota) && nota <= 10) x.nota = nota;
            else if (n.find("matr") == 0 || n == "mh") {
                x.nota = 10;
                x.matricula = true;
            }
        }
        if (p.size() > 3) x.matricula = x.matricula || minusculas(p[3]).find("m") == 0;
        v.push_back(x);
    }
    return v;
}

}  // namespace expediente
