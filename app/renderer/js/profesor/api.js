// Llamadas al motor del profesor (proceso principal).
export class ErrorProfesor extends Error {}

export async function llamar(metodo, ...args) {
  const r = await window.uni.profesor(metodo, ...args);
  if (r && r.error) throw new ErrorProfesor(r.error);
  return r ? r.ok : undefined;
}

let contador = 0;
export const nuevoId = (prefijo = 'p') => `${prefijo}${Date.now().toString(36)}${(contador++).toString(36)}`;

// Bus de eventos del motor: varias partes de la interfaz pueden escuchar a la vez.
const oyentes = new Set();
let conectado = false;
export function escuchar(fn) {
  if (!conectado) { window.uni.alEvento((e) => oyentes.forEach((o) => { try { o(e); } catch (er) { console.error(er); } })); conectado = true; }
  oyentes.add(fn);
  return () => oyentes.delete(fn);
}
