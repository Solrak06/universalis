'use strict';
// Texto del Temario: limpieza, frases legibles, claves para comparar y raíces para buscar.
// Port fiel de profesor/texto.py (las claves y raíces dan lo mismo que en Python).

const PALABRAS_VACIAS = new Set(`
a al algo algunos ante antes aquel aquella aquellas aquellos aqui así asi aun aunque bajo bien
cada casi como con contra cual cuales cualquier cuando cuanto de del desde donde dos durante e el
ella ellas ello ellos en entre era eran es esa esas ese eso esos esta estas este esto estos está
están estar etc fue fueron ha han hasta hay la las le les lo los mas más me mediante mi mientras
mismo mucho muchos muy nada ni no nos nuestra nuestro o otra otras otro otros para pero poco por
porque puede pueden que qué quien se sea sean según segun ser si sí sido siempre sin sino sobre
son su sus tal también tambien tan tanto te tiene tienen todo todos tras tu un una unas uno unos
usted y ya podría podrían debería deberían tendría tendrían sería serían habría cuya cuyo dicho dicha ver vez veces hacer hace hacen tener debe deben forma tipo tipos
caso casos ejemplo ejemplos parte partes manera modo través traves dentro fuera respecto general
alguna alguno algunas primera primero segunda segundo tercera tercero cuarta próxima próximo proxima
proximo última último ultima ultimo cierta cierto ciertas ciertos cualquiera demás demas mismas mismos
`.split(/\s+/).filter(Boolean));

const FORMATOS = new Set(['.pdf', '.docx', '.pptx', '.txt', '.md', '.tex']);

const esLetra = (c) => /\p{L}/u.test(c);
const esMayus = (c) => !!c && c !== c.toLowerCase() && c === c.toUpperCase();
const contarLetras = (t) => { let n = 0; for (const c of t) if (esLetra(c)) n++; return n; };
const largo = (t) => [...t].length;

const VINETA = /^\s*(?:[•●▪■◦○\-–—*►➢✓]|\d{1,2}[.)])\s+/;

function limpiar(texto) {
  texto = String(texto || '').normalize('NFC').replace(/\r\n/g, '\n').replace(/\r/g, '\n');
  texto = texto.replace(/\x02/g, '').replace(/￾/g, '').replace(/­/g, '').replace(/\x0c/g, '\n');
  const lineas = texto.split('\n').map((l) => l.trim());
  const parrafos = [];
  let actual = '';
  let tituloPosible = false;
  for (const linea of lineas) {
    if (!linea || /^\d{1,3}$/.test(linea)) {
      if (actual) { parrafos.push(actual); actual = ''; }
      continue;
    }
    if (VINETA.test(linea)) {
      if (actual) parrafos.push(actual);
      actual = linea.replace(VINETA, '');
      tituloPosible = false;
      continue;
    }
    if (actual.endsWith('-') && !actual.endsWith(' -')) {
      actual = actual.slice(0, -1) + linea;
      tituloPosible = false;
    } else if (actual && esMayus(linea[0]) && ('.:;!?'.includes(actual.slice(-1)) || (tituloPosible && largo(actual) < 60))) {
      parrafos.push(actual);
      actual = linea;
      tituloPosible = true;
    } else {
      tituloPosible = !actual;
      actual = (actual + ' ' + linea).trim();
    }
  }
  if (actual) parrafos.push(actual);
  return parrafos.filter((p) => p.trim()).map((p) => p.replace(/\s+/g, ' ').trim()).join('\n');
}

function esLegible(frase, minimo = 45, maximo = 420) {
  const n = largo(frase);
  if (n < minimo || n > maximo) return false;
  if (frase.includes('http') || frase.includes('www.')) return false;
  if (contarLetras(frase) / n < 0.72) return false;
  const palabras = frase.split(/\s+/).filter(Boolean);
  if (palabras.length < 7) return false;
  if (palabras.some((p) => largo(p) > 22)) return false;
  if (/[=≈≤≥∑∫→←]/.test(frase) || /[\u{1D400}-\u{1D7FF}]/u.test(frase)) return false;
  if (palabras.slice(1).filter((p) => esMayus(p[0])).length / palabras.length > 0.3) return false;
  return true;
}

function frases(texto) {
  const resultado = [];
  for (const parrafo of String(texto || '').split('\n')) {
    for (let trozo of parrafo.split(/(?<=[.!?])\s+(?=[A-ZÁÉÍÓÚÑ¿¡])/)) {
      trozo = trozo.trim();
      if (esLegible(trozo) && (esMayus(trozo[0]) || '¿¡«"“'.includes(trozo[0]))
        && ![',', ' y', ' o', ' de', ' que', ' la', ' el'].some((f) => trozo.endsWith(f))) {
        resultado.push(trozo);
      }
    }
  }
  return resultado;
}

function sinTildes(texto) {
  return String(texto || '').normalize('NFD').replace(/\p{Mn}/gu, '');
}

function clave(texto) {
  return sinTildes(String(texto || '').toLowerCase()).replace(/[^\p{L}\p{N}_]+/gu, ' ').trim();
}

function palabras(texto) {
  return String(texto || '').match(/[A-Za-zÁÉÍÓÚÜÑáéíóúüñ]+/g) || [];
}

function terminos(texto) {
  return palabras(texto).filter((p) => p.length > 2 && !PALABRAS_VACIAS.has(p.toLowerCase())).map((p) => p.toLowerCase());
}

const SUFIJOS = ['aciones', 'amientos', 'imientos', 'amiento', 'imiento', 'idades', 'mente', 'acion', 'ables', 'ibles',
  'idad', 'able', 'ible', 'ivos', 'ivas', 'ivo', 'iva', 'ces', 'es', 'os', 'as', 's', 'o', 'a', 'e'];

function raiz(palabra) {
  let p = sinTildes(String(palabra).toLowerCase());
  for (const s of SUFIJOS) {
    if (p.endsWith(s) && p.length - s.length >= 4) { p = p.slice(0, -s.length); break; }
  }
  return p.slice(0, 8);
}

function raices(texto) { return terminos(texto).map(raiz); }

function esProsa(texto) {
  return contarLetras(texto) / Math.max(1, largo(texto)) >= 0.6;
}

// Parecido entre dos textos (0-1), como difflib.SequenceMatcher.ratio() de Python (Ratcliff/Obershelp).
function parecido(a, b) {
  if (!a && !b) return 1;
  const total = a.length + b.length;
  if (!total) return 1;
  const coincidencias = (s1, s2) => {
    if (!s1 || !s2) return 0;
    // subcadena común más larga
    let mejor = 0, i1 = 0, i2 = 0;
    const prev = new Array(s2.length + 1).fill(0);
    for (let i = 1; i <= s1.length; i++) {
      let diag = 0;
      for (let j = 1; j <= s2.length; j++) {
        const tmp = prev[j];
        if (s1[i - 1] === s2[j - 1]) {
          prev[j] = diag + 1;
          if (prev[j] > mejor) { mejor = prev[j]; i1 = i - mejor; i2 = j - mejor; }
        } else prev[j] = 0;
        diag = tmp;
      }
    }
    if (!mejor) return 0;
    return mejor + coincidencias(s1.slice(0, i1), s2.slice(0, i2))
      + coincidencias(s1.slice(i1 + mejor), s2.slice(i2 + mejor));
  };
  return (2 * coincidencias(a, b)) / total;
}

module.exports = {
  PALABRAS_VACIAS, FORMATOS, limpiar, esLegible, frases, sinTildes, clave, palabras, terminos, raiz, raices,
  esProsa, parecido, esMayus, largo,
};
