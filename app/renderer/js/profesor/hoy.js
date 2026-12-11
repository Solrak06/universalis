// Profesor · Hoy: plan del día, examen, predicción, calendario de estudio y nivel.
import { icono } from '../iconos.js';
import { esc, nota1, plural, MESES, deIso, minutosTexto } from '../util.js';
import { error, cargando } from '../ui.js';
import { P } from './profesor.js';

const ICONO_TAREA = { tarjetas: 'tarjetas', repaso: 'recargar', tema: 'diana', resumen: 'documento', simulacro: 'bandera', desarrollo: 'lapiz', test: 'check' };

export function montar(panel, ctx) {
  panel.innerHTML = cargando('Preparando tu plan…');
  let vivo = true;
  ctx.llamar('inicio').then((d) => { if (vivo) { P.datos.inicio = d; P.datos.resumen = d.resumen; ctx.repintarNav(); pintar(panel, ctx, d); } }).catch((e) => { if (vivo) { panel.innerHTML = ''; error(e.message); } });
  return () => { vivo = false; };
}

function pintar(panel, ctx, d) {
  const r = d.resumen;
  const hechas = d.plan.filter((t) => t.hecha).length;
  const nivel = d.nivel;
  const pctNivel = Math.round((100 * (nivel.xp - nivel.xp_nivel)) / Math.max(1, nivel.xp_siguiente - nivel.xp_nivel));
  const sinApuntes = !P.datos.archivos.length;
  panel.innerHTML = `<div class="hoy">
    ${sinApuntes ? `<div class="tarjeta aviso-apuntes"><span class="icono-burbuja">${icono('carpeta')}</span><div style="flex:1"><b>Aún no hay apuntes</b><p class="tenue peq-txt">Copia tus PDF, Word, PowerPoint o archivos de texto en la carpeta Temario de esta asignatura y vuelve a abrir el profesor.</p></div><button class="btn primario" data-a="temario">${icono('carpeta')}Abrir carpeta Temario</button><button class="btn" data-a="releer">${icono('recargar')}Ya los he copiado</button></div>` : ''}
    ${d.pendiente ? `<div class="tarjeta continuar"><span class="icono-burbuja">${icono('play')}</span><div style="flex:1"><b>Tienes un test a medias</b><p class="tenue peq-txt">${d.pendiente.respondidas} de ${d.pendiente.n} preguntas respondidas.</p></div><button class="btn primario" data-a="continuar">Continuar test</button></div>` : ''}
    ${d.seguir ? `<div class="tarjeta continuar"><span class="icono-burbuja">${icono('documento')}</span><div style="flex:1"><b>Sigue leyendo «${esc(d.seguir.tema)}»</b><div class="barra-prog fina" style="--p:${Math.round(d.seguir.posicion * 100)}%;margin-top:8px;max-width:320px"><i></i></div></div><button class="btn" data-a="leer" data-ruta="${esc(d.seguir.ruta)}">Seguir leyendo</button></div>` : ''}

    <div class="rejilla hoy-rejilla">
      <div class="tarjeta plan">
        <div class="tarjeta-titulo"><span class="icono-burbuja">${icono('diana')}</span><h3>Tu plan de hoy</h3><span class="chip ${hechas === d.plan.length ? 'verde' : ''}">${hechas} de ${d.plan.length}</span></div>
        <div class="col" style="gap:8px">${d.plan.map((t, i) => `<button class="tarea ${t.hecha ? 'hecha' : ''}" data-tarea="${i}">
          <span class="tarea-check">${icono(t.hecha ? 'check' : ICONO_TAREA[t.tipo] || 'check')}</span>
          <span class="tarea-txt"><b>${esc(t.titulo)}</b><span>${esc(t.detalle)}</span></span>${t.hecha ? '' : icono('der')}</button>`).join('')}</div>
      </div>
      <div class="col" style="gap:16px">
        ${d.examen ? `<div class="tarjeta cuenta-atras"><div class="ca-num">${d.examen.dias === 0 ? '¡Hoy!' : d.examen.dias}</div><div><span class="muy-tenue peq-txt">${d.examen.dias === 0 ? '' : d.examen.dias === 1 ? 'día para' : 'días para'}</span><b>${esc(d.examen.nombre)}</b><span class="tenue peq-txt">${fecha(d.examen.fecha)}${d.examen.peso ? ` · ${Math.round(d.examen.peso)} % de la nota` : ''}</span></div></div>` : ''}
        <div class="tarjeta">
          <div class="tarjeta-titulo"><span class="icono-burbuja">${icono('estrella')}</span><h3>Nivel ${nivel.nivel}</h3><span class="muy-tenue peq-txt num">${nivel.xp} XP</span></div>
          <div class="barra-prog" style="--p:${pctNivel}%"><i></i></div>
          <div class="fila peq-txt" style="margin-top:10px"><span class="tenue">${nivel.xp_siguiente - nivel.xp} XP para el nivel ${nivel.nivel + 1}</span><button class="btn peq fantasma empuja" data-ir="logros">${icono('trofeo')}${nivel.conseguidos}/${nivel.total_logros}</button></div>
        </div>
        <div class="rejilla r2" style="gap:12px">
          <div class="tarjeta mini-kpi"><span class="muy-tenue peq-txt">Racha</span><b>${icono('llama')} ${r.racha} ${r.racha === 1 ? 'día' : 'días'}</b></div>
          <div class="tarjeta mini-kpi"><span class="muy-tenue peq-txt">Aciertos</span><b>${r.precision === null ? '—' : `${r.precision} %`}</b></div>
          <div class="tarjeta mini-kpi"><span class="muy-tenue peq-txt">Hoy</span><b>${minutosTexto(nivel.minutos_hoy || 0)}</b></div>
          <div class="tarjeta mini-kpi"><span class="muy-tenue peq-txt">Tarjetas</span><b>${r.tarjetas_pendientes} <small class="muy-tenue">pend.</small></b></div>
        </div>
      </div>
    </div>

    <div class="rejilla r2" style="margin-top:16px">
      ${d.prediccion ? `<div class="tarjeta prediccion"><div class="tarjeta-titulo"><span class="icono-burbuja">${icono('grafica')}</span><h3>Si el examen fuera hoy…</h3></div>
        <div class="fila" style="gap:18px"><div class="anillo" style="--p:${d.prediccion.nota * 10};--t:84px;--c:${colorNota(d.prediccion.nota)}"><span style="font-size:1.25em">${nota1(d.prediccion.nota)}</span></div>
        <div class="col" style="gap:6px"><p>${esc(d.prediccion.consejo)}</p><span class="muy-tenue peq-txt">Basado en tus aciertos · has practicado el ${d.prediccion.cubierto} % del temario</span></div></div></div>`
        : `<div class="tarjeta prediccion"><div class="tarjeta-titulo"><span class="icono-burbuja">${icono('grafica')}</span><h3>Estimación de nota</h3></div><p class="tenue">Haz algún test y te diré qué nota sacarías si el examen fuera hoy.</p><button class="btn suave" style="margin-top:12px" data-ir="test">${icono('check')}Hacer un test</button></div>`}
      <div class="tarjeta herramientas">
        <div class="tarjeta-titulo"><span class="icono-burbuja">${icono('chispas')}</span><h3>Atajos de estudio</h3></div>
        <div class="rejilla r2" style="gap:8px">
          <button class="atajo" data-a="rapido">${icono('rayo')}<span><b>Test rápido</b><span>10 preguntas</span></span></button>
          <button class="atajo" data-ir="tarjetas">${icono('tarjetas')}<span><b>Tarjetas</b><span>${r.tarjetas_total} en el mazo</span></span></button>
          <button class="atajo" data-ir="resumenes">${icono('lista')}<span><b>Resúmenes</b><span>${d.herramientas.resumenes} de ${d.herramientas.temas}</span></span></button>
          <button class="atajo" data-ir="desarrollo">${icono('lapiz')}<span><b>Desarrollo</b><span>${d.herramientas.nota_desarrollo === null ? 'Practica la redacción' : `media ${nota1(d.herramientas.nota_desarrollo)}`}</span></span></button>
        </div>
      </div>
    </div>

    ${d.calendario ? `<div class="tarjeta" style="margin-top:16px"><div class="tarjeta-titulo"><span class="icono-burbuja">${icono('calendario')}</span><h3>Plan hasta ${esc(d.calendario.examen.nombre)}</h3></div>
      <div class="plan-dias">${d.calendario.dias.map((dia) => `<div class="plan-dia ${dia.hoy ? 'hoy' : ''} ${dia.tipo}"><span class="pd-etq">${esc(dia.etiqueta)}</span>${dia.tareas.map((t) => `<span class="pd-tarea">${esc(t)}</span>`).join('')}${dia.hoy && dia.rutas.length ? `<button class="btn peq suave" data-a="test-temas" data-rutas='${esc(JSON.stringify(dia.rutas))}'>Test de estos temas</button>` : ''}</div>`).join('')}</div></div>` : ''}

    ${ctx.ia.disponible && d.sugerencias.length ? `<div class="tarjeta" style="margin-top:16px"><div class="tarjeta-titulo"><span class="icono-burbuja">${icono('chat')}</span><h3>Pregúntame</h3></div>
      <div class="fila envolver" style="gap:8px">${d.sugerencias.map((s) => `<button class="chip boton sugerencia" data-pregunta="${esc(s)}">${esc(s)}</button>`).join('')}</div></div>` : ''}
  </div>`;

  panel.onclick = async (e) => {
    const t = e.target.closest('[data-tarea]');
    if (t) { hacerTarea(ctx, d.plan[+t.dataset.tarea]); return; }
    const ir = e.target.closest('[data-ir]');
    if (ir) { ctx.ir(ir.dataset.ir); return; }
    const p = e.target.closest('[data-pregunta]');
    if (p) { ctx.ir('dudas', { pregunta: p.dataset.pregunta }); return; }
    const b = e.target.closest('[data-a]');
    if (!b) return;
    if (b.dataset.a === 'continuar') ctx.ir('test', { continuar: true });
    if (b.dataset.a === 'rapido') ctx.ir('test', { rapido: true });
    if (b.dataset.a === 'leer') ctx.ir('temario', { ruta: b.dataset.ruta });
    if (b.dataset.a === 'test-temas') ctx.ir('test', { rapido: true, temas: JSON.parse(b.dataset.rutas) });
    if (b.dataset.a === 'temario') { const c = await window.uni.curso.carpetas(ctx.asignatura); window.uni.sistema.abrir(c.temario); }
    if (b.dataset.a === 'releer') { P.datos = null; window.uniIr('profesor', { codigo: ctx.codigo }); }
  };
}

function hacerTarea(ctx, t) {
  if (t.tipo === 'tarjetas') ctx.ir('tarjetas', { empezar: true });
  else if (t.tipo === 'repaso') ctx.ir('test', { repaso: true });
  else if (t.tipo === 'tema') ctx.ir('test', { rapido: true, temas: [t.ruta] });
  else if (t.tipo === 'resumen') ctx.ir('resumenes', { ruta: t.ruta });
  else if (t.tipo === 'simulacro') ctx.ir('test', { simulacro: true });
  else if (t.tipo === 'desarrollo') ctx.ir('desarrollo', { empezar: true });
  else ctx.ir('test', { rapido: true });
}

const colorNota = (n) => (n < 5 ? 'var(--rojo)' : n < 7 ? 'var(--amarillo)' : n < 9 ? 'var(--verde)' : 'var(--azul)');
function fecha(t) { const d = deIso(t); return d ? `${d.getDate()} de ${MESES[d.getMonth()]}` : ''; }
export { plural };
