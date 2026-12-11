'use strict';
// Datos del curso: datos/asignaturas.json, con el MISMO formato que la versión en C++.
// Escritura atómica (archivo temporal + renombrar) y copia del último estado bueno.
const fs = require('node:fs');
const path = require('node:path');

const AJUSTES_POR_DEFECTO = {
  colorAcento: '#6366f1', escalaInterfaz: 100, primerDiaLunes: true, mostrarFinDeSemana: true, diasDeAviso: 7, notaObjetivo: 5,
  ordenarPorDia: false, confirmarBorrado: true, temaSistema: false, paleta: 0, fuente: '', tamTexto: 100, esquinas: 100, fondo: 2,
  cristal: true, animaciones: true, barra: 0, contraste: false, anchura: 0, pomodoro: 25, descanso: 5, musicaAlConcentrarse: false,
  campana: true, respiracion: true, objetivoDiario: 60, efectosAmbiente: true,
  // Nuevos de la versión JavaScript (la versión antigua los ignora)
  estilo: 'universalis', avatar: 'nuevo', volumen: 35, ambiente: '',
};

const dos = (n) => String(n).padStart(2, '0');
const ahoraTexto = () => { const d = new Date(); return `${d.getFullYear()}-${dos(d.getMonth() + 1)}-${dos(d.getDate())} ${dos(d.getHours())}:${dos(d.getMinutes())}`; };

function nombreSeguroParaCarpeta(texto) {
  let s = '';
  for (const c of String(texto)) {
    if ('\\/:*?"<>|'.includes(c)) continue;
    if (c === ' ' && (!s || s.endsWith(' '))) continue;
    s += c;
  }
  return s.replace(/[ .]+$/, '');
}

function normalizarDias(texto) {
  const orden = 'LMXJVSD';
  const s = new Set(String(texto || '').toUpperCase().split('').filter((c) => orden.includes(c)));
  return orden.split('').filter((c) => s.has(c)).join('');
}

function normalizarExamen(e = {}) {
  return { nombre: String(e.nombre ?? 'Sin nombre') || 'Sin nombre', fecha: /^\d{4}-\d{2}-\d{2}/.test(e.fecha || '') ? String(e.fecha).slice(0, 10) : '',
    ponderacion: Number(e.ponderacion) || 0, calificado: !!e.calificado, nota: Number(e.nota) || 0, apuntes: String(e.apuntes ?? '') };
}

function normalizarAsignatura(a = {}) {
  return { codigo: String(a.codigo ?? ''), nombre: String(a.nombre ?? 'Sin nombre') || 'Sin nombre', profesor: String(a.profesor ?? ''),
    creditos: Number.isFinite(Number(a.creditos)) ? Math.round(Number(a.creditos)) : 6, cuatrimestre: String(a.cuatrimestre ?? ''),
    cuatri: [1, 2].includes(Number(a.cuatri)) ? Number(a.cuatri) : 1, diasClase: normalizarDias(a.diasClase), color: String(a.color ?? ''),
    carpetaTemario: String(a.carpetaTemario ?? ''), carpetaPracticas: String(a.carpetaPracticas ?? ''),
    examenes: (Array.isArray(a.examenes) ? a.examenes : []).map(normalizarExamen) };
}

function ejemplo() {
  const hoy = new Date();
  const f = (dias) => { const d = new Date(hoy); d.setDate(d.getDate() + dias); return `${d.getFullYear()}-${dos(d.getMonth() + 1)}-${dos(d.getDate())}`; };
  return {
    titulo: 'Mi curso', temaOscuro: true, guardadoEl: ahoraTexto(), ajustes: { ...AJUSTES_POR_DEFECTO },
    asignaturas: [
      normalizarAsignatura({ codigo: 'PROG2', nombre: 'Programación II', creditos: 6, cuatri: 1, diasClase: 'LX', color: '#6366f1',
        examenes: [{ nombre: 'Parcial 1', fecha: f(-20), ponderacion: 25, calificado: true, nota: 7.5 }, { nombre: 'Práctica', fecha: f(-5), ponderacion: 15, calificado: true, nota: 9 },
          { nombre: 'Parcial 2', fecha: f(9), ponderacion: 25 }, { nombre: 'Final', fecha: f(40), ponderacion: 35 }] }),
      normalizarAsignatura({ codigo: 'BBDD', nombre: 'Bases de Datos', creditos: 6, cuatri: 1, diasClase: 'MJ', color: '#10b981',
        examenes: [{ nombre: 'Prueba SQL', fecha: f(4), ponderacion: 30 }, { nombre: 'Examen final', fecha: f(45), ponderacion: 70 }] }),
      normalizarAsignatura({ codigo: 'MAT', nombre: 'Matemática Discreta', creditos: 6, cuatri: 2, diasClase: 'V', color: '#f59e0b',
        examenes: [{ nombre: 'Final', fecha: f(120), ponderacion: 100 }] }),
    ],
  };
}

class Almacen {
  constructor(base) {
    this.base = base;
    this.datos = path.join(base, 'datos');
    this.ruta = path.join(this.datos, 'asignaturas.json');
    this.aviso = '';
  }

  cargar() {
    fs.mkdirSync(this.datos, { recursive: true });
    let curso;
    if (!fs.existsSync(this.ruta)) {
      curso = ejemplo();
      this.guardar(curso);
      this.aviso = 'Primer arranque: he creado un curso de ejemplo con tres asignaturas para que veas cómo funciona.';
    } else {
      try {
        curso = JSON.parse(fs.readFileSync(this.ruta, 'utf8').replace(/^﻿/, ''));
      } catch (e) {
        // JSON dañado: se conserva el archivo y se intenta la última copia buena.
        const copia = this.ruta + '.bak';
        const danado = path.join(this.datos, `asignaturas.danado-${Date.now()}.json`);
        try { fs.copyFileSync(this.ruta, danado); } catch {}
        if (fs.existsSync(copia)) {
          curso = JSON.parse(fs.readFileSync(copia, 'utf8'));
          this.aviso = `El archivo de datos estaba dañado (${e.message}). He recuperado la última copia buena; el dañado está en ${path.basename(danado)}.`;
        } else {
          curso = ejemplo();
          this.aviso = `El archivo de datos estaba dañado (${e.message}) y no había copia. Lo he apartado en ${path.basename(danado)}.`;
        }
      }
    }
    return this.normalizar(curso);
  }

  normalizar(curso) {
    const salida = { ...curso };
    salida.titulo = String(curso.titulo ?? 'Mi curso');
    salida.temaOscuro = curso.temaOscuro !== false;
    salida.ajustes = { ...AJUSTES_POR_DEFECTO, ...(curso.ajustes || {}) };
    salida.asignaturas = (Array.isArray(curso.asignaturas) ? curso.asignaturas : []).map(normalizarAsignatura);
    return salida;
  }

  guardar(curso) {
    fs.mkdirSync(this.datos, { recursive: true });
    const datos = { ...this.normalizar(curso), guardadoEl: ahoraTexto() };
    // Orden de claves como el C++: titulo, temaOscuro, guardadoEl, ajustes, asignaturas (y el resto detrás).
    const { titulo, temaOscuro, guardadoEl, ajustes, asignaturas, ...resto } = datos;
    const texto = JSON.stringify({ titulo, temaOscuro, guardadoEl, ajustes, asignaturas, ...resto }, null, 2) + '\n';
    const tmp = this.ruta + '.tmp';
    if (fs.existsSync(this.ruta)) { try { fs.copyFileSync(this.ruta, this.ruta + '.bak'); } catch {} }
    fs.writeFileSync(tmp, texto, 'utf8');
    fs.renameSync(tmp, this.ruta);
    return { guardadoEl };
  }

  carpetaRaiz(a) { return path.join(this.base, 'Asignaturas', nombreSeguroParaCarpeta(a.codigo || a.nombre)); }

  carpeta(a, temario = true) {
    const personalizada = temario ? a.carpetaTemario : a.carpetaPracticas;
    if (personalizada) {
      if (!path.isAbsolute(personalizada)) return path.join(this.base, personalizada);
      if (fs.existsSync(personalizada)) return path.normalize(personalizada);
    }
    return path.join(this.carpetaRaiz(a), temario ? 'Temario' : 'Practicas');
  }

  prepararCarpetas(curso) {
    for (const a of curso.asignaturas) {
      for (const t of [true, false]) { try { fs.mkdirSync(this.carpeta(a, t), { recursive: true }); } catch {} }
    }
  }

  resumenEstudio() {
    try { return JSON.parse(fs.readFileSync(path.join(this.datos, 'profesor', 'resumen.json'), 'utf8')); } catch { return {}; }
  }

  copiaSeguridad() {
    const d = new Date();
    const nombre = `copia-${d.getFullYear()}${dos(d.getMonth() + 1)}${dos(d.getDate())}-${dos(d.getHours())}${dos(d.getMinutes())}${dos(d.getSeconds())}`;
    const destino = path.join(this.datos, 'copias', nombre);
    fs.mkdirSync(destino, { recursive: true });
    fs.copyFileSync(this.ruta, path.join(destino, 'asignaturas.json'));
    const prof = path.join(this.datos, 'profesor', 'profesor.sqlite');
    if (fs.existsSync(prof)) fs.copyFileSync(prof, path.join(destino, 'profesor.sqlite'));
    const iaj = path.join(this.datos, 'ia.json');
    if (fs.existsSync(iaj)) fs.copyFileSync(iaj, path.join(destino, 'ia.json'));
    return destino;
  }
}

module.exports = { Almacen, AJUSTES_POR_DEFECTO, nombreSeguroParaCarpeta, normalizarAsignatura, normalizarExamen };
