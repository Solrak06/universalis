// Conversación con el profesor (solo con IA). Se usa en Dudas y como panel «Explícamelo».
import { icono } from '../iconos.js';
import { esc, markdown } from '../util.js';
import { error } from '../ui.js';
import { llamar, escuchar, nuevoId } from './api.js';

export function crearChat(caja, ctx, { contexto = {}, etiqueta = '', historialInicial = [], sugerencias = [], compacto = false, alAbrirFuente = null, placeholder = 'Escribe tu duda…' } = {}) {
  const turnos = historialInicial.map((t) => ({ pregunta: t.pregunta, respuesta: t.respuesta, fuentes: t.fuentes || [] }));
  let enCurso = null;
  caja.classList.add('chat');
  if (compacto) caja.classList.add('compacto');
  caja.innerHTML = `<div class="chat-mensajes"></div>
    <div class="chat-sugerencias"></div>
    <form class="chat-entrada"><textarea class="entrada" rows="1" placeholder="${esc(placeholder)}"></textarea><button class="btn primario icono" type="submit" aria-label="Enviar">${icono('enviar')}</button></form>`;
  const lista = caja.querySelector('.chat-mensajes');
  const area = caja.querySelector('textarea');
  const form = caja.querySelector('form');
  const sug = caja.querySelector('.chat-sugerencias');

  const fuentesHtml = (f) => (f && f.length ? `<div class="chat-fuentes">${f.map((x, i) => `<button class="chip boton" data-fuente="${i}">${icono('documento')}${esc(x.titulo)}</button>`).join('')}</div>` : '');
  const pintar = () => {
    lista.innerHTML = turnos.length ? turnos.map((t, i) => `<div class="msg yo"><div class="burbuja">${esc(t.pregunta)}</div></div>
      <div class="msg prof" data-turno="${i}"><div class="burbuja md ${t.pendiente ? 'cursor-escritura' : ''}">${t.respuesta ? markdown(t.respuesta) : t.pendiente ? '<span class="pensando-puntos"><i></i><i></i><i></i></span>' : ''}</div>${t.pendiente ? '' : fuentesHtml(t.fuentes)}</div>`).join('')
      : `<div class="chat-vacio">${icono('chat')}<p>${compacto ? 'Pregúntame lo que no entiendas de esta pregunta.' : 'Pregúntame cualquier cosa de tus apuntes. Respondo con lo que dice tu temario y te digo de dónde lo saco.'}</p></div>`;
    lista.scrollTop = lista.scrollHeight;
    sug.innerHTML = !turnos.length && sugerencias.length ? sugerencias.map((s) => `<button class="chip boton" data-sug="${esc(s)}">${esc(s)}</button>`).join('') : '';
  };
  pintar();

  const quitar = escuchar((e) => {
    if (e.evento !== 'duda' || !enCurso || e.id !== enCurso.id) return;
    enCurso.turno.respuesta = e.texto;
    const b = lista.querySelector(`[data-turno="${turnos.indexOf(enCurso.turno)}"] .burbuja`);
    if (b) { b.innerHTML = markdown(e.texto); lista.scrollTop = lista.scrollHeight; }
    ctx.avatar.poner('hablando');
  });

  async function enviar(texto) {
    texto = String(texto || '').trim();
    if (!texto || enCurso) return;
    const turno = { pregunta: texto, respuesta: '', pendiente: true, fuentes: [] };
    const historial = turnos.filter((t) => !t.pendiente && t.respuesta).slice(-2).map((t) => ({ pregunta: t.pregunta, respuesta: t.respuesta }));
    turnos.push(turno);
    area.value = '';
    area.style.height = '';
    const id = nuevoId('duda');
    enCurso = { id, turno };
    pintar();
    ctx.avatar.poner('pensando');
    form.querySelector('button').innerHTML = icono('stop');
    form.querySelector('button').classList.remove('primario');
    try {
      const r = await llamar('duda', { texto, id, historial, etiqueta, ...contexto });
      turno.respuesta = r.respuesta;
      turno.fuentes = r.fuentes || [];
      ctx.avatar.poner('contento', 1800);
    } catch (e) {
      turno.respuesta = `*${e.message}*`;
      ctx.avatar.poner('animando', 1800);
    }
    turno.pendiente = false;
    enCurso = null;
    form.querySelector('button').innerHTML = icono('enviar');
    form.querySelector('button').classList.add('primario');
    pintar();
    area.focus();
  }

  form.onsubmit = (e) => {
    e.preventDefault();
    if (enCurso) { llamar('cancelar', enCurso.id).catch(() => {}); return; }
    enviar(area.value);
  };
  area.addEventListener('keydown', (e) => { if (e.key === 'Enter' && !e.shiftKey) { e.preventDefault(); form.requestSubmit(); } e.stopPropagation(); });
  area.addEventListener('input', () => { area.style.height = ''; area.style.height = `${Math.min(160, area.scrollHeight)}px`; });
  caja.addEventListener('click', (e) => {
    const s = e.target.closest('[data-sug]');
    if (s) { enviar(s.dataset.sug); return; }
    const f = e.target.closest('[data-fuente]');
    if (f) {
      const t = turnos[+f.closest('[data-turno]').dataset.turno];
      const fuente = t.fuentes[+f.dataset.fuente];
      if (alAbrirFuente) alAbrirFuente(fuente); else ctx.ir('temario', { ruta: fuente.ruta, ubicacion: fuente.ubicacion });
    }
  });

  return {
    enviar, enfocar: () => area.focus(),
    limpiar: () => { quitar(); if (enCurso) llamar('cancelar', enCurso.id).catch(() => {}); },
    vaciar: () => { turnos.length = 0; pintar(); },
    get turnos() { return turnos; },
  };
}

export function abrirPanelExplicar(ctx, { contexto, titulo = 'Explícamelo', primera = '' }) {
  document.querySelector('.panel-lateral')?.remove();
  const panel = document.createElement('aside');
  panel.className = 'panel-lateral tarjeta flotante cristal';
  panel.innerHTML = `<div class="fila panel-cab"><span class="icono-burbuja">${icono('chat')}</span><h3 style="flex:1">${esc(titulo)}</h3><button class="btn icono fantasma" data-cerrar aria-label="Cerrar">${icono('x')}</button></div><div class="panel-chat"></div>`;
  document.getElementById('vista').appendChild(panel);
  const chat = crearChat(panel.querySelector('.panel-chat'), ctx, { contexto, compacto: true, etiqueta: titulo,
    sugerencias: ['¿Por qué es esa la respuesta correcta?', 'Explícamelo con un ejemplo', '¿En qué se diferencian las opciones?'] });
  const cerrar = () => { chat.limpiar(); panel.classList.add('saliendo'); setTimeout(() => panel.remove(), 200); document.removeEventListener('keydown', esc_); };
  const esc_ = (e) => { if (e.key === 'Escape') cerrar(); };
  document.addEventListener('keydown', esc_);
  panel.querySelector('[data-cerrar]').onclick = cerrar;
  if (primera) chat.enviar(primera); else chat.enfocar();
  return { cerrar, chat };
}
