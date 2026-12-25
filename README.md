# Universalis

Tu carrera en una ventana: qué estudiar hoy, el plan de la semana, el temario con sus repasos, las notas, el expediente y un profesor con IA
que trabaja con tus apuntes. Programa de Windows en C++17, de la familia LIS.

- Lo último que ha cambiado: [NOVEDADES.md](NOVEDADES.md)
- El profesor: [PROFESOR.md](PROFESOR.md), y cómo conectarle una IA: [CONECTAR_IA.md](CONECTAR_IA.md)
- Cómo es y por qué: [DESIGN.md](DESIGN.md)

| Ejecutable | Qué es |
|---|---|
| `gestor_gui.exe` | La ventana |
| `gestor_asignaturas.exe` | La versión de consola, con menús de texto y los mismos datos |

El profesor necesita Python 3.10 o posterior con `pypdfium2` y `pillow` (`python -m pip install pypdfium2 pillow`) y, para lo que hace la IA,
Google Gemini con una clave gratuita o cualquier servidor compatible con OpenAI. Sin IA funciona en modo Rápido.

## Empezar

1. Doble clic en `compilar.bat`: encuentra el compilador solo (también el de Code::Blocks) y deja los dos `.exe` en esta carpeta.
2. Doble clic en `crear_acceso_directo.bat`: pone el icono en el Escritorio.

## La ventana

| Pantalla | Para qué |
|---|---|
| **Hoy** | La carta del cuatrimestre, qué conviene estudiar ahora y por qué, y lo que toca en el día |
| **Semana** | El plan por horas. «Repartir la semana» lo rellena; los ratos se arrastran y se estiran |
| **Calendario** | El mes con pruebas, tareas y eventos. Trae el `.ics` de la universidad, de Google o de Outlook, y exporta el tuyo |
| **Tareas** | Se escriben en una línea: «memoria de Química el viernes 2h !» |
| **Asignaturas** | Lo que llevas en cada una. Su ficha tiene las pruebas, el simulador de notas, el temario con repasos, las faltas y los enlaces |
| **Notas** | Pruebas hechas sin nota, y la media que hace falta para un 5, un 7 o un 9 |
| **Expediente** | La carrera entera: créditos, media sobre 10 y sobre 4, y qué nota necesitas en lo que queda |
| **Estadísticas** | Tiempo de estudio, racha, aciertos y mapa de actividad |

**La carta del cuatrimestre.** A lo ancho, las semanas; una fila por asignatura. Cada prueba es una estrella: más grande cuanto más pesa,
llena si ya tiene nota, y más arriba cuanto mejor ha salido. La línea vertical es hoy.

**El rato de estudio.** «Empezar» pone el reloj en marcha y el cielo se llena: una estrella por minuto. `F11` lo pone a pantalla completa. Si te vas a
otra pantalla, el reloj sigue en la barra de arriba. Al acabar se apunta solo.

**Cómo se reparte la semana.** Con las horas libres de tu perfil, primero lo que está más cerca, pesa más y necesita más nota. No se tocan los
ratos hechos ni los que has puesto tú, y se respetan las clases y los eventos.

**Los repasos.** Al marcar un tema como estudiado, vuelve a los 2, 5, 12, 28 y 60 días. Si te cuesta, la cuenta empieza de nuevo.

**Las faltas.** Di cuántas permite cada asignatura y verás las que te quedan.

**La barra de la nota.** En el color de la asignatura, los puntos que ya tienes; más tenue, los que están en juego; en gris, los
perdidos. La raya vertical es tu objetivo.

## En el móvil

El icono del teléfono, arriba en la ventana (o Ctrl+F, «Usar en el móvil»), enseña un código QR. Se escanea con la cámara y se
abre una versión sencilla en el navegador, sin instalar nada.

Trae el día (clases, tareas, repasos y próximas pruebas), test rápidos, «Mis fallos» y tarjetas del Profesor, un cronómetro que apunta
el rato en el ordenador y las notas. En **Apuntes** se hacen fotos y llegan juntas como un PDF a la carpeta Temario o Prácticas.

- Hace falta que el móvil esté en **la misma wifi** y que el programa siga abierto. La primera vez Windows pregunta si deja pasar
  la conexión: hay que permitirla en redes privadas. En la wifi de una universidad o un bar no suele funcionar, y es mejor no usarlo.
- El QR lleva una clave nueva cada vez y se apaga al cerrar el programa o tras una hora sin uso. No pasa por internet, pero dentro
  de tu wifi va sin cifrar: úsalo en casa.

## El profesor

**Profesor**, en el menú, abre un tutor de la asignatura elegida que trabaja solo con su
carpeta **Temario** y una IA: Google Gemini por defecto («Conectar Gemini» pide la clave) u otro
servidor que elijas (ver [CONECTAR_IA.md](CONECTAR_IA.md)):

- **Plan para hoy** según el calendario de pruebas, tus tarjetas, tus fallos y tus temas flojos, con
  la cuenta atrás hasta la próxima prueba.
- **Tests** rápidos sin IA, redactados por la IA o mezclando ambos, con modo examen, penalización,
  tiempo límite y **simulacro de examen**.
- **Tarjetas de memoria** con repetición espaciada y trucos de la IA para recordarlas.
- **Resúmenes por tema** (ideas clave, conceptos y preguntas de examen) escritos por la IA.
- **Preguntas de desarrollo** que la IA redacta y te corrige: nota, ideas clave cubiertas, errores
  y respuesta modelo.
- **Dudas**: chat que explica con tus apuntes citando las fuentes, y se guarda entre sesiones.
- **Progreso** con un **análisis del profesor** y un plan hasta el examen, y **Mis fallos**.
- **Buscador y glosario** de todos tus apuntes, **mapas mentales** de cada tema, **calendario**
  hasta el examen con **nota estimada**, temporizador **pomodoro**, **niveles y logros**, y
  exportación a un **dossier** imprimible o a **Anki**. Se cambia de asignatura sin cerrar la ventana.

Sin IA funcionan los tests rápidos, las tarjetas, los resúmenes automáticos, el lector y el resto de
herramientas; lo que es preguntar al profesor (Dudas, Explícame…) necesita la IA y se oculta.
Todo se explica en [`PROFESOR.md`](PROFESOR.md).

`gestor_gui.exe --profesor IA` abre directamente el profesor de la asignatura `IA`.

## Ajustes

Están en la propia ventana, abajo en el menú, y se guardan solos.

| Apartado | Qué hay |
|---|---|
| **Aspecto** | 29 temas con su miniatura; los de la casa son «Observatorio» (noche) y «Mediodía» (día) · tamaño de la letra · animaciones |
| **Estudio** | Minutos de concentración y de descanso, música, campanilla y objetivo diario |
| **Calendario y avisos** | Primer día de la semana, fines de semana, con cuánto tiempo avisar y nota objetivo |
| **Datos** | Carpetas, copia de seguridad e informe HTML |

La ventana de *Ajustes y personalización* de siempre sigue ahí para retocar cada color por separado (`gestor_gui.exe --ajustes`).

## Música para estudiar y modo enfoque

En la barra del Profesor, el botón **Música** (o `Ctrl+M` para encenderla y apagarla) ofrece varios ambientes
que el propio programa genera, sin descargar nada: **lluvia**, **olas del mar**, **ruido marrón**,
**chimenea**, **piano tranquilo**, **ondas alfa** (binaurales, con cascos), **tormenta** (lluvia fuerte y truenos
lejanos), **bosque** (viento y pájaros), **cafetería** (murmullo y tazas) y **arroyo**. Todos se repiten sin cortes
y suenan bajitos, de fondo. Mientras suena uno, el fondo del Profesor lo acompaña con un **efecto visual sutil**:
lluvia que cae, relámpagos lejanos, olas abajo, polvo que flota, brasas que suben, luces suaves, ondas, hojas
que caen o destellos de agua (se quitan en Ajustes → Estudio).
**Mi música** reproduce en orden aleatorio los mp3, wav, wma o m4a que copies en la carpeta `Musica/` del
programa. El volumen y el último ambiente se recuerdan, y en Ajustes puedes hacer que la música empiece sola
con el temporizador de concentración.

La **pantalla completa** y el **modo enfoque** no se quitan con `Esc` (así no se salen sin querer): solo con su
botón **Salir** (arriba) o con `F11` / `F9`.

El botón **Enfoque** (o `F9`) pone el **modo enfoque**: pantalla completa sin barra ni menú lateral, con el
contenido centrado y más estrecho, el fondo apagado y sin avisos. Arriba queda una cápsula con la hora, el
temporizador («Concentrarme 25 min»), la música y «Salir». Si no mueves el ratón, la cápsula se reduce a
una pastilla discreta. «Salir» o `F9` lo quitan. Si pones un **objetivo diario** en Ajustes, un anillo junto a la hora
muestra cuánto llevas («35/60 min»).

**Descansos guiados.** Al acabar un bloque de concentración suena una campanilla suave (por encima de la música)
y se abre la **pantalla de descanso**: la cuenta atrás, un círculo que respira contigo (4 s inspirar, 2 s
mantener, 6 s soltar), un consejo para despejarte y lo que llevas estudiado hoy frente a tu objetivo.
«Volver a estudiar ya» empieza otro bloque; `Esc` la oculta y el descanso sigue en la barra. Al terminar el
descanso suena otra campanilla. En **Progreso** hay una gráfica con tus minutos de los últimos 14 días y la línea
del objetivo.

## Leer el temario en el Profesor

La pantalla **Temario** del Profesor deja leer tus apuntes sin salir: a la izquierda los documentos por temas
(con una marca en los que ya has leído) y a la derecha el documento elegido página a página, con letra cómoda.
Al llegar al final queda **marcado como leído** (o a mano). **Pantalla completa** lo abre sin barra ni lateral,
con la columna de lectura centrada; al final hay botones para pasar al documento siguiente o al anterior, y
arriba «Pantalla completa», «Solo el texto» / «Ver como el PDF», «Ocultar lista» y «Abrir el original». Los
tests del tema están en el menú «Test» de la barra de abajo. Desde la paleta: «leer dilemas».

Recuerda **por dónde vas** en cada documento: al volver a abrirlo te lleva a ese punto, la lista muestra un
anillo con lo que llevas («vas por el 40 %») y el Inicio del Profesor ofrece **Seguir leyendo**. Mientras lees,
una franja fija arriba dice el documento, la página y el porcentaje. La barra de abajo tiene «‹» / «›» para
saltar de página y el **tamaño** («−» / «+» o las teclas `-` y `+`: las páginas del PDF del 50 al 300 %, o la
letra en la vista de texto); pulsando el propio valor, o `0`, vuelve al de inicio. La **lista de documentos**
se queda fija a la izquierda con su propio desplazamiento (la rueda encima la mueve a ella) y la barra de la
derecha se puede arrastrar. Teclas: `Espacio` avanza una pantalla, `RePág` / `AvPág` saltan de página,
`←` / `→` cambian de documento, `Inicio` / `Fin`, `T` (PDF o solo texto) y `L` para la lista. Más detalles en
[PROFESOR.md](PROFESOR.md).

## Paleta de comandos

En el Profesor, `Ctrl+K` (o la caja «Buscar o ir a…» de la barra) abre la **paleta de comandos**: escribe unas
letras y salta a cualquier sitio. Encuentra pantallas, acciones (simulacro, repaso, test rápido, test de tus
fallos, concentración, descanso, modo enfoque, exportar…), **cada tema de tus apuntes** («resu dilemas» abre el
resumen de *Dilemas IA*; «test sesgo» hace un test solo de ese tema), los ambientes de música y las otras
asignaturas. No distingue mayúsculas ni tildes. `↑` `↓` para moverse, `Intro` para abrir y `Esc` para cerrar.
`F1` enseña todos los atajos del Profesor.

## Atajos de teclado

| Atajo | Acción |
|---|---|
| `Ctrl+1` … `Ctrl+9` | Las pantallas, en el orden del menú |
| `Ctrl+F` | Buscar o ir a cualquier asignatura, prueba, tarea, pantalla o acción |
| `Ctrl+Z` / `Ctrl+Y` | Deshacer / rehacer |
| `Ctrl` `+` / `Ctrl` `-` / `Ctrl+0` | Letra más grande / más pequeña / normal |
| `Tab`, flechas, Intro, `Esc` | Usar la ventana sin ratón |
| `Ctrl+K` | Escribir una tarea |
| `Ctrl+N` | Nueva asignatura |
| `F2` / `Ctrl+D` | Editar / duplicar la asignatura abierta |
| `Ctrl+P` | Nueva prueba |
| `Ctrl+E` | Exportar informe HTML |
| `Ctrl+T` | Tema claro / oscuro |
| `Ctrl+,` | Ajustes |
| `Ctrl+S` / `F5` | Guardar ahora / volver a leer los datos de estudio |
| `Espacio` | Pausar o seguir el rato de estudio |
| `F11` | El rato de estudio a pantalla completa |
| `F1` | Guía rápida (en el Profesor, todos sus atajos) |
| `F9` (en el Profesor) | Modo enfoque |
| `Ctrl+M` (en el Profesor) | Música sí / no |
| `Ctrl+K` (en el Profesor) | Paleta de comandos: ir a cualquier pantalla, tema o acción |

## Calificaciones

Cada nota se traduce a su nombre: Suspenso (menos de 5), Aprobado (5 – 5,9), Bien (6 – 6,9), Notable (7 – 8,9) y Sobresaliente (9 – 10).

Todo se guarda solo tras cada cambio, en el mismo `datos/asignaturas.json` que usa la versión de consola.

## Dónde va el material de cada asignatura

Las carpetas de temario y prácticas viven **dentro de esta misma carpeta**:

```
Universalis/
└── Asignaturas/
    ├── PROG2/
    │   ├── Temario/
    │   └── Practicas/
    └── BBDD/
        ├── Temario/
        └── Practicas/
```

Se crean **solas al arrancar el programa**, para todas las asignaturas de golpe, y también al
crear una asignatura nueva. Los tres botones bajo la lista abren cada nivel: *Carpeta* (la de
la asignatura), *Temario* y *Prácticas*.

Así puedes mover o copiar toda la carpeta del programa a otro ordenador y seguir teniendo
apuntes, notas y programa juntos.

Si renombras el código de una asignatura, se crea la carpeta nueva y la antigua se queda
donde estaba: mueve tú el contenido si te interesa.

## Compilar

`compilar.bat` hace todo. Por dentro usa el `Makefile`, que es la lista de archivos de referencia:

```bat
mingw32-make            REM gestor_gui.exe
mingw32-make consola    REM gestor_asignaturas.exe
mingw32-make pruebas    REM compila y pasa las pruebas de C++
```

- **Code::Blocks:** abre `GestorAsignaturas.cbp`, elige «Interfaz grafica» o «Consola» y pulsa F9.
- **CMake:** `cmake -S . -B build` y `cmake --build build --config Release`.
- `probar.bat` pasa todas las pruebas, también las del profesor en Python.

Se enlaza con `-static`: sin eso, el `.exe` pide `libwinpthread-1.dll` al abrirlo fuera del entorno de desarrollo.

## Cambiar el nombre de la carpeta

El programa no depende del nombre de la carpeta: todas las rutas se calculan a partir de
dónde está el `.exe`. Puedes renombrarla desde el Explorador (F2) y todo sigue funcionando. Después vuelve a ejecutar `crear_acceso_directo.bat` para que el
icono del Escritorio apunte a la ruta nueva.

## Ejecutar

```bat
gestor_asignaturas.exe                 REM usa datos\asignaturas.json
gestor_asignaturas.exe otro_curso.json REM usa otro fichero
```

En el primer arranque, si no existe el fichero de datos, se carga un curso de ejemplo con
tres asignaturas para que veas cómo funciona. Todo se guarda automáticamente al salir y
después de cada cambio.

## Con los demás programas LIS

La ventana deja en `datos/agenda.json` las clases, las pruebas, las tareas y el estudio de los próximos 45 días. Lo lee Lis, la portada de la
familia, que lo junta con las tareas de Vesperalis y los recibos de Monetalis. Las notas no salen.

Con `--apuntar "memoria de Redes el lunes"` se apunta una tarea sin abrir la ventana, o se pasa a la que ya esté abierta. Devuelve 0 si la ha
apuntado, 3 si no la entiende o no hay curso todavía, y 4 si en ese momento no puede.

## Qué hace cada pantalla

| Opción | Contenido |
|---|---|
| **1. Calendario** | Mes en ASCII con los días de examen marcados `[dd]` y hoy `>dd<`. `a`/`s` para moverte de mes, `h` para volver a hoy. Debajo, el detalle de los exámenes del mes. |
| **2. Mis asignaturas** | Tabla con media actual, % evaluado y próximo examen. Entra en una para ver su ficha. |
| **3. Resumen** | Media del expediente, próximos exámenes y carga pendiente por asignatura. |
| **4. Informe HTML** | Genera `datos/informe.html` con calendarios, tarjetas por asignatura y enlaces a las carpetas. Se abre en el navegador. |

Dentro de la ficha de una asignatura puedes añadir pruebas, poner notas, editarlas o
borrarlas, abrir la carpeta de temario o de prácticas (opciones 5 y 6) y editar los datos
de la asignatura, incluidas esas rutas.

## Cómo se calculan las notas

Cada prueba tiene una **ponderación** (% sobre la nota final de la asignatura):

- **Nota media actual** = media ponderada *solo de lo ya calificado*.
  Es lo que llevas de media, ignorando lo que aún no has hecho.
- **Nota acumulada** = puntos sobre 10 que ya tienes asegurados del total del curso
  (`Σ nota × ponderación / 100`).
Ejemplo: Parcial 1 (25 %) con 7,5 y Práctica (15 %) con 9 →
media actual `(7,5·25 + 9·15) / 40 = 8,06`; acumulada `1,875 + 1,35 = 3,23` puntos.

Las pruebas se guardan **sin hora**: solo la fecha. Si necesitas anotar el aula o la hora,
usa el campo *Qué entra / notas*.

## Estructura del código

| Carpeta | Qué hay |
|---|---|
| `lis/` | La base común de los programas LIS: ventana, menú, buscador, fichas, dibujo, iconos, temas y lector de pantalla |
| `src/`, `include/` | Universalis |
| `recursos/` | Icono, manifiesto y letra, que van dentro del `.exe` |
| `profesor/` | El motor del profesor, en Python, con sus pruebas |
| `pruebas/` | Pruebas en C++ |
| `Asignaturas/`, `Musica/`, `datos/` | Lo tuyo. No se sube al repositorio |

| Módulo | Responsabilidad |
|---|---|
| `Modelo`, `Almacen` | Asignaturas, pruebas, temas, faltas y cálculo de notas; carga y guardado con escritura atómica |
| `Planificador` | Prioridades, reparto de la semana, texto de las tareas y estadísticas |
| `Expediente`, `Ics` | Repasos espaciados, asistencia y expediente; calendarios `.ics` |
| `GuiMain` | Arranque, formularios, atajos e informe |
| `GuiPanel` y `GuiPanel…` | Las pantallas: `Hoy`, `Carta`, `Foco`, `Semana`, `Notas`, `Expediente`, `Datos` y `Buscar` |
| `GuiProfesor…` | La ventana del profesor |
| `GuiAjustes` | La ventana de personalización detallada |
| `Musica`, `Spotify` | Ambientes sintetizados y música propia |
| `ProfesorMotor` | Arranca `profesor/servidor.py` y habla con él |
| `ExportadorHtml`, `Calendario`, `Utilidades`, `main` | Informe HTML y versión de consola |

La lógica de notas está en `Modelo`, separada de las dos interfaces: si cambias una fórmula,
cambia en ambas versiones a la vez.

El formato de `datos/asignaturas.json` es texto plano legible: puedes editarlo a mano o
versionarlo con git.

## Licencias

La letra de los títulos y los iconos son de terceros: [LICENCIAS-DE-TERCEROS.md](LICENCIAS-DE-TERCEROS.md).
