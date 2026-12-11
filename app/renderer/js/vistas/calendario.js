// Calendario mensual con las pruebas de todas las asignaturas.
import { icono } from '../iconos.js';
import { estado, guardar } from '../estado.js';
import { esc, hoy, iso, deIso, MESES, DIAS_CORTOS, colorAsignatura, iniciales, formatoNota, cuenta, diasHasta, fechaLarga, LETRAS_DIA, diaSemana, nota1, calificacion } from '../util.js';
import { abrirDialogo, formulario, avisar } from '../ui.js';

let mes = null;
let verClases = true;

export function montar(cont) {
  if (!mes) { const h = hoy(); mes = new Date(h.getFullYear(), h.getMonth(), 1); }
  pintar(cont);
  cont.onkeydown = (e) => {
    if (e.target.closest('input, textarea')) return;
    if (e.key === 'ArrowLeft' || e.key === 'PageUp') { mover(cont, -1); e.preventDefault(); }
    if (e.key === 'ArrowRight' || e.key === 'PageDown') { mover(cont, 1); e.preventDefault(); }
    if (e.key.toLowerCase() === 'h') { mes = new Date(hoy().getFullYear(), hoy().getMonth(), 1); pintar(cont); }
  };
}

function mover(cont, n) { mes = new Date(mes.getFullYear(), mes.getMonth() + n, 1); pintar(cont); }

function eventos() {
  const mapa = new Map();
  estado.curso.asignaturas.forEach((a, ia) => a.examenes.forEach((e, ie) => {
    if (!deIso(e.fecha)) return;
    if (!mapa.has(e.fecha)) mapa.set(e.fecha, []);
    mapa.get(e.fecha).push({ a, e, ia, ie });
  }));
  return mapa;
}

function pintar(cont) {
  const aj = estado.curso.ajustes;
  const lunes = aj.primerDiaLunes !== false;
  const finde = aj.mostrarFinDeSemana !== false;
  const mapa = eventos();
  const h = iso(hoy());
  const primero = new Date(mes);
  const desfase = lunes ? diaSemana(primero) : primero.getDay();
  const inicio = new Date(primero); inicio.setDate(1 - desfase);
  const nombres = lunes ? DIAS_CORTOS : [DIAS_CORTOS[6], ...DIAS_CORTOS.slice(0, 6)];
  const columnas = finde ? 7 : 5;
  const celdas = [];
  for (let i = 0; i < 42; i++) {
    const d = new Date(inicio); d.setDate(inicio.getDate() + i);
    const ds = diaSemana(d);
    if (!finde && ds >= 5) continue;
    if (i >= 35 && d.getMonth() !== mes.getMonth()) continue;
    const t = iso(d);
    const ev = mapa.get(t) || [];
    const clases = verClases ? estado.curso.asignaturas.map((a, k) => [a, k]).filter(([a]) => a.diasClase.includes(LETRAS_DIA[ds])) : [];
    celdas.push(`<div class="celda ${d.getMonth() !== mes.getMonth() ? 'fuera' : ''} ${t === h ? 'hoy' : ''} ${t < h ? 'pasada' : ''}" data-dia="${t}" tabindex="0">
      <div class="celda-cab"><span class="celda-num">${d.getDate()}</span><span class="celda-clases">${clases.map(([a, k]) => `<i style="--c:${colorAsignatura(a, k)}"></i>`).join('')}</span></div>
      ${ev.slice(0, 3).map(({ a, e, ia }) => `<div class="evento ${e.calificado ? 'hecho' : ''}" style="--c:${colorAsignatura(a, ia)}" data-consejo="${esc(e.nombre)} · ${esc(a.nombre)} · ${formatoNota(e.ponderacion)} %"><b>${esc(a.codigo || iniciales(a))}</b> ${esc(e.nombre)}</div>`).join('')}
      ${ev.length > 3 ? `<div class="evento-mas">+${ev.length - 3} más</div>` : ''}
    </div>`);
  }
  const delMes = [...mapa.entries()].filter(([f]) => { const d = deIso(f); return d.getMonth() === mes.getMonth() && d.getFullYear() === mes.getFullYear(); })
    .sort(([x], [y]) => x.localeCompare(y)).flatMap(([, l]) => l);
  cont.innerHTML = `<div class="pagina calendario">
    <div class="cabecera"><div><div class="eyebrow">Calendario</div><h1><span class="mes-nombre">${MESES[mes.getMonth()]}</span> <span class="tenue">${mes.getFullYear()}</span></h1></div>
      <div class="acciones">
        <label class="fila peq-txt tenue" style="gap:8px;margin-right:8px"><span class="interruptor"><input type="checkbox" id="ver-clases" ${verClases ? 'checked' : ''}><i></i></span>Días de clase</label>
        <div class="grupo-btn"><button data-a="ant" aria-label="Mes anterior">${icono('izq')}</button><button data-a="hoy">Hoy</button><button data-a="sig" aria-label="Mes siguiente">${icono('der')}</button></div>
        <button class="btn primario" data-a="nuevo">${icono('mas')}Nueva prueba</button>
      </div></div>
    <div class="cal-contenedor">
      <div class="tarjeta cal-mes" style="--cols:${columnas}">
        <div class="cal-dias">${nombres.slice(0, columnas === 7 ? 7 : 5).map((n) => `<span>${n}</span>`).join('')}</div>
        <div class="cal-rejilla">${celdas.join('')}</div>
      </div>
      <aside class="tarjeta cal-lado">
        <div class="tarjeta-titulo"><h3>En ${MESES[mes.getMonth()]}</h3><span class="chip">${delMes.length}</span></div>
        ${delMes.length ? delMes.map(({ a, e, ia }) => {
          const d = diasHasta(e.fecha);
          return `<div class="lado-evento" style="--c:${colorAsignatura(a, ia)}" data-ir="${ia}"><div class="fecha-bloque peq"><b>${deIso(e.fecha).getDate()}</b><span>${DIAS_CORTOS[diaSemana(deIso(e.fecha))]}</span></div>
            <div style="min-width:0;flex:1"><b class="recorte">${esc(e.nombre)}</b><span class="muy-tenue peq-txt recorte">${esc(a.nombre)} · ${formatoNota(e.ponderacion)} %</span></div>
            ${e.calificado ? `<span class="chip ${calificacion(e.nota).clase}">${nota1(e.nota)}</span>` : `<span class="chip ${d >= 0 && d <= 3 ? 'rojo' : ''}">${cuenta(d)}</span>`}</div>`;
        }).join('') : '<p class="muy-tenue peq-txt">No hay pruebas este mes.</p>'}
        <p class="muy-tenue peq-txt" style="margin-top:auto;padding-top:14px">Consejo: ← y → cambian de mes, H vuelve a hoy. Arrastra una prueba a otro día para moverla.</p>
      </aside>
    </div></div>`;
  cont.querySelector('#ver-clases').onchange = (e) => { verClases = e.target.checked; pintar(cont); };
  cont.onclick = (e) => {
    const b = e.target.closest('[data-a]');
    if (b) {
      if (b.dataset.a === 'ant') mover(cont, -1);
      else if (b.dataset.a === 'sig') mover(cont, 1);
      else if (b.dataset.a === 'hoy') { mes = new Date(hoy().getFullYear(), hoy().getMonth(), 1); pintar(cont); }
      else if (b.dataset.a === 'nuevo') nuevaEn(cont, iso(hoy()));
      return;
    }
    const lado = e.target.closest('[data-ir]');
    if (lado) { window.uniIr('asignaturas', { indice: +lado.dataset.ir }); return; }
    const celda = e.target.closest('[data-dia]');
    if (celda) verDia(cont, celda.dataset.dia, mapa.get(celda.dataset.dia) || []);
  };
  cont.querySelectorAll('[data-dia]').forEach((c) => c.addEventListener('keydown', (e) => { if (e.key === 'Enter') verDia(cont, c.dataset.dia, mapa.get(c.dataset.dia) || []); }));
  arrastrar(cont, mapa);
}

function arrastrar(cont, mapa) {
  cont.querySelectorAll('.evento').forEach((el) => {
    el.draggable = true;
    el.addEventListener('dragstart', (e) => {
      const dia = el.closest('[data-dia]').dataset.dia;
      const idx = [...el.parentElement.querySelectorAll('.evento')].indexOf(el);
      const ev = mapa.get(dia)[idx];
      e.dataTransfer.setData('text/plain', JSON.stringify({ ia: ev.ia, ie: ev.ie }));
      el.classList.add('arrastrando');
    });
    el.addEventListener('dragend', () => el.classList.remove('arrastrando'));
  });
  cont.querySelectorAll('[data-dia]').forEach((c) => {
    c.addEventListener('dragover', (e) => { e.preventDefault(); c.classList.add('soltar'); });
    c.addEventListener('dragleave', () => c.classList.remove('soltar'));
    c.addEventListener('drop', (e) => {
      e.preventDefault();
      c.classList.remove('soltar');
      try {
        const { ia, ie } = JSON.parse(e.dataTransfer.getData('text/plain'));
        const ex = estado.curso.asignaturas[ia].examenes[ie];
        if (ex.fecha === c.dataset.dia) return;
        const antes = ex.fecha;
        ex.fecha = c.dataset.dia;
        guardar('mover');
        pintar(cont);
        avisar(`«${ex.nombre}» movida al ${fechaLarga(ex.fecha)}.`, { accion: 'Deshacer', alPulsar: () => { ex.fecha = antes; guardar('mover'); pintar(cont); } });
      } catch {}
    });
  });
}

function verDia(cont, dia, lista) {
  const d = abrirDialogo({
    titulo: fechaLarga(dia).replace(/^./, (c) => c.toUpperCase()), icono: 'calendario',
    cuerpo: lista.length ? `<div class="col">${lista.map(({ a, e, ia }, k) => `<div class="lado-evento" style="--c:${colorAsignatura(a, ia)}" data-k="${k}"><span class="insignia-asig peq">${esc(iniciales(a))}</span><div style="flex:1;min-width:0"><b>${esc(e.nombre)}</b><span class="muy-tenue peq-txt">${esc(a.nombre)} · ${formatoNota(e.ponderacion)} %${e.calificado ? ` · nota ${nota1(e.nota)}` : ''}</span>${e.apuntes ? `<p class="tenue peq-txt" style="margin-top:4px">${esc(e.apuntes)}</p>` : ''}</div>${icono('der')}</div>`).join('')}</div>`
      : '<p class="tenue">No hay pruebas este día.</p>',
    pie: `<button class="btn" data-cerrar>Cerrar</button><button class="btn primario" data-nuevo>${icono('mas')}Añadir prueba este día</button>`,
  });
  d.caja.querySelector('[data-nuevo]').onclick = () => { d.cerrar(); nuevaEn(cont, dia); };
  d.caja.querySelectorAll('[data-k]').forEach((el) => el.onclick = () => { d.cerrar(); window.uniIr('asignaturas', { indice: lista[+el.dataset.k].ia }); });
}

async function nuevaEn(cont, dia) {
  const asig = estado.curso.asignaturas;
  if (!asig.length) { avisar('Primero crea una asignatura.', { tipo: 'atencion' }); return; }
  const r = await formulario({
    titulo: 'Nueva prueba', icono: 'calendario', aceptar: 'Añadir',
    campos: [
      { id: 'asig', etiqueta: 'Asignatura', tipo: 'select', valor: 0, opciones: asig.map((a, i) => [i, a.nombre]), ancho: true },
      { id: 'nombre', etiqueta: 'Nombre', requerido: true, ancho: true, placeholder: 'Parcial, práctica, entrega…', autofocus: true },
      { id: 'fecha', etiqueta: 'Fecha', tipo: 'date', valor: dia },
      { id: 'ponderacion', etiqueta: 'Peso (%)', tipo: 'number', valor: 0, min: 0, max: 100, paso: '0.5' },
    ],
    validar: (v) => (v.ponderacion < 0 || v.ponderacion > 100 ? { texto: 'El peso tiene que estar entre 0 y 100 %.', campo: 'ponderacion' } : null),
  });
  if (!r) return;
  asig[+r.asig].examenes.push({ nombre: r.nombre, fecha: r.fecha, ponderacion: r.ponderacion || 0, calificado: false, nota: 0, apuntes: '' });
  guardar('nuevo-examen');
  avisar(`«${r.nombre}» añadida.`, { tipo: 'exito' });
  const d = deIso(r.fecha);
  if (d) mes = new Date(d.getFullYear(), d.getMonth(), 1);
  pintar(cont);
}
