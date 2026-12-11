'use strict';
// Motor del profesor (port de motor.py + estudio.py + herramientas.py).
//   Modos de test: rapido (sin IA), ia (solo IA) y mixto (empieza al instante y la IA sustituye las
//   preguntas rápidas que aún no has visto).
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
const ia = require('./ia');
const { Banco, REPASO_DIAS } = require('./banco');
const { Generador, nombreTema, identificador, mayuscula, barajar } = require('./generador');
const T = require('./temas');
const { FORMATOS, clave, esProsa, frases, limpiar, raices, raiz, terminos } = require('./texto');
const { extraer } = require('./extraer');

const CANTIDADES = [5, 10, 15, 20, 25, 30];
const DIFICULTADES = ['Básica', 'Intermedia', 'Avanzada'];
const CONFIG_INICIAL = { modo: 'mixto', n: 10, dificultad: 'Intermedia', tipo: 'variado', correccion: 'inmediata',
  penalizar: false, temas: [], revision: false, modelo: '', auto_guardar: true, limite: 0, formatos: [], reserva: true };
const LIMITE_RESUMEN = 4800;
const LIMITE_PASAJE = 2200;
const RESERVA = 4;
const DIAS_SEMANA = ['lun', 'mar', 'mié', 'jue', 'vie', 'sáb', 'dom'];
const LOGROS = [
  ['primer_test', 'Primer paso', 'Termina tu primer test', 1],
  ['racha3', 'Constancia', 'Estudia 3 días seguidos', 3],
  ['racha7', 'Imparable', 'Estudia 7 días seguidos', 7],
  ['preguntas100', 'Centenario', 'Responde 100 preguntas', 100],
  ['preguntas500', 'Veterano', 'Responde 500 preguntas', 500],
  ['precision80', 'Francotirador', '80 % de aciertos con al menos 50 respuestas', 80],
  ['tarjetas50', 'Memoria de elefante', 'Repasa 50 tarjetas', 50],
  ['dominadas20', 'Lo tengo grabado', 'Domina 20 tarjetas (repasadas con éxito varias veces)', 20],
  ['desarrollo10', 'Pluma de oro', 'Responde 10 preguntas de desarrollo', 10],
  ['matricula', 'Matrícula', 'Saca un 9 o más en una pregunta de desarrollo', 1],
  ['simulacro', 'Listo para el examen', 'Aprueba un simulacro de examen', 1],
  ['bibliotecario', 'Bibliotecario', 'Ten resumidos todos los temas', 1],
  ['maraton', 'Maratón', 'Estudia 5 horas con el temporizador', 300],
  ['sin_fallos', 'Sin cuentas pendientes', 'Vacía «Mis fallos» después de haber fallado', 1],
];

class ErrorProfesor extends Error { constructor(m) { super(m); this.name = 'ErrorProfesor'; } }

// ----------------------------------------------------------------- utilidades
const ahora = () => Date.now() / 1000;
const dosDig = (n) => String(n).padStart(2, '0');
const iso = (d) => `${d.getFullYear()}-${dosDig(d.getMonth() + 1)}-${dosDig(d.getDate())}`;
const hoy = () => { const d = new Date(); d.setHours(0, 0, 0, 0); return d; };
const hoyEpoch = () => hoy().getTime() / 1000;
const masDias = (d, n) => { const x = new Date(d); x.setDate(x.getDate() + n); return x; };
const deIso = (t) => { const [a, m, d] = String(t).slice(0, 10).split('-').map(Number); const x = new Date(a, m - 1, d); return Number.isNaN(x.getTime()) || !a ? null : x; };
const diasEntre = (a, b) => Math.round((b - a) / 86400000);
const diaSemana = (d) => (d.getDay() + 6) % 7; // lunes = 0
const cuenta = (n, uno, varios) => `${n} ${n === 1 ? uno : varios}`;
const dias = (n) => (n === 0 ? 'hoy' : n === 1 ? 'mañana' : `en ${n} días`);
const contar = (lista, clave) => { const c = new Map(); for (const x of lista) { const k = clave(x); c.set(k, (c.get(k) || 0) + 1); } return c; };
const azarEntero = (n) => Math.floor(Math.random() * n);
const elegir = (lista) => lista[azarEntero(lista.length)];
const muestra = (n) => barajar([...Array(n).keys()]);
const xpPara = (nivel) => Math.floor((120 * (nivel - 1) * nivel) / 2);

function racha(actividad, h = hoy()) {
  let dia = actividad[iso(h)] ? h : masDias(h, -1);
  let n = 0;
  while (actividad[iso(dia)]) { n++; dia = masDias(dia, -1); }
  return n;
}

function claveFormato(p) {
  if (p.tipo === 'vf') return 'vf';
  const f = p.formato || '';
  if (f in ia.FORMATOS) return f;
  return String(p.enunciado || '').startsWith('Completa') ? 'completar' : 'definicion';
}
const nombreFormato = (p) => { const c = claveFormato(p); return c === 'vf' ? 'Verdadero o falso' : ia.FORMATOS[c][0]; };

function extracto(texto, buscadas, limite = 900) {
  if (texto.length <= limite) return texto;
  const trozos = texto.split(/(?<=[.!?:;])\s+|\n+/).map((t) => t.trim()).filter(Boolean);
  const b = new Set(buscadas);
  const puntos = trozos.map((t) => raices(t).filter((r) => b.has(r)).length);
  const vecinos = puntos.map((p, i) => p + 0.4 * ((i ? puntos[i - 1] : 0) + (i + 1 < puntos.length ? puntos[i + 1] : 0)));
  const orden = trozos.map((_, i) => i).sort((x, y) => vecinos[y] - vecinos[x] || x - y);
  const elegidos = new Set();
  let total = 0;
  for (const i of orden) {
    if (total + trozos[i].length > limite && elegidos.size) continue;
    elegidos.add(i);
    total += trozos[i].length + 1;
    if (total >= limite) break;
  }
  const salida = [];
  let anterior = -2;
  for (const i of [...elegidos].sort((a, c) => a - c)) {
    if (anterior >= 0 && i !== anterior + 1) salida.push('[…]');
    salida.push(trozos[i]);
    anterior = i;
  }
  return salida.join(' ').slice(0, limite + 200);
}

const escaparHtml = (t) => String(t ?? '').replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' })[c]);
function markdownHtml(md) {
  const salida = [];
  let enLista = false;
  for (const linea of String(md).split('\n')) {
    const vineta = linea.startsWith('- ') || linea.startsWith('  - ');
    const texto = escaparHtml(vineta ? linea.replace(/^[- ]+/, '').trim() : linea.trim()).replace(/\*\*(.+?)\*\*/g, '<b>$1</b>');
    if (vineta) { if (!enLista) { salida.push('<ul>'); enLista = true; } salida.push(`<li>${texto}</li>`); continue; }
    if (enLista) { salida.push('</ul>'); enLista = false; }
    if (linea.startsWith('## ')) salida.push(`<h4>${texto.slice(3)}</h4>`);
    else if (texto) salida.push(`<p>${texto}</p>`);
  }
  if (enLista) salida.push('</ul>');
  return salida.join('\n');
}

function listarArchivos(raiz) {
  const salida = [];
  const recorrer = (dir) => {
    let entradas = [];
    try { entradas = fs.readdirSync(dir, { withFileTypes: true }); } catch { return; }
    for (const e of entradas) {
      const completo = path.join(dir, e.name);
      if (e.isDirectory()) recorrer(completo);
      else if (e.isFile() && FORMATOS.has(path.extname(e.name).toLowerCase()) && !e.name.startsWith('~$')) salida.push(completo);
    }
  };
  recorrer(raiz);
  return salida.sort();
}

// ========================================================================= Motor
class Motor {
  constructor(carpetaDatos, emitir = () => {}) {
    this.datos = carpetaDatos;
    fs.mkdirSync(carpetaDatos, { recursive: true });
    this.banco = new Banco(path.join(carpetaDatos, 'profesor.sqlite'));
    this.emitir = emitir;
    this.asignatura = null;
    this.fragmentos = [];
    this.firmas = {};
    this.indiceBusqueda = null;
    this.iaEstado = { disponible: false, modelos: [], modelo: '' };
    this.cacheMazo = null;
    this.cacheGlosario = null;
    this.cacheGrupos = null;
    this.examenes = [];
    this.tareas = new Map();
    this.generacion = null;   // AbortController del test en curso
    this.reserva = null;
    this.resumenesCtrl = null;
    this.temasCtrl = null;
    this.ronda = 0;
    this.rondaReserva = 0;
    this.rutasSesion = new Map();
    ia.configurar(path.join(path.dirname(carpetaDatos), 'ia.json'));
    this._migrarBancoAntiguo();
  }

  cerrar() {
    this.detenerGeneracion(); this.detenerReserva(); this.detenerResumenes(); this.detenerTemas();
    this.banco.cerrar();
  }

  _codigo() {
    if (!this.asignatura) throw new ErrorProfesor('Abre primero una asignatura.');
    return this.asignatura.codigo;
  }
  _rutaArchivo(ruta) { return path.join(this.asignatura.temario, ruta); }

  // ================================================================ temario
  async hola({ codigo, nombre, temario, examenes }) {
    this.detenerGeneracion(); this.detenerReserva(); this.detenerResumenes(); this.detenerTemas();
    this.asignatura = { codigo, nombre: nombre || codigo, temario: String(temario) };
    this.cacheMazo = null; this.cacheGlosario = null; this.cacheGrupos = null;
    this.ponerExamenes(examenes);
    const archivos = await this.indexar();
    const config = { ...CONFIG_INICIAL, ...this.banco.ajustes(codigo) };
    await this.comprobarIa(config.modelo || '');
    const pendiente = this.banco.sesionPendiente(codigo);
    this.organizarTemas();
    return { asignatura: this.asignatura, archivos, config, ia: this.iaEstado,
      pendiente: pendiente ? this._resumenSesion(pendiente) : null, resumen: this._resumenProgreso(), inicio: this.inicio(),
      chat: this.conversacion().chat };
  }

  async indexar() {
    const raizT = this.asignatura.temario;
    const codigo = this.asignatura.codigo;
    fs.mkdirSync(raizT, { recursive: true });
    const conocidos = this.banco.archivos(codigo);
    const presentes = new Map();
    for (const completo of listarArchivos(raizT)) presentes.set(path.relative(raizT, completo).split(path.sep).join('/'), completo);
    for (const rel of Object.keys(conocidos)) if (!presentes.has(rel)) this.banco.olvidarArchivo(codigo, rel);
    const cambiados = [];
    for (const [rel, completo] of presentes) {
      const st = fs.statSync(completo);
      const firma = `${st.size}:${Math.floor(st.mtimeMs / 1000)}`;
      if (!conocidos[rel] || conocidos[rel].firma !== firma) cambiados.push([rel, completo, firma]);
    }
    for (let i = 0; i < cambiados.length; i++) {
      const [rel, completo, firma] = cambiados[i];
      this.emitir({ evento: 'leyendo', archivo: path.basename(completo), hechos: i, total: cambiados.length });
      try {
        const paginas = await extraer(completo);
        const frags = paginas.map(([u, t]) => [u, limpiar(t)]).filter(([, t]) => t.length >= 40);
        this.banco.guardarArchivo(codigo, rel, firma, paginas.length, frags, frags.length ? '' : 'Sin texto legible (¿PDF escaneado? necesita OCR).');
      } catch (e) {
        this.banco.guardarArchivo(codigo, rel, firma, 0, [], `No se pudo leer: ${e.message}`);
      }
    }
    if (cambiados.length) this.emitir({ evento: 'leyendo', archivo: '', hechos: cambiados.length, total: cambiados.length, fin: true });
    this.fragmentos = this.banco.fragmentos(codigo);
    this.firmas = {};
    for (const [r, a] of Object.entries(this.banco.archivos(codigo))) this.firmas[r] = a.firma;
    this.indiceBusqueda = null; this.cacheMazo = null; this.cacheGlosario = null; this.cacheGrupos = null;
    const conteo = contar(this.fragmentos, (f) => f.ruta);
    const preguntasIa = contar(this.banco.preguntas(codigo, { origen: 'ia' }), (p) => p.ruta);
    const archivos = Object.entries(this.banco.archivos(codigo)).sort(([a], [b]) => a.localeCompare(b)).map(([rel, info]) => ({
      ruta: rel, tema: nombreTema(rel), paginas: info.paginas, fragmentos: conteo.get(rel) || 0,
      preguntas_ia: preguntasIa.get(rel) || 0, error: info.error }));
    return this.conGrupos(archivos);
  }

  _rutas(config) {
    const validas = new Set(this.fragmentos.map((f) => f.ruta));
    const elegidas = (config.temas || []).filter((r) => validas.has(r));
    return elegidas.length ? elegidas : [...validas].sort();
  }
  _rutasLegibles() {
    const vistas = [];
    const s = new Set();
    for (const f of this.fragmentos) if (!s.has(f.ruta)) { s.add(f.ruta); vistas.push(f.ruta); }
    return vistas;
  }
  _fragmentosDe(ruta) { return this.fragmentos.filter((f) => f.ruta === ruta); }

  // ----------------------------------------------------------------- temas
  grupos() {
    const codigo = this.asignatura.codigo;
    const rutas = Object.keys(this.banco.archivos(codigo)).sort();
    const f = T.firma(rutas);
    if (this.cacheGrupos && this.cacheGrupos[0] === codigo && this.cacheGrupos[1] === f) return this.cacheGrupos[2];
    const [guardado] = this.banco.recuerdo(codigo, T.CLAVE_MEMORIA);
    const propuesta = guardado && guardado.firma === f ? guardado.propuesta : null;
    const grupos = T.agrupar(rutas, propuesta);
    this.cacheGrupos = [codigo, f, grupos];
    return grupos;
  }
  conGrupos(lista) {
    if (!this.asignatura) return lista;
    const g = this.grupos();
    return lista.map((item) => ({ ...item, ...(g[item.ruta] || { grupo: T.SIN_TEMA, grupo_orden: 999, orden: 9999, numero: null }) }))
      .sort((a, b) => a.grupo_orden - b.grupo_orden || a.orden - b.orden);
  }
  temasIaPendiente() {
    const codigo = this.asignatura.codigo;
    const rutas = Object.keys(this.banco.archivos(codigo));
    if (rutas.length < 2) return false;
    const [g] = this.banco.recuerdo(codigo, T.CLAVE_MEMORIA);
    return !(g && g.firma === T.firma(rutas));
  }
  organizarTemas(forzar = false) {
    if (!this.asignatura || !(forzar || this.temasIaPendiente())) return { trabajando: false };
    if (this.temasCtrl) return { trabajando: true };
    if (!this.iaEstado.disponible || !this.iaEstado.modelo) return { trabajando: false };
    const codigo = this.asignatura.codigo;
    const nombre = this.asignatura.nombre;
    const rutas = Object.keys(this.banco.archivos(codigo)).sort();
    const extractos = {};
    for (const f of this.fragmentos) if (!(f.ruta in extractos) && !T.numerado(f.ruta)) extractos[f.ruta] = f.texto.replace(/\s+/g, ' ').slice(0, 110);
    const modelo = this.iaEstado.modelo;
    const ctrl = new AbortController();
    this.temasCtrl = ctrl;
    (async () => {
      this.emitir({ evento: 'temas', estado: 'trabajando' });
      try {
        const propuesta = await T.propuestaIa(ia, modelo, nombre, rutas, extractos, ctrl.signal);
        this.banco.recordar(codigo, T.CLAVE_MEMORIA, { firma: T.firma(rutas), propuesta, modelo });
        this.cacheGrupos = null;
        if (this.asignatura && this.asignatura.codigo === codigo) this.emitir({ evento: 'temas', estado: 'listo' });
      } catch (e) {
        this.emitir({ evento: 'temas', estado: e instanceof ia.Cancelado ? 'parado' : 'error', mensaje: e.message });
      } finally {
        if (this.temasCtrl === ctrl) this.temasCtrl = null;
      }
    })();
    return { trabajando: true };
  }
  detenerTemas() { if (this.temasCtrl) { this.temasCtrl.abort(); this.temasCtrl = null; } }

  // ===================================================================== IA
  async comprobarIa(preferido = '') {
    ia.configurar();
    let disponibles = await ia.modelos();
    if (disponibles === null) disponibles = await ia.modelos(8000);
    this.iaEstado = { disponible: !!(disponibles && disponibles.length), modelos: disponibles || [],
      modelo: ia.modeloRecomendado(disponibles || [], preferido), instalado: ia.instalado(), servidor: ia.nombreServidor(),
      proveedor: ia.CONFIG.proveedor, aviso: ia.CONFIG.aviso || '', url: ia.CONFIG.url };
    return this.iaEstado;
  }
  async arrancarIa() {
    ia.configurar();
    if (!(await ia.arrancar())) {
      if (ia.esOllama()) throw new ErrorProfesor('No he podido arrancar Ollama. Ábrelo desde el menú Inicio o instálalo desde ollama.com.');
      throw new ErrorProfesor(`No consigo conectar con ${ia.nombreServidor()} en ${ia.CONFIG.url}. Comprueba que está encendido y revisa datos/ia.json (ver CONECTAR_IA.md).`);
    }
    return { ia: await this.comprobarIa() };
  }
  async _iaLista() {
    if (!this.iaEstado.disponible) await this.comprobarIa();
    return this.iaEstado.disponible && this.iaEstado.modelo;
  }
  precalentar(modelo = '') {
    modelo = modelo || this.iaEstado.modelo;
    if (!modelo) return { cargando: false };
    (async () => {
      this.emitir({ evento: 'ia', estado: 'cargando', modelo });
      const listo = await ia.precalentar(modelo);
      this.emitir({ evento: 'ia', estado: listo ? 'lista' : 'error', modelo });
      if (listo) this.reservar();
    })();
    return { cargando: true };
  }
  elegirModelo(modelo) {
    const codigo = this._codigo();
    if (modelo && this.iaEstado.modelos.includes(modelo)) this.iaEstado.modelo = modelo;
    this.banco.guardarAjustes(codigo, { ...CONFIG_INICIAL, ...this.banco.ajustes(codigo), modelo: this.iaEstado.modelo });
    return { ia: this.iaEstado };
  }

  _nuevaTarea(id) {
    const ctrl = new AbortController();
    if (id !== undefined && id !== null) this.tareas.set(id, ctrl);
    return ctrl;
  }
  _finTarea(id) { this.tareas.delete(id); }
  cancelar(id = null) {
    for (const [k, c] of this.tareas) if (id === null || k === id) c.abort();
    return {};
  }
  _emisorParcial(id, tipo, cada = 0.3, transformar = ia.textoRico, extra = {}) {
    let momento = 0;
    return (parcial) => {
      const t = Date.now() / 1000;
      if (t - momento > cada) {
        momento = t;
        this.emitir({ evento: 'parcial', id, tipo, texto: transformar ? transformar(parcial) : '', caracteres: parcial.length, ...extra });
      }
    };
  }
  _traducirError(e, mensajeCancelado) {
    if (e instanceof ia.Cancelado) return new ErrorProfesor(mensajeCancelado);
    if (e instanceof ia.ErrorIA) return new ErrorProfesor(e.message);
    return e;
  }

  // ================================================================== tests
  async empezar(entrada = {}) {
    if (!this.asignatura) throw new ErrorProfesor('Abre primero una asignatura.');
    const config = { ...CONFIG_INICIAL, ...entrada };
    const deFallos = !!config.fallos;
    const repetir = config.repetir;
    if (config.simulacro) Object.assign(config, { correccion: 'final', penalizar: true, limite: config.limite || 60 });
    if (!CANTIDADES.includes(config.n) && !(deFallos && config.n === 0)) config.n = 10;
    if (!DIFICULTADES.includes(config.dificultad)) config.dificultad = 'Intermedia';
    config.formatos = (config.formatos || []).filter((f) => f in ia.FORMATOS);
    const codigo = this.asignatura.codigo;
    if (!this.fragmentos.length) throw new ErrorProfesor('No hay apuntes legibles en el Temario de esta asignatura. Copia allí tus PDF, Word, PowerPoint o archivos de texto y vuelve a abrir el profesor.');
    if (deFallos || repetir) config.modo = 'rapido';
    else if (config.modo !== 'rapido' && !this.iaEstado.disponible) {
      await this.comprobarIa(config.modelo || '');
      if (!this.iaEstado.disponible) {
        if (config.modo === 'ia') throw new ErrorProfesor(`La IA (${ia.nombreServidor()}) no está disponible. Ábrela o elige el modo Rápido.`);
        config.modo = 'rapido';
      }
    }
    const deLectura = !!((config.paginas && config.paginas.length) || config.texto);
    if (deLectura) config.modo = 'rapido';
    if (!deFallos && !repetir && !deLectura && !config.repaso && !config.simulacro && !config.efimero) {
      const { repaso, fallos, efimero, paginas, texto, ruta, ...guardar } = config;
      this.banco.guardarAjustes(codigo, guardar);
    }
    let rutas = this._rutas(config);
    let n = config.n;
    let elegidas;
    if (repetir) {
      const anterior = this._sesion(repetir);
      const ids = anterior.preguntas.map((e, i) => [e, anterior.respuestas[i]])
        .filter(([e, r]) => e.id && (!(r && r.correcta) || (r && r.dudosa))).map(([e]) => e.id);
      elegidas = ids.map((i) => this.banco.pregunta(i)).filter((p) => p && !p.descartada).map((p) => [p, false]);
      if (!elegidas.length) throw new ErrorProfesor('En ese test no fallaste ninguna pregunta. ¡Enhorabuena!');
      barajar(elegidas);
      config.n = elegidas.length;
      rutas = anterior.config.rutas || rutas;
    } else if (deFallos) {
      const guardadas = this.banco.guardadas(codigo);
      if (!guardadas.length) throw new ErrorProfesor('Aún no tienes preguntas en «Mis fallos». Se guardan solas cuando fallas una pregunta (o con el botón «Guardar en mis fallos»).');
      barajar(guardadas);
      elegidas = (n ? guardadas.slice(0, n) : guardadas).map((p) => [p, false]);
    } else {
      elegidas = this._elegirPreguntas(config, rutas, n);
    }
    if (config.repaso && !elegidas.length) throw new ErrorProfesor('No tienes fallos pendientes de repaso en estos temas. ¡Buen trabajo!');
    if (!elegidas.length && deLectura) throw new ErrorProfesor('Hay muy poco texto aquí para hacer preguntas. Selecciona un trozo más largo o haz el test de todo el tema.');
    if (!elegidas.length && config.modo === 'rapido') throw new ErrorProfesor('No he encontrado suficientes frases claras en el temario para hacer preguntas. Prueba con el modo IA o añade apuntes con más texto.');
    const entradas = elegidas.map(([p, provisional]) => ({
      id: p.id, orden: p.tipo === 'vf' ? [0, 1] : muestra(p.opciones.length), provisional, mostrada: false }));
    if (config.repaso || deFallos || repetir || config.modo === 'rapido') n = entradas.length;
    while (entradas.length < n) entradas.push({ id: null, orden: [], provisional: true, mostrada: false });
    this.detenerGeneracion();
    const token = crypto.randomUUID().replace(/-/g, '');
    this.banco.abandonarPendientes(codigo);
    this.banco.crearSesion(token, codigo, { ...config, n, rutas }, entradas);
    if (config.modo !== 'rapido' && !config.repaso && !deFallos && !repetir && entradas.some((e) => e.provisional)) this.iniciarGeneracion(token);
    return { sesion: this._resumenSesion(this.banco.sesion(token)), pregunta: this.pregunta(token, 0) };
  }

  _elegirPreguntas(config, rutas, n) {
    const codigo = this.asignatura.codigo;
    const { tipo, dificultad } = config;
    const formatos = new Set(config.formatos || []);
    const paginas = new Set(config.paginas || []);
    const texto = String(config.texto || '').trim();
    const encaja = (p) => {
      if (paginas.size && !paginas.has(p.ubicacion)) return false;
      if (formatos.size && p.tipo !== 'vf' && !formatos.has(p.formato || 'definicion')) return false;
      return tipo === 'variado' || p.tipo === tipo;
    };
    if (texto) {
      const ubicacion = config.ubicacion || 'selección';
      const g = new Generador(codigo, [{ ruta: config.ruta || rutas[0], ubicacion, texto: limpiar(texto) }]);
      return g.generar(n * 3, dificultad, tipo, [], config.formatos).slice(0, n).map((p) => { this.banco.guardarPregunta(p); return [p, false]; });
    }
    const repasar = this.banco.paraRepasar(codigo, rutas).filter(encaja);
    if (config.repaso) return repasar.slice(0, n).map((p) => [p, false]);
    const elegidas = [];
    const usados = new Set();
    const tomar = (lista, cupo, provisional = false) => {
      for (const p of lista) {
        if (elegidas.length >= cupo) break;
        if (!usados.has(p.id) && !usados.has(clave(p.enunciado))) { elegidas.push([p, provisional]); usados.add(p.id); usados.add(clave(p.enunciado)); }
      }
    };
    tomar(repasar, repasar.length ? Math.max(1, Math.floor((n * 3) / 10)) : 0);
    if ((config.modo === 'ia' || config.modo === 'mixto' || paginas.size) && tipo !== 'vf') {
      const bancoIa = barajar(this.banco.preguntas(codigo, { origen: 'ia', rutas }).filter(encaja));
      bancoIa.sort((a, b) => (a.dificultad !== dificultad) - (b.dificultad !== dificultad) || (!a.formato) - (!b.formato) || a.vistas - b.vistas || a.ultima - b.ultima);
      tomar(bancoIa, n);
    }
    if (config.modo === 'rapido' || config.modo === 'mixto') {
      const g = new Generador(codigo, this.fragmentos.filter((f) => rutas.includes(f.ruta) && (!paginas.size || paginas.has(f.ubicacion))));
      const nuevas = g.generar(n * 3, dificultad, tipo, [], config.formatos);
      const vistas = new Map(this.banco.preguntas(codigo, { origen: 'auto', rutas }).map((p) => [p.id, p]));
      nuevas.sort((a, b) => (vistas.has(a.id) ? vistas.get(a.id).vistas : 0) - (vistas.has(b.id) ? vistas.get(b.id).vistas : 0));
      for (const p of nuevas) this.banco.guardarPregunta(p);
      tomar(nuevas, n, config.modo === 'mixto');
    }
    return barajar(elegidas);
  }

  _resumenSesion(s) {
    if (!s) return null;
    const exam = s.config.correccion === 'final' && !s.terminada;
    const provisionales = s.config.provisionales || {};
    const estados = s.preguntas.map((e, i) => {
      if (e.id === null) return 'preparando';
      if (s.respuestas[i]) return exam ? 'respondida' : (s.respuestas[i].correcta ? 'bien' : 'mal');
      if (String(i) in provisionales) return 'respondida';
      return 'sin';
    });
    return { token: s.token, n: s.preguntas.length, config: s.config, estados, creada: s.creada, terminada: !!s.terminada,
      respondidas: estados.filter((x) => ['bien', 'mal', 'respondida'].includes(x)).length, segundos: Math.floor(ahora() - s.creada) };
  }

  continuar() {
    const s = this.banco.sesionPendiente(this._codigo());
    if (!s) throw new ErrorProfesor('No tienes ningún test a medias en esta asignatura.');
    const resumen = this._resumenSesion(s);
    let siguiente = resumen.estados.findIndex((e) => e === 'sin' || e === 'preparando');
    if (siguiente < 0) siguiente = 0;
    if (s.config.modo !== 'rapido' && s.preguntas.some((e) => e.id === null || (e.provisional && !e.mostrada))) this.iniciarGeneracion(s.token);
    return { sesion: resumen, pregunta: this.pregunta(s.token, siguiente) };
  }

  _sesion(token) {
    const s = this.banco.sesion(token);
    if (!s || s.asignatura !== (this.asignatura || {}).codigo) throw new ErrorProfesor('No encuentro ese test.');
    return s;
  }

  _imagen(p) {
    if (!p || !p.ruta || !/\.pdf$/i.test(p.ruta)) return null;
    const m = String(p.ubicacion || '').match(/(\d+)/);
    return { archivo: this._rutaArchivo(p.ruta), pagina: m ? parseInt(m[1], 10) : 1 };
  }

  pregunta(token, indice) {
    const s = this._sesion(token);
    if (!(indice >= 0 && indice < s.preguntas.length)) throw new ErrorProfesor('Esa pregunta no existe en el test.');
    const entrada = s.preguntas[indice];
    if (entrada.id !== null && !entrada.mostrada) { entrada.mostrada = true; this.banco.actualizarPreguntasSesion(token, s.preguntas); }
    const resultado = { indice, n: s.preguntas.length, sesion: this._resumenSesion(s) };
    if (entrada.id === null) return { ...resultado, preparando: true };
    const p = this.banco.pregunta(entrada.id);
    if (!p) return { ...resultado, preparando: true };
    const orden = entrada.orden && entrada.orden.length ? entrada.orden : p.opciones.map((_, i) => i);
    const terminada = !!s.terminada;
    const exam = s.config.correccion === 'final';
    const respuesta = s.respuestas[indice];
    const provisional = (s.config.provisionales || {})[String(indice)];
    const dudosa = respuesta ? !!respuesta.dudosa : !!((s.config.dudosas || {})[String(indice)]);
    let eleccion = null;
    if (respuesta) eleccion = orden.indexOf(respuesta.eleccion);
    else if (provisional !== undefined && provisional !== null) eleccion = provisional;
    const revelar = !!respuesta && (!exam || terminada);
    const guardadas = this.banco.idsGuardadas(this.asignatura.codigo);
    const fallosPrevios = p.fallos - (respuesta && !respuesta.correcta ? 1 : 0);
    Object.assign(resultado, {
      id: p.id, enunciado: ia.reparar(p.enunciado), opciones: orden.map((i) => ia.reparar(p.opciones[i])), tipo: p.tipo, origen: p.origen,
      tema: nombreTema(p.ruta), ruta: p.ruta, formato: claveFormato(p), formato_nombre: nombreFormato(p),
      archivo: this._rutaArchivo(p.ruta), ubicacion: p.ubicacion, dificultad: p.dificultad, eleccion, respondida: eleccion !== null,
      corregida: revelar, examen: exam && !terminada, vistas: p.vistas, fallos_previos: Math.max(0, fallosPrevios), terminada,
      guardada: guardadas.has(p.id), mis_fallos: guardadas.size, de_fallos: !!s.config.fallos, imagen: this._imagen(p), dudosa,
      limite: s.config.limite || 0,
    });
    if (revelar) {
      const motivos = p.motivos || [];
      Object.assign(resultado, { correcta: orden.indexOf(p.respuesta), acierto: !!respuesta.correcta, explicacion: ia.reparar(p.explicacion),
        cita: ia.reparar(p.cita), motivos: motivos.length === p.opciones.length ? orden.map((i) => ia.reparar(motivos[i])) : [] });
    }
    return resultado;
  }

  _registrar(s, token, indice, p, original, dudosa = false) {
    const correcta = original === p.respuesta;
    if (!this.banco.responder(token, indice, p.id, original, correcta, dudosa && correcta)) return;
    const codigo = this.asignatura.codigo;
    if (!correcta && s.config.auto_guardar !== false) this.banco.guardarFallo(codigo, p.id);
    else if (correcta && this.banco.idsGuardadas(codigo).has(p.id)) this.banco.aciertoEnFallo(codigo, p.id);
  }

  guardar(token, indice, guardar) {
    const s = this._sesion(token);
    const id = s.preguntas[indice].id;
    if (!id) throw new ErrorProfesor('Esta pregunta aún se está preparando.');
    if (guardar) this.banco.guardarFallo(this.asignatura.codigo, id); else this.banco.quitarFallo(this.asignatura.codigo, id);
    return { pregunta: this.pregunta(token, indice), mensaje: guardar ? 'Guardada en «Mis fallos».' : 'Quitada de «Mis fallos».' };
  }

  fallos() {
    return { fallos: this.banco.guardadas(this._codigo()).map((p) => ({ id: p.id, enunciado: ia.reparar(p.enunciado), tema: nombreTema(p.ruta),
      ruta: p.ruta, veces: p.fallos, racha: p.racha, guardada: p.guardada, origen: p.origen, formato: claveFormato(p), formato_nombre: nombreFormato(p),
      opciones: p.opciones.map(ia.reparar), correcta: p.respuesta, explicacion: ia.reparar(p.explicacion), cita: ia.reparar(p.cita),
      respuesta: p.opciones.length ? ia.reparar(p.opciones[p.respuesta]) : '' })) };
  }

  quitarFallo({ id = null, token = null, acertadas = false } = {}) {
    const codigo = this._codigo();
    let quitadas = 0;
    if (id) { this.banco.quitarFallo(codigo, id); quitadas = 1; }
    if (token && acertadas) {
      const s = this._sesion(token);
      const guardadas = this.banco.idsGuardadas(codigo);
      for (const r of Object.values(s.respuestas)) if (r.correcta && guardadas.has(r.pregunta)) { this.banco.quitarFallo(codigo, r.pregunta); quitadas++; }
    }
    return { quitadas, ...this.fallos(), resumen: this._resumenProgreso() };
  }

  responder(token, indice, eleccion, dudosa = false) {
    const s = this._sesion(token);
    if (s.terminada) throw new ErrorProfesor('Este test ya está terminado.');
    const entrada = s.preguntas[indice];
    if (!entrada || entrada.id === null) throw new ErrorProfesor('Esta pregunta aún se está preparando.');
    const p = this.banco.pregunta(entrada.id);
    const orden = entrada.orden && entrada.orden.length ? entrada.orden : p.opciones.map((_, i) => i);
    if (!(eleccion >= 0 && eleccion < orden.length)) throw new ErrorProfesor('Elige una de las opciones.');
    const final = s.config.correccion === 'final';
    if (final) {
      s.config.provisionales = { ...(s.config.provisionales || {}), [String(indice)]: eleccion };
      s.config.dudosas = { ...(s.config.dudosas || {}), [String(indice)]: !!dudosa };
      this.banco.actualizarConfigSesion(token, s.config);
    } else {
      this._registrar(s, token, indice, p, orden[eleccion], dudosa);
    }
    const resultado = this.pregunta(token, indice);
    if (!final) resultado.mensaje = this._comentario(resultado);
    return resultado;
  }

  _comentario(r) {
    if (r.acierto) {
      if (r.fallos_previos) return '¡Bien! Esta la habías fallado antes y ahora la dominas.';
      return elegir(['¡Exacto!', '¡Muy bien!', '¡Correcto! Lo tienes claro.', '¡Eso es!', 'Perfecto.']);
    }
    return elegir(['Casi. Mira la explicación, es una buena pista.', 'No pasa nada: los errores son los que más enseñan.',
      'Esta te la volveré a preguntar más adelante para afianzarla.']);
  }

  descartar(token, indice) {
    const s = this._sesion(token);
    const e = s.preguntas[indice];
    if (e && e.id) this.banco.descartar(e.id);
    return { mensaje: 'Gracias. No volveré a hacer esa pregunta.' };
  }

  terminar(token) {
    this.detenerGeneracion();
    this.reservar();
    let s = this._sesion(token);
    if (!s.terminada) {
      if (s.config.correccion === 'final') {
        for (const [k, eleccion] of Object.entries(s.config.provisionales || {})) {
          const i = parseInt(k, 10);
          const e = s.preguntas[i];
          const p = e && e.id ? this.banco.pregunta(e.id) : null;
          if (!p) continue;
          const orden = e.orden && e.orden.length ? e.orden : p.opciones.map((_, j) => j);
          this._registrar(s, token, i, p, orden[eleccion], !!(s.config.dudosas || {})[k]);
        }
        s = this._sesion(token);
      }
      this.banco.terminarSesion(token, this._calcularResultado(s), Math.floor(ahora() - s.creada));
    }
    s = this._sesion(token);
    const guardadas = this.banco.idsGuardadas(this.asignatura.codigo);
    const resp = Object.values(s.respuestas);
    return { resultado: { ...(s.resultado || {}), segundos: s.segundos, acertadas_guardadas: resp.filter((r) => r.correcta && guardadas.has(r.pregunta)).length,
      fallos_guardados: resp.filter((r) => !r.correcta && guardadas.has(r.pregunta)).length, token },
    sesion: this._resumenSesion(s), resumen: this._resumenProgreso() };
  }

  resultadoDe(token) {
    const s = this._sesion(token);
    if (!s.resultado) throw new ErrorProfesor('Ese test no llegó a terminarse.');
    return { resultado: { ...s.resultado, segundos: s.segundos, token }, sesion: this._resumenSesion(s) };
  }

  _calcularResultado(s) {
    let aciertos = 0, fallos = 0, blanco = 0, dudosas = 0, penalizacion = 0;
    const porTema = new Map(), porFormato = new Map(), lista = [];
    s.preguntas.forEach((e, i) => {
      const p = e.id ? this.banco.pregunta(e.id) : null;
      const r = s.respuestas[i];
      const tema = p ? nombreTema(p.ruta) : '—';
      if (!porTema.has(tema)) porTema.set(tema, { tema, aciertos: 0, total: 0 });
      const t = porTema.get(tema); t.total++;
      const formato = p ? nombreFormato(p) : '—';
      if (!porFormato.has(formato)) porFormato.set(formato, { formato, aciertos: 0, total: 0, clave: p ? claveFormato(p) : '' });
      const f = porFormato.get(formato); f.total++;
      let estado;
      if (!r) { blanco++; estado = 'blanco'; } else if (r.correcta) {
        aciertos++; t.aciertos++; f.aciertos++; estado = 'bien'; if (r.dudosa) dudosas++;
      } else { fallos++; estado = 'mal'; penalizacion += 1 / Math.max(1, p.opciones.length - 1); }
      lista.push({ indice: i, estado, tema, formato, dudosa: !!(r && r.dudosa && r.correcta), clave: p ? claveFormato(p) : '',
        enunciado: (p ? ia.reparar(p.enunciado) : 'Pregunta no preparada').slice(0, 160) });
    });
    const n = Math.max(1, s.preguntas.length);
    const neto = aciertos - (s.config.penalizar ? penalizacion : 0);
    const nota = Math.round((Math.max(0, neto) * 10 / n) * 100) / 100;
    return { aciertos, fallos, blanco, n, nota, dudosas, penalizar: !!s.config.penalizar, por_tema: [...porTema.values()],
      por_formato: [...porFormato.values()].sort((a, b) => b.total - a.total), preguntas: lista, modo: s.config.modo,
      dificultad: s.config.dificultad, de_fallos: !!s.config.fallos, repeticion: !!s.config.repetir, simulacro: !!s.config.simulacro,
      repaso: !!s.config.repaso };
  }

  // ================================================================ progreso
  _resumenProgreso() {
    const codigo = this.asignatura.codigo;
    const totales = this.banco.totales(codigo);
    const historial = this.banco.historial(codigo, 12);
    const actividad = this.banco.actividad(codigo);
    const mazo = this._estadoMazo(this._mazo(), this.banco.tarjetas(codigo));
    const diasAct = Object.keys(actividad).sort();
    const resumen = { ...totales, precision: totales.respuestas ? Math.round((100 * totales.aciertos) / totales.respuestas) : null,
      racha: racha(actividad), hoy: actividad[iso(hoy())] || 0, ultimo_dia: diasAct.length ? diasAct[diasAct.length - 1] : '',
      repasar: this.banco.paraRepasar(codigo).length, mis_fallos: this.banco.idsGuardadas(codigo).size,
      tarjetas_pendientes: mazo.pendientes, tarjetas_nuevas: mazo.nuevas, tarjetas_total: mazo.total, tarjetas_cajas: mazo.cajas,
      tarjetas_dominadas: mazo.dominadas, ultimas_notas: historial.map((h) => h.nota), ia_nuevas: [...this.nuevasIa().values()].reduce((a, b) => a + b, 0) };
    this._publicarResumen(codigo, resumen);
    return resumen;
  }

  _publicarResumen(codigo, resumen) {
    const ruta = path.join(this.datos, 'resumen.json');
    let todos = {};
    try { todos = JSON.parse(fs.readFileSync(ruta, 'utf8')); } catch {}
    const r = {};
    for (const k of ['precision', 'respuestas', 'tests', 'racha', 'ultimo_dia', 'mis_fallos', 'tarjetas_pendientes', 'tarjetas_nuevas', 'tarjetas_total']) r[k] = resumen[k] ?? null;
    r.ultima_nota = resumen.ultimas_notas.length ? resumen.ultimas_notas[resumen.ultimas_notas.length - 1] : null;
    todos[codigo] = r;
    try { fs.writeFileSync(ruta + '.tmp', JSON.stringify(todos, null, 1), 'utf8'); fs.renameSync(ruta + '.tmp', ruta); } catch {}
  }

  progreso() {
    const codigo = this._codigo();
    let temas = this.conGrupos(this.banco.estadisticasPorTema(codigo).map((t) => ({ ...t, tema: nombreTema(t.ruta),
      precision: t.total ? Math.round((100 * t.aciertos) / t.total) : null })));
    temas.sort((a, b) => a.grupo_orden - b.grupo_orden || (a.total ? a.aciertos / a.total : 1) - (b.total ? b.aciertos / b.total : 1));
    const historial = this.banco.historial(codigo, 20).map((h) => ({ fecha: h.fecha, nota: h.nota, aciertos: h.aciertos, n: h.n, modo: h.modo,
      token: h.token, simulacro: h.simulacro }));
    const actividad = this.banco.actividad(codigo);
    const h = hoy();
    const inicio = masDias(h, -(diaSemana(h) + 49));
    const diasL = [...Array(56).keys()].map((i) => { const d = masDias(inicio, i); return { fecha: iso(d), n: actividad[iso(d)] || 0, futuro: d > h }; });
    return { resumen: this._resumenProgreso(), temas, historial, actividad: diasL, minutos: this._minutosDias(14) };
  }

  // =============================================================== tarjetas
  _mazo() {
    const codigo = this.asignatura.codigo;
    if (this.cacheMazo && this.cacheMazo[1] === codigo && Date.now() - this.cacheMazo[0] < 60000) return this.cacheMazo[2];
    const g = new Generador(codigo, this.fragmentos);
    const mazo = [];
    const vistos = new Set();
    const anadir = (t) => { const k = clave(t.frente); if (k && !vistos.has(k) && t.reverso.trim()) { vistos.add(k); mazo.push(t); } };
    for (const d of g.definiciones) {
      anadir({ id: 'g' + identificador(codigo, 'tarjeta', d.termino, d.resto), tipo: 'concepto', frente: mayuscula(`${d.articulo} ${d.termino} ${d.verbo}…`),
        reverso: mayuscula(d.resto.replace(/[ .:;,]+$/, '')) + '.', detalle: '', cita: ia.reparar(d.frase), ruta: d.ruta, ubicacion: d.ubicacion });
    }
    let preguntas = this.banco.preguntas(codigo).filter((p) => p.tipo !== 'vf');
    if (preguntas.filter((p) => p.origen === 'auto').length < 40 && this.fragmentos.length) {
      for (const p of g.generar(60, 'Intermedia', 'opcion')) this.banco.guardarPregunta(p);
      preguntas = this.banco.preguntas(codigo).filter((p) => p.tipo !== 'vf');
    }
    preguntas.sort((a, b) => (a.origen !== 'ia') - (b.origen !== 'ia') || a.enunciado.startsWith('Completa') - b.enunciado.startsWith('Completa') || a.creada - b.creada);
    for (const p of preguntas) {
      const completar = p.enunciado.startsWith('Completa');
      anadir({ id: 'p' + p.id, tipo: completar ? 'completar' : 'pregunta', frente: ia.reparar(p.enunciado), reverso: ia.reparar(p.opciones[p.respuesta] || ''),
        detalle: p.origen === 'ia' ? ia.reparar(p.explicacion) : '', cita: ia.reparar(p.cita), ruta: p.ruta, ubicacion: p.ubicacion });
    }
    this.cacheMazo = [Date.now(), codigo, mazo];
    return mazo;
  }

  _estadoMazo(mazo, estado, momento = ahora()) {
    const vistas = mazo.filter((t) => t.id in estado).map((t) => estado[t.id]);
    const futuras = vistas.filter((e) => e.proxima > momento).map((e) => e.proxima);
    const cajas = [0, 0, 0, 0, 0, 0];
    for (const e of vistas) cajas[Math.max(0, Math.min(5, Math.floor(e.caja)))]++;
    return { total: mazo.length, nuevas: mazo.length - vistas.length, pendientes: vistas.filter((e) => e.proxima <= momento).length,
      dominadas: vistas.filter((e) => e.caja >= 3).length, cajas, siguiente: futuras.length ? Math.min(...futuras) - momento : null };
  }

  tarjetas({ n = 20, temas = null, extra = false } = {}) {
    const codigo = this._codigo();
    const rutas = new Set(this._rutas({ temas: temas || [] }));
    const mazo = this._mazo().filter((t) => rutas.has(t.ruta));
    if (!mazo.length) throw new ErrorProfesor('No he encontrado conceptos claros en estos temas para hacer tarjetas. Prueba con otros temas o haz algún test primero.');
    const estado = this.banco.tarjetas(codigo);
    const t0 = ahora();
    const pendientes = mazo.filter((t) => t.id in estado && estado[t.id].proxima <= t0)
      .sort((a, b) => estado[a.id].caja - estado[b.id].caja || estado[a.id].proxima - estado[b.id].proxima);
    const nuevas = mazo.filter((t) => !(t.id in estado));
    let elegidas = [...pendientes, ...nuevas].slice(0, n);
    if (extra && !elegidas.length) {
      elegidas = mazo.filter((t) => t.id in estado).sort((a, b) => estado[a.id].caja - estado[b.id].caja || estado[a.id].proxima - estado[b.id].proxima).slice(0, n);
    }
    barajar(elegidas);
    const salida = elegidas.map((t) => { const e = estado[t.id]; return { ...t, tema: nombreTema(t.ruta), caja: e ? e.caja : 0, nueva: !e,
      archivo: this._rutaArchivo(t.ruta), imagen: this._imagen(t) }; });
    return { tarjetas: salida, mazo: this._estadoMazo(mazo, estado, t0) };
  }

  tarjeta(id, nota) {
    const caja = this.banco.repasarTarjeta(this._codigo(), id, Math.max(0, Math.min(2, Math.round(nota))));
    return { caja, dias: REPASO_DIAS[caja], resumen: this._resumenProgreso() };
  }

  // ============================================================ generación IA
  iniciarGeneracion(token) {
    this.detenerGeneracion();
    this.rutasSesion = new Map();
    this.ronda = 0;
    const ctrl = new AbortController();
    this.generacion = ctrl;
    this._generar(token, ctrl).catch(() => {}).finally(() => { if (this.generacion === ctrl) this.generacion = null; });
  }
  detenerGeneracion() { if (this.generacion) { this.generacion.abort(); this.generacion = null; } }

  nuevasIa(rutas = null) {
    return contar(this.banco.preguntas(this.asignatura.codigo, { origen: 'ia', rutas }).filter((p) => p.formato && !p.vistas), (p) => p.ruta);
  }

  reservar() {
    if (process.env.UNIVERSALIS_SIN_RESERVA) return { reserva: false };
    if (!this.asignatura || !this.iaEstado.disponible || !this.fragmentos.length) return { reserva: false };
    const config = { ...CONFIG_INICIAL, ...this.banco.ajustes(this.asignatura.codigo) };
    if (config.reserva === false) return { reserva: false };
    if (this.reserva) return { reserva: true };
    const ctrl = new AbortController();
    this.reserva = ctrl;
    this._reservar(this.asignatura.codigo, ctrl).catch(() => {}).finally(() => { if (this.reserva === ctrl) this.reserva = null; });
    return { reserva: true };
  }
  ponerReserva(activa) {
    const codigo = this._codigo();
    this.banco.guardarAjustes(codigo, { ...CONFIG_INICIAL, ...this.banco.ajustes(codigo), reserva: !!activa });
    if (activa) this.reservar(); else this.detenerReserva();
    return { reserva: !!activa, listas: [...this.nuevasIa().values()].reduce((a, b) => a + b, 0) };
  }
  detenerReserva() { if (this.reserva) { this.reserva.abort(); this.reserva = null; } }

  async _reservar(codigo, ctrl) {
    let errores = 0;
    const esperar = (ms) => new Promise((r) => { const t = setTimeout(r, ms); ctrl.signal.addEventListener('abort', () => { clearTimeout(t); r(); }, { once: true }); });
    const listas = () => [...this.nuevasIa().values()].reduce((a, b) => a + b, 0);
    let enPausa = false;
    while (!ctrl.signal.aborted) {
      if (!ia.libre(20) || this.generacion) { await esperar(3000); continue; }
      if (await ia.conBateria()) {
        if (!enPausa) { enPausa = true; this.emitir({ evento: 'reserva', estado: 'pausada', motivo: 'bateria', listas: listas() }); }
        await esperar(30000);
        continue;
      }
      enPausa = false;
      if (!this.asignatura || this.asignatura.codigo !== codigo) return;
      const rutas = [...new Set(this.fragmentos.map((f) => f.ruta))].sort();
      const nuevas = this.nuevasIa(rutas);
      const faltan = rutas.filter((r) => (nuevas.get(r) || 0) < RESERVA);
      if (!faltan.length) { this.emitir({ evento: 'reserva', estado: 'completa', listas: listas() }); return; }
      const ruta = faltan.map((r) => [r, (nuevas.get(r) || 0) + Math.random() * 0.9]).sort((a, b) => a[1] - b[1])[0][0];
      const config = { ...CONFIG_INICIAL, ...this.banco.ajustes(codigo) };
      const modelo = config.modelo || this.iaEstado.modelo;
      const guardado = this.rutasSesion;
      const elegido = this._elegirPasaje([ruta]);
      this.rutasSesion = guardado;
      if (!elegido || !modelo) return;
      const [, ventana] = elegido;
      const pasaje = ventana.map((f) => f.texto).join('\n\n');
      this.emitir({ evento: 'reserva', estado: 'trabajando', tema: nombreTema(ruta), listas: listas() });
      const evitar = this.banco.preguntas(codigo, { origen: 'ia', rutas: [ruta] }).map((p) => p.enunciado);
      const ronda = this.rondaReserva++;
      try {
        await ia.generarLote(modelo, pasaje, this.asignatura.nombre, config.dificultad, { n: 3, evitar, signal: ctrl.signal, fondo: true,
          alPregunta: (q) => this.banco.guardarPregunta(this._preguntaIa(q, ruta, ventana, config, modelo)),
          formatos: ia.elegirFormatos(3, config.dificultad, config.formatos, ronda) });
        errores = 0;
      } catch (e) {
        if (e instanceof ia.Cancelado) {
          if (ctrl.signal.aborted) return;
          this.emitir({ evento: 'reserva', estado: 'pausada', listas: listas() });
          await esperar(2000);
          continue;
        }
        errores++;
        if (errores >= 3) { this.emitir({ evento: 'reserva', estado: 'parada', listas: listas() }); return; }
        continue;
      }
      if (ctrl.signal.aborted || !this.asignatura || this.asignatura.codigo !== codigo) return;
      this.emitir({ evento: 'reserva', estado: 'lote', tema: nombreTema(ruta), listas: listas() });
    }
  }

  _huecos(s) {
    const prov = s.config.provisionales || {};
    return s.preguntas.map((e, i) => i).filter((i) => {
      const e = s.preguntas[i];
      return e.id === null || (e.provisional && !e.mostrada && !s.respuestas[i] && !(String(i) in prov));
    });
  }

  _elegirPasaje(rutas, mezclar = false) {
    const codigo = this.asignatura.codigo;
    const hechas = contar(this.banco.preguntas(codigo, { origen: 'ia' }), (p) => p.ruta);
    const usadas = this.rutasSesion || new Map();
    const porRuta = new Map();
    for (const f of this.fragmentos) if (rutas.includes(f.ruta)) { if (!porRuta.has(f.ruta)) porRuta.set(f.ruta, []); porRuta.get(f.ruta).push(f); }
    if (!porRuta.size) return null;
    const orden = [...porRuta.keys()].map((r) => [r, (usadas.get(r) || 0) * 10 + (hechas.get(r) || 0) + Math.random() * 2]).sort((a, b) => a[1] - b[1]).map((x) => x[0]);
    const elegidas = mezclar && orden.length > 1 ? orden.slice(0, 2) : orden.slice(0, 1);
    const limite = Math.floor(1900 / elegidas.length);
    const ventana = [];
    for (const ruta of elegidas) {
      const trozos = porRuta.get(ruta);
      const prosa = trozos.map((f) => frases(f.texto).reduce((s, x) => s + x.length, 0));
      const pesos = prosa.map((p) => p + 40);
      let r = Math.random() * pesos.reduce((a, b) => a + b, 0);
      let inicio = 0;
      for (let i = 0; i < pesos.length; i++) { r -= pesos[i]; if (r <= 0) { inicio = i; break; } }
      let total = 0;
      const rot = [...trozos.slice(inicio), ...trozos.slice(0, inicio)];
      const rotP = [...prosa.slice(inicio), ...prosa.slice(0, inicio)];
      for (let i = 0; i < rot.length; i++) {
        const f = rot[i];
        if (rotP[i] < 60 && total && trozos.length > 3) continue;
        if (total + f.texto.length > limite && total) break;
        ventana.push(f.texto.length <= limite + 200 ? f : { ...f, texto: f.texto.slice(0, limite + 200) });
        total += f.texto.length;
      }
      usadas.set(ruta, (usadas.get(ruta) || 0) + 1);
    }
    this.rutasSesion = usadas;
    return [elegidas[0], ventana, elegidas.length > 1];
  }

  async _generar(token, ctrl) {
    let errores = 0;
    const inicio = Date.now();
    while (!ctrl.signal.aborted) {
      const s = this.banco.sesion(token);
      if (!s || s.terminada) return;
      const huecos = this._huecos(s);
      if (!huecos.length) { this.emitir({ evento: 'generacion', token, estado: 'terminada' }); return; }
      const config = s.config;
      const modelo = config.modelo || this.iaEstado.modelo;
      const permitidos = config.formatos || [];
      const rutas = config.rutas || this._rutas(config);
      const ronda = this.ronda++;
      const mezclar = rutas.length > 1 && ronda % 3 === 2 && (!permitidos.length || permitidos.includes('relacion'));
      const elegido = this._elegirPasaje(rutas, mezclar);
      if (!elegido || !modelo) return;
      const [ruta, ventana, mezclado] = elegido;
      const pasaje = ventana.map((f) => f.texto).join('\n\n');
      const estado = { evento: 'generacion', token, estado: 'redactando', tema: nombreTema(ruta), listas: s.preguntas.length - huecos.length,
        total: s.preguntas.length, faltan: huecos.length };
      this.emitir({ ...estado, progreso: 0 });
      let momento = 0;
      const alRecibir = (texto) => {
        const t = Date.now();
        if (t - momento > 700) { momento = t; this.emitir({ ...estado, progreso: Math.min(99, Math.floor((texto.length * 100) / 1900)), segundos: Math.floor((t - inicio) / 1000) }); }
      };
      const evitar = this.banco.preguntas(this.asignatura.codigo, { origen: 'ia', rutas: [ruta] }).map((p) => p.enunciado);
      let lote = [];
      try {
        const n = huecos.length >= 3 ? 3 : huecos.length > 1 ? huecos.length : 2;
        let formatos = ia.elegirFormatos(n, config.dificultad, permitidos, ronda);
        if (mezclado) formatos = ['relacion', ...formatos.filter((f) => f !== 'relacion').slice(0, n - 1)];
        const colocadas = new Set();
        const entregar = (q) => { if (!ctrl.signal.aborted) { this._entregar(token, this._preguntaIa(q, ruta, ventana, config, modelo)); colocadas.add(q.enunciado); } };
        [lote] = await ia.generarLote(modelo, pasaje, this.asignatura.nombre, config.dificultad, { n, evitar, alRecibir, signal: ctrl.signal, formatos,
          alPregunta: config.revision ? null : entregar, verificarFalsas: !config.revision });
        lote = lote.filter((q) => !colocadas.has(q.enunciado));
        if (config.revision && lote.length) {
          this.emitir({ ...estado, estado: 'revisando', progreso: 99 });
          [lote] = await ia.revisarLote(modelo, pasaje, this.asignatura.nombre, lote, { signal: ctrl.signal });
        }
        errores = lote.length || colocadas.size ? 0 : errores + 1;
      } catch (e) {
        if (e instanceof ia.Cancelado || ctrl.signal.aborted) return;
        errores++;
        this.emitir({ evento: 'aviso', mensaje: e.message });
        lote = [];
      }
      if (errores >= 3) { this.emitir({ evento: 'generacion', token, estado: 'parada', mensaje: 'La IA no consigue preparar más preguntas ahora mismo.' }); return; }
      for (const q of lote) { if (ctrl.signal.aborted) return; this._entregar(token, this._preguntaIa(q, ruta, ventana, config, modelo)); }
    }
  }

  _entregar(token, pregunta) {
    this.banco.guardarPregunta(pregunta);
    const indice = this._colocar(token, pregunta);
    if (indice !== null) this.emitir({ evento: 'pregunta_lista', token, indice, sesion: this._resumenSesion(this.banco.sesion(token)) });
  }

  _preguntaIa(q, ruta, ventana, config, modelo) {
    let ubicacion = ventana[0].ubicacion;
    for (const f of ventana) if (clave(f.texto).includes(clave(q.cita).slice(0, 60))) { ruta = f.ruta; ubicacion = f.ubicacion; break; }
    return { id: identificador(this.asignatura.codigo, 'ia', q.enunciado, q.opciones[q.respuesta]), asignatura: this.asignatura.codigo, ruta, ubicacion,
      origen: 'ia', tipo: 'opcion', dificultad: config.dificultad, enunciado: q.enunciado, opciones: q.opciones, respuesta: q.respuesta,
      explicacion: q.explicacion, cita: q.cita, modelo, formato: q.formato || '', motivos: q.motivos || [] };
  }

  _colocar(token, pregunta) {
    const s = this.banco.sesion(token);
    if (!s || s.terminada) return null;
    if (s.preguntas.some((e) => e.id === pregunta.id)) return null;
    const huecos = this._huecos(s);
    if (!huecos.length) return null;
    const vacios = huecos.filter((i) => s.preguntas[i].id === null);
    const indice = vacios.length ? vacios[0] : huecos[huecos.length - 1];
    s.preguntas[indice] = { id: pregunta.id, orden: muestra(4), provisional: false, mostrada: false };
    this.banco.actualizarPreguntasSesion(token, s.preguntas);
    return indice;
  }

  rellenar(token) {
    this.detenerGeneracion();
    const s = this._sesion(token);
    const vacios = s.preguntas.map((e, i) => (e.id === null ? i : -1)).filter((i) => i >= 0);
    if (vacios.length) {
      const usados = new Set(s.preguntas.map((e) => e.id));
      const g = new Generador(this.asignatura.codigo, this.fragmentos.filter((f) => (s.config.rutas || []).includes(f.ruta)));
      const nuevas = g.generar(vacios.length * 3, s.config.dificultad, 'opcion', [], s.config.formatos).filter((p) => !usados.has(p.id));
      vacios.forEach((i, k) => {
        const p = nuevas[k];
        if (!p) return;
        this.banco.guardarPregunta(p);
        s.preguntas[i] = { id: p.id, orden: muestra(p.opciones.length), provisional: false, mostrada: false };
      });
      // Si no hay bastantes, se quitan los huecos que quedan
      s.preguntas = s.preguntas.filter((e) => e.id !== null);
      this.banco.actualizarPreguntasSesion(token, s.preguntas);
    }
    return { sesion: this._resumenSesion(this.banco.sesion(token)) };
  }

  // ================================================================= dudas
  _buscar(consulta, limite = 3, recortar = true) {
    if (!this.indiceBusqueda) {
      const docs = this.fragmentos.map((f) => {
        const c = new Map();
        for (const r of [...raices(f.texto), ...raices(nombreTema(f.ruta)), ...raices(nombreTema(f.ruta))]) c.set(r, (c.get(r) || 0) + 1);
        let largo = 0; for (const v of c.values()) largo += v;
        return { c, largo };
      });
      const df = new Map();
      for (const d of docs) for (const k of d.c.keys()) df.set(k, (df.get(k) || 0) + 1);
      const media = docs.reduce((s, d) => s + d.largo, 0) / Math.max(1, docs.length);
      this.indiceBusqueda = { docs, df, media };
    }
    const { docs, df, media } = this.indiceBusqueda;
    const palabrasC = [...new Set(raices(consulta))];
    const n = docs.length;
    const puntos = [];
    docs.forEach((d, i) => {
      const largo = d.largo || 1;
      let total = 0;
      for (const w of palabrasC) {
        const tf = d.c.get(w);
        if (tf) {
          const idf = Math.log(1 + (n - df.get(w) + 0.5) / (df.get(w) + 0.5));
          total += (idf * tf * 2.2) / (tf + 1.2 * (0.25 + (0.75 * largo) / media));
        }
      }
      if (total > 0) {
        const t = this.fragmentos[i].texto;
        total *= Math.min(1, t.length / 300) ** 0.5;
        const letras = [...t].filter((c) => /\p{L}/u.test(c)).length / Math.max(1, t.length);
        if (letras < 0.7) total *= Math.max(0.2, letras / 0.7) ** 2;
        puntos.push([total, i]);
      }
    });
    puntos.sort((a, b) => b[0] - a[0] || b[1] - a[1]);
    const elegidos = [];
    const usados = new Set();
    for (const [, i] of puntos) {
      if (usados.has(i)) continue;
      const f = this.fragmentos[i];
      let texto = f.texto, ubicacion = f.ubicacion, j = i;
      usados.add(i);
      while (texto.length < 700 && j - i < 2 && j + 1 < this.fragmentos.length && !usados.has(j + 1)
        && this.fragmentos[j + 1].ruta === f.ruta && esProsa(this.fragmentos[j + 1].texto)) {
        j++; usados.add(j); texto += '\n' + this.fragmentos[j].texto;
        ubicacion = `${f.ubicacion}-${this.fragmentos[j].ubicacion.split(' ').pop()}`;
      }
      elegidos.push({ titulo: `${nombreTema(f.ruta)} · ${ubicacion}`, texto: recortar ? extracto(texto, palabrasC) : texto, ruta: f.ruta,
        ubicacion: f.ubicacion, archivo: this._rutaArchivo(f.ruta) });
      if (elegidos.length === limite) break;
    }
    return elegidos;
  }

  async duda({ texto, token = null, indice = null, id = null, historial = [], pregunta = null, etiqueta = '' }) {
    texto = String(texto || '').trim();
    if (!texto) throw new ErrorProfesor('Escribe tu duda y te la explico.');
    let contexto = '';
    let trozo = false;
    let consulta = texto;
    if (pregunta) {
      const p = typeof pregunta === 'string' && pregunta.length === 20 ? this.banco.pregunta(pregunta) : null;
      if (p) {
        contexto = p.enunciado + '\n' + p.opciones.map((o, i) => `${'ABCD'[i]}) ${o}`).join('\n');
        contexto += `\nRespuesta correcta: ${'ABCD'[p.respuesta]}. ${p.explicacion}`;
        consulta += ' ' + p.enunciado + ' ' + p.opciones[p.respuesta];
      } else {
        contexto = String(pregunta).slice(0, 1600);
        trozo = true;
        consulta += ' ' + contexto;
      }
    }
    const anteriores = (historial || []).filter((h) => h && typeof h === 'object').map((h) => h.pregunta || '');
    if (anteriores.length) consulta += ' ' + anteriores[anteriores.length - 1];
    const enTest = token !== null && token !== undefined && indice !== null && indice !== undefined;
    if (enTest) {
      try {
        const p = this.pregunta(token, indice);
        if (p.enunciado) {
          contexto = p.enunciado + '\n' + p.opciones.map((o, i) => `${'ABCD'[i]}) ${o}`).join('\n');
          if (p.corregida) contexto += `\nRespuesta correcta: ${'ABCD'[p.correcta]}. ${p.explicacion || ''}`;
          consulta += ' ' + p.enunciado + ' ' + p.opciones.join(' ');
        }
      } catch {}
    }
    let pasajes;
    if (trozo && !enTest) {
      const m = clave(contexto).slice(0, 400);
      pasajes = this._buscar(consulta, 3).filter((p) => !m.includes(clave(p.texto).slice(0, 120)) && !clave(p.texto).includes(m.slice(0, 120))).slice(0, 2);
    } else pasajes = this._buscar(consulta, anteriores.length ? 2 : 3);
    const fuentes = pasajes.map((p) => ({ titulo: p.titulo, archivo: p.archivo, ruta: p.ruta, ubicacion: p.ubicacion }));
    if (!this.iaEstado.disponible) await this.comprobarIa();
    if (!this.iaEstado.disponible) throw new ErrorProfesor(`Para responder dudas hace falta la IA (${ia.nombreServidor()}), y ahora no está disponible. Enciéndela y vuelve a preguntar.`);
    if (!pasajes.length && !anteriores.length && !contexto) {
      return { respuesta: 'No encuentro nada sobre eso en tus apuntes. ¿Me dices de qué tema o concepto? Por ejemplo: «' + (this.sugerenciasChat()[0] || '¿Qué es el sobreajuste?') + '»', fuentes: [] };
    }
    const ctrl = this._nuevaTarea(id ?? 'duda');
    let momento = 0;
    const alRecibir = (parcial) => {
      const t = Date.now();
      if (t - momento > 200) { momento = t; this.emitir({ evento: 'duda', id, texto: ia.textoRico(parcial) }); }
    };
    let respuesta;
    try {
      respuesta = await ia.responderDuda(this.iaEstado.modelo, this.asignatura.nombre, texto, pasajes, { contexto, alRecibir, signal: ctrl.signal,
        historial: (historial || []).filter((h) => h && typeof h === 'object').map((h) => [h.pregunta || '', h.respuesta || '']), trozo: trozo && !enTest });
    } catch (e) {
      if (e instanceof ia.Cancelado) return { respuesta: '(Explicación cancelada)', fuentes, cancelada: true };
      throw this._traducirError(e);
    } finally { this._finTarea(id ?? 'duda'); }
    respuesta = ia.textoRico(respuesta);
    this.banco.guardarTurno(this.asignatura.codigo, texto, respuesta, fuentes, etiqueta || '');
    return { respuesta, fuentes };
  }

  // ================================================================ exámenes
  ponerExamenes(examenes) {
    const limpios = [];
    for (const e of examenes || []) {
      const d = deIso(e.fecha || '');
      if (!d || e.calificado) continue;
      limpios.push({ nombre: String(e.nombre || 'Prueba'), fecha: iso(d), peso: Number(e.peso ?? e.ponderacion) || 0 });
    }
    limpios.sort((a, b) => a.fecha.localeCompare(b.fecha));
    this.examenes = limpios;
  }
  proximoExamen() {
    const h = hoy();
    for (const e of this.examenes) { const n = diasEntre(h, deIso(e.fecha)); if (n >= 0) return { ...e, dias: n }; }
    return null;
  }

  // ================================================================== inicio
  _estadisticasTemas() {
    const codigo = this._codigo();
    const hechas = new Map(this.banco.estadisticasPorTema(codigo).map((t) => [t.ruta, t]));
    return this._rutasLegibles().map((ruta) => {
      const t = hechas.get(ruta) || { total: 0, aciertos: 0 };
      return { ruta, tema: nombreTema(ruta), total: t.total, aciertos: t.aciertos, precision: t.total ? Math.round((100 * t.aciertos) / t.total) : null };
    });
  }

  plan() {
    const codigo = this._codigo();
    const h = hoyEpoch();
    const examen = this.proximoExamen();
    const mazo = this._estadoMazo(this._mazo(), this.banco.tarjetas(codigo));
    const repasosHoy = this.banco.repasosDesde(codigo, h);
    const porTemaHoy = this.banco.hoyPorTema(codigo, h);
    const testsHoy = this.banco.sesionesDesde(codigo, h);
    const intentosHoy = this.banco.intentos(codigo, 50).filter((i) => i.momento >= h);
    const temas = this._estadisticasTemas();
    const resumenes = this.banco.resumenes(codigo);
    const tareas = [];
    if (mazo.pendientes > 0) tareas.push({ tipo: 'tarjetas', titulo: 'Repasa ' + cuenta(mazo.pendientes, 'tarjeta pendiente', 'tarjetas pendientes'), detalle: 'Repetición espaciada: hoy es el mejor día para no olvidarlas.', hecha: false });
    else if (mazo.nuevas > 0) tareas.push({ tipo: 'tarjetas', titulo: 'Aprende 10 tarjetas nuevas', detalle: repasosHoy ? `${repasosHoy} ${repasosHoy === 1 ? 'repasada' : 'repasadas'} hoy` : `Te quedan ${mazo.nuevas} conceptos por ver.`, hecha: repasosHoy >= 10 });
    else if (mazo.total) tareas.push({ tipo: 'tarjetas', titulo: 'Tarjetas al día', detalle: 'No te toca repasar ninguna.', hecha: true });
    const repasar = this.banco.paraRepasar(codigo).length;
    if (repasar) tareas.push({ tipo: 'repaso', titulo: 'Repasa ' + cuenta(Math.min(repasar, 10), 'pregunta que fallaste', 'preguntas que fallaste'), detalle: 'Vuelven ahora para que se te queden.', hecha: false });
    const practicados = temas.filter((t) => t.total >= 2);
    const flojo = practicados.length ? practicados.reduce((a, b) => (b.aciertos / b.total < a.aciertos / a.total ? b : a)) : null;
    const nuevo = temas.find((t) => t.total === 0);
    if (flojo && flojo.precision < 75) tareas.push({ tipo: 'tema', ruta: flojo.ruta, titulo: `Practica «${flojo.tema}»`, detalle: `Llevas un ${flojo.precision} % de aciertos: es tu tema más flojo.`, hecha: (porTemaHoy[flojo.ruta] || 0) >= 5 });
    if (nuevo) {
      const leido = resumenes[nuevo.ruta] && resumenes[nuevo.ruta].creado >= h;
      tareas.push({ tipo: 'resumen', ruta: nuevo.ruta, titulo: `Empieza «${nuevo.tema}»`, detalle: 'Aún no lo has practicado: lee su resumen y luego haz un test.', hecha: !!leido || (porTemaHoy[nuevo.ruta] || 0) >= 5 });
    }
    if (examen && examen.dias <= 5) tareas.push({ tipo: 'simulacro', titulo: `Haz un simulacro de ${examen.nombre}`, detalle: `Es ${dias(examen.dias)}: entrénalo en condiciones de examen.`, hecha: testsHoy.some((t) => t.config.simulacro) });
    else tareas.push({ tipo: 'desarrollo', titulo: 'Responde una pregunta de desarrollo', detalle: 'Explicar con tus palabras es la mejor forma de comprobar que lo sabes.', hecha: intentosHoy.length > 0 });
    if (!tareas.length) tareas.push({ tipo: 'test', titulo: 'Haz un test de 10 preguntas', detalle: 'Para empezar a medir tu progreso.', hecha: testsHoy.length > 0 });
    return tareas.slice(0, 5);
  }

  inicio() {
    const codigo = this._codigo();
    const resumenes = this.banco.resumenes(codigo);
    const rutas = this._rutasLegibles();
    const intentos = this.banco.intentos(codigo, 200);
    const [ultimo] = this.banco.recuerdo(codigo, 'temario_ultimo');
    const posiciones = this._posiciones();
    return { plan: this.plan(), examen: this.proximoExamen(), resumen: this._resumenProgreso(), herramientas: {
      resumenes: rutas.filter((r) => r in resumenes).length, resumenes_ia: rutas.filter((r) => (resumenes[r] || {}).origen === 'ia').length,
      temas: rutas.length, desarrollos: intentos.length,
      nota_desarrollo: intentos.length ? Math.round((intentos.reduce((s, i) => s + i.nota, 0) / intentos.length) * 10) / 10 : null,
      conversaciones: this.banco.conversacion(codigo, 100).length },
    sugerencias: this.sugerenciasChat(), prediccion: this.prediccion(), calendario: this.calendario(), nivel: this._nivelCompacto(),
    seguir: ultimo && posiciones[ultimo] > 0 && posiciones[ultimo] < 0.98 ? { ruta: ultimo, tema: nombreTema(ultimo), posicion: posiciones[ultimo] } : null,
    pendiente: (() => { const p = this.banco.sesionPendiente(codigo); return p ? this._resumenSesion(p) : null; })() };
  }

  _nivelCompacto() {
    const l = this.logros();
    const conseguidos = l.logros.filter((x) => x.conseguido);
    return { nivel: l.nivel, xp: l.xp, xp_nivel: l.xp_nivel, xp_siguiente: l.xp_siguiente, conseguidos: l.conseguidos, minutos_hoy: l.minutos_hoy,
      total_logros: l.logros.length, ultimo: conseguidos.length ? conseguidos[conseguidos.length - 1].nombre : '' };
  }

  // =============================================================== resúmenes
  _pasajeCompleto(ruta, limite) {
    let trozos = this._fragmentosDe(ruta);
    if (!trozos.length) return '';
    const prosa = trozos.filter((f) => esProsa(f.texto));
    if (prosa.length >= Math.max(2, Math.floor(trozos.length / 3))) trozos = prosa;
    const total = trozos.reduce((s, f) => s + f.texto.length, 0);
    if (total <= limite) return trozos.map((f) => f.texto).join('\n');
    let cupo = Math.max(320, Math.floor(limite / trozos.length));
    if (cupo * trozos.length > limite * 1.15) {
      const cuantos = Math.max(1, Math.floor(limite / 320));
      const paso = trozos.length / cuantos;
      trozos = [...Array(cuantos).keys()].map((i) => trozos[Math.floor(i * paso)]);
      cupo = Math.floor(limite / trozos.length);
    }
    return trozos.map((f) => {
      let t = f.texto;
      if (t.length > cupo) { const corte = t.lastIndexOf('. ', cupo); t = corte > cupo / 2 ? t.slice(0, corte + 1) : t.slice(0, cupo); }
      return t;
    }).join('\n').slice(0, limite + 200);
  }

  _pasajeAlrededor(ruta, ubicacion = null, limite = LIMITE_PASAJE) {
    const trozos = this._fragmentosDe(ruta);
    if (!trozos.length) return ['', ''];
    let inicio = trozos.findIndex((f) => f.ubicacion === ubicacion);
    if (inicio < 0) inicio = azarEntero(trozos.length);
    const ventana = [];
    let total = 0;
    for (const f of [...trozos.slice(inicio), ...trozos.slice(0, inicio)]) {
      if (total + f.texto.length > limite && ventana.length) break;
      ventana.push(f);
      total += f.texto.length;
    }
    return [ventana.map((f) => f.texto).join('\n').slice(0, limite + 400), ventana[0].ubicacion];
  }

  resumenes() {
    const codigo = this._codigo();
    const hechos = this.banco.resumenes(codigo);
    const temas = new Map(this._estadisticasTemas().map((t) => [t.ruta, t]));
    const archivos = this.banco.archivos(codigo);
    const lista = this._rutasLegibles().map((ruta) => {
      const r = hechos[ruta];
      const actual = !!r && r.firma === (archivos[ruta] || {}).firma;
      return { ruta, tema: nombreTema(ruta), paginas: (archivos[ruta] || {}).paginas || 0, estado: r ? (actual ? r.origen : 'antiguo') : 'no',
        precision: (temas.get(ruta) || {}).precision ?? null };
    });
    return { temas: this.conGrupos(lista), trabajando: !!this.resumenesCtrl };
  }

  async resumen({ ruta, rehacer = false, id = null, usarIa = true, signal = null }) {
    const codigo = this._codigo();
    if (!this._rutasLegibles().includes(ruta)) throw new ErrorProfesor('Ese documento no tiene texto legible.');
    const firma = (this.banco.archivos(codigo)[ruta] || {}).firma || '';
    const guardado = this.banco.resumenes(codigo)[ruta];
    const conIa = usarIa && (await this._iaLista());
    if (guardado && guardado.firma === firma && !rehacer && (guardado.origen === 'ia' || !conIa)) return this._salidaResumen(ruta, guardado);
    if (!conIa) {
      this.banco.guardarResumen(codigo, ruta, firma, this._resumenSinIa(ruta), 'auto');
      return { ...this._salidaResumen(ruta, this.banco.resumenes(codigo)[ruta]), sin_ia: true };
    }
    const ctrl = signal ? { signal } : this._nuevaTarea(id);
    let texto;
    try {
      texto = await ia.resumir(this.iaEstado.modelo, this.asignatura.nombre, nombreTema(ruta), this._pasajeCompleto(ruta, LIMITE_RESUMEN),
        { alRecibir: this._emisorParcial(id, 'resumen', 0.3, ia.textoRico, { ruta }), signal: ctrl.signal });
    } catch (e) {
      if (e instanceof ia.Cancelado && guardado) return { ...this._salidaResumen(ruta, guardado), cancelado: true };
      throw this._traducirError(e, 'Resumen cancelado.');
    } finally { this._finTarea(id); }
    this.banco.guardarResumen(codigo, ruta, firma, texto, 'ia', this.iaEstado.modelo);
    this.cacheGlosario = null;
    return this._salidaResumen(ruta, this.banco.resumenes(codigo)[ruta]);
  }

  _salidaResumen(ruta, r) {
    return { ruta, tema: nombreTema(ruta), texto: ia.textoRico(r.texto), origen: r.origen, modelo: r.modelo, creado: r.creado, archivo: this._rutaArchivo(ruta) };
  }

  _resumenSinIa(ruta) {
    const trozos = this._fragmentosDe(ruta);
    const g = new Generador(this.asignatura.codigo, trozos);
    const todas = g.frases.map((f) => f[0]);
    const frecuencia = new Map();
    for (const f of trozos) for (const t of new Set(terminos(f.texto))) frecuencia.set(t, (frecuencia.get(t) || 0) + 1);
    const puntuadas = [];
    todas.forEach((f, i) => {
      const ps = new Set(terminos(f));
      if (ps.size < 4) return;
      let s = 0; for (const w of ps) s += Math.min(frecuencia.get(w) || 0, 6);
      puntuadas.push([s / ps.size ** 0.6, i, f]);
    });
    const elegidas = puntuadas.sort((a, b) => b[0] - a[0] || b[1] - a[1]).slice(0, 6).sort((a, b) => a[1] - b[1]);
    const conceptos = [];
    const vistos = new Set();
    for (const d of g.definiciones) {
      if (vistos.has(clave(d.termino))) continue;
      vistos.add(clave(d.termino)); conceptos.push(d);
      if (conceptos.length === 7) break;
    }
    const partes = ['## Ideas clave', ...elegidas.map(([, , f]) => `- ${f}`)];
    if (conceptos.length) {
      partes.push('', '## Conceptos');
      for (const d of conceptos) partes.push(`- **${mayuscula(d.termino)}**: ${(['es', 'son'].includes(d.verbo) ? d.resto : `${d.verbo} ${d.resto}`).replace(/[ .]+$/, '')}.`);
      partes.push('', '## Para el examen');
      for (const d of conceptos.slice(0, 3)) partes.push(`- ¿Qué ${d.termino.split(/\s+/)[0].toLowerCase().endsWith('s') ? 'son' : 'es'} ${d.articulo.toLowerCase()} ${d.termino}?`);
    }
    if (partes.length <= 1) return 'No he encontrado frases claras en este documento para resumirlo sin IA.';
    return partes.join('\n');
  }

  async resumirTodos() {
    if (!(await this._iaLista())) throw new ErrorProfesor(`Para resumir todos los temas hace falta la IA (${ia.nombreServidor()}).`);
    if (this.resumenesCtrl) return { trabajando: true };
    const codigo = this._codigo();
    const hechos = this.banco.resumenes(codigo);
    const archivos = this.banco.archivos(codigo);
    const pendientes = this._rutasLegibles().filter((r) => !(hechos[r] && hechos[r].origen === 'ia' && hechos[r].firma === (archivos[r] || {}).firma));
    if (!pendientes.length) return { trabajando: false, pendientes: 0 };
    const ctrl = new AbortController();
    this.resumenesCtrl = ctrl;
    (async () => {
      for (let i = 0; i < pendientes.length; i++) {
        const ruta = pendientes[i];
        if (ctrl.signal.aborted || !this.asignatura || this.asignatura.codigo !== codigo) break;
        this.emitir({ evento: 'resumenes', estado: 'trabajando', ruta, tema: nombreTema(ruta), hechos: i, total: pendientes.length });
        try {
          await this.resumen({ ruta, rehacer: true, id: `todos:${ruta}`, signal: ctrl.signal });
          this.emitir({ evento: 'resumen_listo', ruta });
        } catch (e) {
          if (ctrl.signal.aborted) break;
          this.emitir({ evento: 'aviso', mensaje: `No he podido resumir «${nombreTema(ruta)}»: ${e.message}` });
        }
      }
      if (this.resumenesCtrl === ctrl) this.resumenesCtrl = null;
      this.emitir({ evento: 'resumenes', estado: 'terminado' });
    })();
    return { trabajando: true, pendientes: pendientes.length };
  }
  detenerResumenes() { if (this.resumenesCtrl) { this.resumenesCtrl.abort(); this.resumenesCtrl = null; } return {}; }

  // ============================================================== desarrollo
  desarrollo() {
    const codigo = this._codigo();
    return { temas: this.conGrupos(this._estadisticasTemas()), intentos: this.banco.intentos(codigo, 12).map((i) => ({ ...i, tema: nombreTema(i.ruta) })) };
  }

  _elegirRutaDesarrollo(ruta) {
    if (this._rutasLegibles().includes(ruta)) return ruta;
    const temas = this._estadisticasTemas();
    if (!temas.length) throw new ErrorProfesor('No hay apuntes legibles en el Temario de esta asignatura.');
    const hechas = contar(this.banco.abiertas(this._codigo()), (a) => a.ruta);
    return temas.map((t) => [t.ruta, (t.precision ?? 60) / 100 + (hechas.get(t.ruta) || 0) * 0.15 + Math.random() * 0.5]).sort((a, b) => a[1] - b[1])[0][0];
  }

  async abierta({ ruta = null, dificultad = 'Intermedia', usarIa = true, id = null, nueva = false } = {}) {
    const codigo = this._codigo();
    const automatico = !this._rutasLegibles().includes(ruta);
    ruta = this._elegirRutaDesarrollo(ruta);
    const hechas = this.banco.abiertas(codigo, [ruta]);
    const conIa = usarIa && (await this._iaLista());
    if (!nueva) {
      const sinHacer = hechas.filter((a) => !a.intentos && (a.origen === 'ia' || !conIa));
      if (sinHacer.length) return { pregunta: this._salidaAbierta(elegir(sinHacer)) };
    }
    if (!conIa) {
      const candidatas = [ruta, ...(automatico ? this._rutasLegibles().filter((r) => r !== ruta) : [])];
      for (const r of candidatas) {
        const a = this._abiertaSinIa(r, this.banco.abiertas(codigo, [r]));
        if (a) return { pregunta: this._salidaAbierta(a), sin_ia: true };
      }
      throw new ErrorProfesor('No encuentro conceptos claros en ' + (automatico ? 'tu temario' : 'este tema') + ' para una pregunta sin IA. '
        + (automatico ? `Enciende la IA (${ia.nombreServidor()}).` : `Elige otro tema o enciende la IA (${ia.nombreServidor()}).`));
    }
    let [pasaje, ubicacion] = this._pasajeAlrededor(ruta);
    const ctrl = this._nuevaTarea(id);
    let q = null;
    try {
      for (let k = 0; k < 2 && !q; k++) {
        try {
          q = await ia.preguntaAbierta(this.iaEstado.modelo, this.asignatura.nombre, nombreTema(ruta), pasaje, dificultad,
            { evitar: hechas.map((a) => a.enunciado), alRecibir: this._emisorParcial(id, 'abierta', 0.5, null), signal: ctrl.signal });
        } catch (e) {
          if (!(e instanceof ia.ErrorIA) || ctrl.signal.aborted) throw e;
          [pasaje, ubicacion] = this._pasajeAlrededor(ruta);
        }
      }
      if (!q) throw new ErrorProfesor('La IA no ha conseguido preparar una pregunta válida. Prueba otra vez.');
    } catch (e) { throw this._traducirError(e, 'Pregunta cancelada.'); } finally { this._finTarea(id); }
    const a = { id: identificador(codigo, 'abierta', q.enunciado, ''), asignatura: codigo, ruta, ubicacion, origen: 'ia', enunciado: q.enunciado,
      puntos: q.puntos, respuesta: q.respuesta, cita: Motor._cita(q.respuesta, pasaje), modelo: this.iaEstado.modelo };
    this.banco.guardarAbierta(a);
    return { pregunta: this._salidaAbierta(this.banco.abierta(a.id)) };
  }

  static _cita(texto, pasaje) {
    const objetivo = new Set(terminos(texto));
    let mejor = '', puntos = 0;
    for (const f of frases(pasaje)) {
      const p = terminos(f).filter((t, i, arr) => arr.indexOf(t) === i && objetivo.has(t)).length;
      if (p > puntos) { mejor = f; puntos = p; }
    }
    return mejor;
  }

  _abiertaSinIa(ruta, hechas) {
    const g = new Generador(this._codigo(), this._fragmentosDe(ruta));
    const hechos = new Set(hechas.filter((a) => a.intentos).map((a) => clave(a.enunciado)));
    const candidatas = barajar(g.definiciones.filter((d) => d.resto.length >= 40));
    for (const d of candidatas) {
      const plural = d.termino.split(/\s+/)[0].toLowerCase().endsWith('s');
      const enunciado = `¿Qué ${plural ? 'son' : 'es'} ${d.articulo.toLowerCase()} ${d.termino}? Explícalo con tus palabras y pon un ejemplo si puedes.`;
      if (hechos.has(clave(enunciado))) continue;
      const definicion = (['es', 'son'].includes(d.verbo) ? d.resto : `${d.verbo} ${d.resto}`).replace(/[ .]+$/, '');
      const trozos = definicion.split(/,\s+|;\s+|\s+y\s+(?=[a-záéíóú]{4,})/).map((t) => t.replace(/^[ ,;]+|[ ,;]+$/g, ''));
      let puntos = trozos.filter((t) => terminos(t).length >= 2).slice(0, 4);
      if (!puntos.length) puntos = [definicion];
      const a = { id: identificador(this._codigo(), 'abierta', enunciado, ''), asignatura: this._codigo(), ruta, ubicacion: d.ubicacion, origen: 'auto',
        enunciado, puntos: puntos.map(mayuscula), respuesta: `${mayuscula(d.articulo.toLowerCase())} ${d.termino} ${d.verbo} ${d.resto.replace(/\.+$/, '')}.`, cita: d.frase };
      this.banco.guardarAbierta(a);
      return this.banco.abierta(a.id);
    }
    return null;
  }

  _salidaAbierta(a, conSolucion = false) {
    const s = { id: a.id, enunciado: a.enunciado, tema: nombreTema(a.ruta), ruta: a.ruta, ubicacion: a.ubicacion, origen: a.origen, n_puntos: a.puntos.length, archivo: this._rutaArchivo(a.ruta) };
    if (conSolucion) Object.assign(s, { puntos: a.puntos, respuesta: a.respuesta, cita: a.cita });
    return s;
  }

  async corregir({ id: ident, respuesta, usarIa = true, peticion = null }) {
    const codigo = this._codigo();
    const a = this.banco.abierta(ident);
    if (!a || a.asignatura !== codigo) throw new ErrorProfesor('No encuentro esa pregunta.');
    respuesta = String(respuesta || '').trim();
    const rendirse = !respuesta;
    let correccion;
    if (rendirse || terminos(respuesta).length < 3) {
      correccion = { nota: 0, puntos: a.puntos.map(() => false), errores: [], origen: 'auto',
        comentario: rendirse ? 'No has escrito una respuesta. Lee la respuesta modelo y vuelve a intentarlo más tarde sin mirarla.' : 'Tu respuesta es demasiado corta para poder valorarla. Desarrolla la idea.' };
    } else if (usarIa && (await this._iaLista())) {
      const [pasaje] = this._pasajeAlrededor(a.ruta, a.ubicacion);
      const ctrl = this._nuevaTarea(peticion);
      try {
        correccion = await ia.corregirAbierta(this.iaEstado.modelo, this.asignatura.nombre, nombreTema(a.ruta), pasaje, a.enunciado, a.puntos, respuesta,
          { alRecibir: this._emisorParcial(peticion, 'corregir', 0.5, null), signal: ctrl.signal });
        correccion.origen = 'ia';
      } catch (e) { throw this._traducirError(e, 'Corrección cancelada.'); } finally { this._finTarea(peticion); }
    } else correccion = Motor._corregirSinIa(a, respuesta);
    if (!rendirse) this.banco.guardarIntento(ident, codigo, respuesta, correccion.nota, correccion);
    const anteriores = this.banco.intentos(codigo, 200).filter((i) => i.id === ident).map((i) => i.nota);
    return { correccion: { ...correccion, puntos_texto: a.puntos, respuesta_modelo: a.respuesta, cita: a.cita, intentos: anteriores.length,
      mejor: anteriores.length ? Math.max(...anteriores) : null }, pregunta: this._salidaAbierta(a, true) };
  }

  static _corregirSinIa(a, respuesta) {
    const r6 = (w) => (w.length > 6 ? w.slice(0, 6) : w);
    const escritas = new Set(terminos(respuesta).map(r6));
    const cubiertos = a.puntos.map((p) => {
      const k = new Set(terminos(p).map(r6));
      let comunes = 0; for (const x of k) if (escritas.has(x)) comunes++;
      return k.size > 0 && comunes / k.size >= 0.5;
    });
    const nota = Math.round((10 * cubiertos.filter(Boolean).length) / Math.max(1, cubiertos.length) * 10) / 10;
    const comentario = nota >= 8 ? 'Recoges las ideas clave del apunte. Compara con la respuesta modelo por si falta algún matiz.'
      : nota >= 5 ? 'Vas bien, pero te faltan algunas ideas clave: repásalas en la respuesta modelo.'
        : 'Faltan la mayoría de las ideas clave. Relee el apunte y vuelve a intentarlo.';
    return { nota, puntos: cubiertos, errores: [], comentario, origen: 'auto' };
  }

  descartarAbierta(id) { this.banco.descartarAbierta(id); return { mensaje: 'De acuerdo, no volveré a hacerte esa pregunta.' }; }

  // ================================================================ análisis
  _datosAnalisis() {
    const codigo = this._codigo();
    const resumen = this._resumenProgreso();
    const examen = this.proximoExamen();
    const temas = this._estadisticasTemas();
    const fallos = this.banco.guardadas(codigo).slice(0, 6);
    const intentos = this.banco.intentos(codigo, 30);
    const h = hoy();
    const lineas = [`Hoy es ${dosDig(h.getDate())}/${dosDig(h.getMonth() + 1)}/${h.getFullYear()}.`];
    lineas.push(examen ? `Próxima prueba: ${examen.nombre} ${dias(examen.dias)} (${examen.fecha}, ${Math.round(examen.peso)} % de la nota).` : 'No hay pruebas evaluables próximas en el calendario.');
    lineas.push(`Precisión global en tests: ${resumen.precision ?? 'sin datos'}${resumen.precision !== null ? ' %' : ''} en ${resumen.respuestas} respuestas y ${resumen.tests} tests. Racha: ${resumen.racha} días. Notas de los últimos tests: ${resumen.ultimas_notas.slice(-6).map((n) => n.toFixed(1)).join(', ') || 'ninguna'}.`);
    lineas.push(`Tarjetas: ${resumen.tarjetas_pendientes} pendientes de repaso, ${resumen.tarjetas_nuevas} sin ver de ${resumen.tarjetas_total}.`);
    if (intentos.length) lineas.push(`Preguntas de desarrollo: ${intentos.length} respondidas, nota media ${(intentos.reduce((s, i) => s + i.nota, 0) / intentos.length).toFixed(1)}.`);
    lineas.push('Temas (aciertos en tests):');
    for (const t of temas) lineas.push(`- ${t.tema}: ` + (t.total ? `${t.precision} % de ${t.total} preguntas` : 'sin practicar'));
    if (fallos.length) { lineas.push('Algunas preguntas que ha fallado:'); for (const p of fallos) lineas.push(`- (${nombreTema(p.ruta)}) ${p.enunciado.slice(0, 140)}`); }
    return [lineas.join('\n'), resumen, examen, temas];
  }

  async analisis({ usarIa = true, id = null, rehacer = false, generar = true } = {}) {
    const codigo = this._codigo();
    const [guardado, momento] = this.banco.recuerdo(codigo, 'analisis');
    if (guardado && !rehacer) return { ...guardado, texto: ia.textoRico(guardado.texto || ''), momento };
    if (!generar) return { texto: '', origen: '', momento: 0 };
    const [datos, resumen, examen, temas] = this._datosAnalisis();
    let texto, origen;
    if (usarIa && (await this._iaLista()) && resumen.respuestas + resumen.tarjetas_total > 0) {
      const ctrl = this._nuevaTarea(id);
      try {
        texto = await ia.analizar(this.iaEstado.modelo, this.asignatura.nombre, datos, { alRecibir: this._emisorParcial(id, 'analisis'), signal: ctrl.signal });
        origen = 'ia';
      } catch (e) { throw this._traducirError(e, 'Análisis cancelado.'); } finally { this._finTarea(id); }
    } else { texto = this._analisisSinIa(resumen, examen, temas); origen = 'auto'; }
    const salida = { texto, origen };
    this.banco.recordar(codigo, 'analisis', salida);
    return { ...salida, momento: ahora() };
  }

  _analisisSinIa(resumen, examen, temas) {
    const partes = ['## Cómo vas'];
    if (resumen.respuestas === 0) partes.push('Aún no has hecho ningún test, así que no puedo medir tu nivel. Empieza por uno de 10 preguntas y repasa unas cuantas tarjetas.');
    else {
      const p = resumen.precision;
      const v = p >= 80 ? 'muy bien' : p >= 65 ? 'bien encaminado' : p >= 50 ? 'a medio camino' : 'todavía flojo';
      partes.push(`Llevas un **${p} %** de aciertos en ${resumen.respuestas} preguntas: vas ${v}. Tu racha es de ${resumen.racha} ${resumen.racha === 1 ? 'día' : 'días'}.`);
    }
    const practicados = temas.filter((t) => t.total >= 2).sort((a, b) => a.precision - b.precision);
    const sin = temas.filter((t) => t.total === 0);
    partes.push('', '## Puntos débiles');
    const debiles = practicados.filter((t) => t.precision < 70).slice(0, 3).map((t) => `- **${t.tema}**: ${t.precision} % de aciertos.`);
    if (sin.length) debiles.push(`- **${sin.length} temas sin practicar**, como «${sin[0].tema}».`);
    partes.push(...(debiles.length ? debiles : ['- No tienes temas flojos claros. ¡Sigue así!']));
    partes.push('', examen ? '## Plan hasta el examen' : '## Plan para esta semana');
    const d = examen ? examen.dias : 7;
    const plan = [];
    if (resumen.tarjetas_pendientes) plan.push(`- **Hoy**: repasa tus ${resumen.tarjetas_pendientes} tarjetas pendientes.`);
    for (const t of practicados.slice(0, 2)) if (t.precision < 70) plan.push(`- **${!plan.length ? 'Hoy' : d > 1 ? 'Mañana' : 'Hoy'}**: test de «${t.tema}» y repasa los fallos.`);
    if (sin.length) plan.push(`- **Esta semana**: lee el resumen de «${sin[0].tema}» y haz un test de ese tema.`);
    if (examen) plan.push(`- **${d > 1 ? 'Mañana' : 'Hoy'}**: simulacro de ${examen.nombre} en modo examen.`);
    plan.push('- **Cada día**: responde una pregunta de desarrollo para practicar la redacción.');
    partes.push(...plan.slice(0, 5));
    return partes.join('\n');
  }

  async truco({ tarjeta, frente = '', reverso = '', id = null, rehacer = false }) {
    const codigo = this._codigo();
    const [guardado] = this.banco.recuerdo(codigo, 'truco:' + tarjeta);
    if (guardado && !rehacer) return { tarjeta, texto: ia.textoRico(guardado) };
    if (!(await this._iaLista())) throw new ErrorProfesor('Los trucos para recordar los escribe la IA, y ahora no está disponible.');
    const ctrl = this._nuevaTarea(id);
    let texto;
    try {
      texto = await ia.truco(this.iaEstado.modelo, this.asignatura.nombre, frente, reverso, { alRecibir: this._emisorParcial(id, 'truco', 0.25), signal: ctrl.signal });
    } catch (e) { throw this._traducirError(e, 'Truco cancelado.'); } finally { this._finTarea(id); }
    this.banco.recordar(codigo, 'truco:' + tarjeta, texto);
    return { tarjeta, texto };
  }

  sugerenciasChat() {
    const temas = this._estadisticasTemas();
    if (!temas.length) return [];
    const flojos = temas.map((t) => [t, (t.precision ?? 55) + Math.random()]).sort((a, b) => a[1] - b[1]).map((x) => x[0]);
    const sug = [`Explícame lo más importante de «${flojos[0].tema}»`];
    const rutas = flojos.slice(0, 4).map((t) => t.ruta);
    const defs = new Generador(this._codigo(), this.fragmentos.filter((f) => rutas.includes(f.ruta))).definiciones
      .sort((a, b) => rutas.indexOf(a.ruta) - rutas.indexOf(b.ruta));
    const vistos = new Set();
    for (const d of defs) {
      if (vistos.has(clave(d.termino)) || sug.length >= 3) continue;
      vistos.add(clave(d.termino));
      sug.push(`¿Qué ${d.termino.split(/\s+/)[0].toLowerCase().endsWith('s') ? 'son' : 'es'} ${d.articulo.toLowerCase()} ${d.termino}? Ponme un ejemplo`);
    }
    const examen = this.proximoExamen();
    if (flojos.length > 1) sug.push(examen ? `¿Qué debería repasar de «${flojos[1].tema}» para ${examen.nombre}?` : `¿Qué es lo que más cae en el examen de «${flojos[1].tema}»?`);
    return sug.slice(0, 4);
  }

  conversacion() { return { chat: this.banco.conversacion(this._codigo()).map((t) => ({ ...t, respuesta: ia.textoRico(t.respuesta) })) }; }
  nuevaConversacion() { this.banco.archivarConversacion(this._codigo()); return { chat: [] }; }

  // ============================================================ buscador
  glosario() {
    const codigo = this._codigo();
    const resumenes = this.banco.resumenes(codigo);
    const firma = `${codigo}|${this.fragmentos.length}|${Object.values(resumenes).reduce((s, r) => s + Math.floor(r.creado), 0)}`;
    if (this.cacheGlosario && this.cacheGlosario[0] === firma) return { glosario: this.cacheGlosario[1] };
    const legibles = new Set(this._rutasLegibles());
    const vistos = new Set();
    const lista = [];
    for (const [ruta, r] of Object.entries(resumenes).sort((a, b) => (a[1].origen !== 'ia') - (b[1].origen !== 'ia'))) {
      if (!legibles.has(ruta)) continue;
      for (const m of ia.textoRico(r.texto).matchAll(/^- \*\*(.+?)\*\*:?\s*(.+)$/gm)) {
        const termino = m[1].replace(/^[ :]+|[ :]+$/g, ''), def = m[2].trim();
        if (vistos.has(clave(termino)) || termino.length > 60 || def.length < 10) continue;
        vistos.add(clave(termino));
        lista.push({ termino: mayuscula(termino), definicion: mayuscula(def.replace(/[ .]+$/, '')) + '.', tema: nombreTema(ruta), ruta, ubicacion: 'resumen', archivo: this._rutaArchivo(ruta) });
      }
    }
    for (const d of new Generador(codigo, this.fragmentos).definiciones) {
      const k = clave(d.termino);
      if (vistos.has(k)) continue;
      vistos.add(k);
      const def = ['es', 'son'].includes(d.verbo) ? d.resto : `${d.verbo} ${d.resto}`;
      lista.push({ termino: mayuscula(d.termino), definicion: mayuscula(def.replace(/[ .]+$/, '')) + '.', tema: nombreTema(d.ruta), ruta: d.ruta, ubicacion: d.ubicacion, archivo: this._rutaArchivo(d.ruta) });
    }
    lista.sort((a, b) => clave(a.termino).localeCompare(clave(b.termino)));
    this.cacheGlosario = [firma, lista];
    return { glosario: lista };
  }

  buscar(texto, limite = 12) {
    texto = String(texto || '').trim();
    if (texto.length < 2) return { consulta: texto, resultados: [], conceptos: [] };
    let buscadas = new Set(terminos(texto).map(raiz));
    if (!buscadas.size) buscadas = new Set([raiz(texto)]);
    const resultados = [];
    const vistos = new Set();
    for (const p of this._buscar(texto, limite * 3, false)) {
      let mejor = '', puntos = 0;
      for (const f of frases(p.texto)) {
        const n = terminos(f).filter((t) => buscadas.has(raiz(t))).length;
        if (n > puntos) { mejor = f; puntos = n; }
      }
      if (!mejor || vistos.has(clave(mejor))) continue;
      vistos.add(clave(mejor));
      let ex = mejor.split(/\s+/).join(' ');
      if (ex.length > 320) ex = ex.slice(0, 317) + '…';
      ex = ex.replace(/[A-Za-zÁÉÍÓÚÜÑáéíóúüñ]{3,}/g, (m) => (buscadas.has(raiz(m)) && !['las', 'los', 'del', 'que'].includes(m.toLowerCase()) ? `**${m}**` : m));
      resultados.push({ tema: p.titulo.split(' · ')[0], ubicacion: p.titulo.split(' · ').pop(), extracto: ex, archivo: p.archivo, ruta: p.ruta });
      if (resultados.length === limite) break;
    }
    const consulta = clave(texto);
    const conceptos = this.glosario().glosario.filter((g) => clave(g.termino).includes(consulta) || (consulta.length > 3 && clave(g.definicion).includes(consulta)));
    return { consulta: texto, resultados, conceptos: conceptos.slice(0, 8) };
  }

  // ========================================================= mapa mental
  async mapa({ ruta, rehacer = false, usarIa = true, id = null }) {
    const codigo = this._codigo();
    if (!this._rutasLegibles().includes(ruta)) throw new ErrorProfesor('Ese documento no tiene texto legible.');
    const firma = (this.banco.archivos(codigo)[ruta] || {}).firma || '';
    const [guardado] = this.banco.recuerdo(codigo, 'mapa:' + ruta);
    const conIa = usarIa && (await this._iaLista());
    if (guardado && guardado.firma === firma && !rehacer && (guardado.origen === 'ia' || !conIa)) return { ...guardado, ruta, tema: nombreTema(ruta) };
    let m, origen;
    if (conIa) {
      const ctrl = this._nuevaTarea(id);
      try {
        m = await ia.mapa(this.iaEstado.modelo, this.asignatura.nombre, nombreTema(ruta), this._pasajeCompleto(ruta, 4200),
          { alRecibir: this._emisorParcial(id, 'mapa', 0.5, null), signal: ctrl.signal });
        origen = 'ia';
      } catch (e) { throw this._traducirError(e, 'Mapa cancelado.'); } finally { this._finTarea(id); }
    } else { m = this._mapaSinIa(ruta); origen = 'auto'; }
    const salida = { ...m, origen, firma };
    this.banco.recordar(codigo, 'mapa:' + ruta, salida);
    return { ...salida, ruta, tema: nombreTema(ruta) };
  }

  _mapaSinIa(ruta) {
    const trozos = this._fragmentosDe(ruta);
    const g = new Generador(this._codigo(), trozos);
    const ramas = [];
    const vistos = new Set();
    for (const d of g.definiciones) {
      const k = clave(d.termino);
      if (vistos.has(k)) continue;
      vistos.add(k);
      const td = d.resto.split(/,\s+|;\s+|\s+y\s+(?=[a-záéíóú]{4,})/).map((t) => t.replace(/^[ ,;.]+|[ ,;.]+$/g, ''));
      let ideas = td.filter((t) => terminos(t).length >= 2).map((t) => ia.corto(t, 8)).slice(0, 3);
      if (!ideas.length) ideas = [ia.corto(d.resto, 8)];
      ramas.push({ titulo: ia.corto(mayuscula(d.termino), 5), ideas });
      if (ramas.length === 6) break;
    }
    if (ramas.length < 3) {
      const c = new Map();
      for (const f of trozos) for (const t of new Set(terminos(f.texto))) if (t.length > 5) c.set(t, (c.get(t) || 0) + 1);
      const todas = trozos.flatMap((t) => frases(t.texto));
      for (const [palabra] of [...c.entries()].sort((a, b) => b[1] - a[1]).slice(0, 30)) {
        if (ramas.length === 5 || vistos.has(palabra.slice(0, 6))) continue;
        const ejemplos = todas.filter((f) => f.toLowerCase().includes(palabra)).slice(0, 2);
        if (!ejemplos.length) continue;
        vistos.add(palabra.slice(0, 6));
        ramas.push({ titulo: mayuscula(palabra), ideas: ejemplos.map((e) => ia.corto(e, 8)) });
      }
    }
    return { centro: ia.corto(nombreTema(ruta), 5), ramas };
  }

  // ======================================================= examen y plan
  prediccion() {
    const temas = this._estadisticasTemas();
    const archivos = this.banco.archivos(this._codigo());
    if (!temas.length || !temas.some((t) => t.total)) return null;
    let suma = 0, peso = 0, cubierto = 0;
    const pr = (t) => (t.total ? (t.aciertos + 1) / (t.total + 2) : 0.3);
    for (const t of temas) {
      const w = Math.max(1, (archivos[t.ruta] || {}).paginas || 1);
      suma += w * pr(t); peso += w;
      if (t.total >= 3) cubierto += w;
    }
    const nota = Math.round((100 * suma) / peso) / 10;
    const cub = Math.round((100 * cubierto) / peso);
    const flojos = [...temas].sort((a, b) => pr(a) - pr(b)).slice(0, 2).map((t) => t.tema);
    const consejo = cub < 40 ? 'Aún has practicado poco temario: la estimación es orientativa.' : nota >= 7 ? 'Vas muy bien. Mantén los repasos para no olvidar.'
      : nota >= 5 ? `Aprobarías justo. Lo que más sube la nota: «${flojos[0]}».` : `Ahora mismo no llegas. Empieza por «${flojos[0]}» y «${flojos[flojos.length - 1]}».`;
    return { nota, cubierto: cub, consejo };
  }

  calendario() {
    const examen = this.proximoExamen();
    const temas = this._estadisticasTemas();
    if (!examen || !temas.length) return null;
    const h = hoy();
    const n = examen.dias;
    const pr = (t) => (t.total ? (t.aciertos + 1) / (t.total + 2) : 0.25);
    const orden = [...temas].sort((a, b) => pr(a) - pr(b) || a.tema.localeCompare(b.tema));
    if (n === 0) return { examen, dias: [{ fecha: iso(h), etiqueta: 'Hoy', tipo: 'examen', tareas: ['Repaso ligero de tus fallos y de los conceptos clave', `Examen: ${examen.nombre}`], hoy: true, rutas: [] }] };
    const estudio = [...Array(n).keys()];
    const ultimo = n >= 2 ? estudio[estudio.length - 1] : null;
    let huecos = estudio.filter((d) => d !== ultimo);
    if (!huecos.length) huecos = [0];
    const porDia = Math.min(Math.max(1, Math.ceil(orden.length / huecos.length)), 4);
    const salida = [];
    for (const d of estudio) {
      const dia = masDias(h, d);
      const etiqueta = d === 0 ? 'Hoy' : d === 1 ? 'Mañana' : `${DIAS_SEMANA[diaSemana(dia)]} ${dia.getDate()}`;
      let tareas, tipo, bloque = [];
      if (d === ultimo) { tareas = [`Simulacro de ${examen.nombre}`, 'Repasa «Mis fallos» y tus tarjetas pendientes']; tipo = 'simulacro'; } else {
        const k = huecos.indexOf(d);
        bloque = orden.slice(k * porDia, (k + 1) * porDia);
        if (!bloque.length) { const i = (k * porDia) % orden.length; bloque = orden.slice(i, i + 1); }
        tareas = bloque.map((t) => `${t.total ? 'Repasa' : 'Estudia'} «${t.tema}»` + (t.precision !== null ? ` (${t.precision} %)` : ''));
        tipo = 'temas';
      }
      salida.push({ fecha: iso(dia), etiqueta, tipo, tareas, hoy: d === 0, rutas: tipo === 'temas' ? bloque.map((t) => t.ruta) : [] });
      if (salida.length === 14) break;
    }
    const diaEx = masDias(h, n);
    if (n <= 14) salida.push({ fecha: iso(diaEx), tipo: 'examen', hoy: false, rutas: [], etiqueta: `${DIAS_SEMANA[diaSemana(diaEx)]} ${diaEx.getDate()}`, tareas: [`Examen: ${examen.nombre} (${Math.round(examen.peso)} %)`] });
    return { examen, dias: salida };
  }

  // ============================================================== temario
  _leidos() { const [v] = this.banco.recuerdo(this._codigo(), 'temario_leidos'); return new Set(v || []); }
  _posiciones() { const [v] = this.banco.recuerdo(this._codigo(), 'temario_posiciones'); return { ...(v || {}) }; }
  _tamLectura() { const [v] = this.banco.recuerdo('*', 'lectura_tam'); return v ? parseInt(v, 10) : 17; }

  temario() {
    const leidos = this._leidos();
    const posiciones = this._posiciones();
    const paginas = contar(this.fragmentos, (f) => f.ruta);
    const lista = this.conGrupos(Object.entries(this.banco.archivos(this._codigo())).sort(([a], [b]) => a.localeCompare(b)).map(([rel, info]) => ({
      ruta: rel, tema: nombreTema(rel), paginas: info.paginas, legibles: paginas.get(rel) || 0, visual: /\.pdf$/i.test(rel) && info.paginas > 0,
      leido: leidos.has(rel), error: info.error, posicion: posiciones[rel] || 0, archivo: this._rutaArchivo(rel), formato: path.extname(rel).slice(1).toLowerCase() })));
    const [ultimo] = this.banco.recuerdo(this._codigo(), 'temario_ultimo');
    return { temas: lista, leidos: lista.filter((t) => t.leido).length, total: lista.filter((t) => t.legibles || t.visual).length, ultimo: ultimo || '', tam: this._tamLectura() };
  }

  leer(ruta) {
    const paginas = this.fragmentos.filter((f) => f.ruta === ruta).map((f) => ({ ubicacion: f.ubicacion, texto: f.texto }));
    const palabrasN = paginas.reduce((s, p) => s + p.texto.split(/\s+/).filter(Boolean).length, 0);
    const grupo = this.conGrupos([{ ruta }])[0];
    const info = this.banco.archivos(this._codigo())[ruta] || {};
    return { ruta, tema: nombreTema(ruta), grupo: grupo.grupo || '', archivo: this._rutaArchivo(ruta), paginas, visual: /\.pdf$/i.test(ruta) && info.paginas > 0,
      n_paginas: info.paginas || 0, palabras: palabrasN, minutos: palabrasN ? Math.max(1, Math.round(palabrasN / 200)) : 0,
      leido: this._leidos().has(ruta), posicion: this._posiciones()[ruta] || 0 };
  }

  posicionLectura(ruta, posicion) {
    const p = this._posiciones();
    p[ruta] = Math.round(Math.max(0, Math.min(1, posicion)) * 1000) / 1000;
    this.banco.recordar(this._codigo(), 'temario_posiciones', p);
    this.banco.recordar(this._codigo(), 'temario_ultimo', ruta);
    return { ruta, posicion: p[ruta] };
  }
  tamLectura(tam) { tam = Math.max(14, Math.min(34, Math.round(tam))); this.banco.recordar('*', 'lectura_tam', tam); return { tam }; }
  marcarLeido(ruta, leido = true) {
    const l = this._leidos();
    if (leido) l.add(ruta); else l.delete(ruta);
    this.banco.recordar(this._codigo(), 'temario_leidos', [...l].sort());
    return { ruta, leido, leidos: l.size };
  }

  // ===================================================== tiempo y logros
  registrarEstudio(minutos, tipo = 'pomodoro') {
    this.banco.registrarEstudio(this._codigo(), Math.max(1, Math.min(180, Math.round(minutos))), tipo);
    return { logros: this.logros() };
  }

  logros() {
    const codigo = this._codigo();
    const b = this.banco;
    const resumen = this._resumenProgreso();
    const { respuestas, aciertos } = resumen;
    const repasos = b.contar('SELECT COUNT(*) n FROM repasos WHERE asignatura=?', codigo);
    const dominadas = b.contar('SELECT COUNT(*) n FROM tarjetas WHERE asignatura=? AND caja>=3', codigo);
    const intentos = b.contar('SELECT COUNT(*) n FROM intentos WHERE asignatura=?', codigo);
    const matricula = b.contar('SELECT COUNT(*) n FROM intentos WHERE asignatura=? AND nota>=9', codigo);
    const minutos = b.minutosEstudio(codigo);
    const simulacros = b.sesionesDesde(codigo, 0).filter((s) => s.config.simulacro && s.nota >= 5).length;
    const resumenes = b.resumenes(codigo);
    const legibles = this._rutasLegibles();
    const resumidos = legibles.filter((r) => (resumenes[r] || {}).origen === 'ia').length;
    const fallosAlgunaVez = b.contar('SELECT COUNT(*) n FROM preguntas WHERE asignatura=? AND fallos>0', codigo);
    const maxRacha = this._rachaMaxima();
    const valores = { primer_test: resumen.tests, racha3: maxRacha, racha7: maxRacha, preguntas100: respuestas, preguntas500: respuestas,
      precision80: respuestas >= 50 ? (resumen.precision || 0) : Math.min(79, resumen.precision || 0), tarjetas50: repasos, dominadas20: dominadas,
      desarrollo10: intentos, matricula, simulacro: simulacros, bibliotecario: legibles.length && resumidos === legibles.length ? 1 : 0, maraton: minutos,
      sin_fallos: fallosAlgunaVez && !resumen.mis_fallos ? 1 : 0 };
    const lista = LOGROS.map(([id, nombre, descripcion, objetivo]) => {
      const v = valores[id] || 0;
      return { id, nombre, descripcion, valor: v, objetivo, conseguido: v >= objetivo, progreso: Math.round(Math.min(1, v / objetivo) * 1000) / 1000 };
    });
    let xp = respuestas * 2 + aciertos * 3 + repasos * 2 + intentos * 12 + minutos + resumen.tests * 15;
    xp += lista.filter((l) => l.conseguido).length * 25;
    let nivel = 1;
    while (xpPara(nivel + 1) <= xp) nivel++;
    return { logros: lista, nivel, xp, xp_nivel: xpPara(nivel), xp_siguiente: xpPara(nivel + 1), conseguidos: lista.filter((l) => l.conseguido).length,
      minutos, minutos_hoy: b.minutosEstudio(codigo, hoyEpoch()), minutos_semana: b.minutosEstudio(codigo, hoyEpoch() - 6 * 86400), minutos_dias: this._minutosDias(14) };
  }

  _minutosDias(n) {
    const h = hoy();
    const porDia = this.banco.minutosPorDia(this._codigo(), hoyEpoch() - (n - 1) * 86400);
    return [...Array(n).keys()].map((i) => { const d = masDias(h, -(n - 1 - i)); return { fecha: iso(d), minutos: porDia[iso(d)] || 0 }; });
  }

  _rachaMaxima() {
    const act = Object.keys(this.banco.actividad(this._codigo())).sort();
    let mejor = 0, actual = 0, anterior = null;
    for (const dia of act) {
      const d = deIso(dia);
      actual = anterior && diasEntre(anterior, d) === 1 ? actual + 1 : 1;
      mejor = Math.max(mejor, actual);
      anterior = d;
    }
    return mejor;
  }

  // ============================================================ exportar
  exportar(tipo = 'dossier') {
    const codigo = this._codigo();
    const nombre = codigo.replace(/[^\p{L}\p{N}_\-]+/gu, '_');
    const carpeta = path.join(path.dirname(this.datos), 'exportes');
    fs.mkdirSync(carpeta, { recursive: true });
    if (tipo === 'anki') {
      const mazo = this._mazo();
      if (!mazo.length) throw new ErrorProfesor('No hay tarjetas que exportar en esta asignatura.');
      const ruta = path.join(carpeta, `${nombre}-tarjetas-anki.txt`);
      const celda = (t) => { t = String(t).replace(/\n/g, ' '); return /[\t"]/.test(t) ? '"' + t.replace(/"/g, '""') + '"' : t; };
      const lineas = ['#separator:tab', '#html:false', '#tags column:3'];
      for (const t of mazo) lineas.push([celda(t.frente), celda(t.reverso), `${nombre} ${nombreTema(t.ruta).replace(/[^\p{L}\p{N}_]+/gu, '_').replace(/^_+|_+$/g, '')}`].join('\t'));
      fs.writeFileSync(ruta, lineas.join('\r\n') + '\r\n', 'utf8');
      return { archivo: ruta, cantidad: mazo.length };
    }
    if (tipo !== 'dossier') throw new ErrorProfesor('Formato de exportación desconocido.');
    const ruta = path.join(carpeta, `${nombre}-dossier.html`);
    fs.writeFileSync(ruta, this._dossierHtml(), 'utf8');
    return { archivo: ruta };
  }

  _dossierHtml() {
    const codigo = this._codigo();
    const e = escaparHtml;
    const resumenes = this.banco.resumenes(codigo);
    const examen = this.proximoExamen();
    const cal = this.calendario();
    const pred = this.prediccion();
    const h = hoy();
    const partes = [`<h1>${e(this.asignatura.nombre)}</h1>`,
      `<p class="sub">Dossier de estudio · ${dosDig(h.getDate())}/${dosDig(h.getMonth() + 1)}/${h.getFullYear()}` + (examen ? ` · ${e(examen.nombre)} en ${examen.dias} días` : '') + '</p>'];
    if (pred) partes.push(`<div class="caja">Nota estimada si el examen fuera hoy: <b>${pred.nota.toFixed(1)}</b> (${pred.cubierto} % del temario practicado). ${e(pred.consejo)}</div>`);
    if (cal) { partes.push('<h2>Calendario hasta el examen</h2><table>'); for (const d of cal.dias) partes.push(`<tr><td class="dia">${e(d.etiqueta)}</td><td>${d.tareas.map(e).join('<br>')}</td></tr>`); partes.push('</table>'); }
    partes.push('<h2>Resúmenes por tema</h2>');
    let hay = false;
    for (const ruta of this._rutasLegibles()) {
      const r = resumenes[ruta];
      if (!r) continue;
      hay = true;
      partes.push(`<section><h3>${e(nombreTema(ruta))}</h3>${markdownHtml(ia.textoRico(r.texto))}</section>`);
    }
    if (!hay) partes.push('<p class="sub">Aún no hay resúmenes: créalos en la pantalla «Resúmenes» del profesor.</p>');
    const glosario = this.glosario().glosario;
    if (glosario.length) { partes.push('<h2>Glosario</h2><dl>'); for (const g of glosario) partes.push(`<dt>${e(g.termino)} <span>${e(g.tema)}</span></dt><dd>${e(g.definicion)}</dd>`); partes.push('</dl>'); }
    const fallos = this.banco.guardadas(codigo);
    if (fallos.length) { partes.push('<h2>Mis fallos</h2><ol>'); for (const p of fallos) partes.push(`<li>${e(ia.reparar(p.enunciado))}<br><b>Respuesta:</b> ${e(ia.reparar(p.opciones[p.respuesta]))}</li>`); partes.push('</ol>'); }
    const estilo = 'body{font-family:"Segoe UI",system-ui,sans-serif;max-width:860px;margin:40px auto;padding:0 24px;color:#1d2330;line-height:1.55}h1{margin-bottom:0}h2{border-bottom:2px solid #6366f1;padding-bottom:4px;margin-top:40px}h3{color:#4f46e5}.sub{color:#6b7385}.caja{background:#eef2ff;border-radius:10px;padding:12px 16px;margin:16px 0}table{border-collapse:collapse;width:100%}td{border-bottom:1px solid #e3e6ee;padding:6px 8px;vertical-align:top}td.dia{font-weight:600;width:110px}dt{font-weight:600;margin-top:10px}dt span{font-weight:400;color:#6b7385;font-size:.85em}dd{margin:2px 0 0 0}section{break-inside:avoid}@media print{body{margin:0}h2{break-after:avoid}}';
    return `<!doctype html><html lang="es"><head><meta charset="utf-8"><title>${e(this.asignatura.nombre)} · dossier</title><style>${estilo}</style></head><body>${partes.join('\n')}</body></html>`;
  }

  // ========================================================== compatibilidad
  _migrarBancoAntiguo() {
    const antiguo = path.join(this.datos, 'progreso.sqlite');
    if (!fs.existsSync(antiguo) || Object.keys(this.banco.ajustes('__migracion__')).length) return;
    let importadas = 0;
    try {
      const { DatabaseSync } = require('node:sqlite');
      const db = new DatabaseSync(antiguo, { readOnly: true });
      const filas = db.prepare('SELECT subject, level, model, payload FROM question_bank').all();
      db.close();
      for (const f of filas) {
        try {
          const q = JSON.parse(f.payload);
          const partes = String(q.source.file).split(/[\\/]/);
          const i = partes.indexOf('Temario');
          const rel = i >= 0 ? partes.slice(i + 1).join('/') : partes[partes.length - 1];
          const opciones = q.options.map((o) => o.replace(/^\s*[A-D][.)]\s+/, ''));
          this.banco.guardarPregunta({ id: identificador(f.subject, 'ia', q.question, opciones[q.answer]), asignatura: f.subject, ruta: rel,
            ubicacion: q.source.location || '', origen: 'ia', tipo: 'opcion', dificultad: f.level || 'Intermedia', enunciado: q.question, opciones,
            respuesta: q.answer, explicacion: q.explanation || '', cita: q.quote || '', modelo: f.model || '' });
          importadas++;
        } catch {}
      }
    } catch {}
    this.banco.guardarAjustes('__migracion__', { hecha: ahora(), importadas });
  }
}

module.exports = { Motor, ErrorProfesor, CONFIG_INICIAL, CANTIDADES, DIFICULTADES, nombreTema };
