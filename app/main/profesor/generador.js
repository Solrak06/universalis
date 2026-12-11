'use strict';
// Preguntas instantáneas sin IA, construidas a partir de las frases del Temario (port de generador.py).
//   definición, inversa, falsa, completar y verdadero/falso. Todas llevan la frase original como cita.
const crypto = require('node:crypto');
const path = require('node:path');
const { PALABRAS_VACIAS, clave, frases, sinTildes } = require('./texto');

const L = 'A-Za-zÁÉÍÓÚÜÑáéíóúüñ';
const W = '\\p{L}\\p{N}_';
const VERBOS = 'se define como|se denomina|se conoce como|se llama|consiste en|consisten en|' +
  'se basa en|se basan en|se utiliza para|se utilizan para|se encarga de|se encargan de|' +
  'tiene como objetivo|tienen como objetivo|permite|permiten|representa|representan|' +
  'mide|miden|es|son|son también|es también';
const DEFINICION = new RegExp(
  `^(?:(?:En|Para) [^,]{3,40}, )?(El|La|Los|Las|Un|Una|Unos|Unas)\\s+` +
  `([${L}][${W}ÁÉÍÓÚÜÑáéíóúüñ\\-]*(?:\\s+[${W}ÁÉÍÓÚÜÑáéíóúüñ\\-()]+){0,5}?)\\s+` +
  `(${VERBOS})\\s+(.{25,})$`, 'u');
const ARRANQUES_MALOS = new Set(['resto', 'mismo', 'misma', 'siguiente', 'primero', 'primera', 'segundo', 'segunda',
  'tercera', 'tercero', 'cuarta', 'objetivo', 'idea', 'problema', 'principal', 'mayoría', 'mayoria', 'último', 'ultimo',
  'caso', 'resultado', 'uso', 'hecho', 'tema', 'figura', 'tabla', 'imagen', 'cual', 'alternativa', 'posibilidad',
  'ventaja', 'desventaja', 'término', 'termino', 'propósito', 'proposito', 'poder', 'razón', 'razon', 'motivo',
  'diferencia', 'clave', 'pregunta', 'respuesta', 'ejemplo', 'solución', 'solucion', 'opción', 'opcion', 'definición',
  'definicion', 'paso', 'punto', 'parte', 'cosa', 'mismos', 'mismas', 'demás']);
const RESTOS_MALOS = ['el mismo', 'la misma', 'lo mismo', 'igual', 'correct', 'confus', 'especialmente', 'algo ',
  'denominad', 'que ', 'muy ', 'más ', 'mas ', 'menos ', 'esencial', 'importante', 'posible', 'necesari', 'fundamental',
  'mejor', 'peor', 'así', 'asi ', 'decir', 'entrenad', '“', '"', 'capaz', 'difícil', 'dificil', 'fácil', 'facil', 'útil',
  'util', 'cierto', 'falso', 'mayor', 'menor', 'suficiente', 'distint', 'diferente', 'similar', 'parecid', 'complej', 'sencill'];
const SUFIJOS_TECNICOS = ['ción', 'sión', 'dad', 'miento', 'ismo', 'aje', 'encia', 'ancia', 'ico', 'ica', 'icos', 'icas',
  'ivo', 'iva', 'ivos', 'ivas', 'ura', 'ista', 'logía', 'metro', 'grama', 'ador', 'adora', 'ores', 'ciones', 'siones',
  'dades', 'mientos'];
const SUFIJOS_VERBALES = ['ar', 'er', 'ir', 'ando', 'iendo', 'amos', 'emos', 'imos', 'aron', 'ieron', 'aba', 'aban', 'ian',
  'ara', 'era', 'ira', 'aran', 'eran', 'iran', 'ase', 'iese', 'ados', 'adas', 'ado', 'ada', 'ido', 'ida', 'idos', 'idas',
  'an', 'en', 'aria', 'eria', 'iria', 'nde', 'ere', 'ire'];
const SUSTANTIVOS = ['ción', 'sión', 'ciones', 'siones', 'dad', 'dades', 'tad', 'miento', 'mientos', 'ismo', 'ismos', 'aje',
  'ajes', 'encia', 'encias', 'ancia', 'ancias', 'ura', 'uras', 'logía', 'logías', 'metro', 'metros', 'grama', 'gramas',
  'ador', 'adores', 'ista', 'istas', 'ización', 'izaciones'];
const ADJETIVOS = ['ico', 'ica', 'icos', 'icas', 'ivo', 'iva', 'ivos', 'ivas', 'able', 'ables', 'ible', 'ibles', 'al', 'ales'];
const terminaEn = (p, lista) => lista.some((s) => p.endsWith(s));

function claseDe(palabra) {
  const p = palabra.toLowerCase();
  if (terminaEn(p, SUSTANTIVOS)) return 'sustantivo';
  if (terminaEn(p, ADJETIVOS)) {
    if (terminaEn(p, ['ico', 'ica', 'icos', 'icas']) && !/[áéíóú]/.test(p)) return '';
    return 'adjetivo';
  }
  return '';
}

const TILDES = {
  metrica: 'métrica', metricas: 'métricas', perdida: 'pérdida', perdidas: 'pérdidas', analisis: 'análisis', logica: 'lógica',
  logicas: 'lógicas', tecnica: 'técnica', tecnicas: 'técnicas', teoria: 'teoría', matematica: 'matemática',
  matematicas: 'matemáticas', matematicos: 'matemáticos', estadistica: 'estadística', numero: 'número', numeros: 'números',
  metodo: 'método', metodos: 'métodos', algebra: 'álgebra', calculo: 'cálculo', introduccion: 'introducción',
  busqueda: 'búsqueda', arbol: 'árbol', arboles: 'árboles', grafico: 'gráfico', graficos: 'gráficos', basico: 'básico',
  basicos: 'básicos', caracteristicas: 'características', heuristica: 'heurística', heuristicas: 'heurísticas',
  automatico: 'automático', automatica: 'automática', semantica: 'semántica', sintactico: 'sintáctico', lexico: 'léxico',
  tema: 'tema', modulo: 'módulo', capitulo: 'capítulo', genetico: 'genético', geneticos: 'genéticos', optimo: 'óptimo',
  optima: 'óptima', dinamica: 'dinámica', dinamico: 'dinámico', electronica: 'electrónica', fisica: 'física',
  quimica: 'química', economia: 'economía', informatica: 'informática', ingenieria: 'ingeniería', practica: 'práctica',
  practicas: 'prácticas', teorico: 'teórico', teorica: 'teórica', avanzada: 'avanzada', computacion: 'computación',
};

function conTildes(palabra) {
  const minus = palabra.toLowerCase();
  let nueva = TILDES[minus];
  if (nueva === undefined) {
    nueva = minus.length > 5 ? minus.replace(/([cs])ion(es)?$/, (_, c, es) => c + (es ? 'iones' : 'ión')) : minus;
  }
  if (nueva === minus) return palabra;
  if (palabra === palabra.toUpperCase()) return nueva.toUpperCase();
  return palabra[0] === palabra[0].toUpperCase() ? nueva[0].toUpperCase() + nueva.slice(1) : nueva;
}

function tallo(ruta) {
  const base = path.posix.basename(String(ruta).replace(/\\/g, '/'));
  const i = base.lastIndexOf('.');
  return i > 0 ? base.slice(0, i) : base;
}

function nombreTema(ruta) {
  const stem = tallo(ruta);
  let nombre = stem.replace(/^[\d\s._\-]+/, '').replace(/_/g, ' ').trim();
  if (!nombre) return stem;
  nombre = nombre.replace(/[A-Za-z]+/g, (m) => conTildes(m));
  return nombre[0].toUpperCase() + nombre.slice(1);
}

function identificador(asignatura, tipo, enunciado, correcta) {
  const texto = [asignatura, tipo, clave(enunciado), clave(correcta)].join('|');
  return crypto.createHash('sha1').update(texto, 'utf8').digest('hex').slice(0, 20);
}

const mayuscula = (t) => (t ? t[0].toUpperCase() + t.slice(1) : t);

function esPlural(termino) {
  const primera = String(termino).split(/\s+/)[0].toLowerCase();
  return primera.endsWith('s') && !primera.endsWith('is') && !primera.endsWith('us');
}

const ARTICULOS = { el: ['m', 's'], del: ['m', 's'], al: ['m', 's'], un: ['m', 's'], la: ['f', 's'], una: ['f', 's'],
  los: ['m', 'p'], unos: ['m', 'p'], las: ['f', 'p'], unas: ['f', 'p'] };
const FEMENINAS = ['ción', 'sión', 'dad', 'tad', 'tud', 'umbre', 'eza', 'ía', 'ura', 'encia', 'ancia', 'ciones', 'siones', 'dades', 'a', 'as'];
const MASCULINAS = ['aje', 'ajes', 'miento', 'mientos', 'ismo', 'ismos', 'ema', 'emas', 'ama', 'or', 'ores', 'o', 'os'];
const SUFIJOS_GENERO = [...FEMENINAS, ...MASCULINAS].sort((a, b) => b.length - a.length);

function genero(palabra) {
  const partes = String(palabra).split(/\s+/).filter(Boolean);
  const p = partes.length ? partes[0].toLowerCase() : '';
  for (const s of SUFIJOS_GENERO) if (p.endsWith(s)) return FEMENINAS.includes(s) ? 'f' : 'm';
  return '';
}

function articuloPrevio(frase, inicio) {
  const m = frase.slice(0, inicio).match(/\b(el|la|los|las|un|una|unos|unas|del|al)\s+$/i);
  return m ? ARTICULOS[m[1].toLowerCase()] : null;
}
const igualConc = (a, b) => !!a && !!b && a[0] === b[0] && a[1] === b[1];

function recortar(texto, maximo = 150) {
  if (texto.length <= maximo) return texto;
  const t = texto.slice(0, maximo);
  const i = t.lastIndexOf(' ');
  return (i > 0 ? t.slice(0, i) : t).replace(/[,;:]+$/, '') + '…';
}

const escapar = (s) => s.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');

// Generador pseudoaleatorio con semilla (para pruebas reproducibles).
function azar(semilla) {
  if (semilla === undefined || semilla === null) return Math.random;
  let a = typeof semilla === 'number' ? semilla : [...String(semilla)].reduce((h, c) => (h * 31 + c.charCodeAt(0)) | 0, 7);
  return () => {
    a |= 0; a = (a + 0x6D2B79F5) | 0;
    let t = Math.imul(a ^ (a >>> 15), 1 | a);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}
function barajar(lista, rng = Math.random) {
  for (let i = lista.length - 1; i > 0; i--) {
    const j = Math.floor(rng() * (i + 1));
    [lista[i], lista[j]] = [lista[j], lista[i]];
  }
  return lista;
}

class Generador {
  constructor(asignatura, fragmentos, semilla) {
    this.asignatura = asignatura;
    this.rng = azar(semilla);
    this.frases = [];
    for (const f of fragmentos) for (const frase of frases(f.texto)) this.frases.push([frase, f.ruta, f.ubicacion]);
    this._glosario();
    this._vocabulario(fragmentos);
  }

  _glosario() {
    this.definiciones = [];
    const vistos = new Set();
    for (const [frase, ruta, ubicacion] of this.frases) {
      const m = frase.match(DEFINICION);
      if (!m) continue;
      let [, articulo, termino, verbo, resto] = m;
      termino = termino.replace(/^[ ,:;]+|[ ,:;]+$/g, '');
      const ws = termino.split(/\s+/);
      const primera = ws[0].toLowerCase();
      if (PALABRAS_VACIAS.has(primera) || ARRANQUES_MALOS.has(primera) || termino.length < 4 || ws.length > 4
        || ws.some((w) => ['esto', 'esta', 'este', 'eso', 'esa', 'ese'].includes(w.toLowerCase()))
        || termino.length > 55 || /\d/.test(termino)
        || ws.some((w) => w.length > 1 && w === w.toUpperCase() && w !== w.toLowerCase() && PALABRAS_VACIAS.has(w.toLowerCase()))) continue;
      resto = resto.replace(/^también\s+/, '');
      if (RESTOS_MALOS.some((r) => resto.toLowerCase().startsWith(r)) || resto.length < 25) continue;
      if (clave(resto).includes(clave(termino))) continue;
      const k = clave(termino) + '\u0000' + clave(resto);
      if (vistos.has(k)) continue;
      vistos.add(k);
      this.definiciones.push({ articulo, termino, verbo, resto: resto.replace(/\.+$/, ''), frase, ruta, ubicacion });
    }
    this.terminos = new Map();
    for (const d of this.definiciones) { const k = clave(d.termino); if (!this.terminos.has(k)) this.terminos.set(k, d); }
  }

  _vocabulario(fragmentos) {
    const df = new Map();
    this.forma = new Map();
    for (const f of fragmentos) {
      const vistas = new Set();
      for (const p of String(f.texto).match(new RegExp(`[${L}]{5,}`, 'g')) || []) {
        const b = p.toLowerCase();
        if (PALABRAS_VACIAS.has(b)) continue;
        vistas.add(b);
        if (!this.forma.has(b)) this.forma.set(b, p !== p.toUpperCase() ? p : b);
      }
      for (const v of vistas) df.set(v, (df.get(v) || 0) + 1);
    }
    this.df = df;
    this.nFragmentos = Math.max(1, fragmentos.length);
    this.minimoDf = this.nFragmentos >= 6 ? 2 : 1;
    const limite = Math.max(3, this.nFragmentos * 0.25);
    this.vocabulario = [...df.entries()].filter(([w, n]) => n >= 1 && n <= limite && w.length >= 6).map(([w]) => w);
  }

  _distractoresTermino(correcto, ruta, dificultad, n = 3, concordancia = null) {
    const k = clave(correcto.termino);
    const plural = esPlural(correcto.termino);
    const candidatos = [];
    for (const [kt, d] of this.terminos) {
      if (kt === k || k.includes(kt) || kt.includes(k)) continue;
      if (concordancia && !igualConc(ARTICULOS[d.articulo.toLowerCase()], concordancia)) continue;
      let puntos = this.rng();
      if (esPlural(d.termino) === plural) puntos += 1.0;
      if (dificultad === 'Avanzada' && d.ruta === ruta) puntos += 1.5;
      else if (dificultad === 'Básica' && d.ruta !== ruta) puntos += 0.8;
      candidatos.push([puntos, d.termino]);
    }
    candidatos.sort((a, b) => b[0] - a[0]);
    const elegidos = [];
    const claves = new Set([k]);
    for (const [, t] of candidatos) {
      if (!claves.has(clave(t))) { elegidos.push(t); claves.add(clave(t)); }
      if (elegidos.length === n) break;
    }
    return elegidos;
  }

  _distractoresPalabra(palabra, frase, dificultad, n = 3, concordancia = null) {
    const base = palabra.toLowerCase();
    const sufijo = sinTildes(base).slice(-3);
    const enFrase = new Set((frase.match(/[\p{L}\p{N}_]+/gu) || []).map((w) => w.toLowerCase()));
    const candidatos = [];
    for (const w of this.vocabulario) {
      if (w === base || enFrase.has(w) || sinTildes(w).slice(0, 5) === sinTildes(base).slice(0, 5)) continue;
      if (this.df.get(w) < this.minimoDf || (terminaEn(sinTildes(w), SUFIJOS_VERBALES) && !terminaEn(w, SUFIJOS_TECNICOS))) continue;
      if (esPlural(w) !== esPlural(base)) continue;
      if (concordancia && genero(w) !== concordancia[0]) continue;
      if (!concordancia && genero(base) && genero(w) !== genero(base)) continue;
      if (claseDe(w) !== claseDe(base)) continue;
      let puntos = this.rng();
      if (sinTildes(w).slice(-3) === sufijo) puntos += dificultad !== 'Básica' ? 2.0 : 1.0;
      else if (sinTildes(w).slice(-1) === sinTildes(base).slice(-1)) puntos += 0.7;
      puntos -= Math.abs(w.length - base.length) * 0.08;
      candidatos.push([puntos, w]);
    }
    candidatos.sort((a, b) => b[0] - a[0]);
    const elegidos = candidatos.slice(0, n).map(([, w]) => this._igualarForma(w, palabra));
    return elegidos.length === n ? elegidos : [];
  }

  _igualarForma(palabra, modelo) {
    const forma = this.forma.get(palabra) || palabra;
    if (modelo[0] === modelo[0].toUpperCase() && modelo[0] !== modelo[0].toLowerCase()) return mayuscula(forma);
    return forma[0] === forma[0].toUpperCase() && forma !== forma.toUpperCase() ? forma.toLowerCase() : forma;
  }

  _crear(tipo, enunciado, opciones, correcta, explicacion, cita, ruta, ubicacion, dificultad, formato = 'definicion', motivos = null) {
    const orden = opciones.map((_, i) => i);
    if (tipo !== 'vf') barajar(orden, this.rng);
    const mezcladas = orden.map((i) => opciones[i]);
    const mot = motivos && motivos.length === opciones.length ? orden.map((i) => motivos[i]) : [];
    return {
      id: identificador(this.asignatura, tipo, enunciado, opciones[correcta]), asignatura: this.asignatura, ruta, ubicacion,
      origen: 'auto', tipo, dificultad, enunciado, opciones: mezcladas, respuesta: orden.indexOf(correcta),
      explicacion, cita, formato: tipo === 'vf' ? 'vf' : formato, motivos: mot,
    };
  }

  _queEs(termino) {
    const d = this.terminos.get(clave(termino));
    if (!d) return `«${mayuscula(termino)}» es otro concepto del temario.`;
    return `«${mayuscula(termino)}» ${d.verbo} ${recortar(d.resto, 110)}.`;
  }

  definicion(d, dificultad) {
    if (['se denomina', 'se conoce como', 'se llama'].includes(d.verbo)) return null;
    const distractores = this._distractoresTermino(d, d.ruta, dificultad);
    if (distractores.length < 3) return null;
    let descripcion = ['es', 'son'].includes(d.verbo) ? (esPlural(d.termino) ? 'Son ' : 'Es ') : '';
    descripcion += (!['es', 'son'].includes(d.verbo) ? d.verbo + ' ' : '') + d.resto;
    const enunciado = '¿Qué concepto corresponde a esta descripción?\n«' + mayuscula(descripcion.trim()) + '.»';
    const opciones = [mayuscula(d.termino), ...distractores.map(mayuscula)];
    const explicacion = `La descripción corresponde a ${d.articulo.toLowerCase()} ${d.termino}. Las otras opciones son conceptos del temario que se definen de otra forma.`;
    const motivos = [`Correcta: así define el temario ${d.articulo.toLowerCase()} ${d.termino}.`, ...distractores.map((t) => this._queEs(t))];
    return this._crear('opcion', enunciado, opciones, 0, explicacion, d.frase, d.ruta, d.ubicacion, dificultad, 'definicion', motivos);
  }

  static _descripcion(d) {
    const texto = ['es', 'son'].includes(d.verbo) ? d.resto : d.verbo + ' ' + d.resto;
    return mayuscula(recortar(texto.trim()));
  }

  inversa(d, dificultad) {
    const nombres = ['se denomina', 'se conoce como', 'se llama'];
    if (nombres.includes(d.verbo)) return null;
    const vecinos = this._distractoresTermino(d, d.ruta, dificultad, 6).map((t) => this.terminos.get(clave(t)))
      .filter((v) => v && !nombres.includes(v.verbo)).slice(0, 3);
    if (vecinos.length < 3) return null;
    const opciones = [Generador._descripcion(d), ...vecinos.map((v) => Generador._descripcion(v))];
    if (new Set(opciones.map(clave)).size < 4) return null;
    const enunciado = `¿Qué describe mejor ${d.articulo.toLowerCase()} ${d.termino}?`;
    const explicacion = `${mayuscula(d.articulo.toLowerCase())} ${d.termino} ${d.verbo} ${d.resto}. Las otras descripciones corresponden a: ${vecinos.map((v) => v.termino).join(', ')}.`;
    const motivos = [`Correcta: es la definición de ${d.termino} del temario.`, ...vecinos.map((v) => `Esa descripción es la de «${v.termino}», no la de ${d.termino}.`)];
    return this._crear('opcion', enunciado, opciones, 0, explicacion, d.frase, d.ruta, d.ubicacion, dificultad, 'definicion', motivos);
  }

  falsa(d, dificultad) {
    if (d.frase.length > 230) return null;
    const otro = this._distractoresTermino(d, d.ruta, dificultad, 1, ARTICULOS[d.articulo.toLowerCase()]);
    if (!otro.length) return null;
    const cambiada = d.frase.replace(new RegExp(escapar(d.termino), 'i'), otro[0]);
    if (cambiada === d.frase) return null;
    let ciertas = this.definiciones.filter((x) => ![clave(d.termino), clave(otro[0])].includes(clave(x.termino)) && x.frase.length <= 230);
    barajar(ciertas, this.rng);
    ciertas = [...ciertas.filter((x) => x.ruta === d.ruta), ...ciertas.filter((x) => x.ruta !== d.ruta)];
    const elegidas = [];
    const vistos = new Set();
    for (const x of ciertas) {
      if (!vistos.has(clave(x.termino))) { elegidas.push(x.frase); vistos.add(clave(x.termino)); }
      if (elegidas.length === 3) break;
    }
    if (elegidas.length < 3) return null;
    const explicacion = `Es falsa porque eso no lo hace ${otro[0]}, sino ${d.termino}. Las otras tres afirmaciones las recoge el temario.`;
    const motivos = [`Es la falsa: eso no es ${otro[0]}, sino ${d.termino}.`, 'Es cierta: el temario lo dice así.', 'Es cierta: el temario lo dice así.', 'Es cierta: el temario lo dice así.'];
    return this._crear('opcion', '¿Cuál de estas afirmaciones es FALSA?', [cambiada, ...elegidas], 0, explicacion, d.frase, d.ruta, d.ubicacion, dificultad, 'falsa', motivos);
  }

  completar(frase, ruta, ubicacion, dificultad) {
    for (const [, d] of this.terminos) {
      if (d.termino.split(/\s+/).length < 2) continue;
      const patron = new RegExp(`(?<![\\p{L}\\p{N}_])${escapar(d.termino)}(?![\\p{L}\\p{N}_])`, 'iu');
      const m = patron.exec(frase);
      if (m && d.frase !== frase && this.terminos.size >= 4) {
        const distractores = this._distractoresTermino(d, ruta, dificultad, 3, articuloPrevio(frase, m.index));
        if (distractores.length === 3) {
          const hueco = frase.slice(0, m.index) + '_____' + frase.slice(m.index + m[0].length);
          const motivos = [`Correcta: la frase habla de ${d.termino}.`, ...distractores.map((t) => this._queEs(t))];
          return this._crear('opcion', 'Completa la frase:\n«' + hueco + '»', [m[0], ...distractores], 0,
            `El concepto que falta es «${m[0]}».`, frase, ruta, ubicacion, dificultad, 'completar', motivos);
        }
      }
    }
    const candidatas = [];
    const re = new RegExp(`[${L}]{6,}`, 'g');
    let m;
    while ((m = re.exec(frase))) {
      const w = m[0].toLowerCase();
      if (PALABRAS_VACIAS.has(w) || !this.df.has(w) || m.index === 0) continue;
      const n = this.df.get(w);
      if (n > Math.max(3, this.nFragmentos * 0.25) || n < this.minimoDf) continue;
      if (!claseDe(w)) continue;
      let puntos = Math.log(this.nFragmentos / n) + this.rng() * 0.3;
      if (terminaEn(w, SUFIJOS_TECNICOS)) puntos += 1.5;
      candidatas.push([puntos, m[0], m.index]);
    }
    candidatas.sort((a, b) => b[0] - a[0]);
    for (const [, palabra, inicio] of candidatas.slice(0, 3)) {
      const conc = articuloPrevio(frase, inicio);
      if (conc && genero(palabra) !== conc[0]) continue;
      const distractores = this._distractoresPalabra(palabra, frase, dificultad, 3, conc);
      if (distractores.length === 3) {
        const hueco = frase.slice(0, inicio) + '_____' + frase.slice(inicio + palabra.length);
        return this._crear('opcion', 'Completa la frase:\n«' + hueco + '»', [palabra, ...distractores], 0,
          `La palabra que falta es «${palabra}».`, frase, ruta, ubicacion, dificultad, 'completar');
      }
    }
    return null;
  }

  verdaderoFalso(d, dificultad) {
    const verdadera = this.rng() < 0.5;
    let afirmacion, explicacion;
    if (verdadera) {
      afirmacion = d.frase;
      explicacion = 'Es verdadero: el temario lo afirma tal cual.';
    } else {
      const otros = this._distractoresTermino(d, d.ruta, dificultad, 1, ARTICULOS[d.articulo.toLowerCase()]);
      if (!otros.length) return null;
      afirmacion = d.frase.replace(new RegExp(escapar(d.termino), 'i'), otros[0]);
      if (afirmacion === d.frase) return null;
      explicacion = `Es falso: lo que se describe no es ${otros[0]}, sino ${d.termino}.`;
    }
    return this._crear('vf', '¿Verdadero o falso?\n«' + afirmacion + '»', ['Verdadero', 'Falso'], verdadera ? 0 : 1,
      explicacion, d.frase, d.ruta, d.ubicacion, dificultad);
  }

  *_preguntaDeDefinicion(d, dificultad, formatos) {
    let pesos = { ...(Generador.PESOS[dificultad] || Generador.PESOS.Intermedia) };
    if (formatos && formatos.size) {
      const f = Object.fromEntries(Object.entries(pesos).filter(([k]) => formatos.has(k !== 'inversa' ? k : 'definicion')));
      if (Object.keys(f).length) pesos = f;
    }
    const orden = [];
    while (Object.keys(pesos).length) {
      const claves = Object.keys(pesos);
      const total = claves.reduce((s, k) => s + pesos[k], 0);
      let r = this.rng() * total;
      let elegido = claves[claves.length - 1];
      for (const k of claves) { r -= pesos[k]; if (r <= 0) { elegido = k; break; } }
      orden.push(elegido);
      delete pesos[elegido];
    }
    for (const k of orden) {
      const p = k === 'completar' ? this.completar(d.frase, d.ruta, d.ubicacion, dificultad) : this[k](d, dificultad);
      if (p) yield p;
    }
  }

  generar(cantidad, dificultad = 'Intermedia', tipo = 'variado', excluir = [], formatos = null) {
    const fmts = new Set((formatos || []).filter((f) => ['definicion', 'completar', 'falsa'].includes(f)));
    const excl = new Set(excluir);
    const resultado = [];
    const enunciados = new Set();
    const anadir = (p) => {
      if (p && !excl.has(p.id) && !enunciados.has(clave(p.enunciado))) {
        resultado.push(p); enunciados.add(clave(p.enunciado)); return true;
      }
      return false;
    };
    const porTema = new Map();
    const lista = (r) => { if (!porTema.has(r)) porTema.set(r, []); return porTema.get(r); };
    for (const d of this.definiciones) lista(d.ruta).push(['def', d]);
    for (const f of this.frases) lista(f[1]).push(['frase', f]);
    for (const l of porTema.values()) {
      barajar(l, this.rng);
      l.sort((a, b) => (a[0] === 'def') - (b[0] === 'def'));
    }
    const temas = barajar([...porTema.keys()], this.rng);
    let intentos = 0;
    const quedan = () => [...porTema.values()].some((l) => l.length);
    while (resultado.length < cantidad && quedan() && intentos < cantidad * 40) {
      for (const tema of temas) {
        const l = porTema.get(tema);
        if (resultado.length >= cantidad || !l.length) continue;
        intentos++;
        const [clase, dato] = l.pop();
        const quieroVf = tipo === 'vf' || (tipo === 'variado' && this.rng() < 0.3);
        if (tipo === 'vf' && clase !== 'def') continue;
        if (clase === 'def') {
          if (quieroVf) anadir(this.verdaderoFalso(dato, dificultad));
          else for (const p of this._preguntaDeDefinicion(dato, dificultad, fmts)) { if (anadir(p)) break; }
        } else if (!fmts.size || fmts.has('completar')) {
          anadir(this.completar(dato[0], dato[1], dato[2], dificultad));
        }
      }
    }
    return resultado;
  }
}
Generador.PESOS = {
  Básica: { definicion: 3, inversa: 2, falsa: 1, completar: 1 },
  Intermedia: { definicion: 2, inversa: 2, falsa: 2, completar: 1 },
  Avanzada: { definicion: 1, inversa: 2, falsa: 3, completar: 1 },
};

module.exports = { Generador, nombreTema, identificador, mayuscula, recortar, azar, barajar, tallo };
