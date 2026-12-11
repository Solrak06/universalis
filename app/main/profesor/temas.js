'use strict';
// Temas del Temario: agrupa los apartados (archivos) en temas con título (port de temas.py).
const crypto = require('node:crypto');
const { nombreTema, tallo } = require('./generador');

const NUMERO = /^\s*(?:tema|unidad|ud|u|bloque|cap[ií]tulo|cap|t)?[\s._\-]*(\d{1,2})(?=[\s._\-]|$)/i;
const PREFIJO = /^([^\W\d_]+\d*)(?=[\s._\-])/u;
const VACIAS = new Set(['de', 'del', 'la', 'las', 'el', 'los', 'y', 'e', 'en', 'a', 'con', 'por', 'para', 'un', 'una']);
const CLAVE_MEMORIA = 'temas_ia';
const SIN_TEMA = 'Otros apartados';

function numeroTema(nombre) {
  const m = String(nombre).match(NUMERO);
  if (!m) return null;
  const n = parseInt(m[1], 10);
  return n > 0 && n < 60 ? n : null;
}

function claveNatural(a, b) {
  const pa = String(a).split(/(\d+)/), pb = String(b).split(/(\d+)/);
  for (let i = 0; i < Math.max(pa.length, pb.length); i++) {
    const x = pa[i], y = pb[i];
    if (x === undefined) return -1;
    if (y === undefined) return 1;
    const nx = /^\d+$/.test(x), ny = /^\d+$/.test(y);
    if (nx && ny) { if (+x !== +y) return +x - +y; } else if (nx !== ny) return nx ? -1 : 1;
    else { const c = x.toLowerCase().localeCompare(y.toLowerCase()); if (c) return c; }
  }
  return 0;
}

const firma = (rutas) => crypto.createHash('sha1').update([...rutas].sort().join('\n'), 'utf8').digest('hex').slice(0, 16);

function prefijoComun(nombres) {
  const partes = nombres.map((n) => n.split(/[\s_]+/));
  const comun = [];
  const minimo = Math.min(...partes.map((p) => p.length));
  for (let i = 0; i < minimo; i++) {
    if (new Set(partes.map((p) => p[i].toLowerCase())).size !== 1) break;
    comun.push(partes[0][i]);
  }
  while (comun.length && VACIAS.has(comun[comun.length - 1].toLowerCase())) comun.pop();
  const texto = comun.join(' ').replace(/^[ .\-_]+|[ .\-_]+$/g, '');
  return texto.length >= 5 ? texto : '';
}

function limpiarTitulo(t) {
  t = String(t || '').replace(/\s+/g, ' ').trim().replace(/^[ "'«»*.:\-]+|[ "'«»*.:\-]+$/g, '');
  t = t.replace(/^(tema|unidad|bloque)\s*\d+\s*[:.\-·]?\s*/i, '').replace(/^[ "'«»*.:\-]+|[ "'«»*.:\-]+$/g, '');
  if (t.length > 52) { t = t.slice(0, 52); const i = t.lastIndexOf(' '); if (i > 0) t = t.slice(0, i); }
  return t ? t[0].toUpperCase() + t.slice(1) : t;
}

const partesRuta = (ruta) => String(ruta).replace(/\\/g, '/').split('/');

function agrupar(rutas, propuesta = null) {
  propuesta = propuesta || {};
  const titulosIa = {};
  for (const [k, v] of Object.entries(propuesta.titulos || {})) titulosIa[parseInt(k, 10)] = v;
  const sueltosIa = propuesta.sueltos || {};
  const gruposIa = propuesta.grupos || [];
  const claves = new Map();
  for (const ruta of rutas) {
    const partes = partesRuta(ruta);
    const carpetas = partes.slice(0, -1);
    let n = carpetas.length ? numeroTema(carpetas[0]) : null;
    if (n === null) n = numeroTema(tallo(ruta));
    if (n !== null) claves.set(ruta, ['n', n]);
    else if (ruta in sueltosIa) {
      const d = sueltosIa[ruta];
      claves.set(ruta, typeof d === 'number' ? ['n', d] : ['ia', d]);
    } else if (carpetas.length) claves.set(ruta, ['c', carpetas[0]]);
  }
  const prefijos = new Map();
  for (const ruta of rutas) {
    if (claves.has(ruta)) continue;
    const m = tallo(ruta).match(PREFIJO);
    if (m) { const k = m[1].toLowerCase(); if (!prefijos.has(k)) prefijos.set(k, []); prefijos.get(k).push(ruta); }
  }
  for (const [pre, miembros] of prefijos) if (miembros.length >= 2) for (const r of miembros) claves.set(r, ['p', pre]);
  for (const ruta of rutas) if (!claves.has(ruta)) claves.set(ruta, ['o']);

  const miembros = new Map();
  for (const [ruta, k] of claves) {
    const id = JSON.stringify(k);
    if (!miembros.has(id)) miembros.set(id, { k, rutas: [] });
    miembros.get(id).rutas.push(ruta);
  }
  const hayNumeros = [...miembros.values()].some((g) => g.k[0] === 'n');
  const ordenIa = new Map(gruposIa.map((g, i) => [g.clave, i]));
  const ordenGrupo = (k) => {
    if (k[0] === 'n') return [0, k[1], ''];
    if (k[0] === 'ia') return [1, ordenIa.has(k[1]) ? ordenIa.get(k[1]) : 99, ''];
    if (k[0] === 'c' || k[0] === 'p') return [2, 0, String(k[1]).toLowerCase()];
    return [3, 0, ''];
  };
  const cmp = (a, b) => { const x = ordenGrupo(a.k), y = ordenGrupo(b.k); return x[0] - y[0] || x[1] - y[1] || x[2].localeCompare(y[2]); };
  const salida = {};
  let contador = 0;
  let sinNumero = 0;
  [...miembros.values()].sort(cmp).forEach((g, idx) => {
    const k = g.k;
    const rutasG = [...g.rutas].sort(claveNatural);
    const nombres = rutasG.map(nombreTema);
    let grupo, numero;
    if (k[0] === 'n') {
      const titulo = titulosIa[k[1]] || (nombres.length === 1 ? nombres[0] : prefijoComun(nombres));
      grupo = `Tema ${k[1]}` + (titulo ? ` · ${titulo}` : '');
      numero = k[1];
    } else if (k[0] === 'ia') {
      const titulo = (gruposIa.find((x) => x.clave === k[1]) || {}).titulo || SIN_TEMA;
      numero = null;
      if (!hayNumeros) { sinNumero++; numero = sinNumero; grupo = `Tema ${numero} · ${titulo}`; } else grupo = titulo;
    } else if (k[0] === 'c') {
      grupo = limpiarTitulo(k[1].replace(/_/g, ' ')) || k[1]; numero = null;
    } else if (k[0] === 'p') {
      grupo = prefijoComun(nombres) || limpiarTitulo(k[1]) || k[1];
      grupo = grupo[0].toUpperCase() + grupo.slice(1); numero = null;
    } else { grupo = SIN_TEMA; numero = null; }
    for (const r of rutasG) { contador++; salida[r] = { grupo, grupo_orden: idx + 1, orden: contador, numero }; }
  });
  return salida;
}

const ESQUEMA = { type: 'object', properties: { temas: { type: 'array', items: { type: 'object',
  properties: { titulo: { type: 'string' }, apartados: { type: 'array', items: { type: 'integer' } } }, required: ['titulo', 'apartados'] } } }, required: ['temas'] };
const PEDIR = 'Estos son los apartados (archivos) del temario de la asignatura «{asignatura}». Agrúpalos en temas: ' +
  'los que dicen [Tema N] van juntos en su tema; los demás ponlos en el tema que les corresponda o en temas ' +
  'nuevos (por ejemplo «Exámenes de otros años» o «Prácticas»). Pon a cada tema un título corto de 2 a 6 ' +
  'palabras, en español, que diga de qué trata (sin «Tema N»). Escribe los títulos en minúscula salvo la primera letra, las siglas y los nombres propios. Ordena los temas como se estudiarían.\n\n' +
  '{lista}\n\nResponde en JSON: {"temas": [{"titulo": "...", "apartados": [números]}]}';

function numerado(ruta) {
  const p = partesRuta(ruta);
  return numeroTema(tallo(ruta)) !== null || (p.length > 1 && numeroTema(p[0]) !== null);
}

async function propuestaIa(ia, modelo, asignatura, rutas, extractos, signal) {
  const lista = rutas.map((r, i) => {
    const p = partesRuta(r);
    let n = p.length > 1 ? numeroTema(p[0]) : null;
    if (n === null) n = numeroTema(tallo(r));
    let t = `${i + 1}. ${nombreTema(r)}` + (n !== null ? `  [Tema ${n}]` : '');
    if (n === null && extractos[r]) t += `  — «${extractos[r]}»`;
    return t;
  }).join('\n');
  const texto = await ia.chat(modelo, [{ role: 'user', content: PEDIR.replace('{asignatura}', asignatura).replace('{lista}', lista) }],
    { formato: ESQUEMA, opciones: { num_predict: 520, temperature: 0.2 }, signal, limite: 420 });
  const datos = JSON.parse(texto);
  const base = agrupar(rutas);
  const titulos = {}, sueltos = {}, grupos = [];
  (datos.temas || []).forEach((t, j) => {
    const titulo = limpiarTitulo(t.titulo);
    const miembros = (t.apartados || []).filter((i) => Number.isInteger(i) && i >= 1 && i <= rutas.length).map((i) => rutas[i - 1]);
    if (!titulo || !miembros.length) return;
    const numeros = miembros.filter(numerado).map((r) => base[r].numero);
    let destino;
    if (numeros.length) {
      const cuenta = {};
      for (const n of numeros) cuenta[n] = (cuenta[n] || 0) + 1;
      const n = Number(Object.entries(cuenta).sort((a, b) => b[1] - a[1])[0][0]);
      if (!(n in titulos)) titulos[n] = titulo;
      destino = n;
    } else {
      destino = `g${j}`;
      grupos.push({ clave: destino, titulo });
    }
    for (const r of miembros) if (!numerado(r) && !(r in sueltos)) sueltos[r] = destino;
  });
  return { titulos, sueltos, grupos };
}

module.exports = { agrupar, firma, numeroTema, claveNatural, limpiarTitulo, propuestaIa, numerado, CLAVE_MEMORIA, SIN_TEMA };
