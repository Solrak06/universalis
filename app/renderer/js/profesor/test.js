// Profesor · Test: configuración, preguntas y resultado.
import { icono } from '../iconos.js';
import { esc, nota1, plural, duracion, reloj, markdown } from '../util.js';
import { avisar, error, exito, confirmar, cargando } from '../ui.js';
import { P } from './profesor.js';
import { abrirPanelExplicar } from './chat.js';
import { sumarTiempo } from './api.js';

const FORMATOS = [['definicion', 'Definición'], ['completar', 'Completar'], ['aplicacion', 'Caso práctico'], ['relacion', 'Relacionar'], ['razonamiento', 'Razonamiento'], ['falsa', '¿Cuál es falsa?']];
const LETRAS = 'ABCD';

export function montar(panel, ctx, params = {}) {
  const t = { panel, ctx, sesion: null, pregunta: null, indice: 0, reloj: null, limite: null, dudosa: false, vivo: true, generacion: null };
  ctx.alEvento((e) => alEvento(t, e));
  const teclas = (e) => teclado(t, e);
  document.addEventListener('keydown', teclas);
  if (params.continuar) continuar(t);
  else if (params.repaso) empezar(t, { repaso: true, modo: 'rapido', n: 10 });
  else if (params.simulacro) configurar(t, { simulacro: true });
  else if (params.rapido) empezar(t, { ...(P.datos.config || {}), modo: ctx.ia.disponible && !params.texto && !params.paginas ? 'mixto' : 'rapido', n: params.texto ? 5 : 10, temas: params.temas || [], paginas: params.paginas, texto: params.texto, ruta: (params.temas || [])[0], simulacro: false, correccion: 'inmediata', limite: 0, efimero: true });
  else if (params.fallos) empezar(t, { fallos: true, n: 0 });
  else if (params.repetir) empezar(t, { repetir: params.repetir });
  else if (params.verResultado) ctx.llamar('resultadoDe', params.verResultado).then((r) => { if (t.vivo) mostrarResultado(t, r.resultado); }).catch((e) => { error(e.message); configurar(t); });
  else if (P.datos && P.datos.pendiente && !params.nuevo) preguntarContinuar(t);
  else configurar(t);
  return () => { t.vivo = false; clearInterval(t.reloj); document.removeEventListener('keydown', teclas); document.querySelector('.panel-lateral')?.remove(); };
}

function preguntarContinuar(t) {
  const p = P.datos.pendiente;
  t.panel.innerHTML = `<div class="tarjeta centro-test"><span class="icono-burbuja grande">${icono('play')}</span><h2>Tienes un test a medias</h2>
    <p class="tenue">${p.respondidas} de ${p.n} preguntas respondidas · ${p.config.simulacro ? 'simulacro' : p.config.modo === 'rapido' ? 'modo rápido' : 'con IA'}</p>
    <div class="fila" style="gap:8px;margin-top:18px;justify-content:center"><button class="btn" data-a="nuevo">Empezar otro</button><button class="btn primario grande" data-a="seguir">${icono('play')}Continuar</button></div></div>`;
  t.panel.onclick = (e) => { const b = e.target.closest('[data-a]'); if (!b) return; if (b.dataset.a === 'seguir') continuar(t); else configurar(t); };
}

// ============================================================ configuración
function configurar(t, extra = {}) {
  const { ctx } = t;
  const c = { ...(P.datos.config || {}), ...extra };
  const ia = ctx.ia.disponible;
  if (!ia && c.modo !== 'rapido') c.modo = 'rapido';
  const temas = P.datos.archivos.filter((a) => a.fragmentos > 0);
  const grupos = [];
  for (const a of temas) { let g = grupos.find((x) => x.nombre === a.grupo); if (!g) grupos.push(g = { nombre: a.grupo || 'Temas', temas: [] }); g.temas.push(a); }
  const elegidos = new Set(c.temas || []);
  const tipo = extra.simulacro ? 'simulacro' : 'normal';
  const r = P.datos.resumen;
  t.panel.innerHTML = `<div class="config-test">
    <div class="tipos-test">
      ${tarjetaTipo('normal', 'check', 'Test', 'Preguntas de tus apuntes con corrección al momento.', tipo === 'normal')}
      ${tarjetaTipo('simulacro', 'bandera', 'Simulacro', 'Como el examen: corriges al final, con tiempo y penalización.', tipo === 'simulacro')}
      ${tarjetaTipo('repaso', 'recargar', 'Repaso', r.repasar ? `${plural(r.repasar, 'pregunta toca', 'preguntas tocan')} hoy según tu memoria.` : 'No tienes repasos pendientes.', false, !r.repasar)}
      ${tarjetaTipo('fallos', 'marcador', 'Mis fallos', r.mis_fallos ? `${plural(r.mis_fallos, 'pregunta guardada', 'preguntas guardadas')}.` : 'Se llenan solas cuando fallas.', false, !r.mis_fallos)}
    </div>
    <div class="rejilla config-rejilla">
      <div class="tarjeta">
        <h3>Opciones</h3>
        <div class="opcion"><span class="etiqueta">Preguntas</span><div class="grupo-btn" data-grupo="n">${[5, 10, 15, 20, 25, 30].map((n) => `<button data-v="${n}" class="${c.n === n ? 'activo' : ''}">${n}</button>`).join('')}</div></div>
        <div class="opcion"><span class="etiqueta">Dificultad</span><div class="grupo-btn" data-grupo="dificultad">${['Básica', 'Intermedia', 'Avanzada'].map((n) => `<button data-v="${n}" class="${c.dificultad === n ? 'activo' : ''}">${n}</button>`).join('')}</div></div>
        <div class="opcion"><span class="etiqueta">Tipo</span><div class="grupo-btn" data-grupo="tipo">${[['variado', 'Variado'], ['opcion', 'Elegir respuesta'], ['vf', 'Verdadero o falso']].map(([v, n]) => `<button data-v="${v}" class="${c.tipo === v ? 'activo' : ''}">${n}</button>`).join('')}</div></div>
        <div class="opcion"><span class="etiqueta">Preguntas de</span><div class="grupo-btn" data-grupo="modo">
          <button data-v="rapido" class="${c.modo === 'rapido' ? 'activo' : ''}" data-consejo="Al instante, sacadas de tus apuntes sin IA">${icono('rayo')}Rápidas</button>
          ${ia ? `<button data-v="mixto" class="${c.modo === 'mixto' ? 'activo' : ''}" data-consejo="Empieza al instante y la IA mejora las siguientes">${icono('chispas')}Mixtas</button><button data-v="ia" class="${c.modo === 'ia' ? 'activo' : ''}" data-consejo="Todas redactadas por la IA (tarda un poco más)">${icono('cerebro')}IA</button>` : ''}</div></div>
        <div class="opcion"><span class="etiqueta">Corrección</span><div class="grupo-btn" data-grupo="correccion"><button data-v="inmediata" class="${c.correccion !== 'final' ? 'activo' : ''}">Al momento</button><button data-v="final" class="${c.correccion === 'final' ? 'activo' : ''}">Al final</button></div></div>
        <div class="opcion"><span class="etiqueta">Tiempo por pregunta</span><div class="grupo-btn" data-grupo="limite">${[[0, 'Sin límite'], [30, '30 s'], [60, '1 min'], [90, '1,5 min']].map(([v, n]) => `<button data-v="${v}" class="${(c.limite || 0) === v ? 'activo' : ''}">${n}</button>`).join('')}</div></div>
        <label class="ajuste"><div class="txt"><b>Restar los fallos</b><span>Como en muchos exámenes: cada fallo resta una parte.</span></div><span class="interruptor"><input type="checkbox" data-op="penalizar" ${c.penalizar ? 'checked' : ''}><i></i></span></label>
        <label class="ajuste"><div class="txt"><b>Guardar mis fallos</b><span>Las preguntas falladas van a «Mis fallos».</span></div><span class="interruptor"><input type="checkbox" data-op="auto_guardar" ${c.auto_guardar !== false ? 'checked' : ''}><i></i></span></label>
        ${ia ? `<label class="ajuste"><div class="txt"><b>Revisión doble</b><span>La IA revisa cada pregunta antes de enseñártela (más lento, más fiable).</span></div><span class="interruptor"><input type="checkbox" data-op="revision" ${c.revision ? 'checked' : ''}><i></i></span></label>
        <label class="ajuste"><div class="txt"><b>Preparar preguntas en segundo plano</b><span>Mientras haces otras cosas, la IA deja preguntas listas.</span></div><span class="interruptor"><input type="checkbox" data-op="reserva" ${c.reserva !== false ? 'checked' : ''}><i></i></span></label>` : ''}
        ${ia ? `<div class="opcion columna"><span class="etiqueta">Formatos de pregunta (IA)</span><div class="fila envolver" style="gap:6px">${FORMATOS.map(([v, n]) => `<button class="chip boton ${(c.formatos || []).includes(v) ? 'activo' : ''}" data-formato="${v}">${n}</button>`).join('')}</div><span class="muy-tenue peq-txt">Si no eliges ninguno, mezclo todos.</span></div>` : ''}
      </div>
      <div class="tarjeta temas-test">
        <div class="fila"><h3 style="flex:1">Temas</h3><button class="btn peq fantasma" data-a="todos">${elegidos.size ? 'Todos' : 'Ninguno'}</button></div>
        <p class="muy-tenue peq-txt" style="margin:4px 0 10px">${elegidos.size ? `${plural(elegidos.size, 'tema elegido', 'temas elegidos')}` : 'Todos los temas'}</p>
        <div class="lista-temas">${temas.length ? grupos.map((g) => `<div class="grupo-temas"><div class="grupo-titulo">${esc(g.nombre)}</div>${g.temas.map((a) => `<label class="tema-item"><input type="checkbox" data-ruta="${esc(a.ruta)}" ${elegidos.has(a.ruta) ? 'checked' : ''}><span class="caja-check">${icono('check')}</span><span class="recorte">${esc(a.tema)}</span>${a.preguntas_ia ? `<span class="muy-tenue peq-txt" data-consejo="Preguntas de IA guardadas">${a.preguntas_ia}</span>` : ''}</label>`).join('')}</div>`).join('') : '<p class="tenue">No hay apuntes legibles todavía.</p>'}</div>
      </div>
    </div>
    <div class="barra-empezar tarjeta flotante cristal"><span class="tenue peq-txt" id="resumen-config"></span><button class="btn primario grande" data-a="empezar">${icono('play')}Empezar</button></div>
  </div>`;
  let modoTipo = tipo;
  const leer = () => {
    const v = { ...c };
    t.panel.querySelectorAll('[data-grupo]').forEach((g) => { const a = g.querySelector('.activo'); if (a) v[g.dataset.grupo] = ['n', 'limite'].includes(g.dataset.grupo) ? +a.dataset.v : a.dataset.v; });
    t.panel.querySelectorAll('[data-op]').forEach((i) => { v[i.dataset.op] = i.checked; });
    v.formatos = [...t.panel.querySelectorAll('[data-formato].activo')].map((b) => b.dataset.formato);
    v.temas = [...t.panel.querySelectorAll('[data-ruta]:checked')].map((i) => i.dataset.ruta);
    v.simulacro = modoTipo === 'simulacro';
    return v;
  };
  const resumen = () => {
    const v = leer();
    const s = t.panel.querySelector('#resumen-config');
    s.textContent = `${v.n} preguntas · ${v.dificultad.toLowerCase()} · ${v.simulacro ? 'simulacro con corrección final' : v.correccion === 'final' ? 'corrección al final' : 'corrección al momento'}${v.temas.length ? ` · ${plural(v.temas.length, 'tema', 'temas')}` : ''}`;
    t.panel.querySelector('.temas-test p').textContent = v.temas.length ? plural(v.temas.length, 'tema elegido', 'temas elegidos') : 'Todos los temas';
    t.panel.querySelector('[data-a="todos"]').textContent = v.temas.length ? 'Ninguno' : 'Todos';
  };
  resumen();
  t.panel.onchange = resumen;
  t.panel.onclick = (e) => {
    const g = e.target.closest('[data-grupo] button');
    if (g) { g.parentElement.querySelectorAll('button').forEach((b) => b.classList.toggle('activo', b === g)); resumen(); return; }
    const f = e.target.closest('[data-formato]');
    if (f) { f.classList.toggle('activo'); return; }
    const tp = e.target.closest('[data-tipo]');
    if (tp && !tp.disabled) {
      const v = tp.dataset.tipo;
      if (v === 'repaso') { empezar(t, { ...leer(), repaso: true, simulacro: false, modo: 'rapido' }); return; }
      if (v === 'fallos') { empezar(t, { ...leer(), fallos: true, simulacro: false, n: 0 }); return; }
      modoTipo = v;
      t.panel.querySelectorAll('[data-tipo]').forEach((x) => x.classList.toggle('activo', x === tp));
      if (v === 'simulacro') {
        t.panel.querySelectorAll('[data-grupo="correccion"] button').forEach((b) => b.classList.toggle('activo', b.dataset.v === 'final'));
        t.panel.querySelector('[data-op="penalizar"]').checked = true;
        const l = t.panel.querySelector('[data-grupo="limite"] .activo');
        if (l && l.dataset.v === '0') t.panel.querySelectorAll('[data-grupo="limite"] button').forEach((b) => b.classList.toggle('activo', b.dataset.v === '60'));
      }
      resumen();
      return;
    }
    const b = e.target.closest('[data-a]');
    if (!b) return;
    if (b.dataset.a === 'todos') { const marcar = !t.panel.querySelector('[data-ruta]:checked'); t.panel.querySelectorAll('[data-ruta]').forEach((i) => { i.checked = marcar; }); resumen(); }
    if (b.dataset.a === 'empezar') empezar(t, leer());
  };
}

function tarjetaTipo(id, ic, titulo, texto, activo, desactivado = false) {
  return `<button class="tipo-test ${activo ? 'activo' : ''}" data-tipo="${id}" ${desactivado ? 'disabled' : ''}><span class="icono-burbuja">${icono(ic)}</span><b>${titulo}</b><span>${esc(texto)}</span></button>`;
}

// ================================================================ en curso
async function empezar(t, config) {
  t.panel.innerHTML = cargando(config.modo === 'ia' ? 'La IA está preparando tus preguntas…' : 'Preparando preguntas…');
  t.ctx.avatar.poner('pensando');
  try {
    const r = await t.ctx.llamar('empezar', config);
    if (!t.vivo) return;
    if (config.reserva !== undefined && t.ctx.ia.disponible) t.ctx.llamar('ponerReserva', config.reserva).catch(() => {});
    if (!config.repaso && !config.fallos && !config.repetir && !config.simulacro && !config.efimero) P.datos.config = { ...P.datos.config, ...config };
    t.sesion = r.sesion;
    t.ctx.avatar.poner('reposo');
    t.ctx.decir(config.simulacro ? 'Modo examen: no verás si aciertas hasta entregar. ¡Concéntrate!' : config.repaso ? 'Vamos a repasar lo que te costó. Esta vez sale seguro.' : config.fallos ? 'Tus fallos guardados. Cada acierto cuenta para quitarlos de la lista.' : '¡Adelante! Lee cada opción con calma.');
    pintarTest(t);
    mostrar(t, r.pregunta);
  } catch (e) {
    t.ctx.avatar.poner('animando', 2000);
    error(e.message);
    if (t.vivo) configurar(t);
  }
}

async function continuar(t) {
  t.panel.innerHTML = cargando('Recuperando tu test…');
  try {
    const r = await t.ctx.llamar('continuar');
    if (!t.vivo) return;
    t.sesion = r.sesion;
    pintarTest(t);
    mostrar(t, r.pregunta);
  } catch (e) { error(e.message); configurar(t); }
}

function pintarTest(t) {
  t.panel.innerHTML = `<div class="test-en-curso">
    <div class="test-barra">
      <div class="test-puntos" id="test-puntos"></div>
      <div class="fila" style="gap:8px">
        <span class="chip num" id="test-reloj" data-consejo="Tiempo del test">${icono('reloj')}00:00</span>
        <button class="btn peq" data-a="terminar">${icono('bandera')}${t.sesion.config.correccion === 'final' ? 'Entregar' : 'Terminar'}</button>
      </div>
    </div>
    <div class="pregunta-caja" id="pregunta-caja"></div>
  </div>`;
  pintarPuntos(t);
  clearInterval(t.reloj);
  const inicio = Date.now() - (t.sesion.segundos || 0) * 1000;
  t.reloj = setInterval(() => {
    const el = t.panel.querySelector('#test-reloj');
    if (!el) return;
    el.innerHTML = `${icono('reloj')}${reloj((Date.now() - inicio) / 1000)}`;
    if (t.limite !== null) {
      const resto = t.limite - (Date.now() - t.inicioPregunta) / 1000;
      const barra = t.panel.querySelector('#limite-barra');
      if (barra) barra.style.setProperty('--p', `${Math.max(0, (100 * resto) / t.limite)}%`);
      if (resto <= 0) { t.limite = null; tiempoAgotado(t); }
    }
  }, 250);
  t.panel.onclick = (e) => clicTest(t, e);
}

function pintarPuntos(t) {
  const caja = t.panel.querySelector('#test-puntos');
  if (!caja || !t.sesion) return;
  caja.innerHTML = t.sesion.estados.map((s, i) => `<button class="punto-test ${s} ${i === t.indice ? 'actual' : ''}" data-ir="${i}" aria-label="Pregunta ${i + 1}">${i + 1}</button>`).join('');
  caja.querySelector('.actual')?.scrollIntoView({ block: 'nearest', inline: 'center' });
}

function mostrar(t, p) {
  t.pregunta = p;
  t.indice = p.indice;
  t.sesion = p.sesion || t.sesion;
  t.dudosa = !!p.dudosa;
  pintarPuntos(t);
  const caja = t.panel.querySelector('#pregunta-caja');
  if (!caja) return;
  t.limite = null;
  if (p.preparando) {
    caja.innerHTML = `<div class="tarjeta pregunta preparando">
      <div class="fila"><span class="chip acento">${icono('chispas')}Pregunta ${p.indice + 1} de ${p.n}</span></div>
      <div class="esqueleto" style="height:28px;width:80%;margin:22px 0 10px"></div><div class="esqueleto" style="height:28px;width:55%"></div>
      <div class="col" style="margin-top:26px">${[0, 1, 2, 3].map(() => '<div class="esqueleto" style="height:52px;border-radius:14px"></div>').join('')}</div>
      <div class="fila preparando-pie"><span class="tenue peq-txt" id="gen-estado">${esc(t.generacion ? textoGeneracion(t.generacion) : 'La IA está redactando esta pregunta…')}</span>
      <button class="btn peq empuja" data-a="rellenar">${icono('rayo')}No esperar: usar preguntas rápidas</button></div></div>`;
    t.ctx.avatar.poner('pensando');
    return;
  }
  t.ctx.avatar.poner(p.corregida ? (p.acierto ? 'contento' : 'animando') : 'reposo', p.corregida ? 2400 : 0);
  const exam = p.examen;
  const opciones = p.opciones.map((o, i) => {
    let clase = '';
    if (p.corregida) { if (i === p.correcta) clase = 'correcta'; else if (i === p.eleccion) clase = 'incorrecta'; else clase = 'apagada'; }
    else if (p.eleccion === i) clase = 'elegida';
    const motivo = p.corregida && p.motivos && p.motivos[i] ? `<span class="motivo">${esc(p.motivos[i])}</span>` : '';
    return `<button class="opcion-resp ${clase}" data-op="${i}" ${p.corregida || p.terminada ? 'disabled' : ''}><span class="letra">${p.tipo === 'vf' ? (i === 0 ? 'V' : 'F') : LETRAS[i]}</span><span class="op-txt">${esc(o)}${motivo}</span>${p.corregida && i === p.correcta ? icono('check') : p.corregida && i === p.eleccion ? icono('x') : ''}</button>`;
  }).join('');
  const meta = [`<span class="chip">${p.indice + 1} / ${p.n}</span>`, `<span class="chip acento" data-consejo="Formato de la pregunta">${esc(p.formato_nombre)}</span>`, `<span class="chip recorte" style="max-width:280px" data-consejo="${esc(p.tema)}">${icono('documento')}${esc(p.tema)}</span>`];
  if (p.origen === 'ia') meta.push(`<span class="chip" data-consejo="Redactada por la IA">${icono('chispas')}IA</span>`);
  if (p.fallos_previos) meta.push(`<span class="chip naranja">${icono('recargar')}Ya la fallaste</span>`);
  const ia = t.ctx.ia.disponible;
  caja.innerHTML = `<div class="tarjeta pregunta ${p.corregida ? (p.acierto ? 'acierto' : 'fallo') : ''}">
    ${p.limite && !p.corregida && !exam ? '<div class="barra-prog fina limite" style="--p:100%"><i id="limite-barra"></i></div>' : ''}
    <div class="fila envolver" style="gap:6px">${meta.join('')}<button class="btn icono peq fantasma empuja" data-a="ver-apunte" data-consejo="Ver en el apunte">${icono('documento')}</button></div>
    <h2 class="enunciado">${esc(p.enunciado).replace(/_{3,}/g, '<span class="hueco">_____</span>')}</h2>
    <div class="opciones">${opciones}</div>
    ${!p.corregida && !p.terminada ? `<label class="fila dudosa peq-txt tenue"><span class="interruptor"><input type="checkbox" id="dudosa" ${t.dudosa ? 'checked' : ''}><i></i></span>No estoy seguro (la repasaré aunque acierte)</label>` : ''}
    ${p.corregida ? `<div class="explicacion ${p.acierto ? 'bien' : 'mal'}">
        <div class="fila" style="gap:10px"><span class="icono-burbuja">${icono(p.acierto ? 'check' : 'bombilla')}</span><b>${p.acierto ? (p.dudosa ? '¡Correcta! La repasaremos igualmente.' : '¡Correcta!') : `La respuesta era la ${p.tipo === 'vf' ? (p.correcta === 0 ? 'V' : 'F') : LETRAS[p.correcta]}`}</b></div>
        ${p.explicacion ? `<div class="md" style="margin-top:8px">${markdown(p.explicacion)}</div>` : ''}
        ${p.cita ? `<blockquote class="cita" data-a="ver-apunte">«${esc(p.cita)}»<span class="muy-tenue peq-txt">${esc(p.ubicacion)} · ver en el apunte</span></blockquote>` : ''}
      </div>` : ''}
    <div class="pregunta-pie">
      <button class="btn fantasma" data-a="anterior" ${p.indice === 0 ? 'disabled' : ''}>${icono('izq')}Anterior</button>
      ${p.corregida || exam ? `${ia ? `<button class="btn suave" data-a="explicar">${icono('chat')}Explícamelo</button>` : ''}
        <button class="btn fantasma" data-a="guardar" data-consejo="${p.guardada ? 'Quitar de Mis fallos' : 'Guardar en Mis fallos'}">${icono('marcador')}${p.guardada ? 'Guardada' : 'Guardar'}</button>
        <button class="btn icono fantasma" data-a="descartar" data-consejo="Esta pregunta está mal: no volver a hacerla">${icono('papelera')}</button>` : ''}
      <span class="empuja"></span>
      ${p.indice < p.n - 1 ? `<button class="btn ${p.respondida ? 'primario' : ''}" data-a="siguiente">${p.respondida ? 'Siguiente' : 'Saltar'}${icono('der')}</button>` : `<button class="btn primario" data-a="terminar">${icono('bandera')}${exam ? 'Entregar' : 'Ver resultado'}</button>`}
    </div>
  </div>`;
  if (p.limite && !p.corregida && !exam && !p.respondida) { t.limite = p.limite; t.inicioPregunta = Date.now(); }
  const d = caja.querySelector('#dudosa');
  if (d) d.onchange = () => { t.dudosa = d.checked; };
  caja.querySelector('.enunciado')?.animate([{ opacity: 0, transform: 'translateY(6px)' }, { opacity: 1, transform: 'none' }], { duration: 260, easing: 'cubic-bezier(.2,.8,.2,1)' });
}

function textoGeneracion(g) {
  if (g.estado === 'revisando') return 'La IA está revisando las preguntas…';
  return `La IA está redactando preguntas de «${g.tema}»${g.progreso ? ` · ${g.progreso} %` : ''}${g.segundos ? ` · ${g.segundos} s` : ''}`;
}

async function responder(t, i) {
  const p = t.pregunta;
  if (!p || p.preparando || p.corregida || p.terminada) return;
  try {
    const r = await t.ctx.llamar('responder', t.sesion.token, p.indice, i, t.dudosa);
    if (!t.vivo) return;
    t.sesion = r.sesion;
    mostrar(t, r);
    if (r.mensaje) t.ctx.decir(esc(r.mensaje));
    if (r.examen) setTimeout(() => { if (t.pregunta === r && r.indice < r.n - 1) ir(t, r.indice + 1); }, 260);
  } catch (e) { error(e.message); }
}

async function ir(t, i) {
  if (!t.sesion || i < 0 || i >= t.sesion.n) return;
  try { const r = await t.ctx.llamar('pregunta', t.sesion.token, i); if (t.vivo) mostrar(t, r); } catch (e) { error(e.message); }
}

function tiempoAgotado(t) {
  const p = t.pregunta;
  if (!p || p.respondida || p.corregida) return;
  avisar('Se acabó el tiempo de esta pregunta.', { tipo: 'atencion', duracion: 2000 });
  if (p.indice < p.n - 1) ir(t, p.indice + 1);
}

async function terminar(t) {
  const sinResponder = t.sesion.estados.filter((s) => s === 'sin' || s === 'preparando').length;
  if (sinResponder && !(await confirmar(`Te quedan ${plural(sinResponder, 'pregunta', 'preguntas')} sin responder. Contarán como en blanco.`, { titulo: t.sesion.config.correccion === 'final' ? '¿Entregar el examen?' : '¿Terminar el test?', aceptar: 'Terminar' }))) return;
  clearInterval(t.reloj);
  t.panel.innerHTML = cargando('Corrigiendo…');
  try {
    const r = await t.ctx.llamar('terminar', t.sesion.token);
    P.datos.pendiente = null;
    P.datos.resumen = r.resumen;
    t.ctx.repintarNav();
    await sumarTiempo(t.ctx.codigo, r.resultado.segundos || 0, 'test');
    t.ctx.refrescarResumen();
    mostrarResultado(t, r.resultado);
  } catch (e) { error(e.message); }
}

async function clicTest(t, e) {
  const o = e.target.closest('[data-op]');
  if (o && !o.disabled) { responder(t, +o.dataset.op); return; }
  const irA = e.target.closest('[data-ir]');
  if (irA) { ir(t, +irA.dataset.ir); return; }
  const b = e.target.closest('[data-a]');
  if (!b) return;
  const p = t.pregunta;
  switch (b.dataset.a) {
    case 'siguiente': ir(t, t.indice + 1); break;
    case 'anterior': ir(t, t.indice - 1); break;
    case 'terminar': terminar(t); break;
    case 'volver-resultado': clearInterval(t.reloj); mostrarResultado(t, t.volverResultado); break;
    case 'rellenar': {
      try { const r = await t.ctx.llamar('rellenar', t.sesion.token); t.sesion = r.sesion; ir(t, Math.min(t.indice, t.sesion.n - 1)); } catch (er) { error(er.message); }
      break;
    }
    case 'guardar': try { const r = await t.ctx.llamar('guardar', t.sesion.token, p.indice, !p.guardada); mostrar(t, r.pregunta); avisar(r.mensaje, { duracion: 1600 }); } catch (er) { error(er.message); } break;
    case 'descartar': try { const r = await t.ctx.llamar('descartar', t.sesion.token, p.indice); avisar(r.mensaje); } catch (er) { error(er.message); } break;
    case 'explicar': abrirPanelExplicar(t.ctx, { contexto: { token: t.sesion.token, indice: p.indice }, titulo: `Pregunta ${p.indice + 1}`, primera: p.corregida && !p.acierto ? '¿Por qué es esa la respuesta correcta y no la que elegí?' : '' }); break;
    case 'ver-apunte': t.ctx.ir('temario', { ruta: p.ruta, ubicacion: p.ubicacion, volver: { seccion: 'test', parametros: { continuar: true } } }); break;
    default:
  }
}

function teclado(t, e) {
  if (!t.pregunta || e.target.closest('input, textarea, select') || document.querySelector('.velo')) return;
  const p = t.pregunta;
  const k = e.key.toLowerCase();
  if (!p.preparando && !p.corregida && !p.terminada) {
    const n = '1234'.indexOf(k) >= 0 ? '1234'.indexOf(k) : 'abcd'.indexOf(k);
    if (n >= 0 && n < p.opciones.length) { e.preventDefault(); responder(t, n); return; }
    if (p.tipo === 'vf' && (k === 'v' || k === 'f')) { responder(t, k === 'v' ? 0 : 1); return; }
  }
  if (e.key === 'ArrowRight' || (e.key === 'Enter' && p.respondida)) { e.preventDefault(); if (p.indice < p.n - 1) ir(t, p.indice + 1); else if (e.key === 'Enter') terminar(t); }
  if (e.key === 'ArrowLeft') { e.preventDefault(); ir(t, p.indice - 1); }
}

function alEvento(t, e) {
  if (!t.sesion || e.token !== t.sesion.token) return;
  if (e.evento === 'generacion') {
    t.generacion = e;
    const g = t.panel.querySelector('#gen-estado');
    if (g) g.textContent = e.estado === 'parada' ? e.mensaje : textoGeneracion(e);
    if (e.estado === 'parada') avisar(e.mensaje + ' Puedes usar preguntas rápidas.', { tipo: 'atencion' });
  } else if (e.evento === 'pregunta_lista') {
    t.sesion = e.sesion;
    pintarPuntos(t);
    if (t.pregunta && t.pregunta.preparando && t.pregunta.indice === e.indice) ir(t, e.indice);
  }
}

// ================================================================ resultado
function mostrarResultado(t, r) {
  const { ctx } = t;
  const nota = r.nota;
  const color = nota < 5 ? 'var(--rojo)' : nota < 7 ? 'var(--amarillo)' : nota < 9 ? 'var(--verde)' : 'var(--azul)';
  const frase = nota >= 9 ? '¡Impresionante! Dominas este temario.' : nota >= 7 ? '¡Muy bien! Vas por buen camino.' : nota >= 5 ? 'Aprobado. Repasa los fallos y subirás rápido.' : 'Este tema necesita más repaso. Vamos a por los fallos.';
  ctx.avatar.poner(nota >= 5 ? 'contento' : 'animando', 3500);
  ctx.decir(`${frase}${r.dudosas ? ` Acertaste ${plural(r.dudosas, 'pregunta', 'preguntas')} sin estar seguro: las repasaremos.` : ''}`);
  t.panel.innerHTML = `<div class="resultado">
    <div class="tarjeta resultado-cab">
      <div class="anillo grande" style="--p:${nota * 10};--c:${color};--t:150px"><span><b class="num" id="nota-final">0</b><small>de 10</small></span></div>
      <div class="col" style="gap:10px;flex:1">
        <span class="eyebrow">${r.simulacro ? 'Simulacro' : r.repaso ? 'Repaso' : r.de_fallos ? 'Mis fallos' : 'Test'} terminado</span>
        <h1>${esc(frase)}</h1>
        <div class="fila envolver" style="gap:8px"><span class="chip verde">${icono('check')}${r.aciertos} aciertos</span><span class="chip rojo">${icono('x')}${r.fallos} fallos</span>${r.blanco ? `<span class="chip">${r.blanco} en blanco</span>` : ''}<span class="chip">${icono('reloj')}${duracion(r.segundos || 0)}</span>${r.penalizar ? '<span class="chip amarillo" data-consejo="Cada fallo resta 1/(opciones−1)">Con penalización</span>' : ''}</div>
        <div class="fila envolver" style="gap:8px;margin-top:6px">
          ${r.fallos || r.dudosas ? `<button class="btn primario" data-a="repetir">${icono('recargar')}Repetir los fallos</button>` : ''}
          <button class="btn" data-a="nuevo">${icono('mas')}Otro test</button>
          ${r.acertadas_guardadas ? `<button class="btn suave" data-a="quitar">${icono('check')}Quitar ${r.acertadas_guardadas} de Mis fallos</button>` : ''}
        </div>
      </div>
    </div>
    <div class="rejilla r2" style="margin-top:16px">
      <div class="tarjeta"><h3 style="margin-bottom:14px">Por tema</h3>${barras(r.por_tema.map((x) => [x.tema, x.aciertos, x.total]))}</div>
      <div class="tarjeta"><h3 style="margin-bottom:14px">Por tipo de pregunta</h3>${barras(r.por_formato.map((x) => [x.formato, x.aciertos, x.total]))}</div>
    </div>
    <div class="tarjeta" style="margin-top:16px"><h3 style="margin-bottom:10px">Revisa tus respuestas</h3>
      <div class="revision">${r.preguntas.map((q) => `<button class="rev-item ${q.estado}" data-rev="${q.indice}"><span class="rev-n">${q.indice + 1}</span><span class="recorte">${esc(q.enunciado)}</span>${q.dudosa ? '<span class="chip amarillo">dudosa</span>' : ''}${icono(q.estado === 'bien' ? 'check' : q.estado === 'mal' ? 'x' : 'menos')}</button>`).join('')}</div></div>
  </div>`;
  const el = t.panel.querySelector('#nota-final');
  let k = 0;
  const paso = () => { k = Math.min(1, k + 0.04); el.textContent = nota1(nota * (1 - (1 - k) ** 3)); if (k < 1) requestAnimationFrame(paso); };
  requestAnimationFrame(paso);
  if (nota >= 9) confeti(t.panel);
  t.panel.onclick = async (e) => {
    const rev = e.target.closest('[data-rev]');
    if (rev) { revisar(t, r, +rev.dataset.rev); return; }
    const b = e.target.closest('[data-a]');
    if (!b) return;
    if (b.dataset.a === 'repetir') empezar(t, { repetir: r.token });
    if (b.dataset.a === 'nuevo') configurar(t);
    if (b.dataset.a === 'quitar') { try { const q = await ctx.llamar('quitarFallo', { token: r.token, acertadas: true }); exito(`${plural(q.quitadas, 'pregunta quitada', 'preguntas quitadas')} de Mis fallos.`); b.remove(); P.datos.resumen = q.resumen; ctx.repintarNav(); } catch (er) { error(er.message); } }
  };
}

async function revisar(t, r, i) {
  try {
    const sesion = await t.ctx.llamar('resultadoDe', r.token);
    t.sesion = sesion.sesion;
    pintarTest(t);
    clearInterval(t.reloj);
    t.panel.querySelector('#test-reloj').innerHTML = `${icono('reloj')}${reloj(r.segundos || 0)}`;
    const fin = t.panel.querySelector('[data-a="terminar"]');
    fin.innerHTML = `${icono('izq')}Volver al resultado`;
    fin.dataset.a = 'volver-resultado';
    t.volverResultado = r;
    ir(t, i);
  } catch (e) { error(e.message); }
}

function barras(filas) {
  if (!filas.length) return '<p class="tenue">Sin datos.</p>';
  return `<div class="col" style="gap:12px">${filas.map(([n, a, tot]) => {
    const p = tot ? Math.round((100 * a) / tot) : 0;
    const c = p >= 80 ? 'var(--verde)' : p >= 50 ? 'var(--amarillo)' : 'var(--rojo)';
    return `<div><div class="fila peq-txt"><span class="recorte" style="flex:1">${esc(n)}</span><span class="num tenue">${a}/${tot}</span></div><div class="barra-prog fina" style="--p:${p}%;--c:${c};margin-top:5px"><i></i></div></div>`;
  }).join('')}</div>`;
}

function confeti(caja) {
  const lienzo = document.createElement('canvas');
  lienzo.className = 'confeti';
  caja.appendChild(lienzo);
  const w = lienzo.width = caja.clientWidth;
  const h = lienzo.height = 420;
  const c = lienzo.getContext('2d');
  const colores = ['#6366f1', '#22c55e', '#eab308', '#ec4899', '#06b6d4', '#f97316'];
  const piezas = Array.from({ length: 120 }, () => ({ x: Math.random() * w, y: -20 - Math.random() * 200, vx: (Math.random() - 0.5) * 3, vy: 2 + Math.random() * 3, r: Math.random() * 6.28, vr: (Math.random() - 0.5) * 0.3, col: colores[Math.floor(Math.random() * colores.length)], t: 4 + Math.random() * 5 }));
  let cuadros = 0;
  const paso = () => {
    c.clearRect(0, 0, w, h);
    for (const p of piezas) { p.x += p.vx; p.y += p.vy; p.vy += 0.04; p.r += p.vr; c.save(); c.translate(p.x, p.y); c.rotate(p.r); c.fillStyle = p.col; c.fillRect(-p.t / 2, -p.t / 4, p.t, p.t / 2); c.restore(); }
    if (++cuadros < 200 && lienzo.isConnected) requestAnimationFrame(paso); else lienzo.remove();
  };
  requestAnimationFrame(paso);
}
