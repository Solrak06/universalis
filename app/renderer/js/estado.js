// Estado de la aplicación: el curso (asignaturas.json), guardado y deshacer.
import { avisar, error } from './ui.js';

export const estado = {
  curso: null,
  info: null,
  resumenEstudio: {},
  minutos: { hoy: 0, semana: 0, dias: {} },
  vista: 'inicio',
  parametros: {},
  oscuroSistema: true,
};

const oyentes = new Set();
export const alCambiar = (fn) => { oyentes.add(fn); return () => oyentes.delete(fn); };
const avisarCambio = (motivo) => oyentes.forEach((fn) => { try { fn(motivo); } catch (e) { console.error(e); } });

let temporizador = null;
let guardando = Promise.resolve();
export function guardar(motivo = 'cambio') {
  clearTimeout(temporizador);
  temporizador = setTimeout(() => {
    guardando = guardando.then(() => window.uni.curso.guardar(estado.curso))
      .then((r) => { estado.curso.guardadoEl = r.guardadoEl; })
      .catch((e) => error(`No he podido guardar: ${e.message}`));
  }, 250);
  avisarCambio(motivo);
}
export async function guardarYa() { clearTimeout(temporizador); await guardando; await window.uni.curso.guardar(estado.curso); }

// ---------------------------------------------------------------- deshacer
const historial = [];
export function conDeshacer(descripcion, cambio) {
  const antes = JSON.stringify(estado.curso.asignaturas);
  cambio();
  historial.push({ descripcion, antes });
  if (historial.length > 30) historial.shift();
  guardar(descripcion);
  avisar(descripcion, { accion: 'Deshacer', alPulsar: deshacer, duracion: 6000 });
}
export function deshacer() {
  const ultimo = historial.pop();
  if (!ultimo) { avisar('No hay nada que deshacer.'); return; }
  estado.curso.asignaturas = JSON.parse(ultimo.antes);
  guardar('deshacer');
  avisar(`Deshecho: ${ultimo.descripcion.toLowerCase()}`, { tipo: 'exito' });
}

// ------------------------------------------------------------- apariencia
// Mismas paletas (y mismos números) que la versión anterior: [nombre, tinte, fuerza en oscuro, fuerza en claro].
export const PALETAS = [
  ['Grafito', [128, 128, 128], 0, 0], ['Medianoche', [46, 84, 196], 0.13, 0.07], ['Océano', [14, 150, 168], 0.12, 0.07], ['Bosque', [38, 150, 86], 0.11, 0.06],
  ['Ciruela', [132, 72, 196], 0.13, 0.07], ['Vino', [176, 44, 82], 0.12, 0.06], ['Arena', [190, 130, 60], 0.11, 0.09], ['Carbón', [0, 0, 0], 0, 0],
  ['Sepia', [176, 124, 64], 0.10, 0.13], ['Pizarra', [84, 104, 132], 0.16, 0.09], ['Rosa', [219, 39, 119], 0.11, 0.05],
];
export const PALETA_CARBON = 7;
export const MARCOS = ['Negro', 'Grafito', 'Color de acento', 'Color de la paleta'];
export const FONDOS = ['Liso', 'Halos suaves', 'Halos', 'Halos intensos'];
export const ANCHURAS = ['Normal', 'Amplio', 'Todo el ancho'];
export const FUENTES = [['', 'Segoe UI Variable (sistema)'], ['Segoe UI', 'Segoe UI'], ['Inter, "Segoe UI", sans-serif', 'Inter'], ['Bahnschrift, "Segoe UI", sans-serif', 'Bahnschrift'], ['Georgia, "Times New Roman", serif', 'Georgia (serif)'], ['"Cascadia Code", Consolas, monospace', 'Cascadia (mono)']];

const hexA = (h) => { const n = parseInt(h.slice(1), 16); return [(n >> 16) & 255, (n >> 8) & 255, n & 255]; };
const aHex = (c) => '#' + c.map((v) => Math.round(Math.max(0, Math.min(255, v))).toString(16).padStart(2, '0')).join('');
const mezclar = (a, b, k) => a.map((v, i) => v + (b[i] - v) * k);

export function temaEfectivo() {
  const a = estado.curso.ajustes;
  if (a.temaSistema) return estado.oscuroSistema ? 'oscuro' : 'claro';
  return estado.curso.temaOscuro ? 'oscuro' : 'claro';
}

function colorPaleta(i) { return PALETAS[Math.max(0, Math.min(PALETAS.length - 1, i | 0))]; }
export function muestraPaleta(i, oscuro = true) {
  if ((i | 0) === PALETA_CARBON) return oscuro ? '#000000' : '#ffffff';
  const [, tinte, ko, kc] = colorPaleta(i);
  return aHex(mezclar(oscuro ? [22, 24, 30] : [243, 244, 247], tinte, (oscuro ? ko : kc) * 2.2));
}

export function aplicarApariencia() {
  const a = estado.curso.ajustes;
  const r = document.documentElement;
  const tema = temaEfectivo();
  const oscuro = tema === 'oscuro';
  const paleta = Math.max(0, Math.min(PALETAS.length - 1, a.paleta | 0));
  r.dataset.tema = tema;
  r.dataset.fondo = String(Math.max(0, Math.min(3, a.fondo ?? 2)));
  r.dataset.cristal = a.cristal ? 'si' : 'no';
  r.dataset.animaciones = a.animaciones ? 'si' : 'no';
  r.dataset.barra = a.barraCompacta ? '1' : '0';
  r.dataset.contraste = a.contraste ? 'si' : 'no';
  r.dataset.anchura = String(Math.max(0, Math.min(2, a.anchura | 0)));
  const acento = /^#[0-9a-f]{6}$/i.test(a.colorAcento) ? a.colorAcento : '#6366f1';
  // Superficies: base del tema teñida con la paleta.
  const [, tinte, ko, kc] = colorPaleta(paleta);
  const k = (oscuro ? ko : kc) * (oscuro ? 2.2 : 1.1);
  const bases = oscuro ? { fondo: [11, 13, 18], 'fondo-2': [16, 19, 26], panel: [21, 25, 34], 'panel-2': [27, 32, 43], 'panel-3': [35, 42, 55] }
    : { fondo: [243, 244, 248], 'fondo-2': [236, 238, 244], panel: [255, 255, 255], 'panel-2': [246, 247, 251], 'panel-3': [236, 239, 245] };
  for (const [nombre, base] of Object.entries(bases)) {
    let c;
    if (paleta === PALETA_CARBON) c = oscuro ? base.map((v) => v * (nombre.startsWith('fondo') ? 0 : 0.62)) : base.map((v) => Math.min(255, v + (nombre.startsWith('fondo') ? 12 : 0)));
    else c = mezclar(base, tinte, nombre === 'panel' && !oscuro ? k * 0.25 : k * (nombre.startsWith('fondo') ? 0.7 : 1));
    r.style.setProperty(`--${nombre}`, aHex(c));
  }
  // Marco (barra lateral y de título): como en la versión anterior.
  const acentoRgb = hexA(acento);
  const marcoRgb = a.barra === 2 ? mezclar([8, 9, 12], acentoRgb, 0.36) : a.barra === 3 ? mezclar([6, 7, 9], hexA(muestraPaleta(paleta, true)), 0.6) : a.barra === 1 ? [30, 32, 39] : (oscuro ? [0, 0, 0] : [20, 23, 31]);
  r.style.setProperty('--marco', aHex(marcoRgb));
  r.style.setProperty('--acento', acento);
  r.style.setProperty('--sobre-acento', luminancia(acento) > 0.6 ? '#111' : '#fff');
  r.style.setProperty('--radio', `${Math.round(14 * (a.esquinas ?? 100) / 100)}px`);
  r.style.setProperty('--texto-base', `${(14 * (a.tamTexto ?? 100) / 100).toFixed(2)}px`);
  r.style.setProperty('--escala', String((a.escalaInterfaz || 100) / 100));
  if (a.fuente) { r.style.setProperty('--fuente', a.fuente.includes(',') ? a.fuente : `"${a.fuente}", "Segoe UI", sans-serif`); r.style.setProperty('--fuente-titulo', r.style.getPropertyValue('--fuente')); } else { r.style.removeProperty('--fuente'); r.style.removeProperty('--fuente-titulo'); }
  window.uni.ventana.barra({ color: '#00000000', simbolos: '#c9cede' });

}

function luminancia(hex) {
  const n = parseInt(hex.slice(1), 16);
  const c = [(n >> 16) & 255, (n >> 8) & 255, n & 255].map((v) => { v /= 255; return v <= 0.03928 ? v / 12.92 : ((v + 0.055) / 1.055) ** 2.4; });
  return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
}

export async function refrescarEstudio() {
  try { estado.resumenEstudio = await window.uni.curso.resumenEstudio(); } catch {}
  try { estado.minutos = await window.uni.curso.minutos(); } catch {}
}
