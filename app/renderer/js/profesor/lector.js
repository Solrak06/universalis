// Profesor · Temario: lector de apuntes (PDF original o texto), con progreso y acciones sobre la selección.
import { icono } from '../iconos.js';
import { esc, plural, debounce, limitar } from '../util.js';
import { error, avisar, exito, cargando, vacio } from '../ui.js';
import { P } from './profesor.js';
import { abrirPanelExplicar } from './chat.js';

let pdfjs = null;
async function cargarPdfjs() {
  if (pdfjs) return pdfjs;
  pdfjs = await import('../../../node_modules/pdfjs-dist/build/pdf.mjs');
  pdfjs.GlobalWorkerOptions.workerSrc = new URL('../../../node_modules/pdfjs-dist/build/pdf.worker.mjs', import.meta.url).href;
  return pdfjs;
}

const prefs = { modo: localStorage.getItem('lector.modo') || 'original', zoom: +(localStorage.getItem('lector.zoom') || 1) };

export function montar(panel, ctx, params = {}) {
  const L = { panel, ctx, vivo: true, doc: null, ruta: null, datos: null, temario: null, observador: null, tam: 17, filtro: '' };
  const limpiar = () => { L.vivo = false; L.observador?.disconnect(); L.doc?.destroy?.(); quitarBarraSeleccion(); document.querySelector('.panel-lateral')?.remove(); document.removeEventListener('selectionchange', L.alSeleccionar); };
  L.alSeleccionar = debounce(() => seleccion(L), 180);
  document.addEventListener('selectionchange', L.alSeleccionar);
  cargarIndice(L, params);
  return limpiar;
}

async function cargarIndice(L, params) {
  L.panel.innerHTML = cargando('Ordenando tus apuntes…');
  try { L.temario = await L.ctx.llamar('temario'); } catch (e) { error(e.message); return; }
  if (!L.vivo) return;
  L.tam = L.temario.tam;
  if (!L.temario.temas.length) {
    L.panel.innerHTML = vacio({ icono: 'carpeta', titulo: 'No hay apuntes todavía', texto: 'Copia tus apuntes en la carpeta Temario de la asignatura y vuelve a abrir el profesor.', accion: `<button class="btn primario" data-a="carpeta">${icono('carpeta')}Abrir carpeta Temario</button>` });
    L.panel.onclick = async () => { const c = await window.uni.curso.carpetas(L.ctx.asignatura); window.uni.sistema.abrir(c.temario); };
    return;
  }
  L.panel.innerHTML = `<div class="lector">
    <aside class="lector-indice tarjeta">
      <div class="fila"><b style="flex:1">Documentos</b><span class="chip" data-consejo="Documentos leídos">${L.temario.leidos}/${L.temario.total}</span></div>
      <div class="barra-prog fina" style="--p:${(100 * L.temario.leidos) / Math.max(1, L.temario.total)}%;margin:8px 0 10px;--c:var(--verde)"><i></i></div>
      <div class="buscar-caja"><span>${icono('buscar')}</span><input class="entrada" id="filtro-doc" placeholder="Filtrar…"></div>
      <div class="indice-lista" id="indice-lista"></div>
    </aside>
    <section class="lector-vista tarjeta" id="lector-vista">${vacio({ icono: 'documento', titulo: 'Elige un documento', texto: 'Tus apuntes, ordenados por temas. Selecciona texto para que te lo explique o para hacer un test de ese trozo.' })}</section>
  </div>`;
  pintarIndice(L);
  L.panel.querySelector('#filtro-doc').oninput = (e) => { L.filtro = e.target.value; pintarIndice(L); };
  L.panel.querySelector('#indice-lista').onclick = (e) => { const b = e.target.closest('[data-ruta]'); if (b) abrir(L, b.dataset.ruta); };
  const ruta = params.ruta || (L.temario.ultimo && L.temario.temas.some((t) => t.ruta === L.temario.ultimo) ? L.temario.ultimo : null);
  if (ruta) abrir(L, ruta, params.ubicacion);
}

function pintarIndice(L) {
  const caja = L.panel.querySelector('#indice-lista');
  let grupo = null;
  const q = L.filtro.trim().toLowerCase();
  caja.innerHTML = L.temario.temas.filter((t) => !q || t.tema.toLowerCase().includes(q) || (t.grupo || '').toLowerCase().includes(q)).map((t) => {
    const cab = t.grupo !== grupo ? `<div class="grupo-titulo">${esc((grupo = t.grupo) || '')}</div>` : '';
    const estado = t.leido ? 'leido' : t.posicion > 0.02 ? 'empezado' : '';
    return `${cab}<button class="doc-item ${t.ruta === L.ruta ? 'activo' : ''} ${estado}" data-ruta="${esc(t.ruta)}" ${t.error && !t.legibles ? `data-consejo="${esc(t.error)}"` : ''}>
      <span class="doc-estado">${t.leido ? icono('check') : `<svg viewBox="0 0 20 20" class="mini-anillo"><circle cx="10" cy="10" r="7.5"/><circle cx="10" cy="10" r="7.5" style="stroke-dasharray:${47 * t.posicion} 47"/></svg>`}</span>
      <span class="doc-txt"><b class="recorte">${esc(t.tema)}</b><span class="muy-tenue">${t.formato.toUpperCase()} · ${plural(t.paginas, 'página', 'páginas')}${t.error && !t.legibles ? ' · sin texto' : ''}</span></span></button>`;
  }).join('');
}

async function abrir(L, ruta, ubicacion = null) {
  L.observador?.disconnect();
  if (L.doc) { try { L.doc.destroy(); } catch {} L.doc = null; }
  L.ruta = ruta;
  pintarIndice(L);
  const vista = L.panel.querySelector('#lector-vista');
  vista.innerHTML = cargando('Abriendo…');
  let d;
  try { d = await L.ctx.llamar('leer', ruta); } catch (e) { error(e.message); return; }
  if (!L.vivo || L.ruta !== ruta) return;
  L.datos = d;
  const modo = d.visual && prefs.modo === 'original' ? 'original' : (d.paginas.length ? 'texto' : 'original');
  vista.innerHTML = `<div class="lector-barra">
      <div style="min-width:0;flex:1 1 220px"><span class="muy-tenue peq-txt">${esc(d.grupo || '')}</span><h3 class="recorte">${esc(d.tema)}</h3></div>
      <span class="muy-tenue peq-txt num" id="pagina-actual"></span>
      ${d.visual && d.paginas.length ? `<div class="grupo-btn"><button data-modo="original" class="${modo === 'original' ? 'activo' : ''}">Original</button><button data-modo="texto" class="${modo === 'texto' ? 'activo' : ''}">Texto</button></div>` : ''}
      <div class="grupo-btn"><button data-a="menos" aria-label="Reducir">${icono('menos')}</button><button data-a="mas" aria-label="Ampliar">${icono('mas')}</button></div>
      <button class="btn peq ${d.leido ? 'suave' : ''}" data-a="leido">${icono('check')}${d.leido ? 'Leído' : 'Marcar leído'}</button>
      <button class="btn peq" data-a="test" data-consejo="Test de la página que estás viendo">${icono('check')}Test</button>
      <button class="btn icono peq fantasma" data-a="resumen" data-consejo="Resumen del tema">${icono('lista')}</button>
      <button class="btn icono peq fantasma" data-a="abrir" data-consejo="Abrir con el programa de Windows">${icono('ampliar')}</button>
    </div>
    <div class="barra-prog fina lector-progreso"><i id="lector-progreso"></i></div>
    <div class="lector-contenido" id="lector-contenido"></div>
    ${P.parametros.volver ? `<button class="btn primario volver-flotante" data-a="volver">${icono('izq')}Volver al test</button>` : ''}`;
  vista.onclick = (e) => accion(L, e);
  const cont = vista.querySelector('#lector-contenido');
  cont.onscroll = debounce(() => guardarPosicion(L), 400);
  cont.addEventListener('scroll', () => progreso(L), { passive: true });
  if (modo === 'original') await pintarPdf(L, ubicacion); else pintarTexto(L, ubicacion);
  if (!ubicacion && d.posicion > 0.01 && d.posicion < 0.99) {
    requestAnimationFrame(() => { cont.scrollTop = d.posicion * (cont.scrollHeight - cont.clientHeight); });
    if (d.posicion > 0.05) avisar('Te llevo a donde lo dejaste.', { duracion: 1800 });
  }
  L.ctx.decir(`«${esc(d.tema)}»: ${d.minutos ? `unos ${d.minutos} minutos de lectura` : 'documento'}. ${L.ctx.ia.disponible ? 'Selecciona cualquier trozo y te lo explico o te pregunto sobre él.' : 'Selecciona cualquier trozo y te hago un test sobre él.'}`);
}

function numeroPagina(ubicacion) { const m = /(\d+)/.exec(ubicacion || ''); return m ? +m[1] : 1; }

async function pintarPdf(L, ubicacion) {
  const cont = L.panel.querySelector('#lector-contenido');
  cont.className = 'lector-contenido pdf';
  cont.innerHTML = cargando('Dibujando páginas…');
  let lib, bytes;
  try { lib = await cargarPdfjs(); bytes = await window.uni.archivo.leer(L.datos.archivo); } catch (e) { cont.innerHTML = vacio({ icono: 'alerta', titulo: 'No puedo abrir el PDF', texto: esc(e.message) }); return; }
  if (!L.vivo) return;
  const doc = await lib.getDocument({ data: bytes, isEvalSupported: false }).promise;
  L.doc = doc;
  const primera = await doc.getPage(1);
  const base = primera.getViewport({ scale: 1 });
  const ancho = Math.min(cont.clientWidth - 48, 980) * prefs.zoom;
  const escala = ancho / base.width;
  cont.innerHTML = '';
  for (let i = 1; i <= doc.numPages; i++) {
    const p = document.createElement('div');
    p.className = 'pagina-pdf';
    p.dataset.pagina = i;
    p.style.width = `${ancho}px`;
    p.style.height = `${base.height * escala}px`;
    p.innerHTML = `<span class="num-pag">${i}</span>`;
    cont.appendChild(p);
  }
  const dibujar = async (div) => {
    if (div.dataset.hecho) return;
    div.dataset.hecho = '1';
    const pag = await doc.getPage(+div.dataset.pagina);
    if (!L.vivo || L.doc !== doc) return;
    const vp = pag.getViewport({ scale: escala });
    const dpr = window.devicePixelRatio || 1;
    const lienzo = document.createElement('canvas');
    lienzo.width = Math.floor(vp.width * dpr);
    lienzo.height = Math.floor(vp.height * dpr);
    lienzo.style.width = `${vp.width}px`;
    lienzo.style.height = `${vp.height}px`;
    div.appendChild(lienzo);
    await pag.render({ canvasContext: lienzo.getContext('2d'), viewport: vp, transform: dpr !== 1 ? [dpr, 0, 0, dpr, 0, 0] : null }).promise;
    try {
      const capa = document.createElement('div');
      capa.className = 'textLayer';
      div.style.setProperty('--scale-factor', vp.scale);
      div.appendChild(capa);
      const tl = new lib.TextLayer({ textContentSource: pag.streamTextContent(), container: capa, viewport: vp });
      await tl.render();
    } catch {}
  };
  L.observador = new IntersectionObserver((entradas) => entradas.forEach((en) => { if (en.isIntersecting) dibujar(en.target); }), { root: cont, rootMargin: '600px 0px' });
  cont.querySelectorAll('.pagina-pdf').forEach((p) => L.observador.observe(p));
  if (ubicacion) {
    const destino = cont.querySelector(`[data-pagina="${limitar(numeroPagina(ubicacion), 1, doc.numPages)}"]`);
    if (destino) requestAnimationFrame(() => { cont.scrollTop = destino.offsetTop - 16; destino.classList.add('resaltada'); });
  }
  progreso(L);
}

function pintarTexto(L, ubicacion) {
  const cont = L.panel.querySelector('#lector-contenido');
  cont.className = 'lector-contenido texto';
  cont.style.setProperty('--tam-lectura', `${L.tam}px`);
  if (!L.datos.paginas.length) { cont.innerHTML = vacio({ icono: 'alerta', titulo: 'Sin texto legible', texto: 'Este documento no tiene texto que se pueda leer (¿es un PDF escaneado?). Ábrelo con su programa.' }); return; }
  cont.innerHTML = `<article class="texto-lectura">${L.datos.paginas.map((p) => `<section data-ubicacion="${esc(p.ubicacion)}"><span class="ubic">${esc(p.ubicacion)}</span>${p.texto.split(/\n+/).map((l) => `<p>${esc(l)}</p>`).join('')}</section>`).join('')}</article>`;
  if (ubicacion) {
    const s = [...cont.querySelectorAll('section')].find((x) => x.dataset.ubicacion === ubicacion) || [...cont.querySelectorAll('section')].find((x) => numeroPagina(x.dataset.ubicacion) === numeroPagina(ubicacion));
    if (s) requestAnimationFrame(() => { cont.scrollTop = s.offsetTop - 16; s.classList.add('resaltada'); });
  }
  progreso(L);
}

function paginaVisible(L) {
  const cont = L.panel.querySelector('#lector-contenido');
  if (!cont) return null;
  const items = [...cont.querySelectorAll('.pagina-pdf, section[data-ubicacion]')];
  const centro = cont.scrollTop + cont.clientHeight / 3;
  let actual = items[0];
  for (const it of items) { if (it.offsetTop <= centro) actual = it; else break; }
  return actual;
}

function progreso(L) {
  const cont = L.panel.querySelector('#lector-contenido');
  if (!cont) return;
  const max = cont.scrollHeight - cont.clientHeight;
  const p = max > 0 ? cont.scrollTop / max : 1;
  L.panel.querySelector('#lector-progreso')?.parentElement.style.setProperty('--p', `${Math.round(p * 100)}%`);
  const v = paginaVisible(L);
  const etq = L.panel.querySelector('#pagina-actual');
  if (etq && v) etq.textContent = v.dataset.pagina ? `pág. ${v.dataset.pagina} de ${L.doc ? L.doc.numPages : '?'}` : v.dataset.ubicacion;
}

async function guardarPosicion(L) {
  const cont = L.panel.querySelector('#lector-contenido');
  if (!cont || !L.ruta) return;
  const max = cont.scrollHeight - cont.clientHeight;
  const p = max > 0 ? cont.scrollTop / max : 1;
  try { await L.ctx.llamar('posicionLectura', L.ruta, p); } catch {}
  const t = L.temario.temas.find((x) => x.ruta === L.ruta);
  if (t) { t.posicion = p; }
  if (p > 0.97 && L.datos && !L.datos.leido) {
    avisar('Has llegado al final. ¿Lo marco como leído?', { accion: 'Marcar leído', alPulsar: () => marcarLeido(L, true) });
    L.datos.leido = 'preguntado';
  }
}

async function marcarLeido(L, leido) {
  try {
    const r = await L.ctx.llamar('marcarLeido', L.ruta, leido);
    L.datos.leido = leido;
    const t = L.temario.temas.find((x) => x.ruta === L.ruta);
    if (t) t.leido = leido;
    L.temario.leidos = r.leidos;
    const b = L.panel.querySelector('[data-a="leido"]');
    if (b) { b.classList.toggle('suave', leido); b.innerHTML = `${icono('check')}${leido ? 'Leído' : 'Marcar leído'}`; }
    const chip = L.panel.querySelector('.lector-indice .chip');
    if (chip) chip.textContent = `${r.leidos}/${L.temario.total}`;
    L.panel.querySelector('.lector-indice .barra-prog')?.style.setProperty('--p', `${(100 * r.leidos) / Math.max(1, L.temario.total)}%`);
    pintarIndice(L);
    if (leido) { exito('Marcado como leído.', { accion: 'Hacer un test', alPulsar: () => L.ctx.ir('test', { rapido: true, temas: [L.ruta] }) }); L.ctx.avatar.poner('contento', 1500); }
  } catch (e) { error(e.message); }
}

async function accion(L, e) {
  const m = e.target.closest('[data-modo]');
  if (m) {
    prefs.modo = m.dataset.modo;
    localStorage.setItem('lector.modo', prefs.modo);
    L.panel.querySelectorAll('[data-modo]').forEach((x) => x.classList.toggle('activo', x === m));
    const v = paginaVisible(L);
    const ubic = v ? (v.dataset.pagina ? `pág. ${v.dataset.pagina}` : v.dataset.ubicacion) : null;
    L.observador?.disconnect();
    if (prefs.modo === 'original') await pintarPdf(L, ubic); else pintarTexto(L, ubic);
    return;
  }
  const b = e.target.closest('[data-a]');
  if (!b) return;
  const a = b.dataset.a;
  if (a === 'leido') marcarLeido(L, !(L.datos.leido === true));
  if (a === 'abrir') { const r = await window.uni.sistema.abrir(L.datos.archivo); if (r.error) error(r.error); }
  if (a === 'resumen') L.ctx.ir('resumenes', { ruta: L.ruta });
  if (a === 'volver') { const v = P.parametros.volver; L.ctx.ir(v.seccion, v.parametros); }
  if (a === 'test') {
    const v = paginaVisible(L);
    const ubic = v ? (v.dataset.pagina ? (L.datos.paginas.find((p) => numeroPagina(p.ubicacion) === +v.dataset.pagina) || {}).ubicacion : v.dataset.ubicacion) : null;
    L.ctx.ir('test', ubic ? { rapido: true, temas: [L.ruta], paginas: [ubic] } : { rapido: true, temas: [L.ruta] });
  }
  if (a === 'mas' || a === 'menos') {
    const cont = L.panel.querySelector('#lector-contenido');
    if (cont.classList.contains('texto')) {
      L.tam = limitar(L.tam + (a === 'mas' ? 2 : -2), 14, 34);
      cont.style.setProperty('--tam-lectura', `${L.tam}px`);
      L.ctx.llamar('tamLectura', L.tam).catch(() => {});
    } else {
      prefs.zoom = limitar(Math.round((prefs.zoom + (a === 'mas' ? 0.15 : -0.15)) * 100) / 100, 0.55, 2.2);
      localStorage.setItem('lector.zoom', prefs.zoom);
      const v = paginaVisible(L);
      L.observador?.disconnect();
      await pintarPdf(L, v && v.dataset.pagina ? `pág. ${v.dataset.pagina}` : null);
    }
  }
}

// --------------------------------------------------------- selección de texto
function quitarBarraSeleccion() { document.querySelector('.barra-seleccion')?.remove(); }

function seleccion(L) {
  if (!L.vivo) return;
  const sel = window.getSelection();
  const texto = sel ? sel.toString().trim() : '';
  const cont = L.panel.querySelector('#lector-contenido');
  if (!texto || texto.length < 12 || !cont || !sel.rangeCount || !cont.contains(sel.anchorNode)) { quitarBarraSeleccion(); return; }
  const r = sel.getRangeAt(0).getBoundingClientRect();
  quitarBarraSeleccion();
  const barra = document.createElement('div');
  barra.className = 'barra-seleccion tarjeta flotante';
  const ia = L.ctx.ia.disponible;
  barra.innerHTML = `${ia ? `<button class="btn peq fantasma" data-s="explicar">${icono('chat')}Explícame esto</button>` : ''}<button class="btn peq fantasma" data-s="test">${icono('check')}Test de este trozo</button><button class="btn peq fantasma" data-s="copiar">${icono('copiar')}</button>`;
  document.body.appendChild(barra);
  const z = parseFloat(getComputedStyle(document.body).zoom) || 1;
  const bw = barra.getBoundingClientRect().width;
  barra.style.left = `${limitar((r.left + r.width / 2) * z - bw / 2, 8, innerWidth - bw - 8)}px`;
  barra.style.top = `${Math.max(8, r.top * z - 48)}px`;
  barra.onmousedown = (e) => e.preventDefault();
  barra.onclick = (e) => {
    const b = e.target.closest('[data-s]');
    if (!b) return;
    quitarBarraSeleccion();
    const recorte = texto.slice(0, 1600);
    if (b.dataset.s === 'explicar') abrirPanelExplicar(L.ctx, { contexto: { pregunta: recorte }, titulo: 'Explícame esto', primera: 'Explícame este fragmento de forma sencilla.' });
    if (b.dataset.s === 'test') L.ctx.ir('test', { rapido: true, temas: [L.ruta], texto: recorte });
    if (b.dataset.s === 'copiar') { navigator.clipboard.writeText(texto); avisar('Copiado.', { duracion: 1200 }); }
  };
}
