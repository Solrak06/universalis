// Asignaturas: lista, detalle con notas, simulador y pruebas.
import { icono } from '../iconos.js';
import { estado, guardar, conDeshacer } from '../estado.js';
import { esc, notas, calificacion, colorAsignatura, iniciales, COLORES, formatoNota, nota1, deIso, diasHasta, cuenta, fechaCorta, coincide, iso, hoy, LETRAS_DIA, DIAS } from '../util.js';
import { formulario, confirmar, avisar, vacio, error } from '../ui.js';
import { avisoCeros, corregirCeros } from './inicio.js';

let seleccion = 0;
let filtro = '';

export function montar(cont, params = {}) {
  const asig = estado.curso.asignaturas;
  if (Number.isInteger(params.indice)) seleccion = params.indice;
  if (params.codigo) { const i = asig.findIndex((a) => a.codigo === params.codigo); if (i >= 0) seleccion = i; }
  seleccion = Math.max(0, Math.min(asig.length - 1, seleccion));
  pintar(cont);
  if (params.nueva) setTimeout(() => nuevaAsignatura(cont), 50);
  if (params.nuevoExamen) setTimeout(() => editarExamen(cont, asig.length ? seleccion : -1, -1, true), 50);
}

function pintar(cont) {
  const asig = estado.curso.asignaturas;
  const visibles = asig.map((a, i) => [a, i]).filter(([a]) => !filtro || coincide(`${a.nombre} ${a.codigo} ${a.profesor}`, filtro));
  const porCuatri = [1, 2].map((c) => visibles.filter(([a]) => a.cuatri === c));
  const scroll = cont.querySelector('.lista-asig')?.scrollTop || 0;
  cont.innerHTML = `<div class="pagina asignaturas">
    <div class="cabecera"><div><div class="eyebrow">${esc(estado.curso.titulo)}</div><h1>Asignaturas</h1></div>
      <div class="acciones"><button class="btn" data-a="carpeta">${icono('carpeta')}Carpeta</button><button class="btn primario" data-a="nueva">${icono('mas')}Nueva asignatura</button></div></div>
    ${asig.length ? `<div class="maestro-detalle">
      <aside class="tarjeta lista-panel">
        <div class="buscar-caja">${icono('buscar')}<input class="entrada" id="filtro" placeholder="Filtrar…" value="${esc(filtro)}"></div>
        <div class="lista-asig">${porCuatri.map((grupo, k) => grupo.length ? `<div class="grupo-titulo">${k + 1}.º cuatrimestre</div>${grupo.map(([a, i]) => itemLista(a, i)).join('')}` : '').join('') || '<p class="muy-tenue peq-txt" style="padding:12px">Nada coincide.</p>'}</div>
      </aside>
      <section class="detalle">${detalle(asig[seleccion], seleccion)}</section>
    </div>` : vacio({ icono: 'libro', titulo: 'Aún no hay asignaturas', texto: 'Crea tu primera asignatura. Después podrás añadir sus pruebas, poner notas y estudiar con el profesor.', accion: `<button class="btn primario" data-a="nueva">${icono('mas')}Nueva asignatura</button>` })}
  </div>`;
  const lista = cont.querySelector('.lista-asig');
  if (lista) lista.scrollTop = scroll;
  const f = cont.querySelector('#filtro');
  if (f) f.oninput = () => { filtro = f.value; const pos = f.selectionStart; pintar(cont); const n = cont.querySelector('#filtro'); n.focus(); n.setSelectionRange(pos, pos); };
  conectar(cont);
}

function itemLista(a, i) {
  const n = notas(a);
  const cal = calificacion(n.media);
  return `<button class="item-asig ${i === seleccion ? 'activo' : ''}" data-sel="${i}" style="--c:${colorAsignatura(a, i)}">
    <span class="insignia-asig peq">${esc(iniciales(a))}</span>
    <span class="ia-txt"><b>${esc(a.nombre)}</b><span>${esc(a.codigo || '—')}${a.creditos ? ` · ${a.creditos} ECTS` : ''}</span></span>
    ${n.media !== null ? `<span class="ia-nota" style="color:${cal.color}">${nota1(n.media)}</span>` : ''}
  </button>`;
}

function detalle(a, i) {
  const objetivo = estado.curso.ajustes.notaObjetivo || 5;
  const n = notas(a, objetivo);
  const cal = calificacion(n.media);
  const color = colorAsignatura(a, i);
  const dias = LETRAS_DIA.map((l, k) => (a.diasClase.includes(l) ? DIAS[k].slice(0, 3) : null)).filter(Boolean);
  const examenes = a.examenes.map((e, k) => [e, k]);
  if (estado.curso.ajustes.ordenarPorDia !== false) examenes.sort(([x], [y]) => (x.fecha || '9999').localeCompare(y.fecha || '9999'));
  let necesitaTxt, necesitaClase = '';
  if (n.necesaria === 0) { necesitaTxt = '¡Asegurado!'; necesitaClase = 'verde'; }
  else if (n.necesaria < 0 && a.examenes.length) { necesitaTxt = n.media >= objetivo ? 'Conseguido' : '—'; necesitaClase = n.media >= objetivo ? 'verde' : ''; }
  else if (n.necesaria < 0) { necesitaTxt = '—'; }
  else if (n.necesaria > 10) { necesitaTxt = nota1(n.necesaria); necesitaClase = 'rojo'; }
  else { necesitaTxt = nota1(n.necesaria); necesitaClase = n.necesaria >= 8 ? 'naranja' : ''; }
  const simInicial = n.necesaria > 0 && n.necesaria <= 10 ? Math.ceil(n.necesaria * 10) / 10 : 7;

  return `<div class="detalle-cab tarjeta" style="--c:${color}">
      <div class="fila" style="gap:16px;align-items:flex-start">
        <span class="insignia-asig grande">${esc(iniciales(a))}</span>
        <div style="flex:1;min-width:0"><h1 class="recorte">${esc(a.nombre)}</h1>
          <div class="fila envolver" style="gap:6px;margin-top:10px">
            ${a.codigo ? `<span class="chip">${esc(a.codigo)}</span>` : ''}
            <span class="chip">${a.creditos} créditos</span><span class="chip">${a.cuatri}.º cuatrimestre${a.cuatrimestre ? ` · ${esc(a.cuatrimestre)}` : ''}</span>
            ${a.profesor ? `<span class="chip">${icono('persona')}${esc(a.profesor)}</span>` : ''}
            ${dias.length ? `<span class="chip">${icono('reloj')}${dias.join(', ')}</span>` : ''}
          </div></div>
        <div class="fila" style="gap:6px">
          <button class="btn icono" data-a="editar" data-consejo="Editar asignatura (F2)">${icono('editar')}</button>
          <button class="btn icono peligro" data-a="borrar" data-consejo="Borrar asignatura">${icono('papelera')}</button>
        </div>
      </div>
      <div class="fila envolver" style="margin-top:18px;gap:8px">
        <button class="btn primario" data-a="estudiar">${icono('birrete')}Estudiar con el profesor</button>
        <button class="btn" data-a="temario">${icono('carpeta')}Temario</button>
        <button class="btn" data-a="practicas">${icono('matraz')}Prácticas</button>
      </div>
    </div>

    ${avisoCeros([a], true).replace('class="tarjeta aviso-ceros', 'style="margin-top:16px" class="tarjeta aviso-ceros')}
    <div class="rejilla r4" style="margin-top:16px">
      <div class="tarjeta kpi"><span class="etq">Media actual</span><span class="valor" style="color:${cal.color}">${nota1(n.media)}</span><span class="pie">${n.media === null ? 'Aún sin notas' : `<span class="chip ${cal.clase}">${cal.texto}</span>`}</span></div>
      <div class="tarjeta kpi"><span class="etq">Acumulado</span><span class="valor">${formatoNota(n.acumulada)}<small>/ 10</small></span><span class="pie">Puntos ya conseguidos</span></div>
      <div class="tarjeta kpi"><span class="etq">Para un ${formatoNota(objetivo)}</span><span class="valor ${necesitaClase ? `texto-${necesitaClase}` : ''}">${necesitaTxt}</span><span class="pie">${n.necesaria > 10 ? 'Ya no es posible llegar' : n.necesaria > 0 ? 'Media necesaria en lo que queda' : n.necesaria === 0 ? 'Ya tienes el objetivo' : a.examenes.length ? 'No quedan pruebas por calificar' : 'Añade pruebas con ponderación'}</span></div>
      <div class="tarjeta kpi"><span class="etq">Evaluado</span><span class="valor">${formatoNota(n.pondCal)}<small>%</small></span><div class="barra-prog fina" style="--p:${Math.min(100, n.pondCal)}%;--c:${color}"><i></i></div></div>
    </div>

    <div class="rejilla detalle-inferior" style="margin-top:16px">
      <div class="tarjeta">
        <div class="tarjeta-titulo"><span class="icono-burbuja">${icono('lista')}</span><h3>Pruebas y notas</h3>
          ${Math.abs(n.total - 100) > 0.01 && a.examenes.length ? `<span class="chip ${n.total > 100 ? 'rojo' : 'amarillo'}" data-consejo="Lo normal es que las ponderaciones sumen 100 %">Suman ${formatoNota(n.total)} %</span>` : ''}
          <button class="btn peq suave mas" data-a="nuevo-examen">${icono('mas')}Añadir</button></div>
        ${a.examenes.length ? `<table class="tabla"><thead><tr><th>Prueba</th><th>Fecha</th><th>Peso</th><th>Nota</th><th></th></tr></thead><tbody>
          ${examenes.map(([e, k]) => filaExamen(e, k)).join('')}</tbody></table>` : vacio({ icono: 'calendario', titulo: 'Sin pruebas', texto: 'Añade exámenes, prácticas y entregas con su peso en la nota final.', accion: `<button class="btn suave" data-a="nuevo-examen">${icono('mas')}Añadir prueba</button>` })}
      </div>
      <div class="tarjeta simulador">
        <div class="tarjeta-titulo"><span class="icono-burbuja">${icono('dados')}</span><h3>¿Y si…?</h3></div>
        ${n.pondPend > 0 ? `<p class="tenue peq-txt">Si en lo que queda (${formatoNota(n.pondPend)} %) sacas de media…</p>
          <div class="sim-valor"><span id="sim-x">${nota1(simInicial)}</span></div>
          <input type="range" id="sim" min="0" max="10" step="0.1" value="${simInicial}" style="--v:${simInicial * 10}%">
          <div class="sim-resultado"><span class="tenue">Nota final</span><b id="sim-final">—</b><span class="chip" id="sim-cal"></span></div>`
          : `<p class="tenue">${a.examenes.length ? 'Todas las pruebas están calificadas.' : 'Añade pruebas para simular tu nota final.'}</p>${n.media !== null ? `<div class="sim-resultado"><span class="tenue">Nota final</span><b style="color:${calificacion(n.acumulada).color}">${nota1(n.acumulada)}</b><span class="chip ${calificacion(n.acumulada).clase}">${calificacion(n.acumulada).texto}</span></div>` : ''}`}
      </div>
    </div>`;
}

function filaExamen(e, k) {
  const d = diasHasta(e.fecha);
  const pasado = d !== null && d < 0;
  const clase = e.calificado ? '' : d === null ? '' : d < 0 ? 'amarillo' : d <= 2 ? 'rojo' : d <= (estado.curso.ajustes.diasDeAviso || 7) ? 'naranja' : '';
  const cal = calificacion(e.calificado ? e.nota : null);
  return `<tr data-ex="${k}">
    <td><div class="fila" style="gap:10px"><button class="casilla ${e.calificado ? 'marcada' : ''}" data-a="calificar" data-consejo="${e.calificado ? 'Calificada' : 'Marcar como calificada'}">${icono('check')}</button><div><b>${esc(e.nombre)}</b>${e.apuntes ? `<div class="muy-tenue peq-txt recorte" style="max-width:280px">${esc(e.apuntes)}</div>` : ''}</div></div></td>
    <td class="num">${e.fecha ? `${fechaCorta(e.fecha)}${!e.calificado && d !== null ? ` <span class="chip ${clase}" style="margin-left:6px">${pasado ? 'sin nota' : cuenta(d)}</span>` : ''}` : '<span class="muy-tenue">Sin fecha</span>'}</td>
    <td class="num">${formatoNota(e.ponderacion)} %</td>
    <td>${e.calificado ? `<input class="entrada nota-celda" data-a="nota" type="number" min="0" max="10" step="0.01" value="${e.nota}" style="color:${cal.color}" aria-label="Nota">` : `<button class="btn peq fantasma" data-a="poner-nota">Poner nota</button>`}</td>
    <td class="acciones"><button class="btn icono peq fantasma" data-a="editar-examen" data-consejo="Editar">${icono('editar')}</button><button class="btn icono peq fantasma peligro" data-a="borrar-examen" data-consejo="Borrar">${icono('papelera')}</button></td>
  </tr>`;
}

function actualizarSimulador(cont) {
  const s = cont.querySelector('#sim');
  if (!s) return;
  const a = estado.curso.asignaturas[seleccion];
  const n = notas(a);
  const x = parseFloat(s.value);
  const final = n.acumulada + (x * n.pondPend) / 100;
  const cal = calificacion(final);
  s.style.setProperty('--v', `${x * 10}%`);
  cont.querySelector('#sim-x').textContent = nota1(x);
  const f = cont.querySelector('#sim-final');
  f.textContent = nota1(final);
  f.style.color = cal.color;
  const c = cont.querySelector('#sim-cal');
  c.className = `chip ${cal.clase}`;
  c.textContent = cal.texto;
}

function conectar(cont) {
  actualizarSimulador(cont);
  const sim = cont.querySelector('#sim');
  if (sim) sim.oninput = () => actualizarSimulador(cont);
  cont.onkeydown = (e) => {
    if (e.key === 'F2' && estado.curso.asignaturas.length) { e.preventDefault(); editarAsignatura(cont, seleccion); }
    if (e.key === 'Delete' && !e.target.closest('input, textarea') && estado.curso.asignaturas.length) borrarAsignatura(cont, seleccion);
    if ((e.key === 'ArrowDown' || e.key === 'ArrowUp') && e.target.closest('.lista-asig')) {
      e.preventDefault();
      const n = estado.curso.asignaturas.length;
      seleccion = (seleccion + (e.key === 'ArrowDown' ? 1 : -1) + n) % n;
      pintar(cont);
      cont.querySelector('.item-asig.activo')?.focus();
    }
  };
  cont.onchange = (e) => {
    if (e.target.dataset.a === 'nota') {
      const k = +e.target.closest('[data-ex]').dataset.ex;
      const v = Number(String(e.target.value).replace(',', '.'));
      if (Number.isNaN(v) || v < 0 || v > 10) { error('La nota tiene que estar entre 0 y 10.'); pintar(cont); return; }
      estado.curso.asignaturas[seleccion].examenes[k].nota = Math.round(v * 100) / 100;
      guardar('nota');
      pintar(cont);
    }
  };
  cont.onclick = async (e) => {
    const sel = e.target.closest('[data-sel]');
    if (sel) { seleccion = +sel.dataset.sel; pintar(cont); cont.querySelector('.item-asig.activo')?.focus(); return; }
    const b = e.target.closest('[data-a]');
    if (!b || b.dataset.a === 'nota') return;
    const a = estado.curso.asignaturas[seleccion];
    const fila = b.closest('[data-ex]');
    const k = fila ? +fila.dataset.ex : -1;
    switch (b.dataset.a) {
      case 'nueva': nuevaAsignatura(cont); break;
      case 'carpeta': window.uni.sistema.carpeta('asignaturas'); break;
      case 'editar': editarAsignatura(cont, seleccion); break;
      case 'borrar': borrarAsignatura(cont, seleccion); break;
      case 'estudiar': window.uniIr('profesor', { codigo: a.codigo }); break;
      case 'temario': case 'practicas': {
        const c = await window.uni.curso.carpetas(a);
        const r = await window.uni.sistema.abrir(b.dataset.a === 'temario' ? c.temario : c.practicas);
        if (r.error) error(r.error);
        break;
      }
      case 'nuevo-examen': editarExamen(cont, seleccion, -1); break;
      case 'ceros': corregirCeros([estado.curso.asignaturas[seleccion]]); break;
      case 'editar-examen': editarExamen(cont, seleccion, k); break;
      case 'poner-nota': editarExamen(cont, seleccion, k, false, true); break;
      case 'borrar-examen': {
        const ex = a.examenes[k];
        if (estado.curso.ajustes.confirmarBorrado && !(await confirmar(`Se borrará «${ex.nombre}» de ${a.nombre}.`, { titulo: 'Borrar prueba', aceptar: 'Borrar', peligro: true }))) return;
        conDeshacer(`Prueba «${ex.nombre}» borrada`, () => a.examenes.splice(k, 1));
        pintar(cont);
        break;
      }
      case 'calificar': {
        const ex = a.examenes[k];
        if (!ex.calificado) { editarExamen(cont, seleccion, k, false, true); return; }
        ex.calificado = false;
        guardar('calificar');
        pintar(cont);
        break;
      }
      default:
    }
  };
}

const campoCodigoAyuda = 'El profesor guarda tu progreso con este código: si lo cambias, empezarás de cero en él.';

async function nuevaAsignatura(cont) {
  const usados = new Set(estado.curso.asignaturas.map((a) => a.color));
  const color = COLORES.find((c) => !usados.has(c)) || COLORES[estado.curso.asignaturas.length % COLORES.length];
  const r = await formulario({
    titulo: 'Nueva asignatura', icono: 'libro', aceptar: 'Crear', campos: camposAsignatura({ nombre: '', codigo: '', profesor: '', creditos: 6, cuatri: 1, cuatrimestre: '', diasClase: '', color, carpetaTemario: '', carpetaPracticas: '' }),
    validar: validarAsignatura(-1),
  });
  if (!r) return;
  const a = aAsignatura(r, { examenes: [] });
  estado.curso.asignaturas.push(a);
  seleccion = estado.curso.asignaturas.length - 1;
  guardar('nueva');
  await window.uni.curso.carpetas(a);
  avisar(`Asignatura «${a.nombre}» creada. Copia sus apuntes en la carpeta Temario para estudiar con el profesor.`, { tipo: 'exito', accion: 'Abrir Temario', alPulsar: async () => { const c = await window.uni.curso.carpetas(a); window.uni.sistema.abrir(c.temario); } });
  pintar(cont);
}

async function editarAsignatura(cont, i) {
  const a = estado.curso.asignaturas[i];
  const r = await formulario({ titulo: 'Editar asignatura', icono: 'editar', campos: camposAsignatura(a), validar: validarAsignatura(i) });
  if (!r) return;
  estado.curso.asignaturas[i] = aAsignatura(r, a);
  guardar('editar');
  pintar(cont);
}

async function borrarAsignatura(cont, i) {
  const a = estado.curso.asignaturas[i];
  if (estado.curso.ajustes.confirmarBorrado && !(await confirmar(`Se borrará «${a.nombre}» con sus ${a.examenes.length} pruebas. Tus apuntes y tu progreso con el profesor no se tocan.`, { titulo: 'Borrar asignatura', aceptar: 'Borrar', peligro: true }))) return;
  conDeshacer(`Asignatura «${a.nombre}» borrada`, () => estado.curso.asignaturas.splice(i, 1));
  seleccion = Math.max(0, i - 1);
  pintar(cont);
}

function camposAsignatura(a) {
  return [
    { id: 'nombre', etiqueta: 'Nombre', valor: a.nombre, requerido: true, ancho: true, autofocus: true, placeholder: 'Por ejemplo: Inteligencia Artificial' },
    { id: 'codigo', etiqueta: 'Código o siglas', valor: a.codigo, placeholder: 'IA', ayuda: a.codigo ? campoCodigoAyuda : 'Da nombre a su carpeta de apuntes.' },
    { id: 'profesor', etiqueta: 'Profesor o profesora', valor: a.profesor },
    { id: 'creditos', etiqueta: 'Créditos ECTS', tipo: 'number', valor: a.creditos, min: 0, max: 30 },
    { id: 'cuatri', etiqueta: 'Cuatrimestre', tipo: 'select', valor: a.cuatri, opciones: [[1, '1.º cuatrimestre'], [2, '2.º cuatrimestre']] },
    { id: 'cuatrimestre', etiqueta: 'Curso o periodo', valor: a.cuatrimestre, placeholder: '3.º · 2026-27' },
    { id: 'diasClase', etiqueta: 'Días de clase', tipo: 'dias', valor: a.diasClase },
    { id: 'color', etiqueta: 'Color', tipo: 'color', valor: a.color || COLORES[0], opciones: COLORES, ancho: true },
    { id: 'carpetaTemario', etiqueta: 'Carpeta de temario (opcional)', valor: a.carpetaTemario, placeholder: 'Por defecto: Asignaturas/CÓDIGO/Temario', ancho: true, ayuda: 'Ruta relativa al programa o absoluta. Déjalo vacío para usar la carpeta por defecto.' },
    { id: 'carpetaPracticas', etiqueta: 'Carpeta de prácticas (opcional)', valor: a.carpetaPracticas, placeholder: 'Por defecto: Asignaturas/CÓDIGO/Practicas', ancho: true },
  ];
}

function validarAsignatura(indice) {
  return (r) => {
    if (r.creditos !== null && (r.creditos < 0 || r.creditos > 30)) return { texto: 'Los créditos tienen que estar entre 0 y 30.', campo: 'creditos' };
    const codigo = r.codigo.trim().toLowerCase();
    if (codigo && estado.curso.asignaturas.some((a, i) => i !== indice && a.codigo.trim().toLowerCase() === codigo)) return { texto: 'Ya hay otra asignatura con ese código.', campo: 'codigo' };
    return null;
  };
}

function aAsignatura(r, base) {
  return { ...base, nombre: r.nombre, codigo: r.codigo, profesor: r.profesor, creditos: Math.round(r.creditos ?? 6), cuatri: +r.cuatri || 1, cuatrimestre: r.cuatrimestre,
    diasClase: r.diasClase, color: r.color, carpetaTemario: r.carpetaTemario, carpetaPracticas: r.carpetaPracticas, examenes: base.examenes || [] };
}

async function editarExamen(cont, ia, ie, elegirAsignatura = false, enfocarNota = false) {
  const asig = estado.curso.asignaturas;
  if (!asig.length) { avisar('Primero crea una asignatura.', { tipo: 'atencion' }); return; }
  const nuevo = ie < 0;
  const e = nuevo ? { nombre: '', fecha: iso(hoy()), ponderacion: 0, calificado: false, nota: 0, apuntes: '' } : asig[ia].examenes[ie];
  const campos = [];
  if (elegirAsignatura || nuevo) campos.push({ id: 'asig', etiqueta: 'Asignatura', tipo: 'select', valor: Math.max(0, ia), opciones: asig.map((a, i) => [i, a.nombre]), ancho: true });
  campos.push(
    { id: 'nombre', etiqueta: 'Nombre de la prueba', valor: e.nombre, requerido: true, ancho: true, placeholder: 'Parcial 1, Práctica 2, Examen final…', autofocus: !enfocarNota },
    { id: 'fecha', etiqueta: 'Fecha', tipo: 'date', valor: e.fecha },
    { id: 'ponderacion', etiqueta: 'Peso en la nota final (%)', tipo: 'number', valor: e.ponderacion, min: 0, max: 100, paso: '0.5' },
    { id: 'calificado', etiqueta: 'Calificada', tipo: 'interruptor', valor: e.calificado || enfocarNota, texto: 'Ya tengo la nota' },
    { id: 'nota', etiqueta: 'Nota (0 a 10)', tipo: 'number', valor: e.nota, min: 0, max: 10, paso: '0.01', autofocus: enfocarNota },
    { id: 'apuntes', etiqueta: 'Notas', tipo: 'textarea', valor: e.apuntes, ancho: true, placeholder: 'Temas que entran, aula, material permitido…' },
  );
  const r = await formulario({
    titulo: nuevo ? 'Nueva prueba' : 'Editar prueba', icono: 'calendario', aceptar: nuevo ? 'Añadir' : 'Guardar', campos,
    validar: (v) => {
      if (v.ponderacion !== null && (v.ponderacion < 0 || v.ponderacion > 100)) return { texto: 'El peso tiene que estar entre 0 y 100 %.', campo: 'ponderacion' };
      if (v.calificado && (v.nota === null || v.nota < 0 || v.nota > 10)) return { texto: 'La nota tiene que estar entre 0 y 10.', campo: 'nota' };
      return null;
    },
  });
  if (!r) return;
  const destino = r.asig !== undefined ? +r.asig : ia;
  const examen = { nombre: r.nombre, fecha: r.fecha || '', ponderacion: r.ponderacion || 0, calificado: !!r.calificado, nota: r.calificado ? Math.round((r.nota || 0) * 100) / 100 : (e.nota || 0), apuntes: r.apuntes };
  if (nuevo) asig[destino].examenes.push(examen);
  else if (destino !== ia) { asig[ia].examenes.splice(ie, 1); asig[destino].examenes.push(examen); }
  else asig[ia].examenes[ie] = examen;
  seleccion = destino;
  guardar(nuevo ? 'nuevo-examen' : 'examen');
  if (nuevo) avisar(`«${examen.nombre}» añadida a ${asig[destino].nombre}.`, { tipo: 'exito' });
  if (estado.vista === 'asignaturas') pintar(cont);
}

export { editarExamen };
