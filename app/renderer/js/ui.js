// Piezas de interfaz compartidas: avisos, diálogos, confirmaciones y consejos emergentes.
import { icono } from './iconos.js';
import { esc, $ } from './util.js';

// ------------------------------------------------------------------ avisos
export function avisar(texto, { tipo = 'info', accion = null, alPulsar = null, duracion = 4200 } = {}) {
  const caja = document.getElementById('avisos');
  const el = document.createElement('div');
  el.className = `aviso ${tipo}`;
  const ic = { exito: 'check', error: 'alerta', atencion: 'alerta', info: 'info' }[tipo] || 'info';
  el.innerHTML = `<span class="icono-burbuja">${icono(ic)}</span><p>${esc(texto)}</p>${accion ? `<button class="btn peq suave">${esc(accion)}</button>` : ''}<button class="btn icono peq fantasma" aria-label="Cerrar">${icono('x')}</button>`;
  caja.appendChild(el);
  while (caja.children.length > 4) caja.firstElementChild.remove();
  let quitado = false;
  const quitar = () => { if (quitado) return; quitado = true; el.classList.add('saliendo'); setTimeout(() => el.remove(), 260); };
  const botones = el.querySelectorAll('button');
  if (accion) botones[0].onclick = () => { quitar(); alPulsar && alPulsar(); };
  botones[botones.length - 1].onclick = quitar;
  let t = setTimeout(quitar, tipo === 'error' ? Math.max(duracion, 7000) : duracion);
  el.onmouseenter = () => clearTimeout(t);
  el.onmouseleave = () => { t = setTimeout(quitar, 2000); };
  return quitar;
}
export const error = (texto) => avisar(texto, { tipo: 'error' });
export const exito = (texto, extra = {}) => avisar(texto, { tipo: 'exito', ...extra });

// ----------------------------------------------------------------- diálogos
const pila = [];
export function abrirDialogo({ titulo = '', icono: ic = '', cuerpo = '', pie = '', clase = '', alAbrir = null, alCerrar = null, cerrarFuera = true }) {
  const capa = document.getElementById('capa-dialogos');
  const velo = document.createElement('div');
  velo.className = 'velo';
  velo.innerHTML = `<div class="dialogo ${clase}" role="dialog" aria-modal="true" aria-label="${esc(titulo)}">
    ${titulo ? `<div class="dialogo-cab">${ic ? `<span class="icono-burbuja">${icono(ic)}</span>` : ''}<h2>${esc(titulo)}</h2><button class="btn icono fantasma" data-cerrar aria-label="Cerrar">${icono('x')}</button></div>` : ''}
    <div class="dialogo-cuerpo">${cuerpo}</div>${pie ? `<div class="dialogo-pie">${pie}</div>` : ''}</div>`;
  capa.appendChild(velo);
  const anterior = document.activeElement;
  const d = { velo, caja: velo.firstElementChild, cerrado: false };
  d.cerrar = (valor) => {
    if (d.cerrado) return; d.cerrado = true;
    pila.splice(pila.indexOf(d), 1);
    velo.classList.add('saliendo');
    setTimeout(() => velo.remove(), 150);
    if (anterior && anterior.focus) anterior.focus();
    alCerrar && alCerrar(valor);
  };
  velo.addEventListener('mousedown', (e) => { if (e.target === velo && cerrarFuera) d.cerrar(null); });
  velo.querySelectorAll('[data-cerrar]').forEach((b) => b.addEventListener('click', () => d.cerrar(null)));
  pila.push(d);
  alAbrir && alAbrir(d);
  setTimeout(() => {
    const foco = velo.querySelector('[autofocus]') || velo.querySelector('input:not([type=hidden]), textarea, select') || velo.querySelector('.dialogo-pie .primario');
    foco && foco.focus();
  }, 30);
  return d;
}
export const hayDialogo = () => pila.length > 0;
export function cerrarDialogoSuperior() { const d = pila[pila.length - 1]; if (d) { d.cerrar(null); return true; } return false; }

export function confirmar(texto, { titulo = '¿Seguro?', aceptar = 'Aceptar', peligro = false, detalle = '' } = {}) {
  return new Promise((resolver) => {
    const d = abrirDialogo({
      titulo, icono: peligro ? 'alerta' : 'ayuda',
      cuerpo: `<p>${esc(texto)}</p>${detalle ? `<p class="tenue peq-txt" style="margin-top:8px">${esc(detalle)}</p>` : ''}`,
      pie: `<button class="btn" data-cerrar>Cancelar</button><button class="btn ${peligro ? 'peligro' : 'primario'}" data-ok>${esc(aceptar)}</button>`,
      alCerrar: (v) => resolver(v === true),
    });
    d.caja.querySelector('[data-ok]').onclick = () => d.cerrar(true);
    d.caja.querySelector('[data-ok]').focus();
  });
}

// Formulario genérico. campos: [{id, etiqueta, tipo, valor, opciones, ayuda, ancho, requerido, min, max, paso}]
export function formulario({ titulo, icono: ic, campos, aceptar = 'Guardar', validar = null, clase = '', extraPie = '' }) {
  return new Promise((resolver) => {
    const html = campos.map((c) => {
      const id = `f-${c.id}`;
      const v = c.valor ?? '';
      let control;
      if (c.tipo === 'select') control = `<select class="entrada" id="${id}">${c.opciones.map((o) => `<option value="${esc(o[0])}" ${String(o[0]) === String(v) ? 'selected' : ''}>${esc(o[1])}</option>`).join('')}</select>`;
      else if (c.tipo === 'textarea') control = `<textarea class="entrada" id="${id}" placeholder="${esc(c.placeholder || '')}">${esc(v)}</textarea>`;
      else if (c.tipo === 'interruptor') control = `<label class="fila"><span class="interruptor"><input type="checkbox" id="${id}" ${v ? 'checked' : ''}><i></i></span><span class="tenue">${esc(c.texto || '')}</span></label>`;
      else if (c.tipo === 'dias') control = `<div class="grupo-btn" id="${id}" data-dias="${esc(v)}">${'LMXJVSD'.split('').map((l) => `<button type="button" data-l="${l}" class="${String(v).includes(l) ? 'activo' : ''}">${l}</button>`).join('')}</div>`;
      else if (c.tipo === 'color') control = `<div class="fila envolver" id="${id}" data-color="${esc(v)}">${c.opciones.map((col) => `<button type="button" class="muestra-color ${col === v ? 'activo' : ''}" data-c="${col}" style="--c:${col}" aria-label="${col}"></button>`).join('')}<input type="color" class="entrada" value="${esc(v || '#6366f1')}" title="Otro color"></div>`;
      else control = `<input class="entrada" id="${id}" type="${c.tipo || 'text'}" value="${esc(v)}" placeholder="${esc(c.placeholder || '')}" ${c.min !== undefined ? `min="${c.min}"` : ''} ${c.max !== undefined ? `max="${c.max}"` : ''} ${c.paso ? `step="${c.paso}"` : ''} ${c.autofocus ? 'autofocus' : ''}>`;
      return `<div class="campo ${c.ancho ? 'ancho' : ''}"><label for="${id}">${esc(c.etiqueta)}${c.requerido ? ' <span style="color:var(--rojo)">*</span>' : ''}</label>${control}${c.ayuda ? `<span class="ayuda">${esc(c.ayuda)}</span>` : ''}</div>`;
    }).join('');
    const d = abrirDialogo({
      titulo, icono: ic, clase,
      cuerpo: `<form class="form-rejilla" novalidate>${html}<p class="error-form ancho" style="color:var(--rojo);font-size:.88em;min-height:1em"></p></form>`,
      pie: `${extraPie}<button class="btn" data-cerrar>Cancelar</button><button class="btn primario" data-ok>${esc(aceptar)}</button>`,
      alCerrar: (v) => resolver(v || null),
    });
    const caja = d.caja;
    caja.querySelectorAll('[data-dias] button').forEach((b) => b.onclick = () => b.classList.toggle('activo'));
    caja.querySelectorAll('[data-color]').forEach((g) => {
      const marcar = (col) => { g.dataset.color = col; g.querySelectorAll('.muestra-color').forEach((m) => m.classList.toggle('activo', m.dataset.c === col)); g.querySelector('input').value = col; };
      g.querySelectorAll('.muestra-color').forEach((m) => m.onclick = () => marcar(m.dataset.c));
      g.querySelector('input').oninput = (e) => marcar(e.target.value);
    });
    const leer = () => {
      const r = {};
      for (const c of campos) {
        const el = caja.querySelector(`#f-${c.id}`);
        if (c.tipo === 'interruptor') r[c.id] = el.checked;
        else if (c.tipo === 'dias') r[c.id] = [...el.querySelectorAll('button.activo')].map((b) => b.dataset.l).join('');
        else if (c.tipo === 'color') r[c.id] = el.dataset.color;
        else if (c.tipo === 'number') r[c.id] = el.value === '' ? null : Number(String(el.value).replace(',', '.'));
        else r[c.id] = el.value.trim();
      }
      return r;
    };
    const enviar = (e) => {
      e && e.preventDefault();
      caja.querySelectorAll('.entrada.error').forEach((x) => x.classList.remove('error'));
      const r = leer();
      for (const c of campos) {
        if (c.requerido && (r[c.id] === '' || r[c.id] === null)) { caja.querySelector(`#f-${c.id}`).classList.add('error'); caja.querySelector('.error-form').textContent = `Falta «${c.etiqueta}».`; return; }
      }
      const fallo = validar && validar(r);
      if (fallo) { caja.querySelector('.error-form').textContent = typeof fallo === 'string' ? fallo : fallo.texto; if (fallo.campo) caja.querySelector(`#f-${fallo.campo}`)?.classList.add('error'); return; }
      d.cerrar(r);
    };
    caja.querySelector('[data-ok]').onclick = enviar;
    caja.querySelector('form').onsubmit = enviar;
    caja.querySelectorAll('input').forEach((i) => i.addEventListener('keydown', (e) => { if (e.key === 'Enter') enviar(e); }));
    d.form = caja;
  });
}

// ------------------------------------------------------------------ consejos
let consejo = null;
export function activarConsejos() {
  document.addEventListener('mouseover', (e) => {
    const el = e.target.closest('[data-consejo]');
    if (!el) { if (consejo) { consejo.remove(); consejo = null; } return; }
    if (consejo && consejo.dueño === el) return;
    if (consejo) consejo.remove();
    consejo = document.createElement('div');
    consejo.className = 'consejo';
    consejo.dueño = el;
    consejo.textContent = el.dataset.consejo;
    document.body.appendChild(consejo);
    const r = el.getBoundingClientRect();
    const escala = parseFloat(getComputedStyle(document.body).zoom) || 1;
    const c = consejo.getBoundingClientRect();
    let x = (r.left + r.width / 2) * escala - c.width / 2;
    let y = r.top * escala - c.height - 8;
    if (y < 4) y = r.bottom * escala + 8;
    x = Math.max(6, Math.min(innerWidth - c.width - 6, x));
    consejo.style.left = `${x}px`;
    consejo.style.top = `${y}px`;
  });
  document.addEventListener('mousedown', () => { if (consejo) { consejo.remove(); consejo = null; } });
}

export function animarNumero(el, hasta, { decimales = 0, duracion = 700, sufijo = '' } = {}) {
  if (!el) return;
  const inicio = performance.now();
  const desde = 0;
  const paso = (t) => {
    const k = Math.min(1, (t - inicio) / duracion);
    const e = 1 - (1 - k) ** 3;
    el.textContent = (desde + (hasta - desde) * e).toLocaleString('es-ES', { minimumFractionDigits: decimales, maximumFractionDigits: decimales }) + sufijo;
    if (k < 1) requestAnimationFrame(paso);
  };
  requestAnimationFrame(paso);
}

export function cargando(texto = 'Cargando…') {
  return `<div class="vacio"><div class="cargando-linea" style="width:180px"></div><p class="tenue">${esc(texto)}</p></div>`;
}

export function vacio({ icono: ic = 'info', titulo, texto = '', accion = '' }) {
  return `<div class="vacio"><div class="icono-grande">${icono(ic)}</div><h3>${esc(titulo)}</h3>${texto ? `<p>${texto}</p>` : ''}${accion}</div>`;
}

export function enfocar(sel) { const el = $(sel); el && el.focus(); }
