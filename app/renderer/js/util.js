// Utilidades puras: texto, fechas, notas y markdown.
export const esc = (t) => String(t ?? '').replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' })[c]);
export const $ = (sel, raiz = document) => raiz.querySelector(sel);
export const $$ = (sel, raiz = document) => [...raiz.querySelectorAll(sel)];
export const limitar = (v, a, b) => Math.max(a, Math.min(b, v));
export const esperar = (ms) => new Promise((r) => setTimeout(r, ms));
export const sinTildes = (t) => String(t || '').normalize('NFD').replace(/[̀-ͯ]/g, '').toLowerCase();
export const coincide = (texto, consulta) => sinTildes(texto).includes(sinTildes(consulta).trim());
export const plural = (n, uno, varios) => `${n} ${n === 1 ? uno : varios}`;
export const formatoNota = (n) => (n === null || n === undefined || Number.isNaN(n) ? '—' : (Math.round(n * 100) / 100).toLocaleString('es-ES', { maximumFractionDigits: 2 }));
export const nota1 = (n) => (n === null || n === undefined || Number.isNaN(n) ? '—' : n.toLocaleString('es-ES', { minimumFractionDigits: 1, maximumFractionDigits: 1 }));
export function debounce(fn, ms) { let t; return (...a) => { clearTimeout(t); t = setTimeout(() => fn(...a), ms); }; }

// ---------------------------------------------------------------- fechas
export const DIAS = ['Lunes', 'Martes', 'Miércoles', 'Jueves', 'Viernes', 'Sábado', 'Domingo'];
export const DIAS_CORTOS = ['lun', 'mar', 'mié', 'jue', 'vie', 'sáb', 'dom'];
export const LETRAS_DIA = ['L', 'M', 'X', 'J', 'V', 'S', 'D'];
export const MESES = ['enero', 'febrero', 'marzo', 'abril', 'mayo', 'junio', 'julio', 'agosto', 'septiembre', 'octubre', 'noviembre', 'diciembre'];
const dos = (n) => String(n).padStart(2, '0');
export const hoy = () => { const d = new Date(); d.setHours(0, 0, 0, 0); return d; };
export const iso = (d) => `${d.getFullYear()}-${dos(d.getMonth() + 1)}-${dos(d.getDate())}`;
export function deIso(t) {
  const m = /^(\d{4})-(\d{2})-(\d{2})/.exec(t || '');
  if (!m) return null;
  const d = new Date(+m[1], +m[2] - 1, +m[3]);
  return Number.isNaN(d.getTime()) ? null : d;
}
export const diaSemana = (d) => (d.getDay() + 6) % 7;
export const masDias = (d, n) => { const x = new Date(d); x.setDate(x.getDate() + n); return x; };
export const diasHasta = (t) => { const d = typeof t === 'string' ? deIso(t) : t; return d ? Math.round((d - hoy()) / 86400000) : null; };
export function fechaLarga(t) {
  const d = typeof t === 'string' ? deIso(t) : t;
  return d ? `${DIAS[diaSemana(d)].toLowerCase()}, ${d.getDate()} de ${MESES[d.getMonth()]}` : 'sin fecha';
}
export function fechaCorta(t) {
  const d = typeof t === 'string' ? deIso(t) : t;
  return d ? `${d.getDate()} ${MESES[d.getMonth()].slice(0, 3)}` + (d.getFullYear() !== new Date().getFullYear() ? ` ${d.getFullYear()}` : '') : '—';
}
export function cuenta(n) {
  if (n === null) return 'sin fecha';
  if (n === 0) return 'hoy';
  if (n === 1) return 'mañana';
  if (n === -1) return 'ayer';
  if (n < 0) return `hace ${-n} días`;
  if (n < 14) return `en ${n} días`;
  if (n < 60) return `en ${Math.round(n / 7)} semanas`;
  return `en ${Math.round(n / 30)} meses`;
}
export function haceTiempo(segundosEpoch) {
  const s = Date.now() / 1000 - segundosEpoch;
  if (s < 60) return 'ahora mismo';
  if (s < 3600) return `hace ${Math.round(s / 60)} min`;
  if (s < 86400) return `hace ${Math.round(s / 3600)} h`;
  const d = Math.round(s / 86400);
  return d === 1 ? 'ayer' : `hace ${d} días`;
}
export const duracion = (seg) => { seg = Math.max(0, Math.round(seg)); const m = Math.floor(seg / 60); return m >= 60 ? `${Math.floor(m / 60)} h ${m % 60} min` : m ? `${m} min ${dos(seg % 60)} s` : `${seg} s`; };
export const reloj = (seg) => `${dos(Math.floor(Math.max(0, seg) / 60))}:${dos(Math.floor(Math.max(0, seg) % 60))}`;
export const minutosTexto = (m) => (m >= 60 ? `${Math.floor(m / 60)} h${m % 60 ? ` ${m % 60} min` : ''}` : `${m} min`);

// ---------------------------------------------------------------- notas
export function calificacion(n) {
  if (n === null || n === undefined || Number.isNaN(n)) return { texto: 'Sin notas', clase: '', color: 'var(--texto-3)' };
  if (n < 5) return { texto: 'Suspenso', clase: 'rojo', color: 'var(--rojo)' };
  if (n < 6) return { texto: 'Aprobado', clase: 'naranja', color: 'var(--naranja)' };
  if (n < 7) return { texto: 'Bien', clase: 'amarillo', color: 'var(--amarillo)' };
  if (n < 9) return { texto: 'Notable', clase: 'verde', color: 'var(--verde)' };
  return { texto: 'Sobresaliente', clase: 'azul', color: 'var(--azul)' };
}

export function notas(a, objetivo = 5) {
  const ex = a.examenes || [];
  const cal = ex.filter((e) => e.calificado);
  const pondCal = cal.reduce((s, e) => s + e.ponderacion, 0);
  const pondPend = ex.filter((e) => !e.calificado).reduce((s, e) => s + e.ponderacion, 0);
  const acumulada = cal.reduce((s, e) => s + (e.nota * e.ponderacion) / 100, 0);
  const media = pondCal > 0 ? cal.reduce((s, e) => s + e.nota * e.ponderacion, 0) / pondCal : null;
  let necesaria;
  if (acumulada >= objetivo) necesaria = 0;
  else if (pondPend <= 0) necesaria = -1;
  else necesaria = (objetivo - acumulada) / (pondPend / 100);
  const total = ex.reduce((s, e) => s + e.ponderacion, 0);
  return { media, acumulada, necesaria, pondCal, pondPend, total, calificadas: cal.length, pendientes: ex.length - cal.length };
}

export function mediaExpediente(asignaturas) {
  let suma = 0, creditos = 0;
  for (const a of asignaturas) {
    const n = notas(a);
    if (n.media === null) continue;
    const c = a.creditos > 0 ? a.creditos : 1;
    suma += n.media * c; creditos += c;
  }
  return creditos ? suma / creditos : null;
}

export function proximosExamenes(asignaturas, { desde = 0, hasta = 3650, incluirCalificados = false } = {}) {
  const lista = [];
  asignaturas.forEach((a, ia) => (a.examenes || []).forEach((e, ie) => {
    const d = diasHasta(e.fecha);
    if (d === null || d < desde || d > hasta) return;
    if (e.calificado && !incluirCalificados) return;
    lista.push({ asignatura: a, examen: e, dias: d, ia, ie });
  }));
  return lista.sort((x, y) => x.dias - y.dias || y.examen.ponderacion - x.examen.ponderacion);
}

export const COLORES = ['#6366f1', '#8b5cf6', '#ec4899', '#ef4444', '#f97316', '#eab308', '#22c55e', '#10b981', '#14b8a6', '#06b6d4', '#3b82f6', '#64748b'];
export function colorAsignatura(a, i = 0) {
  if (a.color && /^#[0-9a-f]{6}$/i.test(a.color)) return a.color;
  let h = 0;
  for (const c of a.codigo || a.nombre || String(i)) h = (h * 31 + c.charCodeAt(0)) >>> 0;
  return COLORES[h % COLORES.length];
}
export const iniciales = (a) => (a.codigo || a.nombre || '?').replace(/[^\p{L}\p{N}]/gu, '').slice(0, 3).toUpperCase();

// ------------------------------------------------------------- markdown
// El profesor escribe un markdown sencillo: ## títulos, - viñetas, **negrita**, `código`, > citas.
function enLinea(t) {
  return esc(t)
    .replace(/\*\*(.+?)\*\*/g, '<b>$1</b>')
    .replace(/(^|[\s(])\*(?!\s)(.+?)\*(?=[\s).,;:!?]|$)/g, '$1<i>$2</i>')
    .replace(/`([^`]+)`/g, '<code>$1</code>')
    .replace(/==(.+?)==/g, '<mark>$1</mark>');
}
export function markdown(md) {
  const salida = [];
  let lista = null;
  const cerrar = () => { if (lista) { salida.push(`</${lista}>`); lista = null; } };
  for (const crudo of String(md || '').split('\n')) {
    const linea = crudo.replace(/\s+$/, '');
    const vineta = /^\s*[-•*]\s+(.*)$/.exec(linea);
    const numero = /^\s*\d+[.)]\s+(.*)$/.exec(linea);
    if (vineta || numero) {
      const tipo = vineta ? 'ul' : 'ol';
      if (lista !== tipo) { cerrar(); salida.push(`<${tipo}>`); lista = tipo; }
      salida.push(`<li>${enLinea((vineta || numero)[1])}</li>`);
      continue;
    }
    cerrar();
    if (/^#{1,4}\s/.test(linea)) salida.push(`<h4>${enLinea(linea.replace(/^#+\s*/, ''))}</h4>`);
    else if (/^>\s?/.test(linea)) salida.push(`<blockquote>${enLinea(linea.replace(/^>\s?/, ''))}</blockquote>`);
    else if (linea.trim()) salida.push(`<p>${enLinea(linea)}</p>`);
  }
  cerrar();
  return salida.join('');
}

export function aUrlArchivo(ruta) {
  return 'file:///' + String(ruta).replace(/\\/g, '/').split('/').map((p, i) => (i === 0 && /^[a-z]:$/i.test(p) ? p : encodeURIComponent(p))).join('/');
}

// Pruebas con fecha futura marcadas como calificadas con un 0: casi siempre son pruebas pendientes mal marcadas.
export function cerosFuturos(asignaturas) {
  const h = iso(hoy());
  const lista = [];
  for (const a of asignaturas) for (const e of a.examenes || []) if (e.calificado && !(e.nota > 0) && e.fecha && e.fecha > h) lista.push({ a, e });
  return lista;
}
