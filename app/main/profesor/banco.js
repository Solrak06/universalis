'use strict';
// Persistencia del profesor en SQLite (node:sqlite). Mismo esquema y mismos formatos JSON que
// profesor/banco.py: la base de datos de la versión anterior se usa tal cual.
const { DatabaseSync } = require('node:sqlite');

const ESQUEMA = `
CREATE TABLE IF NOT EXISTS archivos(
    asignatura TEXT, ruta TEXT, firma TEXT, paginas INTEGER DEFAULT 0, error TEXT DEFAULT '',
    PRIMARY KEY(asignatura, ruta));
CREATE TABLE IF NOT EXISTS fragmentos(
    id INTEGER PRIMARY KEY AUTOINCREMENT, asignatura TEXT, ruta TEXT, ubicacion TEXT, texto TEXT);
CREATE INDEX IF NOT EXISTS fragmentos_ruta ON fragmentos(asignatura, ruta);
CREATE TABLE IF NOT EXISTS preguntas(
    id TEXT PRIMARY KEY, asignatura TEXT, ruta TEXT, ubicacion TEXT,
    origen TEXT, tipo TEXT, dificultad TEXT, enunciado TEXT, opciones TEXT, respuesta INTEGER,
    explicacion TEXT, cita TEXT, modelo TEXT DEFAULT '', creada REAL,
    vistas INTEGER DEFAULT 0, aciertos INTEGER DEFAULT 0, fallos INTEGER DEFAULT 0,
    caja INTEGER DEFAULT 0, ultima REAL DEFAULT 0, descartada INTEGER DEFAULT 0);
CREATE INDEX IF NOT EXISTS preguntas_asig ON preguntas(asignatura, origen);
CREATE TABLE IF NOT EXISTS sesiones(
    token TEXT PRIMARY KEY, asignatura TEXT, config TEXT, preguntas TEXT,
    creada REAL, terminada REAL DEFAULT 0, segundos INTEGER DEFAULT 0, resultado TEXT DEFAULT '');
CREATE TABLE IF NOT EXISTS respuestas(
    token TEXT, indice INTEGER, pregunta TEXT, eleccion INTEGER, correcta INTEGER, momento REAL,
    PRIMARY KEY(token, indice));
CREATE TABLE IF NOT EXISTS ajustes(asignatura TEXT PRIMARY KEY, config TEXT);
CREATE TABLE IF NOT EXISTS guardadas(
    asignatura TEXT, pregunta TEXT, creada REAL, aciertos INTEGER DEFAULT 0,
    PRIMARY KEY(asignatura, pregunta));
CREATE TABLE IF NOT EXISTS tarjetas(
    asignatura TEXT, id TEXT, caja INTEGER DEFAULT 0, proxima REAL DEFAULT 0, vistas INTEGER DEFAULT 0,
    PRIMARY KEY(asignatura, id));
CREATE TABLE IF NOT EXISTS repasos(asignatura TEXT, tarjeta TEXT, momento REAL, nota INTEGER);
CREATE TABLE IF NOT EXISTS resumenes(
    asignatura TEXT, ruta TEXT, firma TEXT, texto TEXT, origen TEXT, modelo TEXT DEFAULT '', creado REAL,
    PRIMARY KEY(asignatura, ruta));
CREATE TABLE IF NOT EXISTS abiertas(
    id TEXT PRIMARY KEY, asignatura TEXT, ruta TEXT, ubicacion TEXT, origen TEXT, enunciado TEXT,
    puntos TEXT, respuesta TEXT, cita TEXT, modelo TEXT DEFAULT '', creada REAL, descartada INTEGER DEFAULT 0);
CREATE TABLE IF NOT EXISTS intentos(
    abierta TEXT, asignatura TEXT, momento REAL, respuesta TEXT, nota REAL, correccion TEXT);
CREATE TABLE IF NOT EXISTS conversacion(
    asignatura TEXT, momento REAL, pregunta TEXT, respuesta TEXT, fuentes TEXT, contexto TEXT DEFAULT '',
    archivada INTEGER DEFAULT 0);
CREATE TABLE IF NOT EXISTS memoria(asignatura TEXT, clave TEXT, valor TEXT, momento REAL,
    PRIMARY KEY(asignatura, clave));
CREATE TABLE IF NOT EXISTS estudio(asignatura TEXT, momento REAL, minutos INTEGER, tipo TEXT DEFAULT 'pomodoro');
`;

const REPASO_DIAS = [0, 1, 3, 7, 16, 35];
const ahora = () => Date.now() / 1000;
const json = (v) => JSON.stringify(v);
const leer = (t, defecto) => { try { return t ? JSON.parse(t) : defecto; } catch { return defecto; } };
const plano = (fila) => (fila ? { ...fila } : fila);

function pregunta(fila) {
  if (!fila) return null;
  const p = { ...fila };
  p.opciones = leer(p.opciones, []);
  p.motivos = leer(p.motivos, []);
  if (!Array.isArray(p.motivos)) p.motivos = [];
  return p;
}

function abierta(fila) {
  if (!fila) return null;
  const a = { ...fila };
  a.puntos = leer(a.puntos, []);
  return a;
}

class Banco {
  constructor(ruta) {
    this.ruta = ruta;
    this.db = new DatabaseSync(ruta);
    this.db.exec('PRAGMA busy_timeout = 10000');
    this.db.exec(ESQUEMA);
    const columnas = new Set(this.db.prepare('PRAGMA table_info(preguntas)').all().map((c) => c.name));
    if (!columnas.has('formato')) this.db.exec("ALTER TABLE preguntas ADD COLUMN formato TEXT DEFAULT ''");
    if (!columnas.has('motivos')) this.db.exec("ALTER TABLE preguntas ADD COLUMN motivos TEXT DEFAULT ''");
    if (!columnas.has('dudas')) this.db.exec('ALTER TABLE preguntas ADD COLUMN dudas INTEGER DEFAULT 0');
    const colResp = new Set(this.db.prepare('PRAGMA table_info(respuestas)').all().map((c) => c.name));
    if (!colResp.has('dudosa')) this.db.exec('ALTER TABLE respuestas ADD COLUMN dudosa INTEGER DEFAULT 0');
    this._sentencias = new Map();
  }

  q(sql) {
    let s = this._sentencias.get(sql);
    if (!s) { s = this.db.prepare(sql); this._sentencias.set(sql, s); }
    return s;
  }
  all(sql, ...a) { return this.q(sql).all(...a).map(plano); }
  get(sql, ...a) { return plano(this.q(sql).get(...a)); }
  run(sql, ...a) { return this.q(sql).run(...a); }
  transaccion(fn) {
    this.db.exec('BEGIN');
    try { const r = fn(); this.db.exec('COMMIT'); return r; } catch (e) { try { this.db.exec('ROLLBACK'); } catch {} throw e; }
  }
  cerrar() { try { this.db.close(); } catch {} }

  // ------------------------------------------------------------- temario
  archivos(asignatura) {
    const salida = {};
    for (const r of this.all('SELECT * FROM archivos WHERE asignatura=?', asignatura)) salida[r.ruta] = r;
    return salida;
  }
  guardarArchivo(asignatura, ruta, firma, paginas, fragmentos, error = '') {
    this.transaccion(() => {
      this.run('DELETE FROM fragmentos WHERE asignatura=? AND ruta=?', asignatura, ruta);
      const ins = this.q('INSERT INTO fragmentos(asignatura,ruta,ubicacion,texto) VALUES(?,?,?,?)');
      for (const [u, t] of fragmentos) ins.run(asignatura, ruta, u, t);
      this.run('INSERT OR REPLACE INTO archivos(asignatura,ruta,firma,paginas,error) VALUES(?,?,?,?,?)',
        asignatura, ruta, firma, paginas, error);
    });
  }
  olvidarArchivo(asignatura, ruta) {
    this.transaccion(() => {
      this.run('DELETE FROM fragmentos WHERE asignatura=? AND ruta=?', asignatura, ruta);
      this.run('DELETE FROM archivos WHERE asignatura=? AND ruta=?', asignatura, ruta);
    });
  }
  fragmentos(asignatura) {
    return this.all('SELECT * FROM fragmentos WHERE asignatura=? ORDER BY ruta, id', asignatura);
  }

  // ------------------------------------------------------------ preguntas
  guardarPregunta(p) {
    this.run(`INSERT OR IGNORE INTO preguntas(id,asignatura,ruta,ubicacion,origen,tipo,
      dificultad,enunciado,opciones,respuesta,explicacion,cita,modelo,creada,formato,motivos)
      VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)`,
    p.id, p.asignatura, p.ruta, p.ubicacion, p.origen, p.tipo, p.dificultad, p.enunciado, json(p.opciones),
    p.respuesta, p.explicacion || '', p.cita || '', p.modelo || '', ahora(), p.formato || '', json(p.motivos || []));
    if (p.motivos && p.motivos.length) {
      this.run("UPDATE preguntas SET motivos=? WHERE id=? AND (motivos IS NULL OR motivos IN ('', '[]'))", json(p.motivos), p.id);
    }
  }
  pregunta(id) { return pregunta(this.get('SELECT * FROM preguntas WHERE id=?', id)); }
  preguntas(asignatura, { origen = null, dificultad = null, rutas = null } = {}) {
    let sql = 'SELECT * FROM preguntas WHERE asignatura=? AND descartada=0';
    const args = [asignatura];
    if (origen) { sql += ' AND origen=?'; args.push(origen); }
    if (dificultad) { sql += ' AND dificultad=?'; args.push(dificultad); }
    let filas = this.q(sql).all(...args).map(pregunta);
    if (rutas) { const r = new Set(rutas); filas = filas.filter((p) => r.has(p.ruta)); }
    return filas;
  }
  paraRepasar(asignatura, rutas = null, momento = ahora()) {
    const res = [];
    for (const p of this.preguntas(asignatura, { rutas })) {
      if (p.fallos === 0 && !p.dudas) continue;
      const espera = REPASO_DIAS[Math.min(p.caja, REPASO_DIAS.length - 1)] * 86400;
      if (p.caja === 0 || p.ultima + espera <= momento) res.push(p);
    }
    res.sort((a, b) => a.caja - b.caja || a.ultima - b.ultima);
    return res;
  }
  descartar(id) { this.run('UPDATE preguntas SET descartada=1 WHERE id=?', id); }

  // -------------------------------------------------------------- sesiones
  crearSesion(token, asignatura, config, preguntas) {
    this.run('INSERT INTO sesiones(token,asignatura,config,preguntas,creada) VALUES(?,?,?,?,?)',
      token, asignatura, json(config), json(preguntas), ahora());
  }
  sesion(token) {
    const f = this.get('SELECT * FROM sesiones WHERE token=?', token);
    if (!f) return null;
    const s = { ...f, config: leer(f.config, {}), preguntas: leer(f.preguntas, []), resultado: f.resultado ? leer(f.resultado, null) : null };
    s.respuestas = {};
    for (const r of this.all('SELECT * FROM respuestas WHERE token=?', token)) s.respuestas[r.indice] = r;
    return s;
  }
  actualizarPreguntasSesion(token, preguntas) { this.run('UPDATE sesiones SET preguntas=? WHERE token=?', json(preguntas), token); }
  actualizarConfigSesion(token, config) { this.run('UPDATE sesiones SET config=? WHERE token=?', json(config), token); }
  responder(token, indice, id, eleccion, correcta, dudosa = false) {
    const t = ahora();
    return this.transaccion(() => {
      if (this.get('SELECT 1 x FROM respuestas WHERE token=? AND indice=?', token, indice)) return false;
      this.run('INSERT INTO respuestas(token,indice,pregunta,eleccion,correcta,momento,dudosa) VALUES(?,?,?,?,?,?,?)',
        token, indice, id, eleccion, correcta ? 1 : 0, t, dudosa ? 1 : 0);
      if (correcta && dudosa) {
        this.run('UPDATE preguntas SET vistas=vistas+1, aciertos=aciertos+1, dudas=dudas+1, caja=MIN(caja,1), ultima=? WHERE id=?', t, id);
      } else if (correcta) {
        this.run('UPDATE preguntas SET vistas=vistas+1, aciertos=aciertos+1, caja=MIN(caja+1,5), ultima=? WHERE id=?', t, id);
      } else {
        this.run('UPDATE preguntas SET vistas=vistas+1, fallos=fallos+1, caja=0, ultima=? WHERE id=?', t, id);
      }
      return true;
    });
  }
  terminarSesion(token, resultado, segundos) {
    this.run('UPDATE sesiones SET terminada=?, resultado=?, segundos=? WHERE token=?', ahora(), json(resultado), segundos, token);
  }
  sesionPendiente(asignatura) {
    const f = this.get('SELECT token FROM sesiones WHERE asignatura=? AND terminada=0 ORDER BY creada DESC LIMIT 1', asignatura);
    return f ? this.sesion(f.token) : null;
  }
  abandonarPendientes(asignatura, salvo = '') {
    this.run("UPDATE sesiones SET terminada=?, resultado='' WHERE asignatura=? AND terminada=0 AND token<>?", ahora(), asignatura, salvo || '');
  }
  historial(asignatura, limite = 20) {
    const filas = this.all(`SELECT token, creada, terminada, segundos, resultado FROM sesiones
      WHERE asignatura=? AND terminada>0 AND resultado<>'' ORDER BY terminada DESC LIMIT ?`, asignatura, limite);
    return filas.map((f) => ({ token: f.token, fecha: f.terminada, segundos: f.segundos, ...leer(f.resultado, {}) })).reverse();
  }
  estadisticasPorTema(asignatura) {
    return this.all(`SELECT p.ruta ruta, COUNT(*) total, SUM(r.correcta) bien
      FROM respuestas r JOIN preguntas p ON p.id = r.pregunta
      WHERE p.asignatura=? GROUP BY p.ruta ORDER BY p.ruta`, asignatura)
      .map((f) => ({ ruta: f.ruta, total: f.total, aciertos: f.bien || 0 }));
  }
  totales(asignatura) {
    const r = this.get(`SELECT COUNT(*) n, COALESCE(SUM(r.correcta),0) bien FROM respuestas r
      JOIN preguntas p ON p.id=r.pregunta WHERE p.asignatura=?`, asignatura);
    const tests = this.get("SELECT COUNT(*) n FROM sesiones WHERE asignatura=? AND terminada>0 AND resultado<>''", asignatura).n;
    const ia = this.get("SELECT COUNT(*) n FROM preguntas WHERE asignatura=? AND origen='ia' AND descartada=0", asignatura).n;
    return { respuestas: r.n, aciertos: r.bien, tests, banco_ia: ia };
  }
  actividad(asignatura) {
    const filas = this.all(`SELECT dia, SUM(n) n FROM (
        SELECT date(r.momento, 'unixepoch', 'localtime') dia, COUNT(*) n
        FROM respuestas r JOIN preguntas p ON p.id = r.pregunta WHERE p.asignatura=? GROUP BY dia
      UNION ALL
        SELECT date(momento, 'unixepoch', 'localtime') dia, COUNT(*) n FROM repasos WHERE asignatura=? GROUP BY dia
      UNION ALL
        SELECT date(momento, 'unixepoch', 'localtime') dia, COUNT(*) * 3 n FROM intentos WHERE asignatura=? GROUP BY dia)
      GROUP BY dia`, asignatura, asignatura, asignatura);
    const salida = {};
    for (const f of filas) if (f.dia) salida[f.dia] = f.n;
    return salida;
  }
  hoyPorTema(asignatura, desde) {
    const salida = {};
    for (const f of this.all(`SELECT p.ruta ruta, COUNT(*) n FROM respuestas r JOIN preguntas p ON p.id = r.pregunta
      WHERE p.asignatura=? AND r.momento>=? GROUP BY p.ruta`, asignatura, desde)) salida[f.ruta] = f.n;
    return salida;
  }
  repasosDesde(asignatura, desde) { return this.get('SELECT COUNT(*) n FROM repasos WHERE asignatura=? AND momento>=?', asignatura, desde).n; }
  sesionesDesde(asignatura, desde) {
    return this.all("SELECT config, resultado FROM sesiones WHERE asignatura=? AND terminada>=? AND resultado<>''", asignatura, desde)
      .map((f) => ({ config: leer(f.config, {}), ...leer(f.resultado, {}) }));
  }

  // ------------------------------------------------------------ mis fallos
  guardarFallo(asignatura, id) {
    this.run(`INSERT INTO guardadas(asignatura,pregunta,creada) VALUES(?,?,?)
      ON CONFLICT(asignatura,pregunta) DO UPDATE SET aciertos=0`, asignatura, id, ahora());
  }
  quitarFallo(asignatura, id) { this.run('DELETE FROM guardadas WHERE asignatura=? AND pregunta=?', asignatura, id); }
  aciertoEnFallo(asignatura, id) { this.run('UPDATE guardadas SET aciertos=aciertos+1 WHERE asignatura=? AND pregunta=?', asignatura, id); }
  guardadas(asignatura) {
    return this.q(`SELECT g.creada guardada, g.aciertos racha, p.* FROM guardadas g
      JOIN preguntas p ON p.id = g.pregunta WHERE g.asignatura=? AND p.descartada=0 ORDER BY g.creada DESC`).all(asignatura).map(pregunta);
  }
  idsGuardadas(asignatura) { return new Set(this.all('SELECT pregunta FROM guardadas WHERE asignatura=?', asignatura).map((f) => f.pregunta)); }

  // -------------------------------------------------------------- tarjetas
  tarjetas(asignatura) {
    const salida = {};
    for (const f of this.all('SELECT id, caja, proxima, vistas FROM tarjetas WHERE asignatura=?', asignatura)) salida[f.id] = f;
    return salida;
  }
  repasarTarjeta(asignatura, id, nota, momento = ahora()) {
    return this.transaccion(() => {
      const f = this.get('SELECT caja FROM tarjetas WHERE asignatura=? AND id=?', asignatura, id);
      let caja = f ? f.caja : 0;
      caja = nota <= 0 ? 0 : Math.min(caja + nota, REPASO_DIAS.length - 1);
      const proxima = nota > 0 ? momento + REPASO_DIAS[caja] * 86400 : momento;
      this.run(`INSERT INTO tarjetas(asignatura,id,caja,proxima,vistas) VALUES(?,?,?,?,1)
        ON CONFLICT(asignatura,id) DO UPDATE SET caja=?, proxima=?, vistas=vistas+1`, asignatura, id, caja, proxima, caja, proxima);
      this.run('INSERT INTO repasos VALUES(?,?,?,?)', asignatura, id, momento, nota);
      return caja;
    });
  }

  // --------------------------------------------------------------- ajustes
  ajustes(asignatura) { const f = this.get('SELECT config FROM ajustes WHERE asignatura=?', asignatura); return f ? leer(f.config, {}) : {}; }
  guardarAjustes(asignatura, config) { this.run('INSERT OR REPLACE INTO ajustes VALUES(?,?)', asignatura, json(config)); }

  // ------------------------------------------------------------- resúmenes
  resumenes(asignatura) {
    const salida = {};
    for (const f of this.all('SELECT * FROM resumenes WHERE asignatura=?', asignatura)) salida[f.ruta] = f;
    return salida;
  }
  guardarResumen(asignatura, ruta, firma, texto, origen, modelo = '') {
    this.run('INSERT OR REPLACE INTO resumenes VALUES(?,?,?,?,?,?,?)', asignatura, ruta, firma, texto, origen, modelo, ahora());
  }

  // --------------------------------------------------- preguntas abiertas
  guardarAbierta(a) {
    this.run(`INSERT OR IGNORE INTO abiertas(id,asignatura,ruta,ubicacion,origen,enunciado,puntos,respuesta,cita,modelo,creada)
      VALUES(?,?,?,?,?,?,?,?,?,?,?)`, a.id, a.asignatura, a.ruta, a.ubicacion, a.origen, a.enunciado, json(a.puntos),
    a.respuesta, a.cita || '', a.modelo || '', ahora());
  }
  abierta(id) { return abierta(this.get('SELECT * FROM abiertas WHERE id=?', id)); }
  abiertas(asignatura, rutas = null) {
    let lista = this.q(`SELECT a.*, COUNT(i.momento) intentos, MAX(i.nota) mejor, MAX(i.momento) ultimo
      FROM abiertas a LEFT JOIN intentos i ON i.abierta = a.id WHERE a.asignatura=? AND a.descartada=0 GROUP BY a.id`).all(asignatura).map(abierta);
    if (rutas) { const r = new Set(rutas); lista = lista.filter((a) => r.has(a.ruta)); }
    return lista;
  }
  descartarAbierta(id) { this.run('UPDATE abiertas SET descartada=1 WHERE id=?', id); }
  guardarIntento(id, asignatura, respuesta, nota, correccion) {
    this.run('INSERT INTO intentos VALUES(?,?,?,?,?,?)', id, asignatura, ahora(), respuesta, nota, json(correccion));
  }
  intentos(asignatura, limite = 20) {
    return this.all(`SELECT i.momento momento, i.nota nota, a.enunciado enunciado, a.ruta ruta, a.id id FROM intentos i
      JOIN abiertas a ON a.id = i.abierta WHERE i.asignatura=? ORDER BY i.momento DESC LIMIT ?`, asignatura, limite);
  }

  // ------------------------------------------------------------ conversación
  guardarTurno(asignatura, pregunta, respuesta, fuentes, contexto = '') {
    this.run('INSERT INTO conversacion(asignatura,momento,pregunta,respuesta,fuentes,contexto) VALUES(?,?,?,?,?,?)',
      asignatura, ahora(), pregunta, respuesta, json(fuentes), contexto);
  }
  conversacion(asignatura, limite = 30) {
    return this.all('SELECT * FROM conversacion WHERE asignatura=? AND archivada=0 ORDER BY momento DESC LIMIT ?', asignatura, limite)
      .map((f) => ({ pregunta: f.pregunta, respuesta: f.respuesta, fuentes: leer(f.fuentes, []), contexto: f.contexto, momento: f.momento }))
      .reverse();
  }
  archivarConversacion(asignatura) { this.run('UPDATE conversacion SET archivada=1 WHERE asignatura=?', asignatura); }

  // ------------------------------------------------------- tiempo de estudio
  registrarEstudio(asignatura, minutos, tipo = 'pomodoro') { this.run('INSERT INTO estudio VALUES(?,?,?,?)', asignatura, ahora(), Math.round(minutos), tipo); }
  minutosEstudio(asignatura, desde = 0) {
    return this.get('SELECT COALESCE(SUM(minutos),0) n FROM estudio WHERE asignatura=? AND momento>=?', asignatura, desde).n;
  }
  minutosEstudioTodas(desde = 0) { return this.get('SELECT COALESCE(SUM(minutos),0) n FROM estudio WHERE momento>=?', desde).n; }
  minutosPorDia(asignatura, desde) {
    const dias = {};
    const filas = asignatura === '*'
      ? this.all('SELECT momento, minutos FROM estudio WHERE momento>=?', desde)
      : this.all('SELECT momento, minutos FROM estudio WHERE asignatura=? AND momento>=?', asignatura, desde);
    for (const f of filas) {
      const d = new Date(f.momento * 1000);
      const dia = `${d.getFullYear()}-${String(d.getMonth() + 1).padStart(2, '0')}-${String(d.getDate()).padStart(2, '0')}`;
      dias[dia] = (dias[dia] || 0) + Number(f.minutos);
    }
    return dias;
  }
  contar(sql, ...args) { const f = this.q(sql).get(...args); return f ? (Object.values(f)[0] || 0) : 0; }

  // ---------------------------------------------------------------- memoria
  recordar(asignatura, clave, valor) { this.run('INSERT OR REPLACE INTO memoria VALUES(?,?,?,?)', asignatura, clave, json(valor), ahora()); }
  recuerdo(asignatura, clave) {
    const f = this.get('SELECT valor, momento FROM memoria WHERE asignatura=? AND clave=?', asignatura, clave);
    return f ? [leer(f.valor, null), f.momento] : [null, 0];
  }
}

module.exports = { Banco, REPASO_DIAS };
