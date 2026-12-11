// Universalis 3 · arranque de la interfaz, navegación, paleta de comandos y atajos.
import { icono, pintarIconos } from './iconos.js';
import { estado, alCambiar, aplicarApariencia, refrescarEstudio, deshacer, guardarYa } from './estado.js';
import { activarConsejos, avisar, abrirDialogo, hayDialogo, cerrarDialogoSuperior, error } from './ui.js';
import { esc, $, coincide, proximosExamenes } from './util.js';
import * as inicio from './vistas/inicio.js';
import * as asignaturas from './vistas/asignaturas.js';
import * as calendario from './vistas/calendario.js';
import * as ajustes from './vistas/ajustes.js';
import * as profesor from './profesor/profesor.js';
import { Concentracion } from './concentracion.js';

const VISTAS = {
  inicio: { modulo: inicio, titulo: 'Inicio', icono: 'inicio', tecla: '1' },
  asignaturas: { modulo: asignaturas, titulo: 'Asignaturas', icono: 'libro', tecla: '2' },
  calendario: { modulo: calendario, titulo: 'Calendario', icono: 'calendario', tecla: '3' },
  profesor: { modulo: profesor, titulo: 'Profesor', icono: 'birrete', tecla: '4' },
  ajustes: { modulo: ajustes, titulo: 'Ajustes', icono: 'ajustes', tecla: '5' },
};
let limpiarVista = null;
export const concentracion = new Concentracion();

export function ir(vista, parametros = {}) {
  if (!VISTAS[vista]) vista = 'inicio';
  const misma = estado.vista === vista;
  // Los diálogos pertenecen a la vista que se deja (p. ej. «¿Terminar el test?»).
  for (let n = 0; n < 10 && hayDialogo(); n++) cerrarDialogoSuperior();
  if (limpiarVista) { try { limpiarVista(); } catch {} limpiarVista = null; }
  estado.vista = vista;
  estado.parametros = parametros;
  pintarLateral();
  const vistaEl = $('#vista');
  vistaEl.innerHTML = '';
  if (!misma) vistaEl.scrollTop = 0;
  // Contenedor nuevo en cada visita: los oyentes de la vista anterior desaparecen con él.
  const cont = document.createElement('div');
  cont.className = `vista-raiz vista-${vista}`;
  vistaEl.appendChild(cont);
  $('#titulo-vista').textContent = '';
  const r = VISTAS[vista].modulo.montar(cont, parametros);
  limpiarVista = typeof r === 'function' ? r : null;
  vistaEl.focus({ preventScroll: true });
}
window.uniIr = ir;

export function repintar() { ir(estado.vista, estado.parametros); }

function pintarLateral() {
  const nav = $('#lateral');
  const urgentes = proximosExamenes(estado.curso.asignaturas, { hasta: estado.curso.ajustes.diasDeAviso || 7 }).length;
  const boton = (id) => {
    const v = VISTAS[id];
    const cont = id === 'calendario' && urgentes ? `<span class="contador" data-consejo="Pruebas en los próximos ${estado.curso.ajustes.diasDeAviso} días">${urgentes}</span>` : '';
    return `<button class="nav-item ${estado.vista === id ? 'activo' : ''}" data-ir="${id}" ${estado.curso.ajustes.barraCompacta ? `data-consejo="${v.titulo}"` : ''}>${icono(v.icono)}<span>${v.titulo}</span>${cont}</button>`;
  };
  nav.innerHTML = `${boton('inicio')}${boton('asignaturas')}${boton('calendario')}<div class="nav-titulo">Estudio</div>${boton('profesor')}
    <div class="nav-espacio"></div><div id="dock"></div>${boton('ajustes')}`;
  concentracion.montarDock(nav.querySelector('#dock'));
}

// ------------------------------------------------------------- paleta Ctrl+K
function comandos() {
  const lista = [];
  for (const [id, v] of Object.entries(VISTAS)) lista.push({ grupo: 'Ir a', texto: v.titulo, icono: v.icono, atajo: `Ctrl ${v.tecla}`, hacer: () => ir(id) });
  estado.curso.asignaturas.forEach((a, i) => {
    lista.push({ grupo: 'Asignaturas', texto: a.nombre, detalle: a.codigo, icono: 'libro', hacer: () => ir('asignaturas', { indice: i }) });
    lista.push({ grupo: 'Estudiar', texto: `Estudiar ${a.nombre}`, detalle: 'Profesor', icono: 'birrete', hacer: () => ir('profesor', { codigo: a.codigo }) });
  });
  lista.push(
    { grupo: 'Acciones', texto: 'Nueva asignatura', icono: 'mas', atajo: 'Ctrl N', hacer: () => ir('asignaturas', { nueva: true }) },
    { grupo: 'Acciones', texto: 'Añadir prueba o examen', icono: 'calendario', atajo: 'Ctrl E', hacer: () => ir('asignaturas', { nuevoExamen: true }) },
    { grupo: 'Acciones', texto: 'Empezar a concentrarme (pomodoro)', icono: 'temporizador', atajo: 'Ctrl P', hacer: () => concentracion.alternar() },
    { grupo: 'Acciones', texto: 'Modo enfoque', icono: 'ojo', atajo: 'F9', hacer: () => concentracion.enfoque() },
    { grupo: 'Acciones', texto: 'Música para estudiar', icono: 'musica', atajo: 'Ctrl M', hacer: () => concentracion.abrirMusica() },
    { grupo: 'Acciones', texto: 'Cambiar tema claro / oscuro', icono: 'luna', atajo: 'Ctrl T', hacer: () => ajustes.alternarTema() },
    { grupo: 'Acciones', texto: 'Informe del curso (HTML para imprimir)', icono: 'imprimir', hacer: () => ajustes.informe() },
    { grupo: 'Acciones', texto: 'Hacer copia de seguridad', icono: 'guardar', hacer: () => ajustes.copia() },
    { grupo: 'Acciones', texto: 'Deshacer', icono: 'deshacer', atajo: 'Ctrl Z', hacer: deshacer },
    { grupo: 'Acciones', texto: 'Atajos de teclado y ayuda', icono: 'ayuda', atajo: 'F1', hacer: ayuda },
    { grupo: 'Carpetas', texto: 'Abrir carpeta de asignaturas', icono: 'carpeta', hacer: () => window.uni.sistema.carpeta('asignaturas') },
    { grupo: 'Carpetas', texto: 'Abrir carpeta de datos', icono: 'carpeta', hacer: () => window.uni.sistema.carpeta('datos') },
    { grupo: 'Carpetas', texto: 'Abrir carpeta de música', icono: 'carpeta', hacer: () => window.uni.sistema.carpeta('musica') },
  );
  for (const p of profesor.comandosPaleta()) lista.push(p);
  return lista;
}

function abrirPaleta() {
  if (hayDialogo()) return;
  const d = abrirDialogo({ cuerpo: '', clase: 'paleta-envoltorio' });
  d.caja.className = 'paleta';
  d.caja.innerHTML = `<div class="buscar-caja">${icono('buscar')}<input placeholder="Escribe un comando, una asignatura o una sección…" aria-label="Buscar"></div><div class="paleta-lista"></div>`;
  const entrada = d.caja.querySelector('input');
  const lista = d.caja.querySelector('.paleta-lista');
  const todos = comandos();
  let visibles = [];
  let activo = 0;
  const pintar = () => {
    const q = entrada.value.trim();
    visibles = q ? todos.filter((c) => coincide(`${c.texto} ${c.detalle || ''} ${c.grupo}`, q)) : todos.filter((c) => c.grupo !== 'Estudiar');
    visibles = visibles.slice(0, 60);
    activo = Math.min(activo, Math.max(0, visibles.length - 1));
    let grupo = '';
    lista.innerHTML = visibles.length ? visibles.map((c, i) => {
      const cab = c.grupo !== grupo ? `<div class="paleta-grupo">${esc((grupo = c.grupo))}</div>` : '';
      return `${cab}<div class="paleta-item ${i === activo ? 'activo' : ''}" data-i="${i}">${icono(c.icono)}<b>${esc(c.texto)}</b>${c.detalle ? `<span class="muy-tenue">${esc(c.detalle)}</span>` : ''}${c.atajo ? `<kbd style="margin-left:${c.detalle ? '8px' : 'auto'}">${esc(c.atajo)}</kbd>` : ''}</div>`;
    }).join('') : '<div class="vacio" style="padding:28px"><p>Nada coincide.</p></div>';
    lista.querySelector('.activo')?.scrollIntoView({ block: 'nearest' });
  };
  const ejecutar = (i) => { const c = visibles[i]; if (!c) return; d.cerrar(); setTimeout(() => c.hacer(), 60); };
  entrada.oninput = () => { activo = 0; pintar(); };
  entrada.onkeydown = (e) => {
    if (e.key === 'ArrowDown') { activo = Math.min(visibles.length - 1, activo + 1); pintar(); e.preventDefault(); }
    else if (e.key === 'ArrowUp') { activo = Math.max(0, activo - 1); pintar(); e.preventDefault(); }
    else if (e.key === 'Enter') ejecutar(activo);
  };
  lista.onclick = (e) => { const it = e.target.closest('[data-i]'); if (it) ejecutar(+it.dataset.i); };
  lista.onmousemove = (e) => { const it = e.target.closest('[data-i]'); if (it && +it.dataset.i !== activo) { activo = +it.dataset.i; lista.querySelectorAll('.paleta-item').forEach((x) => x.classList.toggle('activo', +x.dataset.i === activo)); } };
  pintar();
  setTimeout(() => entrada.focus(), 20);
}

export function ayuda() {
  const atajos = [
    ['Ctrl K', 'Buscar o ir a cualquier sitio'], ['Ctrl 1 … 5', 'Cambiar de sección'], ['Ctrl N', 'Nueva asignatura'], ['Ctrl E', 'Nueva prueba o examen'],
    ['Ctrl Z', 'Deshacer el último borrado o cambio'], ['Ctrl P', 'Empezar o pausar el pomodoro'], ['Ctrl M', 'Música para estudiar'], ['F9', 'Modo enfoque'],
    ['F11', 'Pantalla completa'], ['Ctrl T', 'Tema claro u oscuro'], ['Ctrl + / Ctrl −', 'Agrandar o reducir la interfaz'], ['Esc', 'Cerrar el diálogo'],
    ['1 … 4', 'Responder una pregunta del test'], ['Espacio', 'Girar la tarjeta'], ['← →', 'Pregunta anterior o siguiente'],
  ];
  abrirDialogo({
    titulo: 'Ayuda y atajos', icono: 'ayuda', clase: 'ancho',
    cuerpo: `<div class="rejilla r2" style="gap:24px"><div><h3 style="margin-bottom:10px">Atajos de teclado</h3><table class="tabla"><tbody>${atajos.map(([k, t]) => `<tr><td style="width:40%"><kbd>${esc(k)}</kbd></td><td>${esc(t)}</td></tr>`).join('')}</tbody></table></div>
      <div class="col" style="gap:14px"><h3>Cómo funciona</h3>
      <p class="tenue"><b>Asignaturas</b>: añade tus asignaturas y sus pruebas con la ponderación. Al poner notas, Universalis calcula tu media, lo que llevas acumulado y la nota que necesitas en lo que queda.</p>
      <p class="tenue"><b>Profesor</b>: copia tus apuntes (PDF, Word, PowerPoint o texto) en la carpeta <i>Asignaturas/CÓDIGO/Temario</i>. El profesor los lee y te prepara tests, tarjetas, resúmenes, preguntas de desarrollo y un plan diario.</p>
      <p class="tenue"><b>IA</b>: con Ollama o LM Studio encendido, el profesor escribe preguntas mejores, corrige tus respuestas y resuelve dudas. Sin IA todo lo demás sigue funcionando.</p>
      <p class="tenue"><b>Tus datos</b> están en la carpeta <i>datos</i> del programa. En Ajustes puedes hacer una copia de seguridad cuando quieras.</p></div></div>`,
  });
}

function atajos(e) {
  const ctrl = e.ctrlKey || e.metaKey;
  const enCampo = e.target instanceof Element && e.target.closest('input, textarea, select, [contenteditable]');
  if (e.key === 'Escape') { if (cerrarDialogoSuperior()) { e.preventDefault(); return; } if (concentracion.enEnfoque) { concentracion.enfoque(false); return; } }
  if (ctrl && e.key.toLowerCase() === 'k') { e.preventDefault(); abrirPaleta(); return; }
  if (e.key === 'F1') { e.preventDefault(); ayuda(); return; }
  if (e.key === 'F9') { e.preventDefault(); concentracion.enfoque(); return; }
  if (e.key === 'F11') { e.preventDefault(); window.uni.ventana.completa(); return; }
  if (hayDialogo()) return;
  if (ctrl && /^[1-5]$/.test(e.key)) { e.preventDefault(); ir(Object.keys(VISTAS)[+e.key - 1]); return; }
  if (ctrl && e.key.toLowerCase() === 'n') { e.preventDefault(); ir('asignaturas', { nueva: true }); return; }
  if (ctrl && e.key.toLowerCase() === 'e') { e.preventDefault(); ir('asignaturas', { nuevoExamen: true }); return; }
  if (ctrl && e.key.toLowerCase() === 'p') { e.preventDefault(); concentracion.alternar(); return; }
  if (ctrl && e.key.toLowerCase() === 'm') { e.preventDefault(); concentracion.abrirMusica(); return; }
  if (ctrl && e.key.toLowerCase() === 't') { e.preventDefault(); ajustes.alternarTema(); return; }
  if (ctrl && e.key.toLowerCase() === 's') { e.preventDefault(); guardarYa().then(() => avisar('Guardado.', { tipo: 'exito', duracion: 1500 })); return; }
  if (ctrl && (e.key === '+' || e.key === '=')) { e.preventDefault(); ajustes.zoom(10); return; }
  if (ctrl && e.key === '-') { e.preventDefault(); ajustes.zoom(-10); return; }
  if (ctrl && e.key === '0') { e.preventDefault(); ajustes.zoom(0); return; }
  if (ctrl && e.key.toLowerCase() === 'z' && !enCampo) { e.preventDefault(); deshacer(); return; }
}

// ------------------------------------------------------------------ arranque
async function arrancar() {
  try {
    estado.info = await window.uni.info();
    estado.oscuroSistema = estado.info.oscuroSistema;
    estado.curso = await window.uni.curso.cargar();
  } catch (e) {
    document.body.innerHTML = `<div class="vacio" style="height:100vh"><h3>No he podido abrir tus datos</h3><p>${esc(e.message)}</p></div>`;
    return;
  }
  aplicarApariencia();
  pintarIconos();
  activarConsejos();
  await refrescarEstudio();
  document.addEventListener('keydown', atajos);
  $('#boton-paleta').onclick = abrirPaleta;
  $('#lateral').addEventListener('click', (e) => { const b = e.target.closest('[data-ir]'); if (b) ir(b.dataset.ir); });
  window.uni.alTemaSistema((oscuro) => { estado.oscuroSistema = oscuro; if (estado.curso.ajustes.temaSistema) aplicarApariencia(); });
  window.uni.alDespertar(() => { refrescarEstudio(); pintarLateral(); });
  alCambiar((motivo) => { pintarLateral(); if (motivo === 'deshacer' || motivo === 'externo') repintar(); });
  concentracion.iniciar();
  ir('inicio');
  if (estado.info.aviso) avisar(estado.info.aviso, { tipo: 'atencion', duracion: 9000 });
  window.addEventListener('error', (e) => { console.error(e.error && e.error.stack ? e.error.stack : e.message); error(`Error inesperado: ${e.message}`); });
  window.addEventListener('unhandledrejection', (e) => { console.error(e.reason && e.reason.stack ? e.reason.stack : e.reason); });
}
arrancar();
