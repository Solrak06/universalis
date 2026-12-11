'use strict';
// Lectura de documentos del Temario: PDF (pdf.js), DOCX/PPTX (zip + XML) y texto (TXT, MD, TEX).
// Devuelve [[ubicacion, texto]] como profesor/texto.py: 'página N', 'diapositiva N', 'documento' o 'texto'.
const fs = require('node:fs');
const path = require('node:path');
const zlib = require('node:zlib');
const { pathToFileURL } = require('node:url');

let pdfjs = null;
async function cargarPdfjs() {
  if (!pdfjs) {
    const ruta = require.resolve('pdfjs-dist/legacy/build/pdf.mjs');
    pdfjs = await import(pathToFileURL(ruta).href);
  }
  return pdfjs;
}

// --------------------------------------------------------------- zip mínimo
function leerZip(buffer) {
  // Busca el registro de fin del directorio central.
  let fin = -1;
  for (let i = buffer.length - 22; i >= Math.max(0, buffer.length - 66000); i--) {
    if (buffer.readUInt32LE(i) === 0x06054b50) { fin = i; break; }
  }
  if (fin < 0) throw new Error('no es un archivo zip válido');
  const total = buffer.readUInt16LE(fin + 10);
  let p = buffer.readUInt32LE(fin + 16);
  const entradas = new Map();
  for (let n = 0; n < total; n++) {
    if (buffer.readUInt32LE(p) !== 0x02014b50) break;
    const metodo = buffer.readUInt16LE(p + 10);
    const comprimido = buffer.readUInt32LE(p + 20);
    const lNombre = buffer.readUInt16LE(p + 28);
    const lExtra = buffer.readUInt16LE(p + 30);
    const lComent = buffer.readUInt16LE(p + 32);
    const local = buffer.readUInt32LE(p + 42);
    const nombre = buffer.toString('utf8', p + 46, p + 46 + lNombre);
    entradas.set(nombre, { metodo, comprimido, local });
    p += 46 + lNombre + lExtra + lComent;
  }
  return {
    nombres: () => [...entradas.keys()],
    leer(nombre) {
      const e = entradas.get(nombre);
      if (!e) throw new Error('falta ' + nombre);
      const lNombre = buffer.readUInt16LE(e.local + 26);
      const lExtra = buffer.readUInt16LE(e.local + 28);
      const inicio = e.local + 30 + lNombre + lExtra;
      const datos = buffer.subarray(inicio, inicio + e.comprimido);
      return e.metodo === 8 ? zlib.inflateRawSync(datos) : datos;
    },
  };
}

const ENTIDADES = { amp: '&', lt: '<', gt: '>', quot: '"', apos: "'" };
const desescapar = (t) => t.replace(/&(#x[0-9a-f]+|#\d+|\w+);/gi, (m, e) => {
  if (e[0] === '#') return String.fromCodePoint(e[1].toLowerCase() === 'x' ? parseInt(e.slice(2), 16) : parseInt(e.slice(1), 10));
  return ENTIDADES[e] ?? m;
});

function parrafosXml(xml) {
  const parrafos = [];
  // <w:p ...>...</w:p> o <a:p>...</a:p>
  const reP = /<(\w+):p(?:\s[^>]*)?>([\s\S]*?)<\/\1:p>/g;
  let m;
  while ((m = reP.exec(xml))) {
    const textos = [];
    const reT = /<\w+:t(?:\s[^>]*)?>([\s\S]*?)<\/\w+:t>/g;
    let t;
    while ((t = reT.exec(m[2]))) textos.push(desescapar(t[1]));
    const texto = textos.join('');
    if (texto.trim()) parrafos.push(texto);
  }
  return parrafos;
}

function office(ruta) {
  const zip = leerZip(fs.readFileSync(ruta));
  const docx = ruta.toLowerCase().endsWith('.docx');
  const nombres = docx ? ['word/document.xml']
    : zip.nombres().filter((n) => /^ppt\/slides\/slide\d+\.xml$/.test(n))
      .sort((a, b) => Number(a.match(/(\d+)\.xml$/)[1]) - Number(b.match(/(\d+)\.xml$/)[1]));
  return nombres.map((n, i) => [docx ? 'documento' : `diapositiva ${i + 1}`, parrafosXml(zip.leer(n).toString('utf8')).join('\n')]);
}

function limpiarLatex(texto) {
  texto = texto.replace(/(?<!\\)%.*/g, '');
  texto = texto.replace(/\\begin\{(?:figure|table|tikzpicture|lstlisting|verbatim)\}[\s\S]*?\\end\{(?:figure|table|tikzpicture|lstlisting|verbatim)\}/g, '');
  texto = texto.replace(/\\(?:section|subsection|subsubsection|chapter|paragraph)\*?\{([^}]*)\}/g, '\n$1.\n');
  texto = texto.replace(/\\item\s*/g, '\n• ');
  texto = texto.replace(/\\(?:textbf|textit|emph|underline|texttt)\{([^}]*)\}/g, '$1');
  texto = texto.replace(/\\[a-zA-Z]+\*?(?:\[[^\]]*\])?(?:\{[^}]*\})?/g, ' ');
  return texto.replace(/[{}]/g, '').replace(/~/g, ' ');
}

function plano(ruta) {
  const crudo = fs.readFileSync(ruta);
  let texto;
  try {
    texto = new TextDecoder('utf-8', { fatal: true }).decode(crudo).replace(/^﻿/, '');
  } catch {
    texto = new TextDecoder('windows-1252').decode(crudo);
  }
  if (ruta.toLowerCase().endsWith('.tex')) texto = limpiarLatex(texto);
  return [['texto', texto]];
}

// ---------------------------------------------------------------------- PDF
async function pdf(ruta) {
  const lib = await cargarPdfjs();
  const datos = new Uint8Array(fs.readFileSync(ruta));
  const doc = await lib.getDocument({ data: datos, disableFontFace: true, useSystemFonts: false, isEvalSupported: false,
    verbosity: 0, standardFontDataUrl: undefined }).promise;
  const paginas = [];
  try {
    for (let i = 1; i <= doc.numPages; i++) {
      const pagina = await doc.getPage(i);
      const contenido = await pagina.getTextContent();
      let texto = '';
      let ultimoY = null;
      for (const item of contenido.items) {
        if (!('str' in item)) continue;
        const y = item.transform ? item.transform[5] : null;
        if (ultimoY !== null && y !== null && Math.abs(y - ultimoY) > 2 && !texto.endsWith('\n')) texto += '\n';
        texto += item.str;
        if (item.hasEOL) texto += '\n';
        if (y !== null) ultimoY = y;
      }
      paginas.push([`página ${i}`, texto]);
      pagina.cleanup();
    }
  } finally {
    await doc.destroy();
  }
  return paginas;
}

async function extraer(ruta) {
  const sufijo = path.extname(ruta).toLowerCase();
  if (sufijo === '.pdf') return pdf(ruta);
  if (sufijo === '.docx' || sufijo === '.pptx') return office(ruta);
  return plano(ruta);
}

module.exports = { extraer, leerZip, cargarPdfjs };
