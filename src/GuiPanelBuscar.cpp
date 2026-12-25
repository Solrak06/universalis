// GuiPanelBuscar.cpp - Lo que se encuentra con Ctrl+F en la ventana principal: pantallas, asignaturas,
// pruebas, tareas y acciones. La caja y las teclas son las del Profesor (GuiProfesorComandos.cpp).
#include "PanelUi.hpp"

namespace panel {

std::vector<Comando> Panel::comandos() {
    const gui::Tema& tm = gui::tema();
    const Curso& c = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    std::vector<Comando> v;
    auto poner = [&](const std::wstring& t, const std::wstring& d, const wchar_t* grupo, const char* i, COLORREF col, const wchar_t* atajo, std::function<void()> f, bool soloBuscando = false) {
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
    auto accion = [](int a, int dato = 0) { return [a, dato]() { lis::ejecutar(&estado().ui, a, dato); }; };
    const COLORREF ac = tm.acento, gris = tm.textoSuave;

    poner(L"Nueva tarea", L"Escríbela en una línea, con su día", L"Crear", "check", tm.ok, L"Ctrl+K", accion(P_TAREA_ESCRIBIR));
    if (!c.asignaturas.empty()) poner(L"Nueva prueba", L"Un examen, práctica o entrega", L"Crear", "calendar-days", tm.ok, L"Ctrl+P", accion(P_PRUEBA_NUEVA, -1));
    poner(L"Nueva asignatura", L"Con sus días de clase", L"Crear", "book-open", tm.ok, L"Ctrl+N", accion(P_ASIG_NUEVA));

    const struct { const wchar_t *t, *d; const char* i; Seccion s; const wchar_t* atajo; } PANTALLAS[] = {
        {L"Hoy", L"El cuatrimestre de un vistazo y qué estudiar ahora", "sun", S_HOY, L"Ctrl+1"},
        {L"Semana", L"Tu plan de estudio, hora a hora", "calendar-clock", S_SEMANA, L"Ctrl+2"},
        {L"Calendario", L"Pruebas, tareas y eventos del mes", "calendar-days", S_CALENDARIO, L"Ctrl+3"},
        {L"Tareas", L"Todo lo que tienes pendiente", "list-todo", S_TAREAS, L"Ctrl+4"},
        {L"Asignaturas", L"Todas, con lo que llevas en cada una", "book-open", S_ASIGNATURAS, L"Ctrl+5"},
        {L"Notas", L"Lo que llevas y lo que necesitas", "award", S_NOTAS, L"Ctrl+6"},
        {L"Expediente", L"La carrera entera y la nota con la que acabarás", "graduation-cap", S_EXPEDIENTE, L"Ctrl+7"},
        {L"Profesor", L"Tu temario explicado, con tests y tarjetas", "brain", S_PROFESOR, L"Ctrl+8"},
        {L"Estadísticas", L"Tu tiempo de estudio", "chart-column", S_ESTADISTICAS, L"Ctrl+9"},
        {L"Perfil", L"Tu nombre, tu foto y cuánto puedes estudiar", "users", S_PERFIL, L""},
        {L"Ajustes", L"Aspecto, estudio, avisos y tus datos", "settings", S_AJUSTES, L""}};
    for (const auto& q : PANTALLAS) poner(q.t, q.d, L"Ir a", q.i, ac, q.atajo, accion(A_SECCION, q.s));

    const int faltan = (int)plan::notasPorPoner(c, hoy).size();
    if (faltan) poner(L"Poner las notas que faltan", faltan == 1 ? L"Hay una prueba hecha sin nota" : L"Hay " + std::to_wstring(faltan) + L" pruebas hechas sin nota", L"Hacer", "award", tm.medio, L"", accion(P_NOTAS_TODAS));
    if (!c.asignaturas.empty()) poner(L"Repartir la semana", L"Un plan de estudio con el tiempo que tienes", L"Hacer", "repeat", ac, L"", accion(P_REPARTIR, 1));
    poner(L"Apuntar tiempo de estudio", L"El que hiciste sin el reloj", L"Hacer", "clock", ac, L"", accion(P_APUNTAR));
    poner(L"Deshacer el último cambio", L"Recupera lo que acabas de borrar o cambiar", L"Hacer", "repeat", gris, L"Ctrl+Z", accion(A_DESHACER));
    poner(L"Informe del curso", L"Una página para imprimir o enviar", L"Hacer", "file-text", gris, L"Ctrl+E", accion(P_INFORME));
    poner(tm.oscuro ? L"Cambiar a claro" : L"Cambiar a oscuro", L"El modo de color de todo el programa", L"Hacer", "sun", gris, L"Ctrl+T", accion(A_MODO));
    poner(L"Letra más grande", L"Ctrl y − la hace más pequeña; Ctrl+0, normal", L"Hacer", "search", gris, L"Ctrl++", accion(A_TEXTO_MAS));
    poner(L"Nuevo evento", L"Una tutoría, una excursión, el dentista…", L"Crear", "calendar-days", tm.ok, L"", accion(P_EVENTO_EN_DIA));
    poner(L"Importar un calendario", L"El de la universidad, Google u Outlook, en .ics", L"Hacer", "download", gris, L"", accion(P_ICS_IMPORTAR));
    poner(L"Exportar mi calendario", L"Pruebas, clases y estudio, para el móvil", L"Hacer", "upload", gris, L"", accion(P_ICS_EXPORTAR));
    poner(L"Copia de seguridad", L"Guarda ahora una copia de todo", L"Hacer", "database", gris, L"", accion(P_COPIA));
    if (sesion.activa) poner(L"Rato de estudio a pantalla completa", L"Solo el cielo y el reloj", L"Hacer", "maximize-2", ac, L"F11", accion(P_ENTERA));
    poner(L"Ayuda y atajos", L"Cómo se usa cada cosa", L"Hacer", "lightbulb", gris, L"F1", accion(P_GUIA));

    for (std::size_t i = 0; i < c.asignaturas.size(); ++i) {
        const Asignatura& a = c.asignaturas[i];
        const std::wstring n = gui::aW(a.nombre), cod = gui::aW(a.codigo);
        poner(n, cod + (a.profesor.empty() ? L"" : L", " + gui::aW(a.profesor)), L"Asignatura", "book-open", colorDe(i), L"", accion(P_ASIG_VER, (int)i * 100), true);
        poner(L"Estudiar " + cod + L" con el Profesor", n, L"Profesor", "brain", colorDe(i), L"", accion(P_PROFESOR, (int)i), true);
        for (std::size_t j = 0; j < a.temas.size(); ++j)
            poner(gui::aW(a.temas[j].nombre), L"Tema de " + cod, L"Tema", "book-open", colorDe(i), L"", accion(P_TEMA_ESTUDIAR, (int)(i * 1000 + j)), true);
        for (std::size_t j = 0; j < a.examenes.size(); ++j) {
            const Examen& e = a.examenes[j];
            poner(gui::aW(e.nombre) + L" de " + cod, mayuscula(diaCorto(e.fecha)) + (e.calificado ? L", nota " + num(e.nota) : L", " + cuentaAtras(hoy.diasHasta(e.fecha))), L"Prueba", "calendar-days", colorDe(i), L"",
                  accion(P_PRUEBA_EDITAR, (int)(i * 100 + j)), true);
        }
    }
    for (const Evento& e : c.eventos)
        if (hoy.diasHasta(e.dia) >= 0) poner(gui::aW(e.titulo), mayuscula(diaCorto(e.dia)), L"Evento", "calendar-days", colorDeCodigo(e.asignatura), L"", accion(P_EVENTO, e.id), true);
    for (const Tarea& t : c.tareas) {
        const std::wstring cuando = cuandoTarea(t);
        poner(gui::aW(t.texto), t.hecha ? L"Hecha" : cuando.empty() ? L"Sin fecha" : mayuscula(cuando), L"Tarea", "check", colorDeCodigo(t.asignatura), L"", accion(P_TAREA_EDITAR, t.id), true);
    }
    return v;
}

}  // namespace panel
