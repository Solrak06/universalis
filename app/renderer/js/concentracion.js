// Concentración: pomodoro, descanso con respiración guiada, ambientes sonoros sintetizados y modo enfoque.
import { icono } from './iconos.js';
import { estado, guardar, refrescarEstudio } from './estado.js';
import { esc, reloj, colorAsignatura, aUrlArchivo } from './util.js';
import { abrirDialogo, avisar, exito } from './ui.js';

export const AMBIENTES = [
  ['lluvia', 'Lluvia', 'gota'], ['tormenta', 'Tormenta', 'nube'], ['olas', 'Olas del mar', 'respirar'], ['arroyo', 'Arroyo', 'hoja'],
  ['bosque', 'Bosque', 'hoja'], ['chimenea', 'Chimenea', 'llama'], ['cafeteria', 'Cafetería', 'copa'], ['marron', 'Ruido marrón', 'auriculares'],
  ['piano', 'Piano tranquilo', 'musica'], ['alfa', 'Ondas alfa', 'cerebro'],
];

// ============================================================ motor de sonido
class Sonido {
  constructor() { this.ctx = null; this.salida = null; this.nodos = []; this.temporizadores = []; this.actual = ''; this.audio = null; this.lista = []; this.pista = 0; }
  _iniciar() {
    if (this.ctx) return;
    this.ctx = new AudioContext({ latencyHint: 'playback' });
    // Si el dispositivo de audio falla (auriculares desconectados…), se rehace el contexto y se sigue sonando.
    this.ctx.onerror = () => this._rehacer();
    this.ctx.onstatechange = () => { if (this.ctx && this.ctx.state === 'interrupted') this.ctx.resume().catch(() => {}); };
    this.salida = this.ctx.createGain();
    this.salida.gain.value = 0;
    this.salida.connect(this.ctx.destination);
  }
  _rehacer() {
    const sonaba = this.actual, vol = this.vol ?? 35;
    try { this.ctx.close(); } catch {}
    this.ctx = null; this.nodos = []; this.temporizadores.forEach(clearTimeout); this.temporizadores = []; this.eco = null;
    this.actual = '';
    if (sonaba && sonaba !== 'mimusica') setTimeout(() => { try { this.tocar(sonaba, vol); } catch {} }, 800);
  }
  volumen(v) {
    this.vol = v;
    if (this.salida) this.salida.gain.setTargetAtTime(Math.pow(v / 100, 1.6) * 0.9, this.ctx.currentTime, 0.15);
    if (this.audio) this.audio.volume = v / 100;
  }
  _ruido(tipo = 'blanco', segundos = 4) {
    const c = this.ctx;
    const b = c.createBuffer(2, c.sampleRate * segundos, c.sampleRate);
    for (let canal = 0; canal < 2; canal++) {
      const d = b.getChannelData(canal);
      let ultimo = 0, b0 = 0, b1 = 0, b2 = 0;
      for (let i = 0; i < d.length; i++) {
        const w = Math.random() * 2 - 1;
        if (tipo === 'marron') { ultimo = (ultimo + 0.02 * w) / 1.02; d[i] = ultimo * 3.5; }
        else if (tipo === 'rosa') { b0 = 0.99765 * b0 + w * 0.099; b1 = 0.963 * b1 + w * 0.2965; b2 = 0.57 * b2 + w * 1.0526; d[i] = (b0 + b1 + b2 + w * 0.1848) * 0.11; }
        else d[i] = w * 0.5;
      }
    }
    const s = c.createBufferSource();
    s.buffer = b; s.loop = true;
    return s;
  }
  _filtro(tipo, f, q = 0.7) { const x = this.ctx.createBiquadFilter(); x.type = tipo; x.frequency.value = f; x.Q.value = q; return x; }
  _ganancia(v) { const g = this.ctx.createGain(); g.gain.value = v; return g; }
  _lfo(destino, frec, prof, base) {
    const o = this.ctx.createOscillator(); o.frequency.value = frec;
    const g = this._ganancia(prof); o.connect(g); g.connect(destino); destino.value = base; o.start(); this.nodos.push(o);
  }
  _cadena(...n) { for (let i = 0; i < n.length - 1; i++) n[i].connect(n[i + 1]); this.nodos.push(...n); return n[n.length - 1]; }
  _cada(fn, minimo, maximo) {
    const programar = () => { const t = setTimeout(() => { fn(); programar(); }, minimo + Math.random() * (maximo - minimo)); this.temporizadores.push(t); };
    programar();
  }
  _golpe({ frec = 2000, q = 8, dur = 0.05, vol = 0.2, tipo = 'bandpass' } = {}) {
    const c = this.ctx;
    const s = c.createBufferSource();
    const b = c.createBuffer(1, Math.floor(c.sampleRate * dur), c.sampleRate);
    const d = b.getChannelData(0);
    for (let i = 0; i < d.length; i++) d[i] = (Math.random() * 2 - 1) * Math.pow(1 - i / d.length, 3);
    s.buffer = b;
    const f = this._filtro(tipo, frec, q);
    const g = this._ganancia(vol);
    const p = c.createStereoPanner(); p.pan.value = Math.random() * 1.6 - 0.8;
    s.connect(f); f.connect(g); g.connect(p); p.connect(this.salida);
    s.start();
  }
  _nota(frec, cuando, dur, vol, tipo = 'sine') {
    const c = this.ctx;
    const o = c.createOscillator(); o.type = tipo; o.frequency.value = frec;
    const o2 = c.createOscillator(); o2.type = 'sine'; o2.frequency.value = frec * 2.01;
    const g = c.createGain(); g.gain.setValueAtTime(0, cuando); g.gain.linearRampToValueAtTime(vol, cuando + 0.02); g.gain.exponentialRampToValueAtTime(0.0001, cuando + dur);
    const g2 = c.createGain(); g2.gain.value = 0.18;
    o.connect(g); o2.connect(g2); g2.connect(g); g.connect(this.eco || this.salida);
    o.start(cuando); o2.start(cuando); o.stop(cuando + dur + 0.1); o2.stop(cuando + dur + 0.1);
  }
  _eco() {
    const c = this.ctx;
    const d = c.createDelay(1); d.delayTime.value = 0.33;
    const r = this._ganancia(0.35);
    const entrada = this._ganancia(1);
    entrada.connect(this.salida); entrada.connect(d); d.connect(r); r.connect(d); r.connect(this.salida);
    this.nodos.push(d, r, entrada);
    this.eco = entrada;
  }

  parar() {
    this.temporizadores.forEach(clearTimeout); this.temporizadores = [];
    for (const n of this.nodos) { try { n.stop?.(); } catch {} try { n.disconnect(); } catch {} }
    this.nodos = []; this.eco = null;
    if (this.audio) { this.audio.pause(); this.audio = null; }
    this.actual = '';
  }

  async tocar(nombre, volumen) {
    this.parar();
    if (!nombre) return;
    if (nombre === 'mimusica') { await this._miMusica(volumen); return; }
    this._iniciar();
    if (this.ctx.state === 'suspended') await this.ctx.resume();
    this.actual = nombre;
    const s = this.salida;
    if (nombre === 'lluvia' || nombre === 'tormenta') {
      const r = this._ruido('rosa');
      this._cadena(r, this._filtro('highpass', 500), this._filtro('lowpass', 7000), this._ganancia(0.9), s); r.start();
      const r2 = this._ruido('marron');
      this._cadena(r2, this._filtro('lowpass', 400), this._ganancia(0.5), s); r2.start();
      this._cada(() => this._golpe({ frec: 2500 + Math.random() * 3500, q: 3, dur: 0.03, vol: 0.12 }), 30, 140);
      if (nombre === 'tormenta') this._cada(() => this._trueno(), 9000, 22000);
    } else if (nombre === 'olas') {
      const r = this._ruido('rosa');
      const g = this._ganancia(0.5);
      const f = this._filtro('lowpass', 900);
      this._cadena(r, f, g, s); r.start();
      this._lfo(g.gain, 0.09, 0.42, 0.5);
      this._lfo(f.frequency, 0.09, 500, 900);
    } else if (nombre === 'arroyo') {
      const r = this._ruido('blanco');
      const f = this._filtro('bandpass', 1500, 0.8);
      this._cadena(r, f, this._ganancia(0.7), s); r.start();
      this._lfo(f.frequency, 0.7, 500, 1500);
      this._cada(() => this._golpe({ frec: 600 + Math.random() * 900, q: 15, dur: 0.08, vol: 0.18, tipo: 'bandpass' }), 60, 260);
    } else if (nombre === 'bosque') {
      const r = this._ruido('rosa');
      const f = this._filtro('bandpass', 600, 0.4);
      const g = this._ganancia(0.35);
      this._cadena(r, f, g, s); r.start();
      this._lfo(g.gain, 0.05, 0.2, 0.35);
      this._cada(() => this._pajaro(), 1500, 6000);
    } else if (nombre === 'chimenea') {
      const r = this._ruido('marron');
      this._cadena(r, this._filtro('lowpass', 500), this._ganancia(1), s); r.start();
      this._cada(() => this._golpe({ frec: 1200 + Math.random() * 3000, q: 1.5, dur: 0.012 + Math.random() * 0.02, vol: 0.35 + Math.random() * 0.4, tipo: 'highpass' }), 40, 600);
    } else if (nombre === 'cafeteria') {
      const r = this._ruido('rosa');
      const f = this._filtro('bandpass', 700, 0.9);
      const g = this._ganancia(0.9);
      this._cadena(r, f, g, s); r.start();
      this._lfo(f.frequency, 0.3, 250, 700);
      this._cada(() => this._golpe({ frec: 4000 + Math.random() * 2500, q: 30, dur: 0.15, vol: 0.06 }), 2500, 9000);
    } else if (nombre === 'marron') {
      const r = this._ruido('marron');
      this._cadena(r, this._filtro('lowpass', 1200), this._ganancia(1.1), s); r.start();
    } else if (nombre === 'piano') {
      this._eco();
      const escala = [261.63, 293.66, 329.63, 392, 440, 523.25, 587.33, 659.25];
      const acordes = [[0, 2, 4], [3, 5, 7], [1, 3, 5], [2, 4, 6]];
      let k = 0;
      const frase = () => {
        const t = this.ctx.currentTime + 0.05;
        const a = acordes[k++ % acordes.length];
        a.forEach((n) => this._nota(escala[n] / 2, t, 4, 0.05, 'triangle'));
        for (let i = 0; i < 4; i++) if (Math.random() < 0.75) this._nota(escala[Math.floor(Math.random() * escala.length)], t + i * 0.9 + Math.random() * 0.2, 2.4, 0.07, 'sine');
      };
      frase();
      const ciclo = () => { const t = setTimeout(() => { frase(); ciclo(); }, 3600); this.temporizadores.push(t); };
      ciclo();
    } else if (nombre === 'alfa') {
      const c = this.ctx;
      const mezcla = c.createChannelMerger(2);
      const izq = c.createOscillator(); izq.frequency.value = 200;
      const der = c.createOscillator(); der.frequency.value = 210;
      const gi = this._ganancia(0.18), gd = this._ganancia(0.18);
      izq.connect(gi); der.connect(gd); gi.connect(mezcla, 0, 0); gd.connect(mezcla, 0, 1); mezcla.connect(s);
      izq.start(); der.start();
      this.nodos.push(izq, der, gi, gd, mezcla);
      const pad = this._ruido('rosa');
      this._cadena(pad, this._filtro('lowpass', 300), this._ganancia(0.25), s); pad.start();
    }
    this.volumen(volumen);
  }
  _trueno() {
    const c = this.ctx;
    const r = this._ruido('marron', 6);
    const f = this._filtro('lowpass', 180);
    const g = c.createGain();
    const t = c.currentTime;
    g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(1.6, t + 0.3 + Math.random() * 0.5); g.gain.exponentialRampToValueAtTime(0.001, t + 5);
    r.connect(f); f.connect(g); g.connect(this.salida);
    r.start(); r.stop(t + 5.5);
  }
  _pajaro() {
    const c = this.ctx;
    const t = c.currentTime;
    const base = 2200 + Math.random() * 2200;
    const notas = 2 + Math.floor(Math.random() * 5);
    const p = c.createStereoPanner(); p.pan.value = Math.random() * 1.6 - 0.8; p.connect(this.salida);
    for (let i = 0; i < notas; i++) {
      const o = c.createOscillator(); const g = c.createGain();
      const t0 = t + i * (0.09 + Math.random() * 0.06);
      o.frequency.setValueAtTime(base * (1 + Math.random() * 0.2), t0);
      o.frequency.exponentialRampToValueAtTime(base * (0.7 + Math.random() * 0.6), t0 + 0.07);
      g.gain.setValueAtTime(0, t0); g.gain.linearRampToValueAtTime(0.05, t0 + 0.01); g.gain.exponentialRampToValueAtTime(0.0001, t0 + 0.08);
      o.connect(g); g.connect(p); o.start(t0); o.stop(t0 + 0.1);
    }
  }
  async _miMusica(volumen) {
    const { archivos } = await window.uni.musica.lista();
    if (!archivos.length) { avisar('Pon tus canciones (MP3, WAV, OGG…) en la carpeta Musica del programa.', { accion: 'Abrir carpeta', alPulsar: () => window.uni.sistema.carpeta('musica') }); return; }
    this.lista = archivos.sort(() => Math.random() - 0.5);
    this.pista = 0;
    this.actual = 'mimusica';
    const siguiente = () => {
      if (this.actual !== 'mimusica') return;
      this.audio = new Audio(aUrlArchivo(this.lista[this.pista % this.lista.length]));
      this.audio.volume = volumen / 100;
      this.audio.onended = () => { this.pista++; siguiente(); };
      this.audio.onerror = () => { this.pista++; if (this.pista < this.lista.length * 2) siguiente(); };
      this.audio.play().catch(() => {});
    };
    siguiente();
  }
  campana() {
    this._iniciar();
    const c = this.ctx;
    const t = c.currentTime + 0.02;
    const g = c.createGain(); g.gain.value = 0.25; g.connect(c.destination);
    [880, 1318.5, 1760].forEach((f, i) => {
      const o = c.createOscillator(); const e = c.createGain();
      o.frequency.value = f;
      e.gain.setValueAtTime(0, t + i * 0.18); e.gain.linearRampToValueAtTime(0.5 / (i + 1), t + i * 0.18 + 0.01); e.gain.exponentialRampToValueAtTime(0.0001, t + i * 0.18 + 2.2);
      o.connect(e); e.connect(g); o.start(t + i * 0.18); o.stop(t + i * 0.18 + 2.4);
    });
  }
}

// ============================================================= concentración
export class Concentracion {
  constructor() {
    this.sonido = new Sonido();
    this.fase = 'inactivo'; // inactivo | trabajo | descanso
    this.pausado = false;
    this.restante = 0;
    this.total = 0;
    this.trabajado = 0;
    this.codigo = '';
    this.intervalo = null;
    this.enEnfoque = false;
    this.dock = null;
    this.efecto = null;
  }
  iniciar() {
    window.uniConcentrando = () => this.fase === 'trabajo' && !this.pausado;
    this.codigo = localStorage.getItem('concentracion.codigo') || '';
    const amb = estado.curso.ajustes.ambiente;
    this.ambiente = amb || '';
  }
  get aj() { return estado.curso.ajustes; }

  montarDock(caja) {
    this.dock = caja;
    this.pintarDock();
  }
  pintarDock() {
    const caja = this.dock;
    if (!caja || !caja.isConnected) return;
    const compacta = !!this.aj.barraCompacta;
    const activo = this.fase !== 'inactivo';
    const p = activo ? (1 - this.restante / this.total) * 100 : 0;
    const asig = estado.curso.asignaturas.find((a) => a.codigo === this.codigo);
    const sonando = !!this.sonido.actual;
    caja.className = `dock tarjeta ${activo ? 'activo' : ''} ${this.fase}`;
    if (compacta) {
      caja.innerHTML = `<button class="dock-boton" data-d="alternar" data-consejo="${activo ? (this.pausado ? 'Reanudar' : 'Pausar') : 'Empezar pomodoro (Ctrl+P)'}"><span class="anillo" style="--p:${p};--t:40px;--c:${this.fase === 'descanso' ? 'var(--verde)' : 'var(--acento)'}"><span>${icono(activo && !this.pausado ? 'pausa' : 'temporizador')}</span></span></button>
        <button class="dock-boton ${sonando ? 'sonando' : ''}" data-d="musica" data-consejo="Música (Ctrl+M)">${icono('musica')}</button>`;
    } else {
      caja.innerHTML = `<div class="fila" style="gap:10px">
          <span class="anillo" style="--p:${p};--t:46px;--c:${this.fase === 'descanso' ? 'var(--verde)' : 'var(--acento)'}"><span class="peq-txt">${icono(this.fase === 'descanso' ? 'respirar' : 'temporizador')}</span></span>
          <div class="dock-texto" style="min-width:0;flex:1"><b class="num dock-reloj">${activo ? reloj(this.restante) : `${this.aj.pomodoro}:00`}</b><span class="muy-tenue peq-txt recorte">${activo ? (this.fase === 'descanso' ? 'Descanso' : esc(asig ? asig.codigo || asig.nombre : 'Concentración')) + (this.pausado ? ' · pausa' : '') : 'Pomodoro'}</span></div>
          <button class="btn icono peq ${activo && !this.pausado ? '' : 'primario'}" data-d="alternar" aria-label="${activo && !this.pausado ? 'Pausar' : 'Empezar'}">${icono(activo && !this.pausado ? 'pausa' : 'play')}</button>
        </div>
        <div class="fila dock-acciones">
          <button class="btn peq fantasma ${sonando ? 'sonando' : ''}" data-d="musica">${icono('musica')}<span class="dock-texto recorte">${sonando ? esc((AMBIENTES.find((a) => a[0] === this.sonido.actual) || ['', 'Mi música'])[1]) : 'Música'}</span></button>
          <button class="btn icono peq fantasma" data-d="enfoque" data-consejo="Modo enfoque (F9)">${icono('ojo')}</button>
          ${activo ? `<button class="btn icono peq fantasma" data-d="parar" data-consejo="Terminar">${icono('stop')}</button>` : ''}
        </div>`;
    }
    caja.onclick = (e) => {
      const b = e.target.closest('[data-d]');
      if (!b) return;
      if (b.dataset.d === 'alternar') this.alternar();
      if (b.dataset.d === 'musica') this.abrirMusica();
      if (b.dataset.d === 'enfoque') this.enfoque();
      if (b.dataset.d === 'parar') this.parar(true);
    };
  }
  _actualizarReloj() {
    if (!this.dock || !this.dock.isConnected) return;
    const r = this.dock.querySelector('.dock-reloj');
    const an = this.dock.querySelector('.anillo');
    if (r) r.textContent = reloj(this.restante);
    if (an) an.style.setProperty('--p', (1 - this.restante / this.total) * 100);
    const grande = document.querySelector('.enfoque-reloj b');
    if (grande) grande.textContent = reloj(this.restante);
    document.title = this.fase === 'inactivo' ? 'Universalis' : `${reloj(this.restante)} · ${this.fase === 'descanso' ? 'Descanso' : 'Concentración'}`;
  }

  alternar() {
    if (this.fase === 'inactivo') { this.elegirYEmpezar(); return; }
    this.pausado = !this.pausado;
    this.pintarDock();
  }
  elegirYEmpezar() {
    const asig = estado.curso.asignaturas.filter((a) => a.codigo);
    if (!asig.length) { this.empezar(''); return; }
    const d = abrirDialogo({
      titulo: '¿Qué vas a estudiar?', icono: 'temporizador',
      cuerpo: `<p class="tenue" style="margin-bottom:12px">${this.aj.pomodoro} minutos de concentración y ${this.aj.descanso} de descanso. El tiempo se suma a la asignatura que elijas.</p>
        <div class="rejilla r2" style="gap:8px">${asig.map((a, i) => `<button class="item-asig ${a.codigo === this.codigo ? 'activo' : ''}" data-c="${esc(a.codigo)}" style="--c:${colorAsignatura(a, i)}"><span class="insignia-asig peq">${esc((a.codigo || a.nombre).slice(0, 3).toUpperCase())}</span><span class="ia-txt"><b>${esc(a.nombre)}</b><span>${esc(a.codigo)}</span></span></button>`).join('')}</div>`,
      pie: `<button class="btn" data-c="">Sin asignatura</button>`,
    });
    d.caja.querySelectorAll('[data-c]').forEach((b) => b.onclick = () => { d.cerrar(); this.empezar(b.dataset.c); });
  }
  empezar(codigo, fase = 'trabajo') {
    this.codigo = codigo;
    localStorage.setItem('concentracion.codigo', codigo);
    this.fase = fase;
    this.pausado = false;
    this.total = this.restante = (fase === 'trabajo' ? this.aj.pomodoro : this.aj.descanso) * 60;
    this.trabajado = 0;
    clearInterval(this.intervalo);
    let ultimo = Date.now();
    this.intervalo = setInterval(() => {
      const ahora = Date.now();
      const dt = (ahora - ultimo) / 1000;
      ultimo = ahora;
      if (this.pausado) return;
      this.restante = Math.max(0, this.restante - dt);
      if (this.fase === 'trabajo') this.trabajado += dt;
      this._actualizarReloj();
      if (this.restante <= 0) this._fin();
    }, 500);
    if (fase === 'trabajo' && this.aj.musicaAlConcentrarse && !this.sonido.actual) this.sonido.tocar(this.ambiente || 'lluvia', this.aj.volumen ?? 35);
    if (fase === 'trabajo') avisar(`¡A por ello! ${this.aj.pomodoro} minutos de concentración.`, { duracion: 2200 });
    this.pintarDock();
  }
  async _registrar() {
    const minutos = Math.floor(this.trabajado / 60);
    this.trabajado = 0;
    if (minutos >= 1 && this.codigo) {
      try { await window.uni.curso.registrar(this.codigo, minutos, 'pomodoro'); await refrescarEstudio(); } catch {}
    }
    return minutos;
  }
  async _fin() {
    clearInterval(this.intervalo);
    if (this.aj.campana) this.sonido.campana();
    if (this.fase === 'trabajo') {
      const m = await this._registrar();
      new Notification('Universalis', { body: `¡Pomodoro terminado! ${m} minutos de estudio. Toca descansar.`, silent: true });
      exito(`¡Bien hecho! ${m} minutos de concentración. Ahora, ${this.aj.descanso} minutos de descanso.`);
      this.empezar(this.codigo, 'descanso');
      if (this.aj.respiracion) this.respiracion();
    } else {
      new Notification('Universalis', { body: 'Se acabó el descanso. ¿Otro pomodoro?', silent: true });
      this.fase = 'inactivo';
      document.title = 'Universalis';
      document.querySelector('.respiracion')?.remove();
      avisar('Se acabó el descanso.', { accion: 'Otro pomodoro', alPulsar: () => this.empezar(this.codigo), duracion: 10000 });
      this.pintarDock();
    }
  }
  async parar(preguntarRegistro = false) {
    clearInterval(this.intervalo);
    const m = this.fase === 'trabajo' ? await this._registrar() : 0;
    if (preguntarRegistro && m) avisar(`He sumado ${m} minutos de estudio.`, { tipo: 'exito' });
    this.fase = 'inactivo';
    this.pausado = false;
    document.title = 'Universalis';
    document.querySelector('.respiracion')?.remove();
    this.pintarDock();
  }

  respiracion() {
    document.querySelector('.respiracion')?.remove();
    const capa = document.createElement('div');
    capa.className = 'respiracion';
    capa.innerHTML = `<div class="resp-circulo"><span id="resp-texto">Inspira</span></div><p class="tenue">Respira conmigo: 4 segundos dentro, 2 aguantando, 6 fuera.</p><button class="btn" data-x>Cerrar</button>`;
    document.body.appendChild(capa);
    const texto = capa.querySelector('#resp-texto');
    const circulo = capa.querySelector('.resp-circulo');
    let vivo = true;
    const ciclo = async () => {
      while (vivo && capa.isConnected) {
        texto.textContent = 'Inspira'; circulo.className = 'resp-circulo dentro'; await new Promise((r) => setTimeout(r, 4000));
        if (!capa.isConnected) break;
        texto.textContent = 'Aguanta'; circulo.className = 'resp-circulo aguanta'; await new Promise((r) => setTimeout(r, 2000));
        if (!capa.isConnected) break;
        texto.textContent = 'Suelta'; circulo.className = 'resp-circulo fuera'; await new Promise((r) => setTimeout(r, 6000));
      }
    };
    ciclo();
    capa.querySelector('[data-x]').onclick = () => { vivo = false; capa.remove(); };
  }

  abrirMusica() {
    const vol = this.aj.volumen ?? 35;
    const d = abrirDialogo({
      titulo: 'Música para estudiar', icono: 'musica', clase: 'ancho',
      cuerpo: `<div class="rejilla ambientes">${[...AMBIENTES, ['mimusica', 'Mi música', 'carpeta']].map(([id, n, ic]) => `<button class="ambiente ${this.sonido.actual === id ? 'activo' : ''}" data-amb="${id}"><span class="icono-burbuja">${icono(ic)}</span><b>${n}</b>${this.sonido.actual === id ? '<span class="ondas"><i></i><i></i><i></i></span>' : ''}</button>`).join('')}</div>
        <div class="fila" style="gap:14px;margin-top:18px">${icono('volumen')}<input type="range" id="vol" min="0" max="100" value="${vol}" style="--v:${vol}%;flex:1"><span class="num tenue" id="vol-n" style="width:40px">${vol}%</span></div>
        <label class="fila peq-txt tenue" style="gap:8px;margin-top:14px"><span class="interruptor"><input type="checkbox" id="auto-musica" ${this.aj.musicaAlConcentrarse ? 'checked' : ''}><i></i></span>Empezar sola al iniciar un pomodoro</label>
        <p class="muy-tenue peq-txt" style="margin-top:10px">Todos los ambientes se generan en tu ordenador: no necesitan internet.</p>`,
      pie: `<button class="btn" data-parar ${this.sonido.actual ? '' : 'disabled'}>${icono('stop')}Parar</button><button class="btn primario" data-cerrar>Listo</button>`,
    });
    const repintar = () => {
      d.caja.querySelectorAll('.ambiente').forEach((b) => {
        const activo = b.dataset.amb === this.sonido.actual;
        b.classList.toggle('activo', activo);
        b.querySelector('.ondas')?.remove();
        if (activo) b.insertAdjacentHTML('beforeend', '<span class="ondas"><i></i><i></i><i></i></span>');
      });
      d.caja.querySelector('[data-parar]').disabled = !this.sonido.actual;
      this.pintarDock();
    };
    d.caja.querySelectorAll('[data-amb]').forEach((b) => b.onclick = async () => {
      const id = b.dataset.amb;
      if (this.sonido.actual === id) this.sonido.parar();
      else { await this.sonido.tocar(id, this.aj.volumen ?? 35); this.ambiente = id; this.aj.ambiente = id; guardar('ambiente'); }
      repintar();
      if (this.enEnfoque) this._efectos();
    });
    const v = d.caja.querySelector('#vol');
    v.oninput = () => { this.aj.volumen = +v.value; v.style.setProperty('--v', `${v.value}%`); d.caja.querySelector('#vol-n').textContent = `${v.value}%`; this.sonido.volumen(+v.value); };
    v.onchange = () => guardar('volumen');
    d.caja.querySelector('#auto-musica').onchange = (e) => { this.aj.musicaAlConcentrarse = e.target.checked; guardar('musica'); };
    d.caja.querySelector('[data-parar]').onclick = () => { this.sonido.parar(); repintar(); };
  }

  enfoque(valor) {
    this.enEnfoque = valor === undefined ? !this.enEnfoque : !!valor;
    document.documentElement.classList.toggle('modo-enfoque', this.enEnfoque);
    document.querySelector('.enfoque-capa')?.remove();
    this.efecto?.parar();
    this.efecto = null;
    if (!this.enEnfoque) return;
    const capa = document.createElement('div');
    capa.className = 'enfoque-capa';
    capa.innerHTML = `<canvas class="enfoque-efecto"></canvas><div class="enfoque-reloj tarjeta flotante cristal"><b class="num">${this.fase === 'inactivo' ? `${this.aj.pomodoro}:00` : reloj(this.restante)}</b><button class="btn icono peq fantasma" data-e="alternar">${icono(this.fase !== 'inactivo' && !this.pausado ? 'pausa' : 'play')}</button><button class="btn icono peq fantasma" data-e="musica">${icono('musica')}</button><button class="btn peq fantasma" data-e="salir">Salir <kbd>Esc</kbd></button></div>`;
    document.body.appendChild(capa);
    capa.onclick = (e) => {
      const b = e.target.closest('[data-e]');
      if (!b) return;
      if (b.dataset.e === 'salir') this.enfoque(false);
      if (b.dataset.e === 'musica') this.abrirMusica();
      if (b.dataset.e === 'alternar') { this.alternar(); b.innerHTML = icono(this.fase !== 'inactivo' && !this.pausado ? 'pausa' : 'play'); }
    };
    avisar('Modo enfoque: solo tú y tus apuntes. Esc para salir.', { duracion: 2500 });
    this._efectos();
  }

  _efectos() {
    this.efecto?.parar();
    this.efecto = null;
    const lienzo = document.querySelector('.enfoque-efecto');
    if (!lienzo || !this.aj.efectosAmbiente || !this.aj.animaciones) return;
    const tipo = ['lluvia', 'tormenta', 'arroyo'].includes(this.sonido.actual) ? 'lluvia' : ['chimenea', 'bosque'].includes(this.sonido.actual) ? 'luciernagas' : this.sonido.actual === 'piano' || this.sonido.actual === 'alfa' ? 'nieve' : null;
    if (!tipo) return;
    const c = lienzo.getContext('2d');
    let vivo = true;
    const ajustar = () => { lienzo.width = innerWidth; lienzo.height = innerHeight; };
    ajustar();
    const n = tipo === 'lluvia' ? 140 : tipo === 'nieve' ? 90 : 35;
    const p = Array.from({ length: n }, () => ({ x: Math.random() * innerWidth, y: Math.random() * innerHeight, v: 0.4 + Math.random(), f: Math.random() * 6.28 }));
    const oscuro = document.documentElement.dataset.tema === 'oscuro';
    const paso = () => {
      if (!vivo || !lienzo.isConnected) return;
      c.clearRect(0, 0, lienzo.width, lienzo.height);
      for (const q of p) {
        if (tipo === 'lluvia') {
          q.y += 9 * q.v; q.x -= 1.2;
          if (q.y > lienzo.height) { q.y = -20; q.x = Math.random() * lienzo.width + 100; }
          c.strokeStyle = oscuro ? 'rgba(170,190,255,.22)' : 'rgba(70,90,140,.18)'; c.lineWidth = 1;
          c.beginPath(); c.moveTo(q.x, q.y); c.lineTo(q.x + 2.4, q.y - 14 * q.v); c.stroke();
        } else if (tipo === 'nieve') {
          q.y += 0.6 * q.v; q.f += 0.01; q.x += Math.sin(q.f) * 0.4;
          if (q.y > lienzo.height) { q.y = -5; q.x = Math.random() * lienzo.width; }
          c.fillStyle = oscuro ? 'rgba(255,255,255,.5)' : 'rgba(120,130,160,.35)';
          c.beginPath(); c.arc(q.x, q.y, 1.2 + q.v * 1.4, 0, 6.28); c.fill();
        } else {
          q.f += 0.02; q.x += Math.cos(q.f * 0.7) * 0.5; q.y += Math.sin(q.f) * 0.4 - 0.1;
          if (q.y < -10) q.y = lienzo.height + 10;
          const a = 0.35 + 0.35 * Math.sin(q.f * 2);
          const g = c.createRadialGradient(q.x, q.y, 0, q.x, q.y, 10);
          g.addColorStop(0, `rgba(255,214,120,${a})`); g.addColorStop(1, 'rgba(255,214,120,0)');
          c.fillStyle = g; c.beginPath(); c.arc(q.x, q.y, 10, 0, 6.28); c.fill();
        }
      }
      requestAnimationFrame(paso);
    };
    requestAnimationFrame(paso);
    window.addEventListener('resize', ajustar);
    this.efecto = { parar: () => { vivo = false; window.removeEventListener('resize', ajustar); } };
  }
}
