// Deshacer y rehacer:
//   g++ -std=c++17 -Iinclude pruebas/test_historial.cpp src/Almacen.cpp src/Modelo.cpp src/Fecha.cpp src/Json.cpp src/Rutas.cpp -o pruebas/test_historial.exe
#include "Historial.hpp"

#include <cstdio>

static int fallos = 0;
#define ES(x) do { if (!(x)) { std::printf("MAL linea %d: %s\n", __LINE__, #x); ++fallos; } } while (0)

static Tarea tarea(int id, const char* t) {
    Tarea x;
    x.id = id;
    x.texto = t;
    return x;
}

int main() {
    Curso c;
    c.tareas = {tarea(1, "una"), tarea(2, "dos")};
    Historial h;
    std::wstring que;
    h.empezar(c);
    ES(!h.deshacer(c, que));
    ES(!h.apuntar(c, L"nada"));  // guardar sin cambios no cuenta

    c.tareas.erase(c.tareas.begin());
    ES(h.apuntar(c, L"Tarea borrada"));
    c.tareas.push_back(tarea(3, "tres"));
    ES(h.apuntar(c, L"Tarea añadida"));

    // Los ajustes no se deshacen ni ocupan un paso
    c.ajustes.paleta = 7;
    c.temaOscuro = false;
    ES(!h.apuntar(c, L"Tema"));

    ES(h.deshacer(c, que) && que == L"Tarea añadida" && c.tareas.size() == 1);
    ES(h.deshacer(c, que) && que == L"Tarea borrada" && c.tareas.size() == 2 && c.tareas[0].texto == "una");
    ES(c.ajustes.paleta == 7 && !c.temaOscuro);
    ES(!h.deshacer(c, que));
    ES(!h.apuntar(c, L"guardar tras deshacer"));  // y no borra lo que se puede rehacer
    ES(h.rehacer(c, que) && que == L"Tarea borrada" && c.tareas.size() == 1);
    ES(h.rehacer(c, que) && c.tareas.size() == 2 && c.tareas[1].texto == "tres");
    ES(!h.rehacer(c, que));

    // Un cambio nuevo corta lo que se podia rehacer
    ES(h.deshacer(c, que));
    c.tareas[0].hecha = true;
    ES(h.apuntar(c, L"Tarea hecha"));
    ES(!h.rehacer(c, que));
    ES(h.deshacer(c, que) && !c.tareas[0].hecha);

    for (int i = 0; i < 60; ++i) {  // no crece sin fin
        c.tareas[0].minutos = i + 1;
        h.apuntar(c, L"x");
    }
    int pasos = 0;
    while (h.deshacer(c, que)) ++pasos;
    ES(pasos == 40);
    std::printf(fallos ? "%d fallos\n" : "test_historial: todo bien\n", fallos);
    return fallos != 0;
}
