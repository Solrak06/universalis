// GuiPanelBuscar.cpp - Lo que se encuentra con Ctrl+F en la ventana principal: pantallas, asignaturas,
// pruebas, tareas y acciones. La caja y las teclas son las del Profesor (GuiProfesorComandos.cpp).
#include "PanelUi.hpp"

namespace panel {

std::vector<Comando> comandosPanel(Estado*) {
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    std::vector<Comando> v;
    auto poner = [&](const std::wstring& t, const std::wstring& d, const wchar_t* grupo, Icono i, COLORREF col, const wchar_t* atajo, std::function<void()> f, bool soloBuscando = false) {
        Comando k;
        k.titulo = t;
        k.detalle = d;
        k.grupo = grupo;
        k.icono = i;
        k.color = col;
        k.atajo = atajo;
        k.hacer = [f](Estado*) { f(); };
        k.soloBuscando = soloBuscando;
        v.push_back(k);
    };
    auto accion = [](int a, int dato = 0) { return [a, dato]() { ejecutar(&estado(), a, dato); }; };
    const COLORREF ac = tm.acento, gris = tm.textoSuave;

    poner(L"Nueva tarea", L"Escríbela en una línea, con su día", L"Crear", I_CHECK, tm.ok, L"Ctrl+K", []() { SendMessageW(estado().ui.ventana, WM_COMMAND, 99, 0); });
    if (!c.asignaturas.empty()) poner(L"Nueva prueba", L"Un examen, práctica o entrega", L"Crear", I_CALENDARIO, tm.ok, L"Ctrl+P", accion(P_PRUEBA_NUEVA, -1));
    poner(L"Nueva asignatura", L"Con sus días de clase", L"Crear", I_LIBRO, tm.ok, L"Ctrl+N", accion(P_ASIG_NUEVA));

    const struct { const wchar_t *t, *d; Icono i; Seccion s; const wchar_t* atajo; } PANTALLAS[] = {
        {L"Hoy", L"Qué estudiar ahora y qué tienes hoy", I_DIANA, S_HOY, L"Ctrl+1"},
        {L"Semana", L"Tu plan de estudio, hora a hora", I_RELOJ, S_SEMANA, L"Ctrl+2"},
        {L"Tareas", L"Todo lo que tienes pendiente", I_CHECK, S_TAREAS, L"Ctrl+3"},
        {L"Calendario", L"Pruebas y tareas del mes", I_CALENDARIO, S_CALENDARIO, L"Ctrl+4"},
        {L"Asignaturas", L"Todas, con lo que llevas en cada una", I_LIBRO, S_ASIGNATURAS, L"Ctrl+5"},
        {L"Notas", L"Lo que llevas y lo que necesitas", I_RESULTADOS, S_NOTAS, L"Ctrl+6"},
        {L"Estadísticas", L"Tu tiempo de estudio", I_PROGRESO, S_ESTADISTICAS, L"Ctrl+7"},
        {L"Perfil", L"Tu nombre, tu foto y cuánto puedes estudiar", I_INICIO, S_PERFIL, L""},
        {L"Temas", L"Colores y aspecto del programa", I_CHISPA, S_TEMAS, L""}};
    for (const auto& q : PANTALLAS) poner(q.t, q.d, L"Ir a", q.i, ac, q.atajo, accion(P_SECCION, q.s));

    const int faltan = (int)plan::notasPorPoner(c, hoy).size();
    if (faltan) poner(L"Poner las notas que faltan", faltan == 1 ? L"Hay una prueba hecha sin nota" : L"Hay " + std::to_wstring(faltan) + L" pruebas hechas sin nota", L"Hacer", I_RESULTADOS, tm.medio, L"", accion(P_NOTAS_TODAS));
    if (!c.asignaturas.empty()) poner(L"Repartir la semana", L"Un plan de estudio con el tiempo que tienes", L"Hacer", I_REPETIR, ac, L"", accion(P_REPARTIR, 1));
    poner(L"Apuntar tiempo de estudio", L"El que hiciste sin el reloj", L"Hacer", I_RELOJ, ac, L"", accion(P_APUNTAR));
    poner(L"Deshacer el último cambio", L"Recupera lo que acabas de borrar o cambiar", L"Hacer", I_REPETIR, gris, L"Ctrl+Z", accion(P_DESHACER));
    poner(L"Informe del curso", L"Una página para imprimir o enviar", L"Hacer", I_EXPORTAR, gris, L"Ctrl+E", accion(P_INFORME));
    poner(tm.oscuro ? L"Cambiar a claro" : L"Cambiar a oscuro", L"El modo de color de todo el programa", L"Hacer", I_CHISPA, gris, L"Ctrl+T", accion(P_MODO));
    poner(L"Letra más grande", L"Ctrl y − la hace más pequeña; Ctrl+0, normal", L"Hacer", I_AMPLIAR, gris, L"Ctrl++", accion(P_TEXTO_MAS));
    poner(L"Ajustes", L"Apariencia, letra, calendario, avisos y copias", L"Hacer", I_CHISPA, gris, L"", accion(P_AJUSTES));
    poner(L"Guía rápida", L"Cómo se usa, en cuatro pasos", L"Hacer", I_BOMBILLA, gris, L"F1", accion(P_GUIA));

    for (std::size_t i = 0; i < c.asignaturas.size(); ++i) {
        const Asignatura& a = c.asignaturas[i];
        const std::wstring n = gui::aW(a.nombre), cod = gui::aW(a.codigo);
        poner(n, cod + (a.profesor.empty() ? L"" : L", " + gui::aW(a.profesor)), L"Asignatura", I_LIBRO, colorDe(i), L"", accion(P_ASIG_VER, (int)i * 100), true);
        poner(L"Estudiar " + cod + L" con el Profesor", n, L"Profesor", I_TEST, colorDe(i), L"", accion(P_PROFESOR, (int)i), true);
        for (std::size_t j = 0; j < a.examenes.size(); ++j) {
            const Examen& e = a.examenes[j];
            poner(gui::aW(e.nombre) + L" de " + cod, mayuscula(diaCorto(e.fecha)) + (e.calificado ? L", nota " + num(e.nota) : L", " + cuentaAtras(hoy.diasHasta(e.fecha))), L"Prueba", I_CALENDARIO, colorDe(i), L"",
                  accion(P_PRUEBA_EDITAR, (int)(i * 100 + j)), true);
        }
    }
    for (const Tarea& t : c.tareas) {
        const std::wstring cuando = cuandoTarea(t);
        poner(gui::aW(t.texto), t.hecha ? L"Hecha" : cuando.empty() ? L"Sin fecha" : mayuscula(cuando), L"Tarea", I_CHECK, colorDeCodigo(t.asignatura), L"", accion(P_TAREA_EDITAR, t.id), true);
    }
    return v;
}

}  // namespace panel
