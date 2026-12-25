# Novedades

## 25 de diciembre de 2026

### En el móvil

- **Un QR en la barra de la ventana** abre en el teléfono una versión sencilla: el día, las tareas, test y tarjetas del Profesor,
  cronómetro y notas. Las fotos de los apuntes llegan juntas como un PDF a la carpeta de la asignatura.
- **Los festivos cuentan**: ni en los nacionales ni en Semana Santa salen clases en «Tu día», ni suman en la asistencia.
- **Qué nota necesitas**: si aún no has puesto todas las pruebas, lo que falta por definir también cuenta. Antes decía «ya no llega»
  con una sola prueba apuntada.

### Aspecto nuevo

- La ventana usa ya la **base común de los programas LIS**: mismo menú, mismo buscador, mismos avisos y mismos atajos que Vesperalis,
  Optimizalis o Corvalis. Todo plano, sin tarjetas ni brillos, con letra propia en los títulos (Concrete, de Donald Knuth).
- **La carta del cuatrimestre**, en Hoy: cada prueba es una estrella y cada asignatura, una constelación.
- **El rato de estudio** es un cielo que se llena, con una estrella por minuto. `F11` lo pone a pantalla completa y, si cambias de pantalla, el reloj
  sigue en la barra.
- **Las fichas se abren dentro de la ventana**: asignaturas, pruebas, tareas, eventos, perfil. Si algo está mal, lo dice debajo de su campo. Fechas
  con calendario y horas para elegir.
- Dos temas propios, **Observatorio** (noche) y **Mediodía** (día), y Ajustes dentro de la ventana.

### Funciones nuevas

- **Temario con repasos**: escribe los temas o tómalos de la carpeta Temario. Al estudiar uno, Universalis te avisa cuando toca
  repasarlo (a los 2, 5, 12, 28 y 60 días) y dice a qué ritmo hay que ir para llegar al examen.
- **Faltas de asistencia**: cuántas llevas y cuántas te quedan en cada asignatura.
- **Expediente** de la carrera: créditos, media sobre 10 y sobre 4, matrículas y qué nota hace falta en lo que queda. Las
  asignaturas de otros años se pegan desde una hoja de cálculo.
- **Calendarios `.ics`**: trae el horario de la universidad, de Google o de Outlook, y llévate tus pruebas, clases y ratos de estudio al móvil.
  Traer dos veces el mismo no duplica nada.
- **Eventos** propios en la semana y el calendario: el reparto de estudio no se pone encima.
- Aula, grupo y página de cada asignatura, a un clic.

### Arreglos

- Los rótulos del calendario usan dos renglones cuando hay sitio.
- El ejemplo de las tareas usa una asignatura tuya.
- `compilar.bat`, CMake y Code::Blocks usan ya la misma lista de archivos.

## 22 de diciembre de 2026

### Más fácil de usar

- **Deshacer**: `Ctrl+Z` deshace lo último y `Ctrl+Y` lo repite (hasta 40 pasos). Al borrar una tarea, vaciar la semana, mover un
  rato o poner una nota sale un aviso con el botón «Deshacer», y ya no te pregunta antes.
- **Buscar o ir a…** (`Ctrl+F` o la caja de arriba): escribe el nombre de una asignatura, una prueba, una tarea o lo que quieras
  hacer, y pulsa Intro. Es el mismo buscador que ya tenía el Profesor.
- **Primeros pasos**: quien empieza ve en Hoy qué hacer y en qué orden, con un botón en cada paso. La guía ya no se abre sola:
  está ahí mismo y en `F1`.
- **Notas que faltan**: si no has puesto la nota de una prueba hecha, Universalis ya no calcula una cifra engañosa. Dice «Faltan 2
  notas» y con «Ponerlas todas» las rellenas en una sola ventana.
- Los apartados vacíos explican qué falta y tienen el botón para hacerlo. En Tareas hay frases de ejemplo que se pueden pulsar.
- El calendario explica qué es cada marca.

### Accesibilidad

- **Lector de pantalla**: el Narrador, NVDA y similares leen ya todas las ventanas (principal, Profesor, Ajustes, guía y
  formularios), con el nombre, el estado y el valor de cada cosa.
- **Solo con el teclado**: `Tab` recorre toda la ventana, de izquierda a derecha y de arriba abajo; las flechas mueven los días del
  calendario y los deslizadores de nota; `Esc` cierra o vuelve.
- **Tamaño de la letra** al momento con `Ctrl` `+`, `Ctrl` `-` y `Ctrl+0`.
- **Contraste de Windows**: si activas un tema de contraste en Windows, Universalis usa sus colores y dibuja todos los bordes.
- Si en Windows has quitado las animaciones, aquí tampoco las hay.
- En ventanas pequeñas los nombres y las cifras ya no salen cortados.

### Ventana nueva

La ventana principal se ha rehecho entera. Mismo estilo (paneles, barra lateral, oscuro de serie), pero ordenada por lo que
necesitas en cada momento:

- **Hoy**: qué te conviene estudiar ahora y por qué, tu día (clases, pruebas y ratos de estudio), la semana en cifras, tareas y
  próximas pruebas. Un botón arranca el reloj.
- **Semana**: el plan de estudio. «Repartir la semana» coloca tus horas libres entre las pruebas que vienen, según lo cerca que
  están, lo que pesan y la nota que necesitas. Los ratos se arrastran para moverlos y se estiran para alargarlos; lo que pones
  o mueves tú, el reparto no lo toca.
- **Tareas**: se escriben como salen. «Memoria de CU el viernes 2h !» crea la tarea con asignatura, fecha, duración y prioridad.
- **Calendario**: mes con pruebas y tareas, y el detalle del día elegido.
- **Asignaturas** y su **ficha**: lo que llevas, lo que está en juego y lo que se ha perdido, en una sola barra. Mueve los
  deslizadores de las pruebas sin nota para ver con qué acabarías.
- **Notas**: las que faltan por poner y la media que necesitas para un 5, un 7 o un 9.
- **Estadísticas**: tiempo de estudio, días, racha, aciertos, reparto por asignatura y mapa de actividad.

### Perfil

- **Tu perfil**: nombre, foto, carrera, meta del curso, horas libres de cada día y objetivos de nota y de estudio. Se guarda solo
  en tu equipo (`datos/`), sin cuenta ni contraseña.
- Fechas de clase de cada cuatrimestre: fuera de ellas y en Navidad no salen clases en tu semana.

### Temporizador

- Sesiones de 25, 45, 60 o 90 minutos por asignatura. El reloj queda a la vista en la barra de arriba mientras usas el resto del
  programa, y al terminar el rato se apunta solo. También puedes apuntar a mano lo que estudias fuera.

### Temas

- **Temas** en el menú: 18 estilos (12 oscuros y 6 claros) con su miniatura. Un clic cambia todo el programa, también el Profesor.
  Nuevos: Cobalto, Nórdico, Neón, Terminal, Café, Menta, Lavanda y Sakura.
- Los textos secundarios y los colores de estado cumplen contraste 4,5:1 en los 18.
- Los formularios (fechas y listas incluidas) usan los colores del tema.

### Otros cambios

- El horario de cada asignatura es opcional: «15:00-17:00» o «L 15-17, X 9-11».
- `Ctrl+1` a `Ctrl+7` cambian de sección y `Ctrl+K` escribe una tarea.
- La ventana recuerda su sitio y su tamaño.
- Las listas por cuatrimestre, la agenda del día y la barra de navegación anteriores ya no existen: su contenido está en Hoy,
  Semana y Asignaturas.

## 13 de diciembre de 2026

### IA: Gemini en lugar de Ollama

- **Ollama se ha quitado de Universalis**: gastaba demasiada CPU y memoria. El Profesor (tests, tarjetas,
  resúmenes, dudas, desarrollo) usa ahora **Google Gemini** (`gemini-2.5-flash` por defecto).
- **«Conectar Gemini»** (arriba a la derecha en el Profesor) pide la clave de Google AI Studio, abre la página
  para conseguirla y la guarda en `datos/ia.json`. Ver [CONECTAR_IA.md](CONECTAR_IA.md).

### Notas

- La nota de cada asignatura es ahora **lo que llevas acumulado** (suma de lo que aporta cada prueba, sobre
  10), no la media de lo evaluado. La media de lo evaluado sigue en el pie de la ficha.
- **Sin la casilla «Ya tengo la nota»**: una prueba tiene nota si escribes una. Para quitarla, borra la nota
  y guarda (o pulsa Espacio sobre la prueba).

### Diseño

- **Barra de navegación** arriba: Estudiar (con la asignatura elegida), Informe, Ajustes, Ayuda y tema, con
  un resalte que se desliza entre opciones.
- En el Profesor, el indicador del menú lateral se desliza a la opción elegida y el contenido entra con un
  fundido y un pequeño desplazamiento.

### Modo estudio

- **Cerrar la ventana del Profesor cierra Universalis.** Para volver al panel, «Volver a Universalis» al
  final del menú lateral.
- **Spotify**: en «Música», pestaña **Spotify**. Conecta con la app de Spotify del ordenador (sin claves),
  muestra lo que suena, tiene anterior / reproducir / siguiente (las órdenes van directas a la ventana de
  Spotify, así no las recoge otro reproductor), listas para estudiar y «Abrir enlace copiado» para tus
  propias listas. Mientras Spotify arranca, el panel dice «Abriendo Spotify…».
- **Conectar mi cuenta** (opcional, Spotify Premium): con la API oficial de Spotify las listas **suenan al
  pulsarlas**, el volumen se controla desde el panel y se ve lo que suena aunque sea en el móvil. Se hace una
  sola vez: crear una app gratuita en el panel de desarrolladores de Spotify, pegar su Client ID y aceptar en
  el navegador (OAuth con PKCE, sin contraseñas ni servidores intermedios). El permiso se guarda en
  `datos/spotify.json`; «Desconectar» lo borra.

## 6 de noviembre de 2026

### Lector del Temario

- **La barra de la derecha se puede arrastrar** (o pulsar en su carril para saltar ahí). Antes solo se veía:
  ahora sirve para ir a cualquier página del PDF, y lo mismo en todas las pantallas del Profesor.
- **La lista de documentos se queda fija** a la izquierda mientras bajas por el apunte, y tiene su propio
  desplazamiento: con el ratón encima, la rueda mueve la lista; fuera, el documento. Si es larga, tiene su
  barra, y al abrir un documento se coloca para que se vea.
- **‹ Página 3 / 20 ›**: flechas para saltar al principio de la página anterior o la siguiente (también
  `RePág` / `AvPág`).
- **Zoom sin botón aparte**: el «Ajustar» que aparecía y desaparecía ya no está. Para volver al tamaño de
  inicio se pulsa el propio porcentaje (se resalta cuando no está al 100 %) o `0`. Al ampliar ya no se
  oculta la lista.

### Conectar tu propio modelo de IA

- Además de Ollama, el Profesor puede usar **cualquier servidor compatible con la API de OpenAI**: LM
  Studio, llama.cpp, vLLM, OpenAI, OpenRouter, Groq… Se configura con `datos/ia.json` (ejemplo en
  `ia.ejemplo.json`) y todo se explica en [CONECTAR_IA.md](CONECTAR_IA.md). Sin ese archivo, todo sigue
  como siempre.
- Probado de verdad contra el endpoint `/v1` de Ollama: JSON con esquema, texto en streaming y un lote de
  preguntas de test (2 válidas de 2).

### Coherencia

- Sin IA ya no se menciona preguntar al profesor en ningún sitio: ni en la ayuda de Buscar, ni en Mis
  fallos, ni en los atajos (`F1`).
- Los atajos de «cualquier pantalla» (`Ctrl+T`, `Ctrl+M`, `Ctrl+F`, `F9`, `Alt+←`, `Alt+0…9`) funcionan
  también escribiendo en un campo. `Alt+1…9` siguen el orden del menú tal como se ve.
- Mismos nombres en todas partes: «Solo IA», «Test de mis fallos», «Repaso de lo que toca hoy», las
  repreguntas del lector iguales que las de Dudas, el simulacro con la misma descripción.
- Plurales («1 página», «1 tarjeta», «1 test»), tildes y «%» con espacio también en el informe HTML, y
  comillas «» en los diálogos de borrar.
- README y PROFESOR.md al día (requisitos de Python, compilación a mano, menú, lector, IA).

## 27 de octubre de 2026

### El profesor (IA)

- **Responde antes.** Antes, cada vez que pasabas de una duda a un resumen o a un test, Ollama volvía a cargar el
  modelo (más de un minuto), porque cada tarea le pedía un contexto distinto. Ahora todas usan las mismas opciones
  y casi todos los hilos del procesador (deja dos libres para que la ventana no se congele): escribe ~50 % más rápido.
- **Lee menos y mejor.** De cada fragmento de tus apuntes solo le pasa las frases que tienen que ver con tu
  pregunta. Las portadas y las tablas de números cuentan menos. En una repregunta y en «Explícame esta página»
  no repite el texto que ya tiene. La primera palabra de una duda llega en 15–40 s (antes, 35–75 s).
- **Encuentra mejor.** La búsqueda ya no depende de tildes ni de plurales («validaciones» encuentra «validación»).
- **Va al grano.** Sin «¡Hola! Como tu profesor…» ni despedidas.
- **Entiende de qué le hablas.** Cuando preguntas sobre un trozo seleccionado de los apuntes, ya no lo confunde
  con una pregunta de test.
- **No te deja a ciegas.** Mientras prepara la respuesta, la burbuja dice en qué está y lleva un cronómetro.
- **«IA apagada» sin estarlo:** corregido. Pasaba cuando Ollama estaba ocupado y tardaba en contestar.
- **Si Ollama se cierra solo**, el profesor lo vuelve a abrir y repite tu petición, sin darte error.
- **Cuida la batería.** Con el portátil desenchufado, la preparación de preguntas en segundo plano se pausa.

### La interfaz

- Todas las pantallas del profesor usan la misma columna y el buscador de arriba no cambia de sitio.
- Los avisos salen arriba a la derecha, sin tapar el título (el trofeo, solo para los logros).
- Temario: los botones caben en una fila y «Leído» es una pastilla que se pulsa. En pantalla completa ya no se
  solapa nada.
- Tarjetas: nuevo panel **Tu mazo por cajas** (cuántas tienes en cada escalón del repaso).
- Corrección del test: botones con icono, como en el resto.
- Atajos **Alt+1…9** (Alt+0: Mis fallos) para ir a cada sección. La ayuda (F1) explica también Ctrl+rueda y
  la selección de texto en el lector.
- Ventana principal: la ficha de la asignatura lleva su icono en un cuadro de color (antes, un dibujo cortado).
  Los nombres de las asignaturas ya no se cortan. En ventanas pequeñas el calendario cede sitio y los
  botones que no caben muestran solo su icono.
- Detalles: los nombres de los temas salen con tildes («Validación Cruzada»), plurales bien
  («1 tarjeta pendiente»), «70 %» con espacio en todas partes y el bocadillo del profesor habla de la
  pantalla en la que estás.
