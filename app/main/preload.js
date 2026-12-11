'use strict';
// Puente seguro entre la interfaz y el proceso principal.
const { contextBridge, ipcRenderer } = require('electron');

const invocar = (canal, ...args) => ipcRenderer.invoke(canal, ...args);

contextBridge.exposeInMainWorld('uni', {
  info: () => invocar('app:info'),
  curso: {
    cargar: () => invocar('curso:cargar'),
    guardar: (curso) => invocar('curso:guardar', curso),
    resumenEstudio: () => invocar('curso:resumenEstudio'),
    carpetas: (a) => invocar('curso:carpetas', a),
    copia: () => invocar('curso:copia'),
    minutos: () => invocar('curso:minutosHoy'),
    registrar: (codigo, minutos, tipo) => invocar('estudio:registrar', codigo, minutos, tipo),
  },
  sistema: {
    abrir: (ruta) => invocar('sistema:abrir', ruta),
    mostrar: (ruta) => invocar('sistema:mostrar', ruta),
    web: (url) => invocar('sistema:web', url),
    carpeta: (cual) => invocar('sistema:carpetaDatos', cual),
  },
  archivo: { leer: (ruta) => invocar('archivo:leer', ruta) },
  informe: { guardar: (html) => invocar('informe:guardar', html) },
  musica: { lista: () => invocar('musica:lista') },
  ventana: {
    barra: (colores) => invocar('ventana:barra', colores),
    completa: (valor) => invocar('ventana:completa', valor),
  },
  ia: {
    leer: () => invocar('ia:leerConfig'),
    guardar: (datos) => invocar('ia:guardarConfig', datos),
    estado: () => invocar('ia:estado'),
    arrancar: () => invocar('ia:arrancar'),
  },
  profesor: (metodo, ...args) => invocar('profesor:llamar', metodo, args),
  alEvento: (fn) => {
    const manejador = (_, e) => fn(e);
    ipcRenderer.on('profesor:evento', manejador);
    return () => ipcRenderer.removeListener('profesor:evento', manejador);
  },
  alTemaSistema: (fn) => ipcRenderer.on('sistema:tema', (_, oscuro) => fn(oscuro)),
  alDespertar: (fn) => ipcRenderer.on('sistema:despertar', () => fn()),
});
