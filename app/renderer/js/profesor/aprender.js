// Profesor · Resúmenes, Mapas, Desarrollo, Dudas y Buscar.
import { icono } from '../iconos.js';
import { esc, markdown, plural, nota1, haceTiempo, debounce, sinTildes } from '../util.js';
import { error, exito, avisar, cargando, vacio, confirmar } from '../ui.js';
import { P } from './profesor.js';
import { crearChat } from './chat.js';
import { nuevoId } from './api.js';

export function montar(panel, ctx, params) {
  const f = { resumenes, mapas, desarrollo, dudas, buscar }[params.vista];
  return f(panel, ctx, params);
}

const ESTADOS = { ia: ['IA', 'acento'], auto: ['Básico', ''], antiguo: ['Desactualizado', 'amarillo'], no: ['Sin hacer', ''] };

function listaTemas(temas, actual, extra = () => '') {
  let grupo = null;
  return temas.map((t) => {
    const cab = t.grupo !== grupo ? `<div class="grupo-titulo">${esc((grupo = t.grupo) || '')}</div>` : '';
    return `${cab}<button class="doc-item ${t.ruta === actual ? 'activo' : ''}" data-ruta="${esc(t.ruta)}"><span class="doc-txt"><b class="recorte">${esc(t.tema)}</b>${extra(t)}</span></button>`;
  }).join('');
}

// ================================================================ resúmenes
function resumenes(panel, ctx, params) {
  const R = { vivo: true, ruta: params.ruta || null, temas: [], id: null, trabajando: false };
  ctx.alEvento((e) => {
    if (e.evento === 'parcial' && e.tipo === 'resumen' && e.id === R.id) {
      const c = panel.querySelector('#resumen-texto');
      if (c) { c.innerHTML = markdown(e.texto); c.classList.add('cursor-escritura'); }
      ctx.avatar.poner('hablando');
    }
    if (e.evento === 'resumenes') {
      R.trabajando = e.estado === 'trabajando';
      const b = panel.querySelector('#estado-todos');
      if (b) b.innerHTML = R.trabajando ? `<div class="cargando-linea" style="width:100%;margin-bottom:6px"></div><span class="peq-txt tenue">Resumiendo «${esc(e.tema)}» (${e.hechos + 1} de ${e.total})</span> <button class="btn peq fantasma" data-a="parar">Parar</button>` : '';
      if (e.estado === 'terminado') { exito('Resúmenes terminados.'); cargar(); }
    }
    if (e.evento === 'resumen_listo') { const t = R.temas.find((x) => x.ruta === e.ruta); if (t) { t.estado = 'ia'; pintarLista(); } if (e.ruta === R.ruta) ver(R.ruta); }
  });
  async function cargar() {
    try { const d = await ctx.llamar('resumenes'); if (!R.vivo) return; R.temas = d.temas; R.trabajando = d.trabajando; pintar(); } catch (e) { error(e.message); }
  }
  function pintar() {
    const hechos = R.temas.filter((t) => t.estado === 'ia').length;
    panel.innerHTML = `<div class="dos-columnas">
      <aside class="tarjeta lista-lateral"><div class="fila"><b style="flex:1">Temas</b><span class="chip">${hechos}/${R.temas.length}</span></div>
        ${ctx.ia.disponible && hechos < R.temas.length ? `<button class="btn suave peq" style="margin:10px 0 4px;width:100%" data-a="todos">${icono('chispas')}Resumir todos con IA</button>` : ''}
        <div id="estado-todos"></div><div class="indice-lista" id="lista"></div></aside>
      <section class="tarjeta contenido-lateral" id="resumen">${vacio({ icono: 'lista', titulo: 'Elige un tema', texto: ctx.ia.disponible ? 'Te escribo un resumen claro con ideas clave, conceptos y lo que suele caer en el examen.' : 'Sin IA preparo un resumen básico con las frases y definiciones más importantes del apunte.' })}</section></div>`;
    pintarLista();
    panel.querySelector('#lista').onclick = (e) => { const b = e.target.closest('[data-ruta]'); if (b) ver(b.dataset.ruta); };
    panel.querySelector('.lista-lateral').addEventListener('click', async (e) => {
      const b = e.target.closest('[data-a]');
      if (!b) return;
      if (b.dataset.a === 'todos') { try { const r = await ctx.llamar('resumirTodos'); if (r.pendientes) avisar(`Voy a resumir ${plural(r.pendientes, 'tema', 'temas')} en segundo plano. Puedes seguir estudiando.`); } catch (er) { error(er.message); } }
      if (b.dataset.a === 'parar') ctx.llamar('detenerResumenes');
    });
    if (R.ruta) ver(R.ruta);
  }
  function pintarLista() {
    const l = panel.querySelector('#lista');
    if (l) l.innerHTML = listaTemas(R.temas, R.ruta, (t) => `<span class="chip ${ESTADOS[t.estado][1]}" style="height:20px">${ESTADOS[t.estado][0]}</span>`);
  }
  async function ver(ruta, rehacer = false) {
    R.ruta = ruta;
    pintarLista();
    const caja = panel.querySelector('#resumen');
    const t = R.temas.find((x) => x.ruta === ruta) || { tema: '' };
    R.id = nuevoId('res');
    caja.innerHTML = `<div class="resumen-cab"><div style="flex:1;min-width:0"><span class="eyebrow">Resumen</span><h2 class="recorte">${esc(t.tema)}</h2></div><button class="btn peq" data-a="cancelar">${icono('x')}Cancelar</button></div><div class="md resumen-texto cursor-escritura" id="resumen-texto"><div class="cargando-linea" style="width:200px"></div><p class="tenue peq-txt" style="margin-top:10px">${ctx.ia.disponible ? 'Leyendo el tema y escribiendo el resumen…' : 'Preparando el resumen…'}</p></div>`;
    caja.querySelector('[data-a="cancelar"]').onclick = () => ctx.llamar('cancelar', R.id);
    ctx.avatar.poner('pensando');
    try {
      const r = await ctx.llamar('resumen', { ruta, rehacer, id: R.id });
      if (!R.vivo || R.ruta !== ruta) return;
      ctx.avatar.poner('reposo');
      if (t.estado !== r.origen) { t.estado = r.origen; pintarLista(); }
      caja.innerHTML = `<div class="resumen-cab"><div style="flex:1;min-width:0"><span class="eyebrow">${r.origen === 'ia' ? `Resumen de la IA · ${haceTiempo(r.creado)}` : 'Resumen básico (sin IA)'}</span><h2 class="recorte">${esc(r.tema)}</h2></div>
        ${ctx.ia.disponible ? `<button class="btn peq fantasma" data-a="rehacer" data-consejo="Escribirlo de nuevo">${icono('recargar')}</button>` : ''}
        <button class="btn peq" data-a="leer">${icono('documento')}Leer apunte</button><button class="btn peq" data-a="mapa">${icono('mapa')}Mapa</button><button class="btn peq primario" data-a="test">${icono('check')}Test del tema</button></div>
        ${r.cancelado ? '<p class="chip amarillo" style="margin-bottom:10px">Cancelado: te enseño el resumen anterior.</p>' : ''}
        <div class="md resumen-texto">${markdown(r.texto)}</div>
        ${r.sin_ia ? `<p class="muy-tenue peq-txt" style="margin-top:18px">${icono('info')} Con la IA encendida el resumen es mucho más completo.</p>` : ''}`;
      caja.onclick = (e) => {
        const b = e.target.closest('[data-a]');
        if (!b) return;
        if (b.dataset.a === 'rehacer') ver(ruta, true);
        if (b.dataset.a === 'leer') ctx.ir('temario', { ruta });
        if (b.dataset.a === 'mapa') ctx.ir('mapas', { ruta });
        if (b.dataset.a === 'test') ctx.ir('test', { rapido: true, temas: [ruta] });
      };
    } catch (e) {
      ctx.avatar.poner('animando', 1500);
      caja.innerHTML = vacio({ icono: 'alerta', titulo: 'No he podido resumirlo', texto: esc(e.message), accion: `<button class="btn" data-reintentar>${icono('recargar')}Reintentar</button>` });
      caja.querySelector('[data-reintentar]').onclick = () => ver(ruta);
    }
  }
  panel.innerHTML = cargando();
  cargar();
  return () => { R.vivo = false; if (R.id) ctx.llamar('cancelar', R.id).catch(() => {}); };
}

// ===================================================================== mapas
function mapas(panel, ctx, params) {
  const M = { vivo: true, ruta: params.ruta || null, temas: [], id: null };
  ctx.alEvento((e) => { if (e.evento === 'parcial' && e.tipo === 'mapa' && e.id === M.id) { const s = panel.querySelector('#mapa-estado'); if (s) s.textContent = `La IA está dibujando el mapa… ${e.caracteres} caracteres`; } });
  (async () => {
    try { const d = await ctx.llamar('resumenes'); if (!M.vivo) return; M.temas = d.temas; } catch (e) { error(e.message); return; }
    panel.innerHTML = `<div class="dos-columnas"><aside class="tarjeta lista-lateral"><b>Temas</b><div class="indice-lista" id="lista"></div></aside>
      <section class="tarjeta contenido-lateral" id="mapa">${vacio({ icono: 'mapa', titulo: 'Mapas mentales', texto: 'Elige un tema y te dibujo sus ideas principales y cómo se relacionan. Ideal para repasar de un vistazo.' })}</section></div>`;
    const pintarLista = () => { panel.querySelector('#lista').innerHTML = listaTemas(M.temas, M.ruta); };
    pintarLista();
    panel.querySelector('#lista').onclick = (e) => { const b = e.target.closest('[data-ruta]'); if (b) { M.ruta = b.dataset.ruta; pintarLista(); ver(M.ruta); } };
    if (M.ruta) ver(M.ruta);
  })();
  async function ver(ruta, rehacer = false) {
    const caja = panel.querySelector('#mapa');
    M.id = nuevoId('mapa');
    caja.innerHTML = `<div class="vacio"><div class="cargando-linea" style="width:200px"></div><p class="tenue" id="mapa-estado">Organizando las ideas…</p></div>`;
    ctx.avatar.poner('pensando');
    try {
      const m = await ctx.llamar('mapa', { ruta, rehacer, id: M.id });
      if (!M.vivo || M.ruta !== ruta) return;
      ctx.avatar.poner('reposo');
      caja.innerHTML = `<div class="resumen-cab"><div style="flex:1;min-width:0"><span class="eyebrow">Mapa mental${m.origen === 'ia' ? ' · IA' : ' · básico'}</span><h2 class="recorte">${esc(m.tema)}</h2></div>
        ${ctx.ia.disponible ? `<button class="btn peq fantasma" data-a="rehacer">${icono('recargar')}Rehacer</button>` : ''}<button class="btn peq" data-a="resumen">${icono('lista')}Resumen</button></div>${dibujarMapa(m)}`;
      caja.onclick = (e) => { const b = e.target.closest('[data-a]'); if (!b) return; if (b.dataset.a === 'rehacer') ver(ruta, true); if (b.dataset.a === 'resumen') ctx.ir('resumenes', { ruta }); };
    } catch (e) { caja.innerHTML = vacio({ icono: 'alerta', titulo: 'No he podido hacer el mapa', texto: esc(e.message) }); ctx.avatar.poner('reposo'); }
  }
  panel.innerHTML = cargando();
  return () => { M.vivo = false; if (M.id) ctx.llamar('cancelar', M.id).catch(() => {}); };
}

function dibujarMapa(m) {
  const ramas = (m.ramas || []).slice(0, 8);
  const n = ramas.length || 1;
  const colores = ['#6366f1', '#22c55e', '#f97316', '#ec4899', '#06b6d4', '#eab308', '#a855f7', '#ef4444'];
  const pos = ramas.map((_, i) => { const a = -Math.PI / 2 + (2 * Math.PI * i) / n; return [50 + 36 * Math.cos(a), 50 + 37 * Math.sin(a)]; });
  return `<div class="mapa-mental">
    <svg class="mapa-lineas" viewBox="0 0 100 100" preserveAspectRatio="none">${pos.map(([x, y], i) => `<path d="M50 50 Q ${(50 + x) / 2 + (y - 50) * 0.12} ${(50 + y) / 2 - (x - 50) * 0.12} ${x} ${y}" stroke="${colores[i % 8]}" vector-effect="non-scaling-stroke"/>`).join('')}</svg>
    <div class="mapa-centro">${esc(m.centro)}</div>
    ${ramas.map((r, i) => `<div class="mapa-rama" style="left:${pos[i][0]}%;top:${pos[i][1]}%;--c:${colores[i % 8]};animation-delay:${i * 70}ms"><b>${esc(r.titulo)}</b><ul>${(r.ideas || []).slice(0, 4).map((x) => `<li>${esc(x)}</li>`).join('')}</ul></div>`).join('')}
  </div>`;
}

// ================================================================ desarrollo
function desarrollo(panel, ctx, params) {
  const D = { vivo: true, pregunta: null, id: null, dificultad: 'Intermedia', ruta: '' };
  ctx.alEvento((e) => {
    if (e.evento !== 'parcial' || e.id !== D.id) return;
    const s = panel.querySelector('#estado-ia');
    if (s) s.textContent = e.tipo === 'corregir' ? `Corrigiendo… (${e.caracteres} caracteres)` : `Escribiendo la pregunta… (${e.caracteres} caracteres)`;
    ctx.avatar.poner('hablando');
  });
  async function inicio() {
    let d;
    try { d = await ctx.llamar('desarrollo'); } catch (e) { error(e.message); return; }
    if (!D.vivo) return;
    const media = d.intentos.length ? d.intentos.reduce((s, i) => s + i.nota, 0) / d.intentos.length : null;
    panel.innerHTML = `<div class="desarrollo">
      <div class="tarjeta des-cab"><span class="icono-burbuja grande">${icono('lapiz')}</span><div style="flex:1"><h2>Preguntas de desarrollo</h2><p class="tenue">Te hago una pregunta abierta, la contestas con tus palabras y ${ctx.ia.disponible ? 'la IA te corrige con nota y te dice qué te falta.' : 'compruebo si recoges las ideas clave del apunte.'}</p></div></div>
      <div class="rejilla r2" style="margin-top:16px">
        <div class="tarjeta"><h3>Nueva pregunta</h3>
          <div class="opcion columna"><span class="etiqueta">Tema</span><select class="entrada" id="des-tema"><option value="">Elige tú por mí (el que más lo necesite)</option>${d.temas.map((t) => `<option value="${esc(t.ruta)}">${esc(t.tema)}${t.precision !== null ? ` · ${t.precision} %` : ''}</option>`).join('')}</select></div>
          ${ctx.ia.disponible ? `<div class="opcion columna"><span class="etiqueta">Dificultad</span><div class="grupo-btn" id="des-dif">${['Básica', 'Intermedia', 'Avanzada'].map((n) => `<button data-v="${n}" class="${D.dificultad === n ? 'activo' : ''}">${n}</button>`).join('')}</div></div>` : ''}
          <button class="btn primario grande" style="margin-top:16px" data-a="nueva">${icono('play')}Pregúntame</button></div>
        <div class="tarjeta"><div class="fila"><h3 style="flex:1">Tus respuestas</h3>${media !== null ? `<span class="chip">media ${nota1(media)}</span>` : ''}</div>
          ${d.intentos.length ? `<div class="col" style="gap:6px;margin-top:10px">${d.intentos.map((i) => `<div class="intento"><span class="nota-mini" style="--c:${colorNota(i.nota)}">${nota1(i.nota)}</span><span class="recorte" style="flex:1">${esc(i.enunciado)}</span><span class="muy-tenue peq-txt">${haceTiempo(i.momento)}</span></div>`).join('')}</div>` : '<p class="tenue" style="margin-top:10px">Aún no has respondido ninguna.</p>'}</div>
      </div></div>`;
    panel.onclick = (e) => {
      const g = e.target.closest('#des-dif button');
      if (g) { D.dificultad = g.dataset.v; g.parentElement.querySelectorAll('button').forEach((b) => b.classList.toggle('activo', b === g)); return; }
      const b = e.target.closest('[data-a="nueva"]');
      if (b) { D.ruta = panel.querySelector('#des-tema').value; nueva(); }
    };
  }
  async function nueva(otra = false) {
    const id = D.id = nuevoId('abierta');
    panel.innerHTML = `<div class="tarjeta centro-test"><div class="cargando-linea" style="width:220px;margin:0 auto"></div><p class="tenue" id="estado-ia" style="margin-top:14px">Pensando una buena pregunta…</p><button class="btn peq" style="margin-top:14px" data-a="cancelar">Cancelar</button></div>`;
    panel.onclick = (e) => { if (e.target.closest('[data-a="cancelar"]')) { D.id = null; ctx.llamar('cancelar', id); inicio(); } };
    ctx.avatar.poner('pensando');
    try {
      const r = await ctx.llamar('abierta', { ruta: D.ruta || null, dificultad: D.dificultad, id: D.id, nueva: otra });
      if (!D.vivo || D.id !== id) return;
      D.pregunta = r.pregunta;
      ctx.avatar.poner('reposo');
      ctx.decir('Tómate tu tiempo. Escribe como lo harías en el examen: ideas claras y, si puedes, un ejemplo.');
      responder();
    } catch (e) { if (!D.vivo || D.id !== id) return; error(e.message); ctx.avatar.poner('reposo'); inicio(); }
  }
  function responder() {
    const p = D.pregunta;
    const guardado = sessionStorage.getItem(`borrador:${p.id}`) || '';
    panel.innerHTML = `<div class="desarrollo">
      <div class="tarjeta pregunta-abierta"><div class="fila envolver" style="gap:6px"><span class="chip">${icono('documento')}${esc(p.tema)}</span><span class="chip">${plural(p.n_puntos, 'idea clave', 'ideas clave')}</span>${p.origen === 'ia' ? `<span class="chip acento">${icono('chispas')}IA</span>` : ''}<button class="btn icono peq fantasma empuja" data-a="descartar" data-consejo="No me hagas esta pregunta">${icono('papelera')}</button></div>
        <h2 class="enunciado">${esc(p.enunciado)}</h2>
        <textarea class="entrada respuesta-larga" id="respuesta" placeholder="Escribe tu respuesta…">${esc(guardado)}</textarea>
        <div class="fila" style="margin-top:12px;gap:8px"><span class="muy-tenue peq-txt" id="contador">0 palabras</span><span class="empuja"></span>
          <button class="btn fantasma" data-a="rendirse">No lo sé: enséñame la respuesta</button><button class="btn" data-a="otra">${icono('recargar')}Otra</button><button class="btn primario" data-a="corregir">${icono('check')}Corregir</button></div></div></div>`;
    const area = panel.querySelector('#respuesta');
    const contar = () => { const n = area.value.trim().split(/\s+/).filter(Boolean).length; panel.querySelector('#contador').textContent = plural(n, 'palabra', 'palabras'); sessionStorage.setItem(`borrador:${p.id}`, area.value); };
    area.oninput = contar; contar(); area.focus();
    area.onkeydown = (e) => { if (e.key === 'Enter' && e.ctrlKey) corregir(area.value); };
    panel.onclick = async (e) => {
      const b = e.target.closest('[data-a]');
      if (!b) return;
      if (b.dataset.a === 'corregir') corregir(area.value);
      if (b.dataset.a === 'rendirse') corregir('');
      if (b.dataset.a === 'otra') nueva(true);
      if (b.dataset.a === 'descartar') { await ctx.llamar('descartarAbierta', p.id).catch(() => {}); nueva(true); }
    };
  }
  async function corregir(texto) {
    const p = D.pregunta;
    if (texto.trim() && texto.trim().split(/\s+/).length < 4 && !(await confirmar('Tu respuesta es muy corta. ¿Corregir igualmente?', { aceptar: 'Corregir' }))) return;
    D.id = nuevoId('corregir');
    panel.innerHTML = `<div class="tarjeta centro-test"><div class="cargando-linea" style="width:220px;margin:0 auto"></div><p class="tenue" id="estado-ia" style="margin-top:14px">${texto.trim() ? 'Leyendo tu respuesta…' : 'Preparando la respuesta modelo…'}</p></div>`;
    ctx.avatar.poner('pensando');
    try {
      const r = await ctx.llamar('corregir', { id: p.id, respuesta: texto, peticion: D.id });
      if (!D.vivo) return;
      sessionStorage.removeItem(`borrador:${p.id}`);
      const c = r.correccion;
      ctx.avatar.poner(c.nota >= 5 ? 'contento' : 'animando', 2500);
      ctx.decir(c.nota >= 9 ? '¡Matrícula! Respuesta de diez.' : c.nota >= 7 ? '¡Muy buena respuesta!' : c.nota >= 5 ? 'Bien, aunque se puede completar. Mira lo que falta.' : texto.trim() ? 'Te faltan ideas importantes. Lee la respuesta modelo y vuelve a intentarlo otro día.' : 'Aquí tienes la respuesta modelo. Léela con calma.');
      panel.innerHTML = `<div class="desarrollo">
        <div class="tarjeta correccion"><div class="fila" style="gap:20px;align-items:flex-start">
          <div class="anillo" style="--p:${c.nota * 10};--c:${colorNota(c.nota)};--t:110px"><span style="font-size:1.6em">${nota1(c.nota)}</span></div>
          <div class="col" style="flex:1;gap:8px"><span class="eyebrow">${c.origen === 'ia' ? 'Corregido por la IA' : 'Corrección por ideas clave'}${c.intentos > 1 ? ` · intento ${c.intentos} (mejor: ${nota1(c.mejor)})` : ''}</span><h2>${esc(r.pregunta.enunciado)}</h2><p class="tenue">${esc(c.comentario || '')}</p></div></div>
          <div class="rejilla r2" style="margin-top:18px">
            <div><h3 style="margin-bottom:10px">Ideas clave</h3><div class="col" style="gap:6px">${c.puntos_texto.map((t, i) => `<div class="punto-clave ${c.puntos[i] ? 'si' : 'no'}">${icono(c.puntos[i] ? 'check' : 'x')}<span>${esc(t)}</span></div>`).join('')}</div>
              ${c.errores && c.errores.length ? `<h3 style="margin:16px 0 8px">A corregir</h3><ul class="errores">${c.errores.map((x) => `<li>${esc(x)}</li>`).join('')}</ul>` : ''}</div>
            <div><h3 style="margin-bottom:10px">Respuesta modelo</h3><div class="md respuesta-modelo">${markdown(c.respuesta_modelo)}</div>${c.cita ? `<blockquote class="cita" data-a="apunte">«${esc(c.cita)}»<span class="muy-tenue peq-txt">${esc(r.pregunta.ubicacion || '')} · ver en el apunte</span></blockquote>` : ''}</div>
          </div>
          ${texto.trim() ? `<details class="tu-respuesta"><summary>Tu respuesta</summary><p>${esc(texto)}</p></details>` : ''}
          <div class="fila" style="gap:8px;margin-top:18px;justify-content:flex-end"><button class="btn" data-a="volver">Volver</button><button class="btn" data-a="reintentar">${icono('recargar')}Intentarlo otra vez</button><button class="btn primario" data-a="otra">${icono('play')}Siguiente pregunta</button></div></div></div>`;
      panel.onclick = (e) => {
        const b = e.target.closest('[data-a]');
        if (!b) return;
        if (b.dataset.a === 'otra') nueva(true);
        if (b.dataset.a === 'reintentar') responder();
        if (b.dataset.a === 'volver') inicio();
        if (b.dataset.a === 'apunte') ctx.ir('temario', { ruta: r.pregunta.ruta, ubicacion: r.pregunta.ubicacion });
      };
    } catch (e) { if (!D.vivo) return; error(e.message); ctx.avatar.poner('reposo'); responder(); }
  }
  panel.innerHTML = cargando();
  if (params.empezar) nueva(); else inicio();
  return () => { D.vivo = false; if (D.id) ctx.llamar('cancelar', D.id).catch(() => {}); };
}

const colorNota = (n) => (n < 5 ? 'var(--rojo)' : n < 7 ? 'var(--amarillo)' : n < 9 ? 'var(--verde)' : 'var(--azul)');

// ===================================================================== dudas
function dudas(panel, ctx, params) {
  let chat = null;
  panel.innerHTML = cargando();
  (async () => {
    let conv = [];
    try { conv = (await ctx.llamar('conversacion')).chat; } catch {}
    const sug = P.datos.inicio ? P.datos.inicio.sugerencias : [];
    panel.innerHTML = `<div class="tarjeta dudas"><div class="fila dudas-cab"><span class="icono-burbuja">${icono('chat')}</span><div style="flex:1"><h3>Dudas</h3><span class="muy-tenue peq-txt">Respondo con lo que dicen tus apuntes y te enseño de dónde sale.</span></div><button class="btn peq" data-a="nueva">${icono('mas')}Nueva conversación</button></div><div class="dudas-chat"></div></div>`;
    chat = crearChat(panel.querySelector('.dudas-chat'), ctx, { historialInicial: conv, sugerencias: sug, etiqueta: 'dudas' });
    panel.querySelector('[data-a="nueva"]').onclick = async () => { await ctx.llamar('nuevaConversacion').catch(() => {}); chat.vaciar(); chat.enfocar(); };
    if (params.pregunta) chat.enviar(params.pregunta); else chat.enfocar();
  })();
  return () => { chat && chat.limpiar(); };
}

// ==================================================================== buscar
function buscar(panel, ctx) {
  let glosario = [];
  let letra = '';
  panel.innerHTML = `<div class="buscador">
    <div class="tarjeta"><div class="buscar-caja grande">${icono('buscar')}<input class="entrada" id="consulta" placeholder="Busca un concepto o una palabra en todos tus apuntes…" autofocus></div></div>
    <div id="resultados" style="margin-top:16px">${cargando('Preparando el glosario…')}</div></div>`;
  const entrada = panel.querySelector('#consulta');
  const res = panel.querySelector('#resultados');
  const pintarGlosario = () => {
    const letras = [...new Set(glosario.map((g) => sinTildes(g.termino[0] || '').toUpperCase()))].filter((l) => /[A-Z0-9]/.test(l)).sort();
    const lista = letra ? glosario.filter((g) => sinTildes(g.termino[0]).toUpperCase() === letra) : glosario;
    res.innerHTML = glosario.length ? `<div class="tarjeta"><div class="fila"><h3 style="flex:1">Glosario</h3><span class="chip">${glosario.length} conceptos</span></div>
      <div class="letras">${['', ...letras].map((l) => `<button class="chip boton ${l === letra ? 'activo' : ''}" data-letra="${l}">${l || 'Todas'}</button>`).join('')}</div>
      <dl class="glosario">${lista.map((g) => `<div class="g-item"><dt>${esc(g.termino)}</dt><dd>${esc(g.definicion)}</dd><button class="chip boton" data-ruta="${esc(g.ruta)}" data-ubic="${esc(g.ubicacion)}">${icono('documento')}${esc(g.tema)}</button></div>`).join('')}</dl></div>`
      : vacio({ icono: 'buscar', titulo: 'Busca en tus apuntes', texto: 'Escribe una palabra y te enseño dónde aparece.' });
  };
  ctx.llamar('glosario').then((g) => { glosario = g.glosario; if (!entrada.value.trim()) pintarGlosario(); }).catch(() => { glosario = []; pintarGlosario(); });
  const hacer = debounce(async () => {
    const q = entrada.value.trim();
    if (q.length < 2) { pintarGlosario(); return; }
    try {
      const r = await ctx.llamar('buscar', q);
      if (entrada.value.trim() !== q) return;
      res.innerHTML = `${r.conceptos.length ? `<div class="tarjeta" style="margin-bottom:16px"><h3 style="margin-bottom:10px">Conceptos</h3><dl class="glosario">${r.conceptos.map((g) => `<div class="g-item"><dt>${esc(g.termino)}</dt><dd>${esc(g.definicion)}</dd><button class="chip boton" data-ruta="${esc(g.ruta)}" data-ubic="${esc(g.ubicacion)}">${icono('documento')}${esc(g.tema)}</button></div>`).join('')}</dl></div>` : ''}
        <div class="tarjeta"><div class="fila"><h3 style="flex:1">En tus apuntes</h3><span class="chip">${r.resultados.length}</span>${ctx.ia.disponible ? `<button class="btn peq suave" data-preguntar="${esc(q)}">${icono('chat')}Pregúntale al profesor</button>` : ''}</div>
        ${r.resultados.length ? `<div class="col" style="gap:4px;margin-top:10px">${r.resultados.map((x) => `<button class="resultado-busqueda" data-ruta="${esc(x.ruta)}" data-ubic="${esc(x.ubicacion)}"><span class="fila peq-txt"><b>${esc(x.tema)}</b><span class="muy-tenue">${esc(x.ubicacion)}</span></span><span class="extracto">${markdown(x.extracto).replace(/^<p>|<\/p>$/g, '')}</span></button>`).join('')}</div>` : '<p class="tenue" style="margin-top:10px">No aparece en tus apuntes. Prueba con otra palabra.</p>'}</div>`;
    } catch (e) { error(e.message); }
  }, 220);
  entrada.oninput = hacer;
  panel.onclick = (e) => {
    const l = e.target.closest('[data-letra]');
    if (l) { letra = l.dataset.letra; pintarGlosario(); return; }
    const p = e.target.closest('[data-preguntar]');
    if (p) { ctx.ir('dudas', { pregunta: `Explícame «${p.dataset.preguntar}» según mis apuntes` }); return; }
    const r = e.target.closest('[data-ruta]');
    if (r) ctx.ir('temario', { ruta: r.dataset.ruta, ubicacion: r.dataset.ubic && r.dataset.ubic !== 'resumen' ? r.dataset.ubic : null });
  };
  setTimeout(() => entrada.focus(), 30);
}
