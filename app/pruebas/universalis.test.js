// Pruebas de Universalis (node --test pruebas/). Trabajan SIEMPRE sobre copias en una carpeta temporal:
// nunca escriben en datos/ del usuario.
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { pathToFileURL } = require('node:url');

const RAIZ = path.resolve(__dirname, '..', '..');
const DATOS = path.join(RAIZ, 'datos');
const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'universalis-pruebas-'));
process.env.UNIVERSALIS_SIN_RESERVA = '1';

test.after(() => { try { fs.rmSync(tmp, { recursive: true, force: true }); } catch {} });

const util = () => import(pathToFileURL(path.join(__dirname, '..', 'renderer', 'js', 'util.js')).href);

// ---------------------------------------------------------------- notas
test('fórmulas de notas: media, acumulada y nota necesaria', async () => {
  const { notas, mediaExpediente } = await util();
  const a = { creditos: 6, examenes: [
    { ponderacion: 40, calificado: true, nota: 6 },
    { ponderacion: 20, calificado: true, nota: 8 },
    { ponderacion: 40, calificado: false, nota: 0 },
  ] };
  const n = notas(a, 5);
  assert.ok(Math.abs(n.media - (6 * 40 + 8 * 20) / 60) < 1e-9);
  assert.ok(Math.abs(n.acumulada - 4) < 1e-9);
  assert.ok(Math.abs(n.necesaria - 2.5) < 1e-9);   // (5 - 4) / 0,4
  assert.equal(notas({ examenes: [{ ponderacion: 100, calificado: true, nota: 7 }] }).necesaria, 0);
  assert.equal(notas({ examenes: [{ ponderacion: 100, calificado: true, nota: 3 }] }).necesaria, -1);
  assert.equal(notas({ examenes: [] }).media, null);
  const b = { creditos: 3, examenes: [{ ponderacion: 100, calificado: true, nota: 10 }] };
  assert.ok(Math.abs(mediaExpediente([a, b]) - (n.media * 6 + 10 * 3) / 9) < 1e-9);
});

test('detecta pruebas futuras calificadas con un 0', async () => {
  const { cerosFuturos, iso, hoy, masDias } = await util();
  const futuro = iso(masDias(hoy(), 10)), pasado = iso(masDias(hoy(), -10));
  const a = { examenes: [
    { fecha: futuro, calificado: true, nota: 0 },
    { fecha: futuro, calificado: true, nota: 6 },
    { fecha: pasado, calificado: true, nota: 0 },
    { fecha: futuro, calificado: false, nota: 0 },
  ] };
  assert.equal(cerosFuturos([a]).length, 1);
});

// ---------------------------------------------------------------- almacén
test('el almacén lee y vuelve a guardar los datos sin perder nada', () => {
  const { Almacen } = require('../main/almacen');
  const base = path.join(tmp, 'almacen');
  fs.mkdirSync(path.join(base, 'datos'), { recursive: true });
  const origen = path.join(DATOS, 'asignaturas.json');
  if (fs.existsSync(origen)) fs.copyFileSync(origen, path.join(base, 'datos', 'asignaturas.json'));
  const al = new Almacen(base);
  const curso = al.cargar();
  assert.ok(Array.isArray(curso.asignaturas));
  const antes = JSON.stringify(curso.asignaturas);
  al.guardar(curso);
  const otra = new Almacen(base).cargar();
  assert.equal(JSON.stringify(otra.asignaturas), antes);
  if (fs.existsSync(origen)) {
    const original = JSON.parse(fs.readFileSync(origen, 'utf8').replace(/^﻿/, ''));
    assert.equal(otra.asignaturas.length, original.asignaturas.length);
    for (let i = 0; i < original.asignaturas.length; i++) {
      const o = original.asignaturas[i], n = otra.asignaturas[i];
      assert.equal(n.nombre, o.nombre);
      assert.equal(n.codigo, o.codigo);
      assert.equal(n.examenes.length, o.examenes.length);
      o.examenes.forEach((e, j) => { assert.equal(n.examenes[j].nota, e.nota); assert.equal(n.examenes[j].fecha, e.fecha); assert.equal(n.examenes[j].calificado, e.calificado); });
    }
  }
});

test('el almacén crea un curso de ejemplo si no hay datos y aparta un JSON dañado', () => {
  const { Almacen } = require('../main/almacen');
  const base = path.join(tmp, 'vacio');
  fs.mkdirSync(path.join(base, 'datos'), { recursive: true });
  const c = new Almacen(base).cargar();
  assert.ok(c.asignaturas.length > 0);
  fs.writeFileSync(path.join(base, 'datos', 'asignaturas.json'), '{ esto no es json');
  const c2 = new Almacen(base).cargar();
  assert.ok(Array.isArray(c2.asignaturas));
  assert.ok(fs.readdirSync(path.join(base, 'datos')).some((f) => f.includes('.bak') || f.includes('dañado') || f.includes('danado')));
});

// ---------------------------------------------------------------- motor del profesor
test('motor del profesor: abrir, test, tarjetas, plan y progreso (sin IA)', { timeout: 120000 }, async () => {
  const { Motor } = require('../main/profesor/motor');
  const carpeta = path.join(tmp, 'motor', 'profesor');
  fs.mkdirSync(carpeta, { recursive: true });
  const bd = path.join(DATOS, 'profesor', 'profesor.sqlite');
  if (fs.existsSync(bd)) fs.copyFileSync(bd, path.join(carpeta, 'profesor.sqlite'));
  // IA apuntando a un puerto cerrado: el profesor debe funcionar igual con preguntas rápidas.
  fs.writeFileSync(path.join(path.dirname(carpeta), 'ia.json'), JSON.stringify({ proveedor: 'ollama', url: 'http://127.0.0.1:9' }));
  // Temario de prueba propio (no depende de los apuntes del usuario).
  const temario = path.join(tmp, 'motor', 'Temario');
  fs.mkdirSync(temario, { recursive: true });
  const parrafo = (t) => `${t} es un concepto fundamental de la asignatura. Se define como el proceso mediante el cual el sistema organiza la información. ` +
    `La ${t.toLowerCase()} permite reducir el tiempo de respuesta y mejorar la eficiencia global. Un ejemplo clásico de ${t.toLowerCase()} aparece en los sistemas operativos modernos.\n\n`;
  fs.writeFileSync(path.join(temario, 'Tema 1 - Planificación.txt'), ['Planificación', 'Memoria virtual', 'Paginación', 'Segmentación'].map(parrafo).join('').repeat(3));
  fs.writeFileSync(path.join(temario, 'Tema 2 - Concurrencia.txt'), ['Concurrencia', 'Exclusión mutua', 'Semáforo', 'Interbloqueo'].map(parrafo).join('').repeat(3));

  const eventos = [];
  const m = new Motor(carpeta, (e) => eventos.push(e));
  const d = await m.hola({ codigo: 'PRUEBA', nombre: 'Asignatura de prueba', temario, examenes: [] });
  assert.equal(d.archivos.length, 2);
  assert.equal(d.ia.disponible, false);

  const t = await m.empezar({ n: 5, temas: null, efimero: true });
  const token = t.sesion ? t.sesion.token : t.token;
  assert.ok(token, 'el test devuelve un token');
  const n = (t.sesion || t).n;
  assert.ok(n >= 1);
  let primera = t.pregunta || m.pregunta(token, 0);
  if (primera && primera.then) primera = await primera;
  assert.ok(primera.enunciado && primera.opciones.length >= 2);
  const r = m.responder(token, 0, primera.opciones.length - 1);
  assert.equal(r.corregida || r.respondida, true);
  const fin = m.terminar(token);
  assert.ok(fin.resultado && typeof fin.resultado.nota === 'number');
  assert.ok(fin.resultado.nota >= 0 && fin.resultado.nota <= 10);

  const tj = m.tarjetas({ n: 5 });
  assert.ok(Array.isArray(tj.tarjetas || tj));
  const plan = m.plan();
  assert.ok(Array.isArray(plan) && plan.length >= 1, "el plan de hoy tiene tareas");
  const pr = m.progreso();
  assert.ok(pr);
  const b = m.buscar('semáforo');
  assert.ok((b.resultados || b).length >= 1, 'el buscador encuentra el término');
  await assert.rejects(() => Promise.resolve().then(() => m.duda({ texto: '¿Qué es un semáforo?' })), 'sin IA, las dudas dan error');
});
