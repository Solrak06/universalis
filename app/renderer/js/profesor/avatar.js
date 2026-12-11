// El profesor: ilustración SVG animada (parpadea, piensa, habla, se alegra) o el retrato clásico.
import { estado } from '../estado.js';

const SVG = `<svg viewBox="0 0 200 200" class="avatar-svg" aria-hidden="true">
  <defs>
    <radialGradient id="av-fondo" cx="35%" cy="25%" r="85%"><stop offset="0" stop-color="var(--av-a)"/><stop offset="1" stop-color="var(--av-b)"/></radialGradient>
    <clipPath id="av-recorte"><circle cx="100" cy="100" r="98"/></clipPath>
    <linearGradient id="av-chaqueta" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#3d4f74"/><stop offset="1" stop-color="#2a3753"/></linearGradient>
  </defs>
  <circle cx="100" cy="100" r="98" fill="url(#av-fondo)"/>
  <g clip-path="url(#av-recorte)">
    <g class="av-cuerpo">
      <path d="M34 204 C36 164 64 147 100 147 C136 147 164 164 166 204Z" fill="url(#av-chaqueta)"/>
      <path d="M82 148 L100 182 L118 148Z" fill="#f4f1ea"/>
      <path d="M82 148 L94 168 L88 150Z M118 148 L106 168 L112 150Z" fill="#dcd6ca"/>
      <path d="M66 156 L84 150 L96 186 L78 200Z M134 156 L116 150 L104 186 L122 200Z" fill="#33446a" opacity=".9"/>
      <circle cx="91" cy="176" r="1.8" fill="#c8cede" opacity=".7"/><circle cx="109" cy="176" r="1.8" fill="#c8cede" opacity=".7"/>
      <rect x="88" y="124" width="24" height="28" rx="10" fill="#dca883"/>
      <g class="av-pajarita"><path d="M100 155 L86 147 Q84 155 86 163Z M100 155 L114 147 Q116 155 114 163Z" fill="var(--acento)"/><circle cx="100" cy="155" r="4" fill="color-mix(in oklab, var(--acento) 70%, #000)"/></g>
    </g>
    <g class="av-cabeza">
      <ellipse cx="62" cy="96" rx="8" ry="10" fill="#e9b892"/><ellipse cx="138" cy="96" rx="8" ry="10" fill="#e9b892"/>
      <ellipse cx="100" cy="92" rx="38" ry="44" fill="#f2c6a0"/>
      <ellipse cx="80" cy="106" rx="7" ry="4.5" fill="#ff8a7a" opacity=".22"/><ellipse cx="120" cy="106" rx="7" ry="4.5" fill="#ff8a7a" opacity=".22"/>
      <path d="M62 104 C64 130 80 142 100 142 C120 142 136 130 138 104 C134 116 126 121 117 120 C110 115 90 115 83 120 C74 121 66 116 62 104Z" fill="#b8bec8"/>
      <path d="M85 113 C91 108.5 109 108.5 115 113 C109 116 91 116 85 113Z" fill="#a7aeba"/>
      <g class="av-boca">
        <path class="av-boca-normal" d="M92.5 120.2 Q100 126.4 107.5 120.2 Q100 123.6 92.5 120.2Z" fill="#7a3b33"/>
        <path class="av-boca-sonrisa" d="M90 119 Q100 130 110 119 Q100 124 90 119Z" fill="#7a3b33"/>
      </g>
      <path d="M58 92 C55 60 76 42 100 42 C125 42 145 60 142 92 C139 79 133 70 124 65 C113 72 90 74 74 67 C67 73 61 82 58 92Z" fill="#b8bec8"/>
      <path d="M74 67 C88 72 110 72 124 65 C118 56 108 52 98 53 C88 54 80 58 74 67Z" fill="#cdd2da"/>
      <path class="av-ceja av-ceja-i" d="M73 76 Q83 70.5 93 75" stroke="#8f97a4" stroke-width="4" fill="none" stroke-linecap="round"/>
      <path class="av-ceja av-ceja-d" d="M107 75 Q117 70.5 127 76" stroke="#8f97a4" stroke-width="4" fill="none" stroke-linecap="round"/>
      <g class="av-ojos">
        <g class="av-ojos-abiertos"><circle cx="84" cy="92" r="3.4" fill="#23262f"/><circle cx="116" cy="92" r="3.4" fill="#23262f"/><circle cx="85.3" cy="90.6" r="1.1" fill="#fff"/><circle cx="117.3" cy="90.6" r="1.1" fill="#fff"/></g>
        <g class="av-ojos-felices"><path d="M79 93 Q84 88 89 93" stroke="#23262f" stroke-width="2.6" fill="none" stroke-linecap="round"/><path d="M111 93 Q116 88 121 93" stroke="#23262f" stroke-width="2.6" fill="none" stroke-linecap="round"/></g>
      </g>
      <path d="M100 95 Q95.5 105 99 108 Q102.5 109 105 106.5" stroke="#d29a74" stroke-width="2.4" fill="none" stroke-linecap="round"/>
      <g class="av-gafas" fill="none" stroke="#2b2f3a" stroke-width="2.8">
        <circle cx="84" cy="92" r="11.5" fill="rgba(255,255,255,.12)"/><circle cx="116" cy="92" r="11.5" fill="rgba(255,255,255,.12)"/>
        <path d="M95.5 91 Q100 87.5 104.5 91"/><path d="M72.5 90 L63 87M127.5 90 L137 87"/>
      </g>
    </g>
  </g>
  <g class="av-piensa"><circle cx="160" cy="44" r="15" fill="var(--panel)" stroke="var(--linea-2)"/><circle cx="141" cy="64" r="4" fill="var(--panel)" stroke="var(--linea-2)"/>
    <circle class="p1" cx="153" cy="44" r="2.6" fill="var(--acento)"/><circle class="p2" cx="160" cy="44" r="2.6" fill="var(--acento)"/><circle class="p3" cx="167" cy="44" r="2.6" fill="var(--acento)"/></g>
</svg>`;

export class Avatar {
  constructor(tam = 96) {
    this.el = document.createElement('div');
    this.el.className = 'avatar';
    this.el.style.setProperty('--tam', `${tam}px`);
    this.clasico = estado.curso.ajustes.avatar === 'clasico';
    this.el.innerHTML = this.clasico ? '<img src="../../assets/profesor.png" alt="" draggable="false"><span class="av-onda"></span>' : SVG;
    this.estadoActual = 'reposo';
    this.temporal = null;
    this._parpadeo();
  }
  _parpadeo() {
    if (this.clasico) return;
    const siguiente = () => {
      this.parpadeoT = setTimeout(() => {
        if (!this.el.isConnected) return;
        this.el.classList.add('parpadea');
        setTimeout(() => this.el.classList.remove('parpadea'), 160);
        siguiente();
      }, 2600 + Math.random() * 3200);
    };
    siguiente();
  }
  poner(estadoNuevo, duracion = 0) {
    clearTimeout(this.temporal);
    this.el.classList.remove('reposo', 'pensando', 'hablando', 'contento', 'animando');
    this.el.classList.add(estadoNuevo);
    this.estadoActual = estadoNuevo;
    if (duracion) this.temporal = setTimeout(() => this.poner('reposo'), duracion);
  }
  destruir() { clearTimeout(this.parpadeoT); clearTimeout(this.temporal); }
}

export function bocadillo(texto, { clase = '' } = {}) {
  return `<div class="bocadillo ${clase}">${texto}</div>`;
}
