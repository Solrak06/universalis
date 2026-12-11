// Profesor · Progreso, Logros y Mis fallos.
import { icono } from '../iconos.js';
import { esc, markdown, plural, nota1, haceTiempo, MESES, deIso, minutosTexto, DIAS_CORTOS } from '../util.js';
import { error, exito, cargando, vacio } from '../ui.js';
import { P } from './profesor.js';
import { nuevoId } from './api.js';

export function montar(panel, ctx, params) {
  return { progreso, logros, fallos }[params.vista](panel, ctx, params);
}

const colorP = (p) => (p === null ? 'var(--texto-3)' : p >= 80 ? 'var(--verde)' : p >= 60 ? 'var(--amarillo)' : 'var(--rojo)');

// ================================================================== progreso
function progreso(panel, ctx) {
  let vivo = true;
  let idAnalisis = null;
  panel.innerHTML = cargando('Calculando tu progreso…');
  ctx.alEvento((e) => { if (e.evento === 'parcial' && e.tipo === 'analisis' && e.id === idAnalisis) { const c = panel.querySelector('#analisis'); if (c) { c.innerHTML = markdown(e.texto); c.classList.add('cursor-escritura'); } ctx.avatar.poner('hablando'); } });
  Promise.all([ctx.llamar('progreso'), ctx.llamar('analisis', { generar: false })]).then(([d, an]) => {
    if (!vivo) return;
    P.datos.resumen = d.resumen;
    const r = d.resumen;
    const maxAct = Math.max(1, ...d.actividad.map((x) => x.n));
    panel.innerHTML = `<div class="progreso">
      <div class="rejilla r4">
        ${kpi('Preguntas respondidas', r.respuestas, `${r.tests} tests`)}
        ${kpi('Aciertos', r.precision === null ? '—' : `${r.precision}<small>%</small>`, `${r.aciertos} correctas`)}
        ${kpi('Racha', `${r.racha}<small>${r.racha === 1 ? 'día' : 'días'}</small>`, r.ultimo_dia ? `Último día: ${fechaCorta(r.ultimo_dia)}` : 'Aún sin actividad')}
        ${kpi('Tarjetas dominadas', r.tarjetas_dominadas, `${r.tarjetas_total} en el mazo`)}
      </div>
      <div class="rejilla r2" style="margin-top:16px">
        <div class="tarjeta"><div class="tarjeta-titulo"><span class="icono-burbuja">${icono('calendario')}</span><h3>Actividad</h3><span class="muy-tenue peq-txt">8 semanas</span></div>
          <div class="mapa-calor">${DIAS_CORTOS.map((dn, fila) => `<span class="mc-dia">${fila % 2 ? '' : dn}</span>${[...Array(8).keys()].map((col) => { const x = d.actividad[col * 7 + fila]; return x ? `<i class="${x.futuro ? 'futuro' : ''}" style="--a:${x.n ? 0.25 + (0.75 * x.n) / maxAct : 0}" data-consejo="${fechaCorta(x.fecha)}: ${plural(x.n, 'respuesta', 'respuestas')}"></i>` : '<i></i>'; }).join('')}`).join('')}</div>
          <div class="fila peq-txt muy-tenue" style="justify-content:flex-end;gap:4px;margin-top:8px">Menos <i class="mc-muestra" style="--a:.1"></i><i class="mc-muestra" style="--a:.45"></i><i class="mc-muestra" style="--a:.75"></i><i class="mc-muestra" style="--a:1"></i> Más</div></div>
        <div class="tarjeta"><div class="tarjeta-titulo"><span class="icono-burbuja">${icono('grafica')}</span><h3>Notas de tus tests</h3></div>${graficaNotas(d.historial)}</div>
      </div>
      <div class="tarjeta" style="margin-top:16px"><div class="tarjeta-titulo"><span class="icono-burbuja">${icono('cerebro')}</span><h3>Análisis del profesor</h3>${an.momento ? `<span class="muy-tenue peq-txt">${haceTiempo(an.momento)}</span>` : ''}<button class="btn peq ${an.texto ? 'fantasma' : 'primario'} mas" data-a="analizar">${icono(an.texto ? 'recargar' : 'chispas')}${an.texto ? 'Actualizar' : 'Analizar mi progreso'}</button></div>
        <div class="md" id="analisis">${an.texto ? markdown(an.texto) : `<p class="tenue">Te digo cómo vas, cuáles son tus puntos débiles y qué estudiar ${P.datos.inicio && P.datos.inicio.examen ? 'hasta el examen' : 'esta semana'}.</p>`}</div></div>
      <div class="tarjeta" style="margin-top:16px"><div class="tarjeta-titulo"><span class="icono-burbuja">${icono('diana')}</span><h3>Por tema</h3></div>
        ${d.temas.length ? `<div class="tabla-temas">${temasHtml(d.temas)}</div>` : '<p class="tenue">Haz tests para ver tus aciertos por tema.</p>'}</div>
      ${d.historial.length ? `<div class="tarjeta" style="margin-top:16px"><div class="tarjeta-titulo"><span class="icono-burbuja">${icono('lista')}</span><h3>Últimos tests</h3></div>
        <div class="col" style="gap:4px">${d.historial.slice().reverse().map((h) => `<button class="intento" data-token="${esc(h.token)}"><span class="nota-mini" style="--c:${colorP(h.nota * 10)}">${nota1(h.nota)}</span><span style="flex:1">${h.simulacro ? 'Simulacro' : 'Test'} · ${h.aciertos}/${h.n} aciertos · ${h.modo === 'rapido' ? 'rápido' : h.modo === 'ia' ? 'IA' : 'mixto'}</span><span class="muy-tenue peq-txt">${haceTiempo(h.fecha)}</span>${icono('der')}</button>`).join('')}</div></div>` : ''}
    </div>`;
    panel.onclick = async (e) => {
      const tk = e.target.closest('[data-token]');
      if (tk) { ctx.ir('test', { verResultado: tk.dataset.token }); return; }
      const tt = e.target.closest('[data-tema-test]');
      if (tt) { ctx.ir('test', { rapido: true, temas: [tt.dataset.temaTest] }); return; }
      const b = e.target.closest('[data-a="analizar"]');
      if (b) {
        b.disabled = true;
        idAnalisis = nuevoId('analisis');
        const c = panel.querySelector('#analisis');
        c.innerHTML = '<div class="cargando-linea" style="width:200px"></div>';
        ctx.avatar.poner('pensando');
        try { const a = await ctx.llamar('analisis', { rehacer: true, id: idAnalisis }); c.classList.remove('cursor-escritura'); c.innerHTML = markdown(a.texto); ctx.avatar.poner('contento', 1500); } catch (er) { error(er.message); c.innerHTML = ''; ctx.avatar.poner('reposo'); }
        b.disabled = false;
      }
    };
  }).catch((e) => { panel.innerHTML = ''; error(e.message); });
  return () => { vivo = false; if (idAnalisis) ctx.llamar('cancelar', idAnalisis).catch(() => {}); };
}

function kpi(etq, valor, pie) { return `<div class="tarjeta kpi"><span class="etq">${etq}</span><span class="valor">${valor}</span><span class="pie">${pie}</span></div>`; }
function fechaCorta(t) { const d = deIso(t); return d ? `${d.getDate()} ${MESES[d.getMonth()].slice(0, 3)}` : t; }

function temasHtml(temas) {
  let grupo = null;
  return temas.map((t) => {
    const cab = t.grupo !== grupo ? `<div class="grupo-titulo">${esc((grupo = t.grupo) || '')}</div>` : '';
    return `${cab}<div class="fila-tema"><span class="recorte" style="flex:1">${esc(t.tema)}</span><span class="muy-tenue peq-txt num" style="width:90px;text-align:right">${t.total ? plural(t.total, 'respuesta', 'respuestas') : 'sin practicar'}</span>
      <div class="barra-prog fina" style="width:160px;--p:${t.precision || 0}%;--c:${colorP(t.precision)}"><i></i></div><b class="num" style="width:44px;text-align:right;color:${colorP(t.precision)}">${t.precision === null ? '—' : `${t.precision}%`}</b>
      <button class="btn icono peq fantasma" data-tema-test="${esc(t.ruta)}" data-consejo="Test de este tema">${icono('play')}</button></div>`;
  }).join('');
}

function graficaNotas(h) {
  if (h.length < 2) return '<p class="tenue">Haz al menos dos tests para ver tu evolución.</p>';
  const w = 520, alto = 170, m = 24;
  const x = (i) => m + ((w - 2 * m) * i) / (h.length - 1);
  const y = (n) => alto - m - ((alto - 2 * m) * n) / 10;
  const puntos = h.map((p, i) => `${x(i)},${y(p.nota)}`).join(' ');
  return `<svg class="grafica-linea" viewBox="0 0 ${w} ${alto}" preserveAspectRatio="none">
    ${[0, 5, 10].map((n) => `<line x1="${m}" x2="${w - m}" y1="${y(n)}" y2="${y(n)}" class="${n === 5 ? 'aprobado' : ''}"/><text x="4" y="${y(n) + 4}">${n}</text>`).join('')}
    <polygon points="${x(0)},${y(0)} ${puntos} ${x(h.length - 1)},${y(0)}" class="area"/>
    <polyline points="${puntos}"/>
    ${h.map((p, i) => `<circle cx="${x(i)}" cy="${y(p.nota)}" r="4"><title>${nota1(p.nota)}</title></circle>`).join('')}
  </svg>`;
}

// ==================================================================== logros
function logros(panel, ctx) {
  panel.innerHTML = cargando();
  ctx.llamar('logros').then((l) => {
    const pct = Math.round((100 * (l.xp - l.xp_nivel)) / Math.max(1, l.xp_siguiente - l.xp_nivel));
    const maxMin = Math.max(30, ...l.minutos_dias.map((x) => x.minutos));
    panel.innerHTML = `<div class="logros">
      <div class="tarjeta nivel-cab"><div class="medalla"><span>${l.nivel}</span></div><div class="col" style="flex:1;gap:8px"><span class="eyebrow">Nivel</span><h2>${tituloNivel(l.nivel)}</h2>
        <div class="barra-prog" style="--p:${pct}%"><i></i></div><span class="tenue peq-txt">${l.xp} XP · ${l.xp_siguiente - l.xp} para el nivel ${l.nivel + 1}</span></div>
        <div class="col" style="gap:4px;text-align:right"><b class="num" style="font-size:1.6em">${l.conseguidos}/${l.logros.length}</b><span class="muy-tenue peq-txt">logros</span></div></div>
      <div class="rejilla auto" style="margin-top:16px">${l.logros.map((x) => `<div class="tarjeta logro ${x.conseguido ? 'conseguido' : ''}"><span class="logro-icono">${icono(x.conseguido ? 'trofeo' : 'estrella')}</span><div style="flex:1;min-width:0"><b>${esc(x.nombre)}</b><p class="tenue peq-txt">${esc(x.descripcion)}</p>
        ${x.conseguido ? '<span class="chip verde" style="margin-top:8px">Conseguido</span>' : `<div class="barra-prog fina" style="--p:${Math.round(x.progreso * 100)}%;margin-top:10px"><i></i></div><span class="muy-tenue peq-txt num">${Math.min(x.valor, x.objetivo)} / ${x.objetivo}</span>`}</div></div>`).join('')}</div>
      <div class="tarjeta" style="margin-top:16px"><div class="tarjeta-titulo"><span class="icono-burbuja">${icono('temporizador')}</span><h3>Tiempo de estudio</h3><span class="muy-tenue peq-txt">${minutosTexto(l.minutos_semana)} esta semana · ${minutosTexto(l.minutos)} en total</span></div>
        <div class="grafica-barras alta">${l.minutos_dias.map((x) => { const d = deIso(x.fecha); return `<div class="gb-col" data-consejo="${d.getDate()} ${MESES[d.getMonth()].slice(0, 3)}: ${x.minutos} min"><i style="height:${Math.max(x.minutos ? 6 : 2, (100 * x.minutos) / maxMin)}%"></i><span>${d.getDate()}</span></div>`; }).join('')}</div>
        <p class="muy-tenue peq-txt" style="margin-top:10px">Cuenta el tiempo de los pomodoros de esta asignatura (barra lateral → temporizador).</p></div>
    </div>`;
  }).catch((e) => { panel.innerHTML = ''; error(e.message); });
}

function tituloNivel(n) {
  return ['Recién llegado', 'Curioso', 'Aprendiz', 'Constante', 'Estudioso', 'Aplicado', 'Brillante', 'Experto', 'Maestro', 'Sabio', 'Erudito'][Math.min(10, n - 1)] || 'Leyenda';
}

// ============================================================== mis fallos
function fallos(panel, ctx) {
  let lista = [];
  let tema = '';
  const pintar = () => {
    const temas = [...new Set(lista.map((f) => f.tema))].sort();
    const visibles = tema ? lista.filter((f) => f.tema === tema) : lista;
    if (!lista.length) { panel.innerHTML = vacio({ icono: 'marcador', titulo: 'No tienes fallos guardados', texto: 'Cuando falles una pregunta en un test se guarda aquí para repasarla. Al acertarla varias veces seguidas, sale sola de la lista.', accion: `<button class="btn primario" data-a="test">${icono('play')}Hacer un test</button>` }); return; }
    panel.innerHTML = `<div class="fallos">
      <div class="tarjeta fallos-cab"><span class="icono-burbuja grande">${icono('marcador')}</span><div style="flex:1"><h2>${plural(lista.length, 'pregunta por dominar', 'preguntas por dominar')}</h2><p class="tenue">Repasa las respuestas o haz un test solo con ellas. Cada acierto cuenta para quitarlas de la lista.</p></div><button class="btn primario grande" data-a="test-fallos">${icono('play')}Test de mis fallos</button></div>
      ${temas.length > 1 ? `<div class="fila envolver" style="gap:6px;margin:14px 0"><button class="chip boton ${!tema ? 'activo' : ''}" data-filtro-tema="">Todos</button>${temas.map((t) => `<button class="chip boton ${tema === t ? 'activo' : ''}" data-filtro-tema="${esc(t)}">${esc(t)}</button>`).join('')}</div>` : '<div style="height:14px"></div>'}
      <div class="col" style="gap:8px">${visibles.map((f) => `<details class="tarjeta fallo"><summary><span class="nota-mini" style="--c:var(--rojo)" data-consejo="Veces fallada">${f.veces}×</span><span style="flex:1">${esc(f.enunciado)}</span><span class="chip">${esc(f.formato_nombre)}</span>${f.racha ? `<span class="chip verde" data-consejo="Aciertos seguidos">${f.racha} ✓</span>` : ''}</summary>
        <div class="fallo-cuerpo"><ul class="opciones-fallo">${f.opciones.map((o, i) => `<li class="${i === f.correcta ? 'correcta' : ''}">${i === f.correcta ? icono('check') : icono('menos')}${esc(o)}</li>`).join('')}</ul>
        ${f.explicacion ? `<div class="md tenue" style="margin-top:8px">${markdown(f.explicacion)}</div>` : ''}${f.cita ? `<blockquote class="cita">«${esc(f.cita)}»</blockquote>` : ''}
        <div class="fila" style="gap:6px;margin-top:10px;justify-content:flex-end"><span class="muy-tenue peq-txt" style="margin-right:auto">${esc(f.tema)}</span><button class="btn peq fantasma" data-apunte="${esc(f.ruta)}">${icono('documento')}Ver en el apunte</button><button class="btn peq" data-quitar="${esc(f.id)}">${icono('check')}Ya la sé: quitar</button></div></div></details>`).join('')}</div></div>`;
  };
  const cargar = () => ctx.llamar('fallos').then((d) => { lista = d.fallos; pintar(); }).catch((e) => error(e.message));
  panel.innerHTML = cargando();
  cargar();
  panel.onclick = async (e) => {
    const t = e.target.closest("[data-filtro-tema]");
    if (t) { tema = t.dataset.filtroTema; pintar(); return; }
    const q = e.target.closest('[data-quitar]');
    if (q) { try { const r = await ctx.llamar('quitarFallo', { id: q.dataset.quitar }); lista = r.fallos; P.datos.resumen = r.resumen; ctx.repintarNav(); exito('Quitada de Mis fallos.', { duracion: 1500 }); pintar(); } catch (er) { error(er.message); } return; }
    const ap = e.target.closest('[data-apunte]');
    if (ap) { ctx.ir('temario', { ruta: ap.dataset.apunte }); return; }
    const b = e.target.closest('[data-a]');
    if (!b) return;
    if (b.dataset.a === 'test-fallos') ctx.ir('test', { fallos: true });
    if (b.dataset.a === 'test') ctx.ir('test', { rapido: true });
  };
}
