'use strict';
// Universalis 3 · proceso principal de Electron.
const { app, BrowserWindow, ipcMain, shell, nativeTheme, dialog, powerMonitor } = require('electron');
const fs = require('node:fs');
const path = require('node:path');
const { Almacen } = require('./almacen');
const { Motor, ErrorProfesor } = require('./profesor/motor');
const ia = require('./profesor/ia');

const BASE = process.env.UNIVERSALIS_BASE ? path.resolve(process.env.UNIVERSALIS_BASE) : path.resolve(__dirname, '..', '..');
const almacen = new Almacen(BASE);
let ventana = null;
let motor = null;
let cursoInicial = null;
const registro = path.join(BASE, 'datos', 'universalis.log');

function log(...partes) {
  try { fs.appendFileSync(registro, `[${new Date().toISOString()}] ${partes.join(' ')}\n`); } catch {}
}

app.setName('Universalis');
if (process.platform === 'win32') app.setAppUserModelId('Universalis');
if (!process.env.UNIVERSALIS_QA && !app.requestSingleInstanceLock()) app.quit();
app.on('second-instance', () => { if (ventana) { if (ventana.isMinimized()) ventana.restore(); ventana.focus(); } });

function crearVentana() {
  const oscuro = cursoInicial ? cursoInicial.temaOscuro : true;
  ventana = new BrowserWindow({
    width: 1440, height: 900, minWidth: 980, minHeight: 640, show: false,
    backgroundColor: oscuro ? '#0b0d12' : '#f5f6fa',
    title: 'Universalis',
    icon: path.join(__dirname, '..', '..', 'gestor.ico'),
    titleBarStyle: 'hidden',
    titleBarOverlay: { color: '#00000000', symbolColor: oscuro ? '#c9cede' : '#3b4252', height: 46 },
    webPreferences: { preload: path.join(__dirname, 'preload.js'), contextIsolation: true, nodeIntegration: false, sandbox: false, spellcheck: false },
  });
  if (process.env.UNIVERSALIS_QA) ventana.setSize(Number(process.env.UNIVERSALIS_ANCHO) || 1440, Number(process.env.UNIVERSALIS_ALTO) || 900);
  ventana.loadFile(path.join(__dirname, '..', 'renderer', 'index.html'));
  ventana.once('ready-to-show', () => {
    if (!process.env.UNIVERSALIS_QA) { ventana.maximize(); ventana.show(); } else ventana.showInactive();
  });
  ventana.webContents.setWindowOpenHandler(({ url }) => { if (/^https?:/.test(url)) shell.openExternal(url); return { action: 'deny' }; });
  ventana.webContents.on('will-navigate', (e, url) => { if (!url.startsWith('file:')) { e.preventDefault(); if (/^https?:/.test(url)) shell.openExternal(url); } });
  let caidas = 0;
  ventana.webContents.on('render-process-gone', (_, d) => {
    log('renderer caído', JSON.stringify(d));
    // Los datos se guardan al momento: recargar la ventana devuelve la app tal cual (máximo 3 veces seguidas).
    if (d.reason !== 'clean-exit' && ventana && !ventana.isDestroyed() && caidas++ < 3) setTimeout(() => { if (ventana && !ventana.isDestroyed()) ventana.reload(); }, 400);
  });
  ventana.webContents.on('console-message', (e) => { const nivel = e.level; if (nivel === 'warning' || nivel === 'error' || nivel >= 2) log('consola', e.message, (e.sourceId || '') + ':' + (e.lineNumber || '')); });
  ventana.on('closed', () => { ventana = null; });
  if (process.env.UNIVERSALIS_QA) {
    ventana.webContents.once('did-finish-load', async () => {
      try {
        const guion = require(path.resolve(process.env.UNIVERSALIS_QA));
        await guion({ ventana, capturar: async (archivo) => { const img = await ventana.webContents.capturePage(); fs.writeFileSync(archivo, img.toPNG()); },
          js: (codigo) => ventana.webContents.executeJavaScript(codigo, true), esperar: (ms) => new Promise((r) => setTimeout(r, ms)) });
      } catch (e) { console.error('QA', e); log('QA', e.stack || e.message); }
      setTimeout(() => app.exit(0), 300);
    });
  }
}

function emitir(evento) {
  if (ventana && !ventana.isDestroyed()) ventana.webContents.send('profesor:evento', evento);
}

function motorListo() {
  if (!motor) motor = new Motor(path.join(BASE, 'datos', 'profesor'), emitir);
  return motor;
}

// ------------------------------------------------------------------ IPC
const dentroDeBase = (ruta) => { const r = path.resolve(ruta); return r.toLowerCase().startsWith(BASE.toLowerCase()); };

ipcMain.handle('app:info', () => ({ base: BASE, version: require('../package.json').version, aviso: almacen.aviso,
  plataforma: process.platform, oscuroSistema: nativeTheme.shouldUseDarkColors, qa: !!process.env.UNIVERSALIS_QA }));

ipcMain.handle('curso:cargar', () => {
  const curso = almacen.cargar();
  almacen.prepararCarpetas(curso);
  return curso;
});
ipcMain.handle('curso:guardar', (_, curso) => almacen.guardar(curso));
ipcMain.handle('curso:resumenEstudio', () => almacen.resumenEstudio());
ipcMain.handle('curso:carpetas', (_, a) => {
  const r = { temario: almacen.carpeta(a, true), practicas: almacen.carpeta(a, false), raiz: almacen.carpetaRaiz(a) };
  for (const c of [r.temario, r.practicas]) { try { fs.mkdirSync(c, { recursive: true }); } catch {} }
  return r;
});
ipcMain.handle('curso:copia', () => almacen.copiaSeguridad());
ipcMain.handle('curso:minutosHoy', () => {
  try {
    const m = motorListo();
    const d = new Date(); d.setHours(0, 0, 0, 0);
    const desde = d.getTime() / 1000;
    return { hoy: m.banco.minutosEstudioTodas(desde), semana: m.banco.minutosEstudioTodas(desde - 6 * 86400), dias: m.banco.minutosPorDia('*', desde - 13 * 86400) };
  } catch { return { hoy: 0, semana: 0, dias: {} }; }
});

ipcMain.handle('estudio:registrar', (_, codigo, minutos, tipo = 'pomodoro') => {
  if (!codigo || !(minutos >= 1)) return {};
  motorListo().banco.registrarEstudio(String(codigo), Math.max(1, Math.min(180, Math.round(minutos))), tipo);
  return {};
});
ipcMain.handle('sistema:abrir', async (_, ruta) => {
  if (!ruta) return { error: 'No hay nada que abrir.' };
  if (!fs.existsSync(ruta)) { try { fs.mkdirSync(ruta, { recursive: true }); } catch {} }
  const e = await shell.openPath(ruta);
  return e ? { error: e } : {};
});
ipcMain.handle('sistema:mostrar', (_, ruta) => { shell.showItemInFolder(ruta); return {}; });
ipcMain.handle('sistema:web', (_, url) => { if (/^https?:/.test(url)) shell.openExternal(url); return {}; });
ipcMain.handle('sistema:carpetaDatos', (_, cual) => {
  const rutas = { programa: BASE, datos: path.join(BASE, 'datos'), asignaturas: path.join(BASE, 'Asignaturas'), musica: path.join(BASE, 'Musica'),
    exportes: path.join(BASE, 'datos', 'exportes'), copias: path.join(BASE, 'datos', 'copias') };
  const r = rutas[cual] || BASE;
  fs.mkdirSync(r, { recursive: true });
  return shell.openPath(r);
});

ipcMain.handle('archivo:leer', (_, ruta) => {
  if (!dentroDeBase(ruta) && !(motor && motor.asignatura && path.resolve(ruta).toLowerCase().startsWith(path.resolve(motor.asignatura.temario).toLowerCase()))) {
    throw new Error('Ruta fuera del programa');
  }
  return new Uint8Array(fs.readFileSync(ruta));
});

ipcMain.handle('informe:guardar', async (_, html) => {
  const ruta = path.join(BASE, 'datos', 'informe.html');
  fs.writeFileSync(ruta, html, 'utf8');
  await shell.openPath(ruta);
  return { archivo: ruta };
});

ipcMain.handle('musica:lista', () => {
  const carpeta = path.join(BASE, 'Musica');
  try { fs.mkdirSync(carpeta, { recursive: true }); } catch {}
  let archivos = [];
  try { archivos = fs.readdirSync(carpeta).filter((n) => /\.(mp3|wav|ogg|m4a|wma|flac|aac)$/i.test(n)).map((n) => path.join(carpeta, n)); } catch {}
  return { carpeta, archivos };
});

ipcMain.handle('ventana:barra', (_, { color, simbolos }) => {
  if (ventana && process.platform === 'win32') { try { ventana.setTitleBarOverlay({ color: color || '#00000000', symbolColor: simbolos, height: 46 }); } catch {} }
  return {};
});
ipcMain.handle('ventana:completa', (_, valor) => { if (ventana) ventana.setFullScreen(valor === undefined ? !ventana.isFullScreen() : !!valor); return ventana ? ventana.isFullScreen() : false; });

ipcMain.handle('ia:leerConfig', () => {
  const ruta = path.join(BASE, 'datos', 'ia.json');
  let datos = {};
  try { datos = JSON.parse(fs.readFileSync(ruta, 'utf8').replace(/^﻿/, '')); } catch {}
  return { existe: fs.existsSync(ruta), datos };
});
ipcMain.handle('ia:guardarConfig', async (_, datos) => {
  const ruta = path.join(BASE, 'datos', 'ia.json');
  fs.writeFileSync(ruta, JSON.stringify(datos, null, 2) + '\n', 'utf8');
  const m = motorListo();
  return { ia: await m.comprobarIa() };
});
ipcMain.handle('ia:estado', async () => motorListo().comprobarIa());
ipcMain.handle('ia:arrancar', async () => {
  try { return await motorListo().arrancarIa(); } catch (e) { return { error: e.message }; }
});

const METODOS = new Set(['hola', 'indexar', 'comprobarIa', 'arrancarIa', 'precalentar', 'elegirModelo', 'empezar', 'continuar', 'pregunta', 'responder',
  'guardar', 'fallos', 'quitarFallo', 'descartar', 'terminar', 'resultadoDe', 'rellenar', 'progreso', 'tarjetas', 'tarjeta', 'reservar', 'ponerReserva',
  'duda', 'inicio', 'plan', 'resumenes', 'resumen', 'resumirTodos', 'detenerResumenes', 'desarrollo', 'abierta', 'corregir', 'descartarAbierta',
  'analisis', 'truco', 'sugerenciasChat', 'conversacion', 'nuevaConversacion', 'cancelar', 'glosario', 'buscar', 'mapa', 'prediccion', 'calendario',
  'temario', 'leer', 'posicionLectura', 'tamLectura', 'marcarLeido', 'registrarEstudio', 'logros', 'exportar', 'organizarTemas', 'ponerExamenes']);

ipcMain.handle('profesor:llamar', async (_, metodo, args = []) => {
  if (!METODOS.has(metodo)) return { error: `Acción desconocida: ${metodo}` };
  const m = motorListo();
  try {
    const r = await m[metodo](...args);
    return { ok: r === undefined ? {} : r };
  } catch (e) {
    if (e instanceof ErrorProfesor) return { error: e.message };
    if (e instanceof ia.ErrorIA) return { error: e.message };
    log('error en', metodo, e.stack || e.message);
    return { error: `Algo ha fallado (${metodo}): ${e.message}` };
  }
});

// ------------------------------------------------------------------ vida
app.whenReady().then(() => {
  try { cursoInicial = almacen.cargar(); } catch {}
  nativeTheme.themeSource = 'system';
  crearVentana();
  nativeTheme.on('updated', () => { if (ventana) ventana.webContents.send('sistema:tema', nativeTheme.shouldUseDarkColors); });
  powerMonitor.on('resume', () => { if (ventana) ventana.webContents.send('sistema:despertar'); });
});
app.on('window-all-closed', () => { if (motor) { try { motor.cerrar(); } catch {} } app.quit(); });
process.on('uncaughtException', (e) => { log('excepción', e.stack || e.message); });
process.on('unhandledRejection', (e) => { log('promesa', (e && e.stack) || String(e)); });
