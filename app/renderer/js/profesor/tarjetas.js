// Profesor · Tarjetas con repetición espaciada (cajas de Leitner).
import { icono } from '../iconos.js';
import { esc, plural, markdown } from '../util.js';
import { error, cargando, vacio } from '../ui.js';
import { P } from './profesor.js';
import { abrirPanelExplicar } from './chat.js';
import { nuevoId, sumarTiempo } from './api.js';

const DIAS = [0, 1, 3, 7, 16, 35];
const CAJAS = ['Nuevas', '1 día', '3 días', '1 semana', '16 días', '35 días'];

export function montar(panel, ctx, params = {}) {
  const s = { panel, ctx, cola: [], hechas: 0, total: 0, resultados: [0, 0, 0], girada: false, vivo: true, temas: null, n: 20, repetidas: new Set() };
  const teclas = (e) => teclado(s, e);
  document.addEventListener('keydown', teclas);
  if (params.empezar) empezar(s); else inicio(s);
  return () => { s.vivo = false; document.removeEventListener('keydown', teclas); document.querySelector('.panel-lateral')?.remove(); };
}

async function inicio(s) {
  s.panel.innerHTML = cargando('Barajando el mazo…');
  let datos;
  try { datos = await s.ctx.llamar('tarjetas', { n: 0, temas: s.temas }); } catch (e) { s.panel.innerHTML = vacio({ icono: 'tarjetas', titulo: 'Sin tarjetas', texto: esc(e.message) }); return; }
  if (!s.vivo) return;
  const m = datos.mazo;
  const max = Math.max(1, ...m.cajas, m.nuevas);
  const sig = m.siguiente !== null ? (m.siguiente < 3600 ? `en ${Math.max(1, Math.round(m.siguiente / 60))} min` : m.siguiente < 86400 ? `en ${Math.round(m.siguiente / 3600)} h` : `en ${Math.round(m.siguiente / 86400)} días`) : null;
  const temas = P.datos.archivos.filter((a) => a.fragmentos > 0);
  s.panel.innerHTML = `<div class="tarjetas-inicio">
    <div class="tarjeta mazo-cab">
      <div class="mazo-ilustracion"><span></span><span></span><span>${icono('tarjetas')}</span></div>
      <div class="col" style="gap:8px;flex:1">
        <h2>${m.pendientes ? `${m.pendientes === 1 ? "Te toca" : "Te tocan"} ${plural(m.pendientes, "tarjeta", "tarjetas")}` : m.nuevas ? 'Aprende conceptos nuevos' : 'Todo repasado por hoy'}</h2>
        <p class="tenue">${m.pendientes ? 'Repasar justo antes de olvidar es lo que hace que se quede para el examen.' : m.nuevas ? `Tienes ${plural(m.nuevas, 'concepto', 'conceptos')} sin ver en el mazo.` : `¡Buen trabajo! ${sig ? `La siguiente toca ${sig}.` : ''}`}</p>
        <div class="fila envolver" style="gap:8px;margin-top:6px">
          <div class="grupo-btn" data-grupo="n">${[10, 20, 30].map((n) => `<button data-v="${n}" class="${s.n === n ? 'activo' : ''}">${n}</button>`).join('')}</div>
          ${m.pendientes || m.nuevas ? `<button class="btn primario grande" data-a="empezar">${icono('play')}Empezar</button>` : `<button class="btn grande" data-a="extra">${icono('recargar')}Repasar de todos modos</button>`}
        </div>
      </div>
    </div>
    <div class="rejilla r2" style="margin-top:16px">
      <div class="tarjeta"><h3>Tu memoria</h3><p class="muy-tenue peq-txt" style="margin:4px 0 16px">Cada acierto sube la tarjeta de caja y la aleja en el tiempo.</p>
        <div class="cajas">${[m.nuevas, ...m.cajas.slice(1)].map((v, i) => `<div class="caja-col"><span class="num">${v}</span><i style="height:${Math.max(4, (100 * v) / max)}%" class="c${i}"></i><span class="muy-tenue">${CAJAS[i]}</span></div>`).join('')}</div>
        <div class="fila peq-txt tenue" style="margin-top:14px;gap:14px"><span>${m.total} en el mazo</span><span>${m.dominadas} dominadas</span></div></div>
      <div class="tarjeta tarjeta-temas"><div class="fila"><h3 style="flex:1">Temas</h3><button class="btn peq fantasma" data-a="todos">Todos</button></div>
        <p class="muy-tenue peq-txt" style="margin:4px 0 0">${s.temas && s.temas.length ? `Solo ${plural(s.temas.length, 'tema marcado', 'temas marcados')}.` : 'Sin marcar ninguno, repasas todos.'}</p>
        <div class="lista-temas" style="margin-top:10px">${temas.map((a) => `<label class="tema-item"><input type="checkbox" data-ruta="${esc(a.ruta)}" ${s.temas && s.temas.includes(a.ruta) ? 'checked' : ''}><span class="caja-check">${icono('check')}</span><span class="recorte">${esc(a.tema)}</span></label>`).join('')}</div></div>
    </div></div>`;
  s.panel.onchange = () => { const r = [...s.panel.querySelectorAll('[data-ruta]:checked')].map((i) => i.dataset.ruta); s.temas = r.length ? r : null; inicio(s); };
  s.panel.onclick = (e) => {
    const g = e.target.closest('[data-grupo] button');
    if (g) { s.n = +g.dataset.v; g.parentElement.querySelectorAll('button').forEach((b) => b.classList.toggle('activo', b === g)); return; }
    const b = e.target.closest('[data-a]');
    if (!b) return;
    if (b.dataset.a === 'empezar') empezar(s);
    if (b.dataset.a === 'extra') empezar(s, true);
    if (b.dataset.a === 'todos') { s.temas = null; inicio(s); }
  };
}

async function empezar(s, extra = false) {
  s.desde = Date.now();
  s.panel.innerHTML = cargando('Barajando…');
  try {
    const d = await s.ctx.llamar('tarjetas', { n: s.n, temas: s.temas, extra });
    if (!s.vivo) return;
    if (!d.tarjetas.length) { inicio(s); return; }
    s.cola = d.tarjetas;
    s.total = d.tarjetas.length;
    s.hechas = 0;
    s.resultados = [0, 0, 0];
    s.repetidas = new Set();
    s.ctx.decir('Intenta responder en voz alta antes de girar la tarjeta. Así se recuerda mucho mejor.');
    mostrar(s);
  } catch (e) { error(e.message); inicio(s); }
}

function mostrar(s) {
  const t = s.cola[0];
  if (!t) { fin(s); return; }
  s.girada = false;
  const ia = s.ctx.ia.disponible;
  s.panel.innerHTML = `<div class="sesion-tarjetas">
    <div class="fila" style="gap:12px"><div class="barra-prog" style="flex:1;--p:${(100 * s.hechas) / s.total}%"><i></i></div><span class="num tenue peq-txt">${s.hechas} / ${s.total}</span><button class="btn peq fantasma" data-a="salir">Terminar</button></div>
    <div class="escena-tarjeta"><div class="flashcard" data-a="girar" tabindex="0">
      <div class="cara frente"><div class="fila envolver" style="gap:6px"><span class="chip ${t.nueva ? 'acento' : ''}">${t.nueva ? 'Nueva' : `Caja ${t.caja}`}</span><span class="chip">${t.tipo === 'concepto' ? 'Concepto' : t.tipo === 'completar' ? 'Completar' : 'Pregunta'}</span><span class="chip recorte" style="max-width:300px">${esc(t.tema)}</span></div>
        <div class="fc-texto">${esc(t.frente).replace(/_{3,}/g, '<span class="hueco">_____</span>')}</div><span class="muy-tenue peq-txt fc-pista">Pulsa o usa Espacio para ver la respuesta</span></div>
      <div class="cara reverso"><span class="chip verde">Respuesta</span><div class="fc-texto">${esc(t.reverso)}</div>
        ${t.detalle ? `<div class="md tenue fc-detalle">${markdown(t.detalle)}</div>` : ''}
        ${t.cita ? `<blockquote class="cita" data-a="apunte">«${esc(t.cita.slice(0, 320))}»<span class="muy-tenue peq-txt">${esc(t.ubicacion)}</span></blockquote>` : ''}
        <div class="truco" id="truco"></div></div>
    </div></div>
    <div class="botones-tarjeta">
      <div class="fila herramientas-tarjeta" style="gap:6px;justify-content:center">${ia ? `<button class="btn peq fantasma" data-a="truco">${icono('bombilla')}Truco para recordar</button><button class="btn peq fantasma" data-a="explicar">${icono('chat')}Explícamelo</button>` : ''}<button class="btn peq fantasma" data-a="apunte">${icono('documento')}Ver en el apunte</button></div>
      <div class="notas-tarjeta">
        <button class="nota-btn mal" data-nota="0"><b>No la sabía</b><span>Vuelve hoy</span><kbd>1</kbd></button>
        <button class="nota-btn regular" data-nota="1"><b>Dudé</b><span>${t.caja <= 1 ? 'Mañana' : 'Se queda en su caja'}</span><kbd>2</kbd></button>
        <button class="nota-btn bien" data-nota="2"><b>La sabía</b><span>${dias(Math.min(5, (t.caja || 0) + 1))}</span><kbd>3</kbd></button>
      </div>
    </div></div>`;
  s.panel.onclick = (e) => clic(s, e);
}

const dias = (caja) => { const d = DIAS[caja]; return d === 0 ? 'Hoy' : d === 1 ? 'Mañana' : `En ${d} días`; };

function girar(s) {
  const fc = s.panel.querySelector('.flashcard');
  if (!fc) return;
  s.girada = !s.girada;
  fc.classList.toggle('girada', s.girada);
  s.panel.querySelector('.sesion-tarjetas').classList.toggle('respuesta', s.girada);
}

async function puntuar(s, nota) {
  if (!s.girada) { girar(s); return; }
  const t = s.cola.shift();
  try {
    const r = await s.ctx.llamar('tarjeta', t.id, nota);
    P.datos.resumen = r.resumen;
  } catch (e) { error(e.message); }
  s.resultados[nota]++;
  if (nota === 0 && !s.repetidas.has(t.id)) { s.repetidas.add(t.id); s.cola.push({ ...t, caja: 0, nueva: false }); s.total++; }
  s.hechas++;
  if (nota === 2) s.ctx.avatar.poner('contento', 900);
  mostrar(s);
}

async function clic(s, e) {
  const n = e.target.closest('[data-nota]');
  if (n) { puntuar(s, +n.dataset.nota); return; }
  const b = e.target.closest('[data-a]');
  if (!b) return;
  const t = s.cola[0];
  if (b.dataset.a === 'girar' && !e.target.closest('blockquote, button')) girar(s);
  if (b.dataset.a === 'salir') fin(s);
  if (b.dataset.a === 'apunte') s.ctx.ir('temario', { ruta: t.ruta, ubicacion: t.ubicacion });
  if (b.dataset.a === 'explicar') abrirPanelExplicar(s.ctx, { contexto: { pregunta: `${t.frente}\nRespuesta: ${t.reverso}` }, titulo: 'Tarjeta', primera: 'Explícamelo de forma sencilla, con un ejemplo.' });
  if (b.dataset.a === 'truco') {
    if (!s.girada) girar(s);
    const caja = s.panel.querySelector('#truco');
    caja.innerHTML = `<div class="cargando-linea" style="width:120px"></div>`;
    b.disabled = true;
    const id = nuevoId('truco');
    try { const r = await s.ctx.llamar('truco', { tarjeta: t.id, frente: t.frente, reverso: t.reverso, id }); if (caja.isConnected) caja.innerHTML = `<div class="fila" style="gap:8px;align-items:flex-start">${icono('bombilla')}<div class="md">${markdown(r.texto)}</div></div>`; } catch (er) { caja.innerHTML = ''; error(er.message); b.disabled = false; }
  }
}

function teclado(s, e) {
  if (!s.cola.length || e.target.closest('input, textarea') || document.querySelector('.velo, .panel-lateral textarea:focus')) return;
  if (e.key === ' ' || e.key === 'Enter') { e.preventDefault(); girar(s); }
  if (['1', '2', '3'].includes(e.key) && s.panel.querySelector('.flashcard')) { e.preventDefault(); puntuar(s, +e.key - 1); }
}

function fin(s) {
  const [mal, regular, bien] = s.resultados;
  const total = mal + regular + bien;
  s.ctx.refrescarResumen();
  s.ctx.repintarNav();
  if (!total) { inicio(s); return; }
  sumarTiempo(s.ctx.codigo, (Date.now() - (s.desde || Date.now())) / 1000, 'tarjetas').then(() => s.ctx.refrescarResumen());
  s.ctx.avatar.poner('contento', 2500);
  s.ctx.decir(bien >= total * 0.7 ? '¡Tu memoria va como un tiro! Mañana te esperan las siguientes.' : 'Buen repaso. Las que no sabías vuelven pronto: así se fijan.');
  s.panel.innerHTML = `<div class="tarjeta centro-test"><span class="icono-burbuja grande">${icono('trofeo')}</span><h2>¡Repaso terminado!</h2>
    <p class="tenue">${plural(total, 'tarjeta repasada', 'tarjetas repasadas')}</p>
    <div class="fila" style="gap:10px;justify-content:center;margin:18px 0"><span class="chip verde">${bien} sabidas</span><span class="chip amarillo">${regular} dudosas</span><span class="chip rojo">${mal} por aprender</span></div>
    <div class="fila" style="gap:8px;justify-content:center"><button class="btn" data-a="volver">Volver al mazo</button><button class="btn primario" data-a="mas">${icono('play')}Otra ronda</button></div></div>`;
  s.cola = [];
  s.panel.onclick = (e) => { const b = e.target.closest('[data-a]'); if (!b) return; if (b.dataset.a === 'mas') empezar(s); else inicio(s); };
}
