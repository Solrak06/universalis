// Ajustes: apariencia, calendario, estudio, profesor e IA, datos.
import { icono } from '../iconos.js';
import { estado, guardar, aplicarApariencia, PALETAS, FUENTES, MARCOS, FONDOS, ANCHURAS, muestraPaleta, guardarYa } from '../estado.js';
import { esc, COLORES, notas, mediaExpediente, calificacion, nota1, formatoNota, fechaCorta, proximosExamenes, cuenta } from '../util.js';
import { avisar, error, exito, confirmar } from '../ui.js';

let seccion = 'apariencia';
const SECCIONES = [['apariencia', 'Apariencia', 'sol'], ['calendario', 'Calendario y notas', 'calendario'], ['estudio', 'Concentración', 'temporizador'], ['ia', 'Profesor e IA', 'chispas'], ['datos', 'Datos y copias', 'guardar'], ['acerca', 'Acerca de', 'info']];

export function alternarTema() {
  const aj = estado.curso.ajustes;
  aj.temaSistema = false;
  estado.curso.temaOscuro = !(document.documentElement.dataset.tema === 'oscuro');
  aplicarApariencia();
  guardar('tema');
  if (estado.vista === 'ajustes') window.uniIr('ajustes');
}

export function zoom(delta) {
  const aj = estado.curso.ajustes;
  aj.escalaInterfaz = delta === 0 ? 100 : Math.max(70, Math.min(160, (aj.escalaInterfaz || 100) + delta));
  aplicarApariencia();
  guardar('zoom');
  avisar(`Tamaño de la interfaz: ${aj.escalaInterfaz} %`, { duracion: 1400 });
}

export async function copia() {
  try { await guardarYa(); const ruta = await window.uni.curso.copia(); exito('Copia de seguridad hecha.', { accion: 'Ver', alPulsar: () => window.uni.sistema.carpeta('copias') }); return ruta; } catch (e) { error(`No he podido hacer la copia: ${e.message}`); }
}

export async function informe() {
  const c = estado.curso;
  const media = mediaExpediente(c.asignaturas);
  const filas = c.asignaturas.map((a) => {
    const n = notas(a, c.ajustes.notaObjetivo || 5);
    const cal = calificacion(n.media);
    return `<section><h2><span style="background:${a.color || '#6366f1'}"></span>${esc(a.nombre)} <small>${esc(a.codigo)} · ${a.creditos} ECTS</small></h2>
      <p>Media actual: <b>${nota1(n.media)}</b> (${cal.texto}) · Acumulado: <b>${formatoNota(n.acumulada)}</b> · Evaluado: ${formatoNota(n.pondCal)} %${n.necesaria > 0 && n.necesaria <= 10 ? ` · Necesitas <b>${nota1(n.necesaria)}</b> en lo que queda para un ${formatoNota(c.ajustes.notaObjetivo)}` : ''}</p>
      <table><tr><th>Prueba</th><th>Fecha</th><th>Peso</th><th>Nota</th></tr>${a.examenes.map((e) => `<tr><td>${esc(e.nombre)}</td><td>${e.fecha ? fechaCorta(e.fecha) : '—'}</td><td>${formatoNota(e.ponderacion)} %</td><td>${e.calificado ? nota1(e.nota) : '<i>pendiente</i>'}</td></tr>`).join('')}</table></section>`;
  }).join('');
  const prox = proximosExamenes(c.asignaturas, { hasta: 60 });
  const html = `<!doctype html><html lang="es"><head><meta charset="utf-8"><title>${esc(c.titulo)} · informe</title><style>
    body{font-family:"Segoe UI",system-ui,sans-serif;max-width:900px;margin:40px auto;padding:0 24px;color:#1d2330;line-height:1.5}
    h1{margin:0}h2{font-size:1.15em;margin:28px 0 6px;display:flex;align-items:center;gap:10px}h2 span{width:12px;height:12px;border-radius:4px;display:inline-block}h2 small{color:#6b7385;font-weight:400}
    table{width:100%;border-collapse:collapse;margin-top:8px}th,td{text-align:left;padding:6px 8px;border-bottom:1px solid #e3e6ee}th{font-size:.8em;text-transform:uppercase;color:#6b7385}
    .caja{background:#eef2ff;border-radius:12px;padding:14px 18px;margin:18px 0}section{break-inside:avoid}</style></head><body>
    <h1>${esc(c.titulo)}</h1><p style="color:#6b7385">Informe generado el ${new Date().toLocaleDateString('es-ES', { dateStyle: 'long' })}</p>
    <div class="caja">Media del expediente: <b>${nota1(media)}</b> · ${c.asignaturas.length} asignaturas · ${c.asignaturas.reduce((s, a) => s + a.creditos, 0)} créditos</div>
    ${prox.length ? `<h2>Próximas pruebas (60 días)</h2><table>${prox.map((p) => `<tr><td>${esc(p.examen.nombre)}</td><td>${esc(p.asignatura.nombre)}</td><td>${fechaCorta(p.examen.fecha)} (${cuenta(p.dias)})</td><td>${formatoNota(p.examen.ponderacion)} %</td></tr>`).join('')}</table>` : ''}
    ${filas}</body></html>`;
  try { await window.uni.informe.guardar(html); exito('Informe abierto en el navegador. Desde allí puedes imprimirlo o guardarlo en PDF.'); } catch (e) { error(e.message); }
}

export function montar(cont, params = {}) {
  if (params.seccion) seccion = params.seccion;
  pintar(cont);
}

function interruptor(id, valor) { return `<span class="interruptor"><input type="checkbox" data-aj="${id}" ${valor ? 'checked' : ''}><i></i></span>`; }
function deslizador(id, valor, min, max, paso, sufijo = '') {
  const v = ((valor - min) / (max - min)) * 100;
  return `<input type="range" data-aj="${id}" min="${min}" max="${max}" step="${paso}" value="${valor}" style="width:180px;--v:${v}%"><span class="num valor-desl" style="min-width:52px;text-align:right">${valor}${sufijo}</span>`;
}
function fila(titulo, desc, control) { return `<div class="ajuste"><div class="txt"><b>${titulo}</b>${desc ? `<span>${desc}</span>` : ''}</div><div class="ctrl">${control}</div></div>`; }

async function pintar(cont) {
  const c = estado.curso;
  const aj = c.ajustes;
  const tema = aj.temaSistema ? 'sistema' : c.temaOscuro ? 'oscuro' : 'claro';
  let cuerpo = '';
  if (seccion === 'apariencia') {
    cuerpo = `<div class="tarjeta"><h3 style="margin-bottom:6px">Tema</h3>
      <div class="selector-tema">${[['claro', 'Claro', 'sol'], ['oscuro', 'Oscuro', 'luna'], ['sistema', 'Como Windows', 'pantalla']].map(([id, t, ic]) => `<button class="opcion-tema ${tema === id ? 'activo' : ''}" data-elegir-tema="${id}"><span class="mini-ventana ${id}"><i></i><i></i><i></i></span><span class="fila" style="gap:6px">${icono(ic)}${t}</span></button>`).join('')}</div>
      ${fila('Color de acento', 'Botones, selección y detalles.', `<div class="fila envolver" style="gap:6px;justify-content:flex-end;max-width:420px">${COLORES.slice(0, 11).map((col) => `<button class="muestra-color ${aj.colorAcento === col ? 'activo' : ''}" data-acento="${col}" style="--c:${col}" aria-label="${col}"></button>`).join('')}<input type="color" class="entrada" data-aj="colorAcento" value="${esc(aj.colorAcento)}" title="Otro color"></div>`)}
      ${fila('Paleta', 'El tinte de fondos y paneles.', `<div class="fila envolver" style="gap:6px;justify-content:flex-end;max-width:440px">${PALETAS.map(([n], i) => `<button class="muestra-paleta ${(aj.paleta | 0) === i ? 'activo' : ''}" data-paleta="${i}" style="--c:${muestraPaleta(i, tema !== 'claro')}" data-consejo="${n}"></button>`).join('')}</div>`)}
      ${fila('Marco', 'Color de la barra lateral y de la barra de título.', `<div class="grupo-btn">${MARCOS.map((n, i) => `<button data-marco="${i}" class="${(aj.barra | 0) === i ? 'activo' : ''}">${n}</button>`).join('')}</div>`)}
      ${fila('Fondo', 'Halos de color detrás de las páginas.', `<div class="grupo-btn">${FONDOS.map((n, i) => `<button data-fondo="${i}" class="${(aj.fondo ?? 2) === i ? 'activo' : ''}">${n}</button>`).join('')}</div>`)}
      ${fila('Efecto cristal', 'Transparencia en paneles flotantes.', interruptor('cristal', aj.cristal))}
      ${fila('Animaciones', 'Transiciones y movimientos suaves.', interruptor('animaciones', aj.animaciones))}
      ${fila('Alto contraste', 'Bordes y textos más marcados.', interruptor('contraste', aj.contraste))}
    </div>
    <div class="tarjeta" style="margin-top:16px"><h3 style="margin-bottom:6px">Texto y tamaño</h3>
      ${fila('Tipo de letra', '', `<select class="entrada" data-aj="fuente" style="width:240px">${(FUENTES.some(([v]) => v === aj.fuente) ? FUENTES : [...FUENTES, [aj.fuente, aj.fuente]]).map(([v, n]) => `<option value="${esc(v)}" ${aj.fuente === v ? 'selected' : ''}>${esc(n)}</option>`).join('')}</select>`)}
      ${fila('Tamaño del texto', '', deslizador('tamTexto', aj.tamTexto, 85, 135, 5, ' %'))}
      ${fila('Tamaño de la interfaz', 'También con Ctrl + y Ctrl −.', deslizador('escalaInterfaz', aj.escalaInterfaz, 70, 160, 5, ' %'))}
      ${fila('Esquinas', 'De rectas a muy redondeadas.', deslizador('esquinas', aj.esquinas, 0, 200, 10, ' %'))}
      ${fila('Barra lateral compacta', 'Solo iconos, más espacio para el contenido.', interruptor('barraCompacta', !!aj.barraCompacta))}
      ${fila('Anchura de las páginas', 'En pantallas grandes.', `<div class="grupo-btn">${ANCHURAS.map((n, i) => `<button data-anchura="${i}" class="${(aj.anchura | 0) === i ? 'activo' : ''}">${n}</button>`).join('')}</div>`)}
    </div>`;
  } else if (seccion === 'calendario') {
    cuerpo = `<div class="tarjeta">
      ${fila('Nombre del curso', 'Aparece en Asignaturas y en el informe.', `<input class="entrada" data-aj="titulo" value="${esc(c.titulo)}" style="width:240px">`)}
      ${fila('La semana empieza en lunes', '', interruptor('primerDiaLunes', aj.primerDiaLunes))}
      ${fila('Mostrar fin de semana', 'En el calendario y en la semana de Inicio.', interruptor('mostrarFinDeSemana', aj.mostrarFinDeSemana))}
      ${fila('Avisar de pruebas cercanas', 'Días antes en los que una prueba se marca como próxima.', deslizador('diasDeAviso', aj.diasDeAviso, 1, 30, 1, ' días'))}
      ${fila('Nota objetivo', 'Se usa para calcular la nota que necesitas.', deslizador('notaObjetivo', aj.notaObjetivo, 5, 10, 0.5, ''))}
      ${fila('Ordenar pruebas por fecha', 'En el detalle de cada asignatura.', interruptor('ordenarPorDia', aj.ordenarPorDia !== false))}
      ${fila('Confirmar antes de borrar', 'Siempre puedes deshacer con Ctrl + Z.', interruptor('confirmarBorrado', aj.confirmarBorrado))}
    </div>`;
  } else if (seccion === 'estudio') {
    cuerpo = `<div class="tarjeta">
      ${fila('Duración del pomodoro', '', deslizador('pomodoro', aj.pomodoro, 10, 90, 5, ' min'))}
      ${fila('Duración del descanso', '', deslizador('descanso', aj.descanso, 3, 30, 1, ' min'))}
      ${fila('Objetivo diario de estudio', 'Minutos de concentración al día.', deslizador('objetivoDiario', aj.objetivoDiario, 15, 360, 15, ' min'))}
      ${fila('Música al concentrarme', 'Empieza tu ambiente al iniciar un pomodoro.', interruptor('musicaAlConcentrarse', aj.musicaAlConcentrarse))}
      ${fila('Campanilla al terminar', '', interruptor('campana', aj.campana))}
      ${fila('Respiración guiada en el descanso', 'Inspira 4 s, mantén 2 s, suelta 6 s.', interruptor('respiracion', aj.respiracion))}
      ${fila('Efectos visuales de ambiente', 'Lluvia, nieve o luciérnagas en modo enfoque.', interruptor('efectosAmbiente', aj.efectosAmbiente))}
    </div>`;
  } else if (seccion === 'ia') {
    cuerpo = `<div class="tarjeta" id="caja-ia"><div class="cargando-linea"></div></div>
      <div class="tarjeta" style="margin-top:16px"><h3 style="margin-bottom:6px">Profesor</h3>
      ${fila('Aspecto del profesor', 'El nuevo es una ilustración animada; el clásico, el retrato de siempre.', `<div class="grupo-btn"><button data-avatar="nuevo" class="${aj.avatar !== 'clasico' ? 'activo' : ''}">Nuevo</button><button data-avatar="clasico" class="${aj.avatar === 'clasico' ? 'activo' : ''}">Clásico</button></div>`)}
      </div>`;
  } else if (seccion === 'datos') {
    cuerpo = `<div class="tarjeta">
      ${fila('Copia de seguridad', 'Guarda tus asignaturas, tu progreso y la configuración de la IA en datos/copias.', `<button class="btn" data-a="copia">${icono('guardar')}Hacer copia</button><button class="btn fantasma" data-a="ver-copias">${icono('carpeta')}Ver</button>`)}
      ${fila('Informe del curso', 'Notas, pruebas y medias en una página lista para imprimir.', `<button class="btn" data-a="informe">${icono('imprimir')}Crear informe</button>`)}
      ${fila('Carpeta de asignaturas', 'Aquí van los apuntes de cada asignatura (Temario y Practicas).', `<button class="btn" data-carpeta="asignaturas">${icono('carpeta')}Abrir</button>`)}
      ${fila('Carpeta de datos', 'asignaturas.json, el progreso del profesor y las exportaciones.', `<button class="btn" data-carpeta="datos">${icono('carpeta')}Abrir</button>`)}
      ${fila('Carpeta de música', 'Pon aquí tus MP3 para «Mi música».', `<button class="btn" data-carpeta="musica">${icono('carpeta')}Abrir</button>`)}
      <p class="muy-tenue peq-txt" style="margin-top:12px">Último guardado: ${esc(c.guardadoEl || '—')} · Programa: ${esc(estado.info.base)}</p>
    </div>`;
  } else {
    cuerpo = `<div class="tarjeta acerca"><div class="fila" style="gap:16px"><span class="logo" style="width:56px;height:56px;border-radius:18px"></span><div><h2>Universalis ${esc(estado.info.version)}</h2><p class="tenue">Tu curso, tus notas y un profesor particular que estudia contigo.</p></div></div>
      <hr class="sep"><p class="tenue">Versión reescrita en JavaScript (Electron). Lee y guarda los mismos datos que la versión anterior: <i>datos/asignaturas.json</i> y <i>datos/profesor/profesor.sqlite</i>.</p>
      <p class="tenue" style="margin-top:8px">Pulsa <kbd>F1</kbd> para ver los atajos de teclado o <kbd>Ctrl K</kbd> para ir a cualquier sitio.</p></div>`;
  }
  cont.innerHTML = `<div class="pagina ajustes"><div class="cabecera"><div><div class="eyebrow">Preferencias</div><h1>Ajustes</h1></div></div>
    <div class="ajustes-rejilla"><nav class="ajustes-nav">${SECCIONES.map(([id, t, ic]) => `<button class="nav-item ${seccion === id ? 'activo' : ''}" data-sec="${id}">${icono(ic)}<span>${t}</span></button>`).join('')}</nav>
    <div class="ajustes-cuerpo">${cuerpo}</div></div></div>`;
  conectar(cont);
  if (seccion === 'ia') pintarIa(cont);
}

function conectar(cont) {
  const c = estado.curso;
  const aj = c.ajustes;
  const aplicar = (motivo) => { aplicarApariencia(); guardar(motivo); };
  cont.onclick = async (e) => {
    const t = e.target.closest('button');
    if (!t) return;
    if (t.dataset.sec) { seccion = t.dataset.sec; pintar(cont); return; }
    if (t.dataset.elegirTema) { aj.temaSistema = t.dataset.elegirTema === "sistema"; if (!aj.temaSistema) c.temaOscuro = t.dataset.elegirTema === "oscuro"; aplicar('tema'); pintar(cont); return; }
    if (t.dataset.acento) { aj.colorAcento = t.dataset.acento; aplicar('acento'); pintar(cont); return; }
    if (t.dataset.paleta) { aj.paleta = +t.dataset.paleta; aplicar('paleta'); pintar(cont); return; }
    if (t.dataset.fondo) { aj.fondo = +t.dataset.fondo; aplicar('fondo'); pintar(cont); return; }
    if (t.dataset.marco) { aj.barra = +t.dataset.marco; aplicar('marco'); pintar(cont); return; }
    if (t.dataset.anchura) { aj.anchura = +t.dataset.anchura; aplicar('anchura'); pintar(cont); return; }
    if (t.dataset.avatar) { aj.avatar = t.dataset.avatar; guardar('avatar'); pintar(cont); return; }
    if (t.dataset.carpeta) { window.uni.sistema.carpeta(t.dataset.carpeta); return; }
    if (t.dataset.a === 'copia') copia();
    if (t.dataset.a === 'ver-copias') window.uni.sistema.carpeta('copias');
    if (t.dataset.a === 'informe') informe();
  };
  cont.oninput = (e) => {
    const el = e.target;
    const k = el.dataset.aj;
    if (!k) return;
    if (el.type === 'range') {
      const v = Number(el.value);
      el.style.setProperty('--v', `${((v - el.min) / (el.max - el.min)) * 100}%`);
      const etiqueta = el.nextElementSibling;
      etiqueta.textContent = etiqueta.textContent.replace(/^[\d.,]+/, String(v));
      aj[k] = v;
      if (['tamTexto', 'esquinas'].includes(k)) aplicarApariencia();
    } else if (el.type === 'color') { aj.colorAcento = el.value; aplicarApariencia(); }
  };
  cont.onchange = (e) => {
    const el = e.target;
    const k = el.dataset.aj;
    if (!k) return;
    if (el.type === 'checkbox') { aj[k] = el.checked; aplicar(k); if (k === 'barraCompacta') pintar(cont); return; }
    if (k === 'titulo') { c.titulo = el.value.trim() || 'Mi curso'; guardar('titulo'); return; }
    if (k === 'fuente') { aj.fuente = el.value; aplicar('fuente'); return; }
    if (el.type === 'range') { aj[k] = Number(el.value); aplicar(k); return; }
    if (el.type === 'color') { aj.colorAcento = el.value; aplicar('acento'); }
  };
}

// --------------------------------------------------------------- IA
async function pintarIa(cont) {
  const caja = cont.querySelector('#caja-ia');
  const [{ datos }, est] = await Promise.all([window.uni.ia.leer(), window.uni.ia.estado().catch(() => null)]);
  if (!caja.isConnected) return;
  const proveedor = datos.proveedor === 'openai' ? 'openai' : 'ollama';
  const url = datos.url || (proveedor === 'ollama' ? 'http://127.0.0.1:11434' : 'http://127.0.0.1:1234/v1');
  const conectada = est && est.disponible;
  caja.innerHTML = `<div class="fila" style="gap:14px;margin-bottom:10px"><span class="estado-ia ${conectada ? 'ok' : 'no'}"></span><div style="flex:1"><h3>${conectada ? `Conectado a ${esc(est.servidor)}` : 'IA no disponible'}</h3>
      <p class="tenue peq-txt">${conectada ? `${est.modelos.length} ${est.modelos.length === 1 ? 'modelo' : 'modelos'} · recomendado: <b>${esc(est.modelo)}</b>` : 'El profesor funciona sin IA (tests, tarjetas, resúmenes básicos…). Con IA escribe preguntas mejores, corrige y resuelve dudas.'}</p></div>
      <button class="btn" data-ia="probar">${icono('recargar')}Comprobar</button>${!conectada && proveedor === 'ollama' ? `<button class="btn suave" data-ia="arrancar">${icono('play')}Arrancar Ollama</button>` : ''}</div>
    ${fila('Servidor', 'Ollama, o cualquier servidor compatible con OpenAI (LM Studio, llama.cpp, Jan…).', `<div class="grupo-btn"><button data-prov="ollama" class="${proveedor === 'ollama' ? 'activo' : ''}">Ollama</button><button data-prov="openai" class="${proveedor === 'openai' ? 'activo' : ''}">Compatible OpenAI</button></div>`)}
    ${fila('Dirección', '', `<input class="entrada" id="ia-url" value="${esc(url)}" style="width:280px">`)}
    ${proveedor === 'openai' ? fila('Nombre a mostrar', '', `<input class="entrada" id="ia-nombre" value="${esc(datos.nombre || 'LM Studio')}" style="width:280px">`) + fila('Clave (opcional)', 'Solo si tu servidor la pide.', `<input class="entrada" id="ia-clave" type="password" value="${esc(datos.clave || '')}" style="width:280px">`) : ''}
    ${conectada && est.modelos.length ? fila('Modelos disponibles', '', `<span class="tenue peq-txt" style="max-width:340px;text-align:right">${est.modelos.map(esc).join(', ')}</span>`) : ''}
    <div class="fila" style="justify-content:flex-end;margin-top:12px"><button class="btn primario" data-ia="guardar">${icono('guardar')}Guardar y conectar</button></div>`;
  let prov = proveedor;
  caja.onclick = async (e) => {
    const b = e.target.closest('button');
    if (!b) return;
    if (b.dataset.prov) {
      prov = b.dataset.prov;
      caja.querySelectorAll('[data-prov]').forEach((x) => x.classList.toggle('activo', x === b));
      caja.querySelector('#ia-url').value = prov === 'ollama' ? 'http://127.0.0.1:11434' : 'http://127.0.0.1:1234/v1';
      return;
    }
    if (b.dataset.ia === 'probar') { caja.innerHTML = '<div class="cargando-linea"></div>'; pintarIa(cont); }
    if (b.dataset.ia === 'arrancar') {
      b.disabled = true; b.innerHTML = `${icono('recargar', 'girando')}Arrancando…`;
      const r = await window.uni.ia.arrancar();
      if (r.error) error(r.error); else exito('IA conectada.');
      pintarIa(cont);
    }
    if (b.dataset.ia === 'guardar') {
      const nuevo = { ...datos, proveedor: prov, url: caja.querySelector('#ia-url').value.trim() };
      if (prov === 'openai') { nuevo.nombre = caja.querySelector('#ia-nombre')?.value.trim() || 'LM Studio'; const k = caja.querySelector('#ia-clave')?.value; if (k) nuevo.clave = k; else delete nuevo.clave; }
      else { delete nuevo.nombre; delete nuevo.clave; }
      b.disabled = true;
      try { const r = await window.uni.ia.guardar(nuevo); if (r.ia.disponible) exito(`Conectado a ${r.ia.servidor}.`); else avisar('Guardado, pero ahora mismo no responde. Comprueba que el servidor está encendido.', { tipo: 'atencion' }); } catch (er) { error(er.message); }
      pintarIa(cont);
    }
  };
}
