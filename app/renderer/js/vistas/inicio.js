// Inicio: resumen del curso, próximas pruebas, semana y asignaturas.
import { icono } from '../iconos.js';
import { estado, conDeshacer } from '../estado.js';
import { cerosFuturos } from '../util.js';
import { esc, notas, mediaExpediente, calificacion, proximosExamenes, colorAsignatura, iniciales, fechaLarga, cuenta, hoy, masDias, iso,
  diaSemana, DIAS_CORTOS, LETRAS_DIA, nota1, formatoNota, minutosTexto, deIso, MESES } from '../util.js';
import { animarNumero, vacio } from '../ui.js';

function saludo() {
  const h = new Date().getHours();
  return h < 6 ? 'Buenas noches' : h < 14 ? 'Buenos días' : h < 21 ? 'Buenas tardes' : 'Buenas noches';
}

export function montar(cont) {
  const curso = estado.curso;
  const aj = curso.ajustes;
  const asig = curso.asignaturas;
  const media = mediaExpediente(asig);
  const cal = calificacion(media);
  const proximos = proximosExamenes(asig, { hasta: 400 });
  const semana = proximos.filter((p) => p.dias <= 7);
  const siguiente = proximos[0];
  const minutosHoy = estado.minutos.hoy || 0;
  const objetivo = aj.objetivoDiario || 60;
  const creditos = asig.reduce((s, a) => s + (a.creditos || 0), 0);
  const pendientes = asig.reduce((s, a) => s + a.examenes.filter((e) => !e.calificado).length, 0);

  let resumen;
  if (!asig.length) resumen = 'Empieza añadiendo tus asignaturas.';
  else if (!siguiente) resumen = 'No tienes pruebas pendientes en el calendario. Buen momento para adelantar temario.';
  else {
    const urg = semana.length;
    resumen = `${urg ? `Tienes ${urg === 1 ? 'una prueba' : `${urg} pruebas`} en los próximos 7 días. ` : ''}La próxima es <b>${esc(siguiente.examen.nombre)}</b> de ${esc(siguiente.asignatura.nombre)}, <b>${cuenta(siguiente.dias)}</b>.`;
  }

  const masUrgente = siguiente ? siguiente.asignatura : asig[0];
  cont.innerHTML = `<div class="pagina inicio">
    <div class="cabecera">
      <div><div class="eyebrow">${esc(fechaLarga(hoy()))}</div><h1>${saludo()}</h1><p class="sub">${resumen}</p></div>
      <div class="acciones">
        <button class="btn" data-a="examen">${icono('mas')}Nueva prueba</button>
        ${masUrgente ? `<button class="btn primario" data-a="estudiar" data-codigo="${esc(masUrgente.codigo)}">${icono('birrete')}Estudiar ${esc(masUrgente.codigo || masUrgente.nombre)}</button>` : ''}
      </div>
    </div>

    ${avisoCeros(asig)}
    <div class="rejilla r4 kpis">
      <div class="tarjeta kpi-tarjeta">
        <div class="kpi"><span class="etq">${icono('estrella')}Media del expediente</span>
          <span class="valor" id="k-media">${media === null ? '—' : '0,00'}</span>
          <span class="pie">${media === null ? 'Pon notas para calcularla' : `<span class="chip ${cal.clase}">${cal.texto}</span> ponderada por créditos`}</span></div>
      </div>
      <div class="tarjeta kpi-tarjeta ${siguiente && siguiente.dias <= (aj.diasDeAviso || 7) ? 'urgente' : ''}" ${siguiente ? `data-a="ver" data-i="${siguiente.ia}" style="cursor:pointer"` : ''}>
        <div class="kpi"><span class="etq">${icono('bandera')}Próxima prueba</span>
          <span class="valor">${siguiente ? (siguiente.dias === 0 ? 'Hoy' : siguiente.dias === 1 ? 'Mañana' : `${siguiente.dias}<small>días</small>`) : '—'}</span>
          <span class="pie">${siguiente ? `${esc(siguiente.examen.nombre)} · ${esc(siguiente.asignatura.codigo || siguiente.asignatura.nombre)}` : 'Nada pendiente'}</span></div>
      </div>
      <div class="tarjeta kpi-tarjeta fila" style="gap:16px">
        <div class="anillo" style="--p:${Math.min(100, Math.round((100 * minutosHoy) / objetivo))};--t:68px"><span>${Math.min(999, Math.round((100 * minutosHoy) / objetivo))}%</span></div>
        <div class="kpi"><span class="etq">${icono('temporizador')}Estudio de hoy</span>
          <span class="valor">${minutosHoy}<small>/ ${objetivo} min</small></span>
          <span class="pie">${minutosTexto(estado.minutos.semana || 0)} esta semana</span></div>
      </div>
      <div class="tarjeta kpi-tarjeta">
        <div class="kpi"><span class="etq">${icono('libro')}Curso</span>
          <span class="valor">${asig.length}<small>asignaturas</small></span>
          <span class="pie">${creditos} créditos · ${pendientes} ${pendientes === 1 ? 'prueba pendiente' : 'pruebas pendientes'}</span></div>
      </div>
    </div>

    <div class="rejilla inicio-medio">
      <div class="tarjeta">
        <div class="tarjeta-titulo"><span class="icono-burbuja">${icono('calendario')}</span><h3>Próximas pruebas</h3><button class="btn peq fantasma mas" data-a="calendario">Ver calendario${icono('der')}</button></div>
        ${proximos.length ? `<div class="linea-tiempo">${proximos.slice(0, 7).map(filaExamen).join('')}</div>` : vacio({ icono: 'calendario', titulo: 'Sin pruebas a la vista', texto: 'Añade exámenes, prácticas o entregas con su fecha y ponderación.', accion: `<button class="btn suave" data-a="examen">${icono('mas')}Añadir prueba</button>` })}
      </div>
      <div class="col" style="gap:16px">
        <div class="tarjeta">
          <div class="tarjeta-titulo"><span class="icono-burbuja">${icono('reloj')}</span><h3>Esta semana</h3></div>
          ${semanaHtml()}
        </div>
        <div class="tarjeta">
          <div class="tarjeta-titulo"><span class="icono-burbuja">${icono('barras')}</span><h3>Minutos de estudio</h3><span class="muy-tenue peq-txt">14 días</span></div>
          ${graficaMinutos()}
        </div>
      </div>
    </div>

    <div class="fila" style="margin:28px 0 14px"><h2>Tus asignaturas</h2><button class="btn peq fantasma empuja" data-a="asignaturas">Gestionar${icono('der')}</button></div>
    ${asig.length ? `<div class="rejilla auto">${asig.map(tarjetaAsignatura).join('')}</div>` : vacio({ icono: 'libro', titulo: 'Aún no hay asignaturas', texto: 'Crea tu primera asignatura para empezar a organizar el curso.', accion: `<button class="btn primario" data-a="nueva">${icono('mas')}Nueva asignatura</button>` })}
  </div>`;

  if (media !== null) animarNumero(cont.querySelector('#k-media'), media, { decimales: 2 });

  cont.onclick = (e) => {
    const b = e.target.closest('[data-a]');
    if (!b) return;
    const a = b.dataset.a;
    if (a === 'estudiar') window.uniIr('profesor', { codigo: b.dataset.codigo });
    else if (a === 'examen') window.uniIr('asignaturas', { nuevoExamen: true });
    else if (a === 'nueva') window.uniIr('asignaturas', { nueva: true });
    else if (a === 'calendario') window.uniIr('calendario');
    else if (a === 'asignaturas') window.uniIr('asignaturas');
    else if (a === 'ver') window.uniIr('asignaturas', { indice: +b.dataset.i });
    else if (a === 'ceros') corregirCeros(asig);
  };
}

export function avisoCeros(asig, una = false) {
  const lista = cerosFuturos(asig);
  if (!lista.length) return '';
  const n = lista.length;
  return `<div class="tarjeta aviso-ceros fila" style="gap:14px">
    <span class="icono-burbuja" style="background:color-mix(in srgb,var(--naranja) 16%,transparent);color:var(--naranja)">${icono('alerta')}</span>
    <div style="flex:1"><b>${n === 1 ? 'Hay una prueba con fecha futura marcada como calificada con un 0' : `Hay ${n} pruebas con fecha futura marcadas como calificadas con un 0`}</b>
    <p class="tenue peq-txt">${una ? 'Cuenta como un 0 en tu media.' : 'Cuentan como un 0 en tu media y no salen como próximas.'} Si aún no las has hecho, márcalas como pendientes (se puede deshacer).</p></div>
    <button class="btn" data-a="ceros">${icono('check')}Marcar como pendientes</button></div>`;
}

export function corregirCeros(asig) {
  const lista = cerosFuturos(asig);
  if (!lista.length) return;
  conDeshacer(`${lista.length === 1 ? 'Una prueba marcada' : `${lista.length} pruebas marcadas`} como pendiente${lista.length === 1 ? '' : 's'}`, () => { for (const { e } of lista) { e.calificado = false; e.nota = 0; } });
  window.uniIr(estado.vista, estado.parametros);
}

function filaExamen(p) {
  const { asignatura: a, examen: e, dias } = p;
  const d = deIso(e.fecha);
  const aviso = estado.curso.ajustes.diasDeAviso || 7;
  const clase = dias <= 2 ? 'rojo' : dias <= aviso ? 'naranja' : '';
  const n = notas(a, estado.curso.ajustes.notaObjetivo || 5);
  const necesita = e.ponderacion <= 0 ? '' : n.necesaria === 0 || (n.necesaria > 0 && n.necesaria < 0.05) ? `<span class="peq-txt texto-verde">Ya tienes el ${(estado.curso.ajustes.notaObjetivo || 5) === 5 ? 'aprobado' : 'objetivo'} asegurado</span>`
    : n.necesaria > 10 ? `<span class="peq-txt texto-rojo">Ya no llegas al ${nota1(estado.curso.ajustes.notaObjetivo || 5)} con lo que queda</span>`
    : n.necesaria > 0 ? `<span class="muy-tenue peq-txt">Necesitas ${nota1(n.necesaria)} de media en lo que queda</span>` : '';
  return `<div class="fila-examen" data-a="ver" data-i="${p.ia}" style="--c:${colorAsignatura(a, p.ia)}">
    <div class="fecha-bloque"><b>${d.getDate()}</b><span>${MESES[d.getMonth()].slice(0, 3)}</span></div>
    <div class="fe-txt"><b>${esc(e.nombre)}</b><span class="tenue peq-txt"><span class="punto"></span> ${esc(a.nombre)}${e.ponderacion ? ` · ${formatoNota(e.ponderacion)} %` : ''}</span>${necesita}</div>
    <span class="chip ${clase}">${cuenta(dias)}</span>
  </div>`;
}

function semanaHtml() {
  const h = hoy();
  const lunes = masDias(h, -diaSemana(h));
  const dias = estado.curso.ajustes.mostrarFinDeSemana ? 7 : 5;
  const asig = estado.curso.asignaturas;
  let html = '<div class="semana">';
  for (let i = 0; i < dias; i++) {
    const d = masDias(lunes, i);
    const letra = LETRAS_DIA[i];
    const clases = asig.map((a, k) => [a, k]).filter(([a]) => a.diasClase.includes(letra));
    const pruebas = proximosExamenes(asig, { desde: -7, hasta: 30 }).filter((p) => p.examen.fecha === iso(d));
    html += `<div class="dia-semana ${iso(d) === iso(h) ? 'hoy' : ''} ${d < h ? 'pasado' : ''}">
      <span class="ds-nombre">${DIAS_CORTOS[i]}</span><span class="ds-num">${d.getDate()}</span>
      <div class="ds-puntos">${clases.map(([a, k]) => `<i style="--c:${colorAsignatura(a, k)}" data-consejo="Clase de ${esc(a.nombre)}"></i>`).join('')}</div>
      ${pruebas.map((p) => `<span class="ds-prueba" style="--c:${colorAsignatura(p.asignatura, p.ia)}" data-consejo="${esc(p.examen.nombre)} · ${esc(p.asignatura.nombre)}">${esc(p.asignatura.codigo || iniciales(p.asignatura))}</span>`).join('')}
    </div>`;
  }
  return html + '</div><p class="muy-tenue peq-txt" style="margin-top:10px">Los puntos son tus días de clase; las etiquetas, pruebas.</p>';
}

function graficaMinutos() {
  const dias = [];
  const h = hoy();
  for (let i = 13; i >= 0; i--) { const d = masDias(h, -i); dias.push([d, estado.minutos.dias?.[iso(d)] || 0]); }
  const max = Math.max(estado.curso.ajustes.objetivoDiario || 60, ...dias.map((x) => x[1]));
  const objetivo = estado.curso.ajustes.objetivoDiario || 60;
  if (!dias.some((x) => x[1] > 0)) return `<div class="grafica-vacia"><span class="icono-burbuja">${icono('reloj')}</span><p><b>Aún no hay minutos registrados</b><br><span class="tenue">Empieza un pomodoro, un test o un repaso de tarjetas y aquí verás tus últimos 14 días.</span></p></div>`;
  return `<div class="grafica-barras" style="--obj:${(100 * objetivo) / max}%">${dias.map(([d, m]) => `<div class="gb-col ${iso(d) === iso(h) ? 'hoy' : ''}" data-consejo="${d.getDate()} ${MESES[d.getMonth()].slice(0, 3)}: ${m} min"><i style="height:${Math.max(m ? 6 : 2, (100 * m) / max)}%" class="${m >= objetivo ? 'cumplido' : ''}"></i><span>${LETRAS_DIA[diaSemana(d)]}</span></div>`).join('')}<div class="gb-objetivo"></div></div>`;
}

function tarjetaAsignatura(a, i) {
  const n = notas(a, estado.curso.ajustes.notaObjetivo || 5);
  const cal = calificacion(n.media);
  const r = estado.resumenEstudio[a.codigo];
  const prox = a.examenes.filter((e) => !e.calificado && deIso(e.fecha) && deIso(e.fecha) >= hoy()).sort((x, y) => x.fecha.localeCompare(y.fecha))[0];
  const evaluado = Math.min(100, n.pondCal);
  return `<div class="tarjeta interactiva tarjeta-asig" style="--c:${colorAsignatura(a, i)}" data-a="ver" data-i="${i}">
    <div class="fila"><span class="insignia-asig">${esc(iniciales(a))}</span><div style="min-width:0;flex:1"><b class="recorte">${esc(a.nombre)}</b><span class="muy-tenue peq-txt">${esc(a.codigo)}${a.creditos ? ` · ${a.creditos} ECTS` : ''}</span></div>
      ${n.media !== null ? `<span class="nota-grande" style="color:${cal.color}">${nota1(n.media)}</span>` : ''}</div>
    <div class="col" style="gap:6px;margin-top:16px"><div class="fila peq-txt"><span class="tenue">Evaluado</span><span class="empuja num">${formatoNota(evaluado)} %</span></div><div class="barra-prog fina" style="--p:${evaluado}%;--c:var(--c)"><i></i></div></div>
    <div class="fila envolver peq-txt" style="margin-top:14px;gap:6px">
      ${prox ? `<span class="chip">${icono('bandera')}${esc(prox.nombre)} ${cuenta(Math.round((deIso(prox.fecha) - hoy()) / 86400000))}</span>` : '<span class="chip">Sin pruebas pendientes</span>'}
      ${r && r.precision !== null && r.precision !== undefined ? `<span class="chip acento" data-consejo="Aciertos en los tests del profesor">${icono('diana')}${r.precision} %</span>` : ''}
      ${r && r.tarjetas_pendientes ? `<span class="chip naranja" data-consejo="Tarjetas por repasar">${icono('tarjetas')}${r.tarjetas_pendientes}</span>` : ''}
    </div>
    <button class="btn suave peq boton-estudiar" data-a="estudiar" data-codigo="${esc(a.codigo)}">${icono('birrete')}Estudiar</button>
  </div>`;
}
