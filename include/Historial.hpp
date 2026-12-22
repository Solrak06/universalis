// Historial.hpp - Deshacer y rehacer. Guarda como estaba el curso antes de cada cambio.
// Los ajustes (tema, letra...) no cuentan: Ctrl+Z devuelve una tarea borrada, no te cambia el color.
#pragma once

#include <string>
#include <vector>

#include "Almacen.hpp"

class Historial {
public:
    void empezar(const Curso& c) {
        ultimo_ = c;
        firma_ = Almacen::datos(c);
        atras_.clear();
        adelante_.clear();
    }

    // Se llama al guardar. `que`: lo que se ha hecho («Tarea borrada»). false = no habia ningun cambio.
    bool apuntar(const Curso& c, const std::wstring& que) {
        const std::string f = Almacen::datos(c);
        if (f == firma_) return false;
        atras_.push_back({ultimo_, que});
        if (atras_.size() > 40) atras_.erase(atras_.begin());
        adelante_.clear();
        ultimo_ = c;
        firma_ = f;
        return true;
    }

    // Devuelven en `que` lo que se ha quitado o vuelto a poner. false = no queda nada.
    bool deshacer(Curso& c, std::wstring& que) { return mover(c, que, atras_, adelante_); }
    bool rehacer(Curso& c, std::wstring& que) { return mover(c, que, adelante_, atras_); }

private:
    struct Paso {
        Curso curso;
        std::wstring que;
    };

    bool mover(Curso& c, std::wstring& que, std::vector<Paso>& de, std::vector<Paso>& a) {
        if (de.empty()) return false;
        Paso p = de.back();
        de.pop_back();
        a.push_back({c, p.que});
        que = p.que;
        p.curso.titulo = c.titulo;
        p.curso.temaOscuro = c.temaOscuro;
        p.curso.ajustes = c.ajustes;
        c = p.curso;
        ultimo_ = c;
        firma_ = Almacen::datos(c);
        return true;
    }

    Curso ultimo_;
    std::string firma_;
    std::vector<Paso> atras_, adelante_;
};
