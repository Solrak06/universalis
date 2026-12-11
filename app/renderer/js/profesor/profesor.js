// Profesor: armazón (asignatura, avatar, navegación interna y eventos del motor).
import { icono } from '../iconos.js';
import { estado, refrescarEstudio } from '../estado.js';
import { esc, colorAsignatura, iniciales, proximosExamenes, plural } from '../util.js';
import { avisar, error, exito, vacio } from '../ui.js';
import { llamar, escuchar } from './api.js';
import { Avatar } from './avatar.js';
import * as hoy from './hoy.js';
import * as test from './test.js';
import * as tarjetas from './tarjetas.js';
import * as lector from './lector.js';
import * as aprender from './aprender.js';
import * as seguimiento from './seguimiento.js';

export const SECCIONES = [
  { id: 'hoy', titulo: 'Hoy', icono: 'inicio', grupo: '', modulo: hoy },
  { id: 'test', frase: 'Elige cuántas preguntas y de qué temas. Si fallas, te explico por qué con la frase de tus apuntes.', titulo: 'Test', icono: 'check', grupo: 'Practicar', modulo: test },
  { id: 'tarjetas', frase: 'Intenta responder antes de girar la tarjeta: así se queda mucho mejor.', titulo: 'Tarjetas', icono: 'tarjetas', grupo: 'Practicar', modulo: tarjetas },
  { id: 'desarrollo', frase: 'Te hago una pregunta abierta y compruebo si recoges las ideas clave.', titulo: 'Desarrollo', icono: 'lapiz', grupo: 'Practicar', modulo: aprender, vista: 'desarrollo' },
  { id: 'fallos', frase: 'Aquí guardo las preguntas que se te resisten. Repásalas hasta quitarlas de la lista.', titulo: 'Mis fallos', icono: 'marcador', grupo: 'Practicar', modulo: seguimiento, vista: 'fallos' },
  { id: 'temario', titulo: 'Temario', icono: 'documento', grupo: 'Aprender', modulo: lector },
  { id: 'resumenes', frase: 'Elige un tema y te lo resumo en lo esencial.', titulo: 'Resúmenes', icono: 'lista', grupo: 'Aprender', modulo: aprender, vista: 'resumenes' },
  { id: 'mapas', frase: 'Un mapa por tema: las ideas principales de un vistazo.', titulo: 'Mapas', icono: 'mapa', grupo: 'Aprender', modulo: aprender, vista: 'mapas' },
  { id: 'dudas', frase: 'Pregúntame lo que no entiendas. Te contesto con tus apuntes y te digo de dónde sale.', titulo: 'Dudas', icono: 'chat', grupo: 'Aprender', modulo: aprender, vista: 'dudas', ia: true },
  { id: 'buscar', frase: 'Busca cualquier palabra en todos tus apuntes, o repasa el glosario.', titulo: 'Buscar', icono: 'buscar', grupo: 'Aprender', modulo: aprender, vista: 'buscar' },
  { id: 'progreso', frase: 'Así vas. Lo que más rinde ahora es practicar tus temas más flojos.', titulo: 'Progreso', icono: 'grafica', grupo: 'Seguimiento', modulo: seguimiento, vista: 'progreso' },
  { id: 'logros', frase: 'Cada test, tarjeta y día de estudio suma experiencia.', titulo: 'Logros', icono: 'trofeo', grupo: 'Seguimiento', modulo: seguimiento, vista: 'logros' },
];

// Estado del profesor que sobrevive al cambiar de vista.
export const P = { codigo: '', datos: null, seccion: 'hoy', parametros: {}, ia: null, reserva: null, cargando: false };
let ctxActual = null;

export function comandosPaleta() {
  const lista = [];
  if (!estado.curso.asignaturas.length) return lista;
  for (const s of SECCIONES) {
    if (s.ia && !(P.ia && P.ia.disponible)) continue;
    lista.push({ grupo: 'Profesor', texto: `Profesor · ${s.titulo}`, icono: s.icono, hacer: () => window.uniIr('profesor', { seccion: s.id }) });
  }
  lista.push({ grupo: 'Profesor', texto: 'Hacer un test rápido de 10 preguntas', icono: 'rayo', hacer: () => window.uniIr('profesor', { seccion: 'test', rapido: true }) });
  lista.push({ grupo: 'Profesor', texto: 'Repasar tarjetas pendientes', icono: 'tarjetas', hacer: () => window.uniIr('profesor', { seccion: 'tarjetas', empezar: true }) });
  return lista;
}

function codigoInicial(params) {
  const asig = estado.curso.asignaturas;
  if (params.codigo && asig.some((a) => a.codigo === params.codigo)) return params.codigo;
  if (P.codigo && asig.some((a) => a.codigo === P.codigo)) return P.codigo;
  const guardado = localStorage.getItem('profesor.codigo');
  if (guardado && asig.some((a) => a.codigo === guardado)) return guardado;
  const prox = proximosExamenes(asig)[0];
  return prox ? prox.asignatura.codigo : (asig[0] || {}).codigo || '';
}

export function montar(cont, params = {}) {
  const asig = estado.curso.asignaturas;
  if (!asig.length) {
    cont.innerHTML = `<div class="pagina">${vacio({ icono: 'birrete', titulo: 'El profesor necesita una asignatura', texto: 'Crea una asignatura y copia sus apuntes en su carpeta Temario. El profesor los leerá y preparará tests, tarjetas y resúmenes.', accion: `<button class="btn primario" onclick="uniIr('asignaturas',{nueva:true})">${icono('mas')}Nueva asignatura</button>` })}</div>`;
    return null;
  }
  const codigo = codigoInicial(params);
  if (!codigo) {
    cont.innerHTML = `<div class="pagina">${vacio({ icono: 'birrete', titulo: 'Pon un código a la asignatura', texto: 'El profesor usa el código de la asignatura para guardar tu progreso y encontrar sus apuntes.', accion: `<button class="btn primario" onclick="uniIr('asignaturas')">${icono('editar')}Ir a Asignaturas</button>` })}</div>`;
    return null;
  }
  if (params.seccion) P.seccion = params.seccion;
  P.parametros = params;
  const asignatura = asig.find((a) => a.codigo === codigo);
  const color = colorAsignatura(asignatura, asig.indexOf(asignatura));
  const avatar = new Avatar(64);
  cont.innerHTML = `<div class="pagina profesor" style="--c-asig:${color}">
    <header class="prof-cab">
      <div class="prof-avatar"></div>
      <div class="prof-titulo">
        <button class="selector-asig" data-a="elegir" aria-haspopup="listbox"><span class="insignia-asig peq" style="--c:${color}">${esc(iniciales(asignatura))}</span><span><span class="muy-tenue peq-txt">Estudiando</span><b>${esc(asignatura.nombre)}</b></span>${icono('abajo')}</button>
        <p class="prof-frase" id="prof-frase"></p>
      </div>
      <div class="prof-estado" id="prof-estado"></div>
    </header>
    <div class="prof-cuerpo">
      <nav class="prof-nav" id="prof-nav"></nav>
      <section class="prof-panel" id="prof-panel"></section>
    </div>
  </div>`;
  cont.querySelector('.prof-avatar').appendChild(avatar.el);
  const panel = cont.querySelector('#prof-panel');
  let limpiezaSeccion = null;
  let oyenteSeccion = null;

  const ctx = {
    codigo, asignatura, avatar, color,
    get datos() { return P.datos; },
    get ia() { return P.ia || { disponible: false }; },
    llamar,
    decir(texto) { const f = cont.querySelector('#prof-frase'); if (f) { f.innerHTML = texto; f.classList.remove('nueva'); void f.offsetWidth; f.classList.add('nueva'); } },
    ir(seccion, parametros = {}) { abrirSeccion(seccion, parametros); },
    alEvento(fn) { oyenteSeccion = fn; },
    refrescarResumen: async () => { await refrescarEstudio(); },
    pintarEstado: () => pintarEstado(),
  };
  ctxActual = ctx;

  function pintarNav() {
    const nav = cont.querySelector('#prof-nav');
    let grupo = null;
    const r = P.datos ? P.datos.resumen : null;
    const insignias = { tarjetas: r ? r.tarjetas_pendientes : 0, fallos: r ? r.mis_fallos : 0 };
    nav.innerHTML = SECCIONES.filter((s) => !s.ia || ctx.ia.disponible).map((s) => {
      const cab = s.grupo !== grupo ? ((grupo = s.grupo) ? `<div class="nav-titulo">${s.grupo}</div>` : '') : '';
      const n = insignias[s.id];
      return `${cab}<button class="nav-item ${P.seccion === s.id ? 'activo' : ''}" data-sec="${s.id}">${icono(s.icono)}<span>${s.titulo}</span>${n ? `<span class="contador ${s.id === 'fallos' ? 'gris' : ''}">${n > 99 ? '99+' : n}</span>` : ''}</button>`;
    }).join('');
  }

  function pintarEstado() {
    const caja = cont.querySelector('#prof-estado');
    if (!caja) return;
    const iaE = ctx.ia;
    const reserva = P.reserva;
    caja.innerHTML = `<button class="pastilla-ia ${iaE.disponible ? 'ok' : 'no'}" data-a="ia" data-consejo="${iaE.disponible ? `Modelo: ${esc(iaE.modelo)}` : 'Pulsa para conectar la IA'}"><span class="estado-ia ${iaE.disponible ? 'ok' : 'no'}"></span>${iaE.disponible ? esc(iaE.servidor || 'IA') : 'Sin IA'}</button>
      ${reserva && reserva.estado === 'trabajando' ? `<span class="chip acento" data-consejo="La IA prepara preguntas en segundo plano para tus próximos tests">${icono('chispas')}Preparando · ${reserva.listas}</span>` : reserva && reserva.listas ? `<span class="chip" data-consejo="Preguntas de IA listas para tus próximos tests">${icono('chispas')}${reserva.listas} listas</span>` : ''}
      <button class="btn icono fantasma" data-a="exportar" data-consejo="Exportar">${icono('descargar')}</button>`;
  }

  function abrirSeccion(id, parametros = {}) {
    let s = SECCIONES.find((x) => x.id === id) || SECCIONES[0];
    if (s.ia && !ctx.ia.disponible) s = SECCIONES[0];
    if (limpiezaSeccion) { try { limpiezaSeccion(); } catch {} limpiezaSeccion = null; }
    oyenteSeccion = null;
    P.seccion = s.id;
    P.parametros = parametros;
    pintarNav();
    panel.innerHTML = '';
    panel.className = `prof-panel seccion-${s.id}`;
    const raiz = document.createElement('div');
    raiz.className = 'seccion-raiz';
    panel.appendChild(raiz);
    document.getElementById('titulo-vista').textContent = `Profesor · ${s.titulo}`;
    if (s.frase) ctx.decir(s.frase);
    const r = s.modulo.montar(raiz, ctx, { ...parametros, vista: s.vista });
    limpiezaSeccion = typeof r === 'function' ? r : null;
  }
  ctx.repintarNav = pintarNav;

  const quitarOyente = escuchar((e) => {
    if (e.evento === 'leyendo') {
      const t = cont.querySelector('#carga-progreso');
      if (t) { t.textContent = e.fin ? 'Organizando lo que he leído…' : `Leyendo ${e.archivo} (${e.hechos + 1} de ${e.total})`; const b = cont.querySelector('#carga-barra'); if (b) b.style.setProperty('--p', `${(100 * e.hechos) / Math.max(1, e.total)}%`); }
    } else if (e.evento === 'ia') {
      if (e.estado === 'lista') { P.ia = { ...ctx.ia, disponible: true }; pintarEstado(); }
    } else if (e.evento === 'reserva') {
      P.reserva = e; pintarEstado();
    } else if (e.evento === 'temas' && e.estado === 'listo') {
      avisar('He organizado tus documentos por temas.', { tipo: 'exito' });
    } else if (e.evento === 'aviso') {
      avisar(e.mensaje, { tipo: 'atencion' });
    }
    if (oyenteSeccion) oyenteSeccion(e);
  });

  cont.addEventListener('click', async (e) => {
    const s = e.target.closest('[data-sec]');
    if (s && s.closest('#prof-nav')) { abrirSeccion(s.dataset.sec); return; }
    const b = e.target.closest('[data-a]');
    if (!b || !b.closest('.prof-cab')) return;
    if (b.dataset.a === 'elegir') elegirAsignatura(b);
    if (b.dataset.a === 'ia') {
      if (ctx.ia.disponible) { window.uniIr('ajustes', { seccion: 'ia' }); return; }
      b.disabled = true; b.innerHTML = `${icono('recargar', 'girando')}Conectando…`;
      try { const r = await llamar('arrancarIa'); P.ia = r.ia; exito(`Conectado a ${r.ia.servidor}.`); pintarNav(); } catch (er) { error(er.message); }
      pintarEstado();
    }
    if (b.dataset.a === 'exportar') exportar();
  });

  // ---- arranque: abrir la asignatura en el motor
  const yaAbierta = P.codigo === codigo && P.datos;
  if (yaAbierta) { pintarEstado(); abrirSeccion(P.seccion, params); saludar(ctx); }
  else {
    avatar.poner('pensando');
    panel.innerHTML = `<div class="carga-prof"><div class="cargando-linea" style="width:240px"></div><p id="carga-progreso" class="tenue">Abriendo ${esc(asignatura.nombre)}…</p><div class="barra-prog fina" style="width:240px"><i id="carga-barra"></i></div></div>`;
    cont.querySelector('#prof-nav').innerHTML = SECCIONES.map(() => '<div class="esqueleto" style="height:34px;margin:4px 0"></div>').join('');
    window.uni.curso.carpetas(asignatura).then((c) => llamar('hola', { codigo, nombre: asignatura.nombre, temario: c.temario, examenes: asignatura.examenes }))
      .then((d) => {
        if (ctxActual !== ctx) return;
        P.codigo = codigo; P.datos = d; P.ia = d.ia;
        localStorage.setItem('profesor.codigo', codigo);
        avatar.poner('reposo');
        pintarEstado();
        abrirSeccion(P.seccion, params);
        saludar(ctx);
        if (d.ia.disponible) llamar('precalentar').catch(() => {});
        refrescarEstudio();
      })
      .catch((er) => {
        if (ctxActual !== ctx) return;
        avatar.poner('animando');
        panel.innerHTML = vacio({ icono: 'alerta', titulo: 'No he podido abrir la asignatura', texto: esc(er.message), accion: `<button class="btn" onclick="uniIr('profesor')">${icono('recargar')}Reintentar</button>` });
      });
  }

  return () => {
    quitarOyente();
    if (limpiezaSeccion) { try { limpiezaSeccion(); } catch {} }
    avatar.destruir();
    if (ctxActual === ctx) ctxActual = null;
  };
}

function saludar(ctx) {
  const d = P.datos;
  if (!d) return;
  const r = d.resumen;
  const archivos = d.archivos.filter((a) => a.fragmentos > 0).length;
  const h = new Date().getHours();
  const hola = h < 6 ? '¿Estudiando a estas horas?' : h < 14 ? '¡Buenos días!' : h < 21 ? '¡Buenas tardes!' : '¡Buenas noches!';
  let frase;
  if (!d.archivos.length) frase = `${hola} Aún no tengo tus apuntes de esta asignatura. Cópialos en su carpeta <b>Temario</b> y los leeré.`;
  else if (!archivos) frase = 'No consigo leer texto en tus apuntes. ¿Son PDF escaneados? Necesitaría la versión con texto.';
  else if (d.pendiente) frase = `${hola} Tienes un test a medias (${d.pendiente.respondidas} de ${d.pendiente.n}). ¿Lo terminamos?`;
  else if (r.tarjetas_pendientes) frase = `${hola} Hoy te tocan ${plural(r.tarjetas_pendientes, 'tarjeta', 'tarjetas')} de repaso. Son pocos minutos y fijan mucho.`;
  else if (r.racha >= 2) frase = `${hola} Llevas ${r.racha} días seguidos estudiando. ¡No rompas la racha!`;
  else if (d.inicio && d.inicio.examen) frase = `${hola} ${esc(d.inicio.examen.nombre)} es ${d.inicio.examen.dias === 0 ? 'hoy' : d.inicio.examen.dias === 1 ? 'mañana' : `en ${d.inicio.examen.dias} días`}. Te he preparado un plan.`;
  else frase = `${hola} He leído ${plural(archivos, 'documento', 'documentos')} de tus apuntes. ¿Por dónde empezamos?`;
  ctx.decir(frase);
}

function elegirAsignatura(boton) {
  const asig = estado.curso.asignaturas;
  const existente = document.querySelector('.menu-asig');
  if (existente) { existente.remove(); return; }
  const menu = document.createElement('div');
  menu.className = 'menu-asig tarjeta flotante cristal';
  menu.innerHTML = asig.map((a, i) => `<button class="item-asig ${a.codigo === P.codigo ? 'activo' : ''}" data-codigo="${esc(a.codigo)}" style="--c:${colorAsignatura(a, i)}" ${a.codigo ? '' : 'disabled'}><span class="insignia-asig peq">${esc(iniciales(a))}</span><span class="ia-txt"><b>${esc(a.nombre)}</b><span>${esc(a.codigo || 'sin código')}</span></span>${estado.resumenEstudio[a.codigo]?.tarjetas_pendientes ? `<span class="chip naranja">${icono('tarjetas')}${estado.resumenEstudio[a.codigo].tarjetas_pendientes}</span>` : ''}</button>`).join('');
  const r = boton.getBoundingClientRect();
  const z = parseFloat(getComputedStyle(document.body).zoom) || 1;
  menu.style.left = `${r.left}px`;
  menu.style.top = `${r.bottom + 6}px`;
  document.body.appendChild(menu);
  menu.style.zoom = z;
  const cerrar = (e) => { if (!menu.contains(e.target) && !boton.contains(e.target)) { menu.remove(); document.removeEventListener('mousedown', cerrar); } };
  setTimeout(() => document.addEventListener('mousedown', cerrar), 0);
  menu.onclick = (e) => {
    const b = e.target.closest('[data-codigo]');
    if (!b) return;
    menu.remove();
    if (b.dataset.codigo !== P.codigo) { P.datos = null; P.seccion = 'hoy'; window.uniIr('profesor', { codigo: b.dataset.codigo }); }
  };
}

async function exportar() {
  const { abrirDialogo } = await import('../ui.js');
  const d = abrirDialogo({
    titulo: 'Exportar', icono: 'descargar',
    cuerpo: `<div class="col"><button class="opcion-grande" data-t="dossier">${icono('documento')}<span><b>Dossier de estudio</b><span class="tenue peq-txt">Resúmenes, glosario, calendario y tus fallos en una página para imprimir.</span></span></button>
      <button class="opcion-grande" data-t="anki">${icono('tarjetas')}<span><b>Tarjetas para Anki</b><span class="tenue peq-txt">Archivo de texto para importar en Anki u otras apps de tarjetas.</span></span></button></div>`,
  });
  d.caja.querySelectorAll('[data-t]').forEach((b) => b.onclick = async () => {
    b.disabled = true;
    try {
      const r = await llamar('exportar', b.dataset.t);
      d.cerrar();
      exito(b.dataset.t === 'anki' ? `${r.cantidad} tarjetas exportadas.` : 'Dossier creado.', { accion: b.dataset.t === 'anki' ? 'Ver archivo' : 'Abrir', alPulsar: () => (b.dataset.t === 'anki' ? window.uni.sistema.mostrar(r.archivo) : window.uni.sistema.abrir(r.archivo)) });
      if (b.dataset.t === 'dossier') window.uni.sistema.abrir(r.archivo);
    } catch (er) { error(er.message); b.disabled = false; }
  });
}
