// Telefono.cpp - Universalis en el movil: lo de hoy, estudiar con tests y tarjetas del Profesor, y subir apuntes con la
// camara. El QR y el servidor son los de lis/Movil.cpp; aqui solo esta lo que se ofrece y quien contesta.
#include "PanelUi.hpp"

#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <set>
#include <thread>

#include "Expediente.hpp"
#include "Movil.hpp"
#include "ProfesorMotor.hpp"
#include "Rutas.hpp"

namespace panel {
namespace {

// ================================================================= Profesor
// Uno solo para el telefono, que se enciende la primera vez que se estudia. Su buzon vive en un hilo propio: las
// peticiones esperan la respuesta sin parar la ventana.
// Lo que contesta el Profesor lleva la ruta de cada archivo en este ordenador: al movil no le hace falta
void sinRutas(js::Valor& v) {
    if (v.esObjeto()) {
        if (v.contiene("archivo")) v["archivo"] = "";
        for (const std::string& k : v.claves()) sinRutas(v[k]);
    } else if (v.esArray()) {
        js::Valor limpio = js::Valor::array();
        const js::Valor& c = v;
        for (std::size_t i = 0; i < c.tam(); ++i) {
            js::Valor x = c[i];
            sinRutas(x);
            limpio.agregar(x);
        }
        v = limpio;
    }
}

std::string sinPuntos(std::string t, const std::string& vacio) {  // ni «..» delante ni punto al final: Windows no los quiere
    while (!t.empty() && (t[0] == '.' || t[0] == ' ')) t.erase(0, 1);
    while (!t.empty() && (t.back() == '.' || t.back() == ' ')) t.pop_back();
    return t.empty() ? vacio : t;
}

class ProfesorFuera {
public:
    ~ProfesorFuera() { cerrar(); }
    // Abre la asignatura si hace falta y manda la orden. Devuelve lo que contesta, o un error.
    js::Valor pedir(const std::string& codigo, const std::string& nombre, const std::string& temario, js::Valor orden) {
        std::lock_guard<std::mutex> uno(turno_);
        std::string error;
        if (!vivo() && !arrancar(error)) return errorMovil(error);
        if (codigo != abierta_) {
            js::Valor hola = js::Valor::objeto();
            hola["cmd"] = "hola", hola["codigo"] = codigo, hola["nombre"] = nombre, hola["temario"] = temario;
            const js::Valor r = mandar(hola, 90000);
            if (r.contiene("error")) return r;
            abierta_ = codigo;
            js::Valor reserva = js::Valor::objeto();  // desde el movil, sin preparar preguntas de IA por detras
            reserva["cmd"] = "reserva", reserva["activa"] = false;
            mandar(reserva, 10000);
        }
        return mandar(orden, 45000);
    }
    void cerrar() {
        if (buzon_) PostMessageW(buzon_, WM_CLOSE, 0, 0);
        if (hilo_.joinable()) hilo_.join();
        buzon_ = NULL;
        abierta_.clear();
    }

private:
    enum { WM_LINEA = WM_APP + 1 };
    bool vivo() const { return buzon_ && !muerto_; }

    bool arrancar(std::string& error) {
        cerrar();
        std::wstring e;
        bool listo = false;
        muerto_ = false;
        hilo_ = std::thread([this, &e, &listo] {
            WNDCLASSW c;
            ZeroMemory(&c, sizeof(c));
            c.lpfnWndProc = proc;
            c.hInstance = GetModuleHandleW(NULL);
            c.lpszClassName = L"UniversalisProfesorFuera";
            RegisterClassW(&c);
            const HWND w = CreateWindowExW(0, c.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, c.hInstance, NULL);
            if (w) SetWindowLongPtrW(w, GWLP_USERDATA, (LONG_PTR)this);
            profesor::Motor motor;
            const bool bien = w && motor.arrancar(w, WM_LINEA, e);
            {
                std::lock_guard<std::mutex> l(candado_);
                buzon_ = bien ? w : NULL;
                motor_ = &motor;
                listo = true;
            }
            hay_.notify_all();
            MSG m;
            while (bien && GetMessageW(&m, NULL, 0, 0) > 0) DispatchMessageW(&m);
            {
                std::lock_guard<std::mutex> l(candado_);
                motor_ = NULL;
                muerto_ = true;
            }
            motor.detener();
            if (!bien && w) DestroyWindow(w);
        });
        std::unique_lock<std::mutex> l(candado_);
        hay_.wait(l, [&] { return listo; });
        if (buzon_) return true;
        error = e.empty() ? "No se ha podido encender el Profesor." : gui::aUtf8(e);
        return false;
    }

    js::Valor mandar(const js::Valor& orden, int espera) {
        std::unique_lock<std::mutex> l(candado_);
        const int id = motor_ ? motor_->enviar(orden) : 0;
        if (!id) return errorMovil("El Profesor se ha cerrado. Prueba otra vez.");
        const bool llego = hay_.wait_for(l, std::chrono::milliseconds(espera), [&] { return muerto_ || llegado_.count(id); });
        if (!llego || !llegado_.count(id)) return errorMovil("El Profesor está tardando demasiado. Prueba otra vez en un momento.");
        js::Valor r = llegado_[id];
        sinRutas(r);
        llegado_.clear();
        return r["ok"].comoBool() ? r : errorMovil(r["mensaje"].comoCadena("El Profesor no ha podido."));
    }

    static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
        ProfesorFuera* yo = (ProfesorFuera*)GetWindowLongPtrW(w, GWLP_USERDATA);
        if (m == WM_LINEA && yo) {
            const std::unique_ptr<std::string> t((std::string*)lp);
            js::Valor v;
            std::string error;
            std::lock_guard<std::mutex> l(yo->candado_);
            if (wp == 1) yo->muerto_ = true;
            else if (t && js::Valor::parsear(*t, v, error) && v.contiene("id") && !v.contiene("evento")) yo->llegado_[v["id"].comoEntero()] = v;
            yo->hay_.notify_all();
            return 0;
        }
        if (m == WM_CLOSE) return DestroyWindow(w), 0;
        if (m == WM_DESTROY) return PostQuitMessage(0), 0;
        return DefWindowProcW(w, m, wp, lp);
    }

    std::mutex turno_, candado_;
    std::condition_variable hay_;
    std::thread hilo_;
    profesor::Motor* motor_ = NULL;
    HWND buzon_ = NULL;
    bool muerto_ = true;
    std::string abierta_;
    std::map<int, js::Valor> llegado_;
};
ProfesorFuera g_profesor;

// ==================================================================== datos
// Nombre y temario de cada asignatura, para el hilo del Profesor: el curso solo lo toca el de la ventana
std::mutex g_candadoTemarios;
std::map<std::string, std::pair<std::string, std::string> > g_temarios;

std::string u8(const std::wstring& t) { return gui::aUtf8(t); }
std::string hexDe(std::size_t i) {
    const COLORREF c = colorDe(i);
    char b[8];
    std::snprintf(b, sizeof(b), "#%02x%02x%02x", GetRValue(c), GetGValue(c), GetBValue(c));
    return b;
}
std::string colorCodigo(const std::string& codigo) {
    const Curso& c = app::curso();
    for (std::size_t i = 0; i < c.asignaturas.size(); ++i)
        if (c.asignaturas[i].codigo == codigo) return hexDe(i);
    return "";
}
js::Valor bien() { return js::Valor::objeto(); }

js::Valor deHoy() {
    const Curso& c = app::curso();
    const Fecha ahora = Fecha::hoy(), hoy = plan::soloDia(ahora);
    js::Valor r = js::Valor::objeto(), dia = js::Valor::array(), pruebas = js::Valor::array(), tareas = js::Valor::array(), repasos = js::Valor::array();
    r["fecha"] = u8(mayuscula(diaLargo(hoy)));
    r["fiesta"] = plan::diaSinClase(hoy);
    for (const plan::Clase& k : plan::clasesDelDia(c, hoy)) {
        const Asignatura& a = c.asignaturas[k.asignatura];
        js::Valor v = js::Valor::objeto();
        v["orden"] = std::max(0, k.inicio), v["hora"] = k.inicio < 0 ? "" : plan::hora(k.inicio), v["t"] = a.nombre, v["s"] = "Clase" + (a.aula.empty() ? "" : ", " + a.aula), v["color"] = hexDe(k.asignatura);
        dia.agregar(v);
    }
    for (const Evento& e : c.eventos)
        if (plan::mismoDia(e.dia, hoy)) {
            js::Valor v = js::Valor::objeto();
            v["orden"] = std::max(0, e.inicio), v["hora"] = e.inicio < 0 ? "" : plan::hora(e.inicio), v["t"] = e.titulo, v["s"] = e.lugar, v["color"] = colorCodigo(e.asignatura);
            dia.agregar(v);
        }
    for (const Bloque& b : c.bloques)
        if (plan::mismoDia(b.dia, hoy)) {
            js::Valor v = js::Valor::objeto();
            v["orden"] = b.inicio, v["hora"] = plan::hora(b.inicio), v["t"] = b.asignatura.empty() ? b.que : b.asignatura + ", " + b.que, v["s"] = plan::duracion(b.minutos) + " de estudio", v["color"] = colorCodigo(b.asignatura);
            v["bloque"] = b.id, v["hecho"] = b.hecho;
            dia.agregar(v);
        }
    int n = 0;
    for (const plan::Prueba& q : plan::pruebasPorDelante(c, hoy)) {
        if (++n > 5) break;
        const Asignatura& a = c.asignaturas[q.asignatura];
        const Examen& e = a.examenes[q.examen];
        js::Valor v = js::Valor::objeto();
        v["t"] = e.nombre + " de " + a.codigo, v["s"] = u8(diaCorto(e.fecha)) + ", vale el " + formatearNota(e.ponderacion, 0) + " %", v["d"] = u8(cuentaAtras(q.dias)), v["color"] = hexDe(q.asignatura);
        pruebas.agregar(v);
    }
    for (const std::size_t i : plan::ordenTareas(c)) {
        const Tarea& t = c.tareas[i];
        if (t.hecha && !plan::mismoDia(t.hechaEl, hoy)) continue;
        js::Valor v = js::Valor::objeto();
        v["id"] = t.id, v["t"] = t.texto, v["s"] = u8(cuandoTarea(t)), v["hecha"] = t.hecha, v["color"] = colorCodigo(t.asignatura);
        tareas.agregar(v);
    }
    for (const temario::Repaso& q : temario::paraHoy(c, hoy)) {
        const Asignatura& a = c.asignaturas[q.asignatura];
        js::Valor v = js::Valor::objeto();
        v["cod"] = a.codigo, v["tema"] = a.temas[q.tema].nombre, v["s"] = a.codigo + (q.dias > 0 ? ", tocaba hace " + u8(plural((int)q.dias, L"día", L"días")) : ""), v["color"] = hexDe(q.asignatura);
        repasos.agregar(v);
    }
    const plan::Siguiente s = plan::siguienteEstudio(c, ahora);
    if (s.hay) {
        const Asignatura& a = c.asignaturas[s.asignatura];
        js::Valor v = js::Valor::objeto();
        v["cod"] = a.codigo, v["nombre"] = a.nombre, v["que"] = s.que, v["minutos"] = s.minutos, v["color"] = hexDe(s.asignatura);
        r["sigue"] = v;
    }
    r["dia"] = dia, r["pruebas"] = pruebas, r["tareas"] = tareas, r["repasos"] = repasos;
    return r;
}

js::Valor asignaturas(Panel* p) {
    const Curso& c = app::curso();
    const int cual = plan::cuatriActual(c, Fecha::hoy());
    js::Valor v = js::Valor::array(), r = js::Valor::objeto();
    {
        std::lock_guard<std::mutex> l(g_candadoTemarios);
        g_temarios.clear();
        for (const Asignatura& a : c.asignaturas) g_temarios[a.codigo] = {a.nombre, carpetaDeAsignatura(a, true)};
    }
    for (int vuelta = 0; vuelta < 2; ++vuelta)  // las de ahora, delante
        for (std::size_t i = 0; i < c.asignaturas.size(); ++i) {
            const Asignatura& a = c.asignaturas[i];
            if ((a.cuatri == cual) != (vuelta == 0)) continue;
            const js::Valor& q = p->resumen[a.codigo];
            js::Valor x = js::Valor::objeto();
            x["cod"] = a.codigo, x["nombre"] = a.nombre, x["color"] = hexDe(i), x["ahora"] = a.cuatri == cual;
            x["lleva"] = a.tieneNotas() ? u8(num(a.notaAcumulada())) : "";
            const double falta = a.notaNecesaria(c.ajustes.notaObjetivo);
            x["meta"] = u8(metaCorta(c.ajustes.notaObjetivo));
            x["falta"] = objetivoCumplido(a, c.ajustes.notaObjetivo) ? "hecho" : sinPoner(a) || falta < 0 ? "" : falta > 10 ? "no" : u8(necesita(falta));
            x["tarjetas"] = q["tarjetas_pendientes"].comoEntero(), x["preguntas"] = q["respuestas"].comoEntero(), x["fallos"] = q["mis_fallos"].comoEntero();
            v.agregar(x);
        }
    r["v"] = v;
    return r;
}

int cualEs(const std::string& codigo) {
    const Curso& c = app::curso();
    for (std::size_t i = 0; i < c.asignaturas.size(); ++i)
        if (c.asignaturas[i].codigo == codigo) return (int)i;
    return -1;
}

// Las fotos llegan de una en una y se juntan al final en un PDF
std::string g_lote;
std::vector<std::string> g_fotos;

js::Valor guardarFotos(const Pedido& q) {
    const int i = cualEs(q.dato("cod"));
    if (i < 0) return errorMovil("Esa asignatura ya no está.");
    if (g_fotos.empty() || q.dato("lote") != g_lote) return errorMovil("No han llegado las fotos. Envíalas otra vez.");
    const Fecha f = Fecha::hoy();
    const Asignatura& a = app::curso().asignaturas[(std::size_t)i];
    const std::string carpeta = prepararCarpetaDeAsignatura(a, q.dato("donde") != "practicas");
    if (carpeta.empty()) return errorMovil("No se ha podido abrir la carpeta de la asignatura.");
    std::string titulo = q.dato("titulo").substr(0, 90);
    while (!titulo.empty() && ((unsigned char)titulo.back() & 0xC0) == 0x80 && q.dato("titulo").size() > 90) titulo.pop_back();  // sin partir una letra
    char cuando[32];
    std::snprintf(cuando, sizeof(cuando), "%04d-%02d-%02d %02d.%02d", f.anio, f.mes, f.dia, std::max(0, f.hora), f.minuto);
    const std::string nombre = titulo.empty() ? std::string("Apuntes ") + cuando : sinPuntos(nombreSeguroParaCarpeta(titulo), std::string("Apuntes ") + cuando);
    for (int k = 1; k < 100; ++k) {  // nunca encima de otro
        const std::string este = nombre + (k > 1 ? " (" + std::to_string(k) + ")" : "") + ".pdf", ruta = rutas::unir(carpeta, este);
        if (rutas::existe(ruta)) continue;
        if (!movil::pdfDeFotos(g_fotos, gui::aW(ruta))) return errorMovil("No se ha podido guardar en el ordenador. Mira si queda espacio.");
        const int n = (int)g_fotos.size();
        g_fotos.clear();
        g_lote.clear();
        avisar(L"Del móvil: " + gui::aW(este) + L", en " + gui::aW(a.codigo));
        js::Valor r = js::Valor::objeto();
        r["archivo"] = este, r["paginas"] = n;
        return r;
    }
    return errorMovil("Ya hay muchos archivos con ese nombre. Pon otro.");
}

js::Valor atender(const Pedido& q) {
    Panel* p = &estado();
    Curso& c = app::curso();
    const Fecha hoy = plan::soloDia(Fecha::hoy());
    if (q.que == "hoy") return deHoy();
    if (q.que == "asignaturas") return asignaturas(p);
    if (q.que == "tarea") {  // una nueva, en una linea
        std::string que;
        if (!plan::apuntarTarea(c, q.dato("t").substr(0, 600), Fecha::hoy(), que)) return errorMovil("Escribe qué hay que hacer.");
        app::guardar(L"Del móvil: " + gui::aW(que));
        js::Valor r = bien();
        r["que"] = que;
        return r;
    }
    if (q.que == "hecha") {
        for (Tarea& t : c.tareas)
            if (t.id == q.datos["id"].comoEntero()) {
                t.hecha = q.datos["si"].comoBool();
                t.hechaEl = t.hecha ? Fecha::hoy() : Fecha();
                app::guardar(t.hecha ? L"Tarea hecha, desde el móvil" : L"Tarea pendiente otra vez");
                return bien();
            }
        return errorMovil("Esa tarea ya no está.");
    }
    if (q.que == "bloque") {
        for (Bloque& b : c.bloques)
            if (b.id == q.datos["id"].comoEntero()) {
                b.hecho = q.datos["si"].comoBool();
                app::guardar(b.hecho ? L"Rato de estudio hecho, desde el móvil" : L"Rato de estudio pendiente");
                return bien();
            }
        return errorMovil("Ese rato ya no está en el plan.");
    }
    if (q.que == "repaso") {
        if (Asignatura* a = c.buscarPorCodigo(q.dato("cod")))
            for (Tema& t : a->temas)
                if (t.nombre == q.dato("tema")) {
                    temario::estudiado(t, hoy, q.datos["bien"].comoBool());
                    app::guardar(L"Repasado en el móvil: " + gui::aW(t.nombre));
                    js::Valor r = bien();
                    r["cuando"] = u8(cuentaAtras(hoy.diasHasta(t.repaso)));
                    return r;
                }
        return errorMovil("Ese tema ya no está.");
    }
    if (q.que == "temas") {
        const Asignatura* a = c.buscarPorCodigo(q.dato("cod"));
        if (!a) return errorMovil("Esa asignatura ya no está.");
        js::Valor v = js::Valor::array(), r = bien();
        for (const Tema& t : a->temas) {
            js::Valor x = js::Valor::objeto();
            x["t"] = t.nombre;
            x["s"] = !t.empezado() ? "Sin empezar" : hoy.diasHasta(t.repaso) <= 0 ? "Toca repasarlo" : "Repaso " + u8(cuentaAtras(hoy.diasHasta(t.repaso)));
            v.agregar(x);
        }
        r["v"] = v;
        return r;
    }
    if (q.que == "sesion") {
        const int minutos = q.datos["minutos"].comoEntero();
        if (minutos < 1 || minutos > 600 || cualEs(q.dato("cod")) < 0) return errorMovil("Ha sido menos de un minuto: no se apunta.");
        Sesion s;
        s.asignatura = q.dato("cod"), s.que = q.dato("que").substr(0, 300), s.minutos = minutos;
        s.cuando = Fecha::hoy();
        const int ini = std::max(0, plan::ahoraEnMinutos(s.cuando) - minutos);  // cuando empezo
        s.cuando.hora = ini / 60, s.cuando.minuto = ini % 60;
        c.sesiones.push_back(s);
        app::guardar(L"Estudiado con el móvil: " + horas(minutos));
        return bien();
    }
    if (q.que == "foto") {
        int w = 0, h = 0;
        if (!movil::esJpeg(q.cuerpo, w, h)) return errorMovil("Eso no es una foto.");
        if (q.dato("lote") != g_lote) g_fotos.clear(), g_lote = q.dato("lote");
        std::size_t suma = q.cuerpo.size();
        for (const std::string& f : g_fotos) suma += f.size();
        if (g_fotos.size() >= 60 || suma > (180u << 20)) return errorMovil("Son demasiadas de una vez. Envía hasta 60 por documento.");
        g_fotos.push_back(q.cuerpo);
        return bien();
    }
    if (q.que == "apuntes") return guardarFotos(q);
    return errorMovil("No sé hacer eso.");
}

// Solo lo que hace falta para estudiar; el resto de ordenes del Profesor no se dan desde fuera
bool delProfesor(const Pedido& q, js::Valor& r) {
    static const std::set<std::string> ORDENES = {"empezar", "pregunta", "responder", "terminar", "tarjetas", "tarjeta"};
    if (q.que != "profesor") return false;
    const std::string cmd = q.datos["cmd"].comoCadena(), codigo = q.datos["cod"].comoCadena();
    if (!ORDENES.count(cmd)) {
        r = errorMovil("No sé hacer eso.");
        return true;
    }
    std::string nombre, temario;
    {
        std::lock_guard<std::mutex> l(g_candadoTemarios);
        const auto i = g_temarios.find(codigo);
        if (i != g_temarios.end()) nombre = i->second.first, temario = i->second.second;
    }
    if (nombre.empty()) {
        r = errorMovil("Esa asignatura ya no está.");
        return true;
    }
    js::Valor orden = js::Valor::objeto();
    orden["cmd"] = cmd;
    if (cmd == "empezar") {  // rapido: sale al momento y no gasta IA
        js::Valor config = js::Valor::objeto();
        config["modo"] = "rapido", config["n"] = 10, config["correccion"] = "inmediata", config["fallos"] = q.datos["fallos"].comoBool();
        orden["config"] = config;
    }
    for (const char* k : {"token", "indice", "eleccion", "dudosa", "tarjeta", "nota", "n", "extra"})
        if (q.datos.contiene(k)) orden[k] = q.datos[k];
    r = g_profesor.pedir(codigo, nombre, temario, orden);
    if (cmd == "terminar" || cmd == "tarjeta") PostMessageW(estado().ui.ventana, WM_RESUMEN, 1, 0);  // que se vea tambien aqui
    return true;
}

const char PANTALLAS[] = R"~~~(
const deCuatri=v=>[...v].sort((a,b)=>b.ahora-a.ahora);
let asigs=[],elegida=localStorage.getItem('uni.asig')||'';
async function cogeAsigs(){asigs=(await api('asignaturas')).v;if(!asigs.some(a=>a.cod===elegida))elegida=(asigs[0]||{}).cod||'';return asigs}
const eligeAsig=(al)=>chips(asigs.map(a=>[a.cod,a.cod]),elegida,id=>{elegida=id;try{localStorage.setItem('uni.asig',id)}catch(e){}al()});
const cual=()=>asigs.find(a=>a.cod===elegida);
const lugar='Añade una con «Nueva asignatura» en el ordenador y vuelve aquí.';

async function hoy(e){
  const d=await api('hoy');
  e.append(h('h1',d.fecha),d.fiesta&&h('p.s',d.fiesta+': hoy no hay clase.'));
  if(d.sigue)e.append(h('h2','Ahora toca'),fila({t:d.sigue.nombre,s:d.sigue.que+', '+d.sigue.minutos+' min',color:d.sigue.color,onclick:()=>{elegida=d.sigue.cod;entra(x=>cronometro(x,d.sigue.cod,d.sigue.que,d.sigue.minutos))}}));
  if(d.dia.length)e.append(h('h2','Tu día'),lista(d.dia.sort((a,b)=>a.orden-b.orden).map(x=>x.bloque?marca((x.hora?x.hora+' ':'')+x.t,x.s,x.hecho,async()=>{try{await api('bloque',{id:x.bloque,si:!x.hecho});otra()}catch(er){dice(er.message)}},x.color):fila({t:x.t,s:x.s,d:x.hora||null,color:x.color}))));
  if(d.repasos.length)e.append(h('h2','Para repasar'),lista(d.repasos.map(x=>fila({t:x.tema,s:x.s,color:x.color,onclick:()=>entra(y=>repaso(y,x))}))));
  e.append(h('h2','Tareas'),linea('Memoria de PL el viernes 2h','Nueva tarea',async t=>{const r=await api('tarea',{t});dice('Apuntado: '+r.que);otra()}),
    d.tareas.length?lista(d.tareas.map(x=>marca(x.t,x.s,x.hecha,async()=>{try{await api('hecha',{id:x.id,si:!x.hecha});otra()}catch(er){dice(er.message)}},x.color))):h('p.s','Nada pendiente.'));
  if(d.pruebas.length)e.append(h('h2','Próximas pruebas'),lista(d.pruebas.map(fila)));
}
async function repaso(e,x){
  const di=async bien=>{try{const r=await api('repaso',{cod:x.cod,tema:x.tema,bien});dice('Lo repasas '+r.cuando);history.back()}catch(er){dice(er.message)}};
  e.append(h('h1',x.tema),h('p.s',x.cod),h('.ficha','Intenta contarlo de memoria, en voz alta. Después di cómo te ha ido.'),h('.dos',h('button.b',{onclick:()=>di(false)},'Me cuesta'),h('button.b.p',{onclick:()=>di(true)},'Me lo sé')));
}
async function estudiar(e){
  await cogeAsigs();
  e.append(h('h1','Estudiar'));
  const a=cual();if(!a)return e.append(vacio('No hay asignaturas',lugar));
  e.append(eligeAsig(otra),h('h2',a.nombre),lista([
    fila({t:'Test rápido',s:'10 preguntas de tu temario',color:a.color,onclick:()=>entra(x=>test(x,a,false))}),
    a.fallos&&fila({t:'Mis fallos',s:'Las que fallaste, otra vez',d:a.fallos,color:a.color,onclick:()=>entra(x=>test(x,a,true))}),
    fila({t:'Tarjetas',s:a.tarjetas?'Toca repasar':'Conceptos del temario',d:a.tarjetas||null,color:a.color,onclick:()=>entra(x=>tarjetas(x,a))}),
    fila({t:'Cronómetro',s:'Mide el rato y lo apunta en el ordenador',color:a.color,onclick:()=>entra(x=>cronometro(x,a.cod,'Estudio',25))})].filter(Boolean)));
  const t=(await api('temas',{cod:a.cod})).v;
  if(t.length)e.append(h('h2','Temario'),lista(t.map(x=>fila({t:x.t,s:x.s,onclick:()=>entra(y=>repaso(y,{cod:a.cod,tema:x.t}))}))));
}
const profe=(a,cmd,o={})=>api('profesor',{cmd,cod:a.cod,...o});
const espera=(e,t)=>e.replaceChildren(vacio(t,'La primera vez lee el temario y puede tardar un poco.'));
async function test(e,a,fallos){
  let q,token,bien=0,hechas=0;
  const falla=er=>e.replaceChildren(vacio('No ha podido ser',er.message),h('button.b',{onclick:()=>history.back()},'Volver'));
  const pon=()=>{
    const ya=q.corregida;
    e.replaceChildren(h('p.s',a.cod+', pregunta '+(q.indice+1)+' de '+q.n),h('.barra',(()=>{const i=h('i');i.style.transform='scaleX('+(q.indice+(ya?1:0))/q.n+')';return i})()),h('h1',q.enunciado),
      lista(q.opciones.map((o,i)=>{const b=h('button.fila',{type:'button',disabled:ya,onclick:()=>responde(i)},h('span',h('b'+(ya&&i===q.correcta?'.bien':ya&&i===q.eleccion?'.mal':''),o)),ya&&i===q.correcta&&h('em.bien','Correcta'),ya&&i===q.eleccion&&i!==q.correcta&&h('em.mal','La tuya'));return b})));
    if(ya){e.append(h('.cita',h('p',q.explicacion),q.tema&&h('p.s',q.tema)),h('button.b.p.w',{onclick:sigue},q.indice+1<q.n?'Siguiente':'Ver el resultado'));$('.b.p',e).focus({preventScroll:true})}
  };
  const responde=async i=>{try{q=await profe(a,'responder',{token,indice:q.indice,eleccion:i}).then(r=>r.pregunta);hechas++;if(q.acierto)bien++;pon()}catch(er){dice(er.message)}};
  const sigue=async()=>{try{
    if(q.indice+1<q.n){q=(await profe(a,'pregunta',{token,indice:q.indice+1})).pregunta;pon();scrollTo(0,0);return}
    await profe(a,'terminar',{token});
    e.replaceChildren(h('h1',a.nombre),h('p.cifra',bien+' de '+hechas),h('p.s',bien===hechas?'Todas bien.':'Las falladas quedan en «Mis fallos», también en el ordenador.'),h('.dos',h('button.b',{onclick:()=>history.back()},'Terminar'),h('button.b.p',{onclick:()=>test(e,a,false)},'Otro test')));
  }catch(er){falla(er)}};
  espera(e,'Preparando el test');
  setTimeout(async()=>{try{const r=await profe(a,'empezar',{fallos});q=r.pregunta;token=r.sesion.token;pon()}catch(er){falla(er)}});
}
async function tarjetas(e,a){
  let v=[],i=0,bien=0;
  const pon=()=>{
    if(i>=v.length)return e.replaceChildren(h('h1','Hecho'),h('p.cifra',bien+' de '+v.length),h('p.s','Te las sabías. Las demás vuelven antes.'),h('button.b.p.w',{onclick:()=>history.back()},'Terminar'));
    const t=v[i],pie=h('div'),f=h('button.ficha',{type:'button'},h('span',t.frente),h('small','Piénsalo y toca para ver la respuesta'));
    f.onclick=()=>{f.onclick=null;f.replaceChildren(h('small',t.frente),h('span',t.reverso),t.detalle&&h('small',t.detalle));
      pie.replaceChildren(h('.dos',...[['No la sabía',0],['Me ha costado',1],['La sabía',2]].map(([n,x])=>h('button.b'+(x===2?'.p':''),{onclick:async()=>{try{await profe(a,'tarjeta',{tarjeta:t.id,nota:x});if(x)bien++;i++;pon()}catch(er){dice(er.message)}}},n))))};
    e.replaceChildren(h('p.s',a.cod+', tarjeta '+(i+1)+' de '+v.length),f,pie);
  };
  espera(e,'Preparando las tarjetas');
  setTimeout(async()=>{try{v=(await profe(a,'tarjetas',{n:15})).tarjetas;if(!v.length)v=(await profe(a,'tarjetas',{n:15,extra:true})).tarjetas;pon()}catch(er){e.replaceChildren(vacio('No ha podido ser',er.message))}});
}
// El rato se guarda por la hora de empezar: sigue contando aunque se apague la pantalla
async function cronometro(e,cod,que,min){
  const K='uni.crono';let c=null;try{c=JSON.parse(localStorage.getItem(K))}catch(er){}
  if(!c){c={cod,que,min,desde:Date.now()};try{localStorage.setItem(K,JSON.stringify(c))}catch(er){}}
  const cifra=h('p.cifra'),i=h('i'),s=h('p.s');
  const van=()=>(Date.now()-c.desde)/60000;
  const pon=()=>{const m=van(),t=Math.floor(m*60);cifra.textContent=Math.floor(t/60)+':'+String(t%60).padStart(2,'0');i.style.transform='scaleX('+Math.min(1,m/c.min)+')';s.textContent=m>=c.min?'Ya has cumplido los '+c.min+' minutos.':'De '+c.min+' minutos.'};
  const id=setInterval(()=>e.isConnected?pon():Date.now()-c.desde>3000&&clearInterval(id),500);
  e.append(h('h1',c.que),h('p.s',c.cod),cifra,s,h('.barra',i),h('.dos',h('button.b',{onclick:()=>{localStorage.removeItem(K);history.back()}},'Descartar'),h('button.b.p',{onclick:async()=>{try{const m=Math.round(van());await api('sesion',{cod:c.cod,que:c.que,minutos:Math.min(600,m)});localStorage.removeItem(K);dice(m+' min apuntados');history.back()}catch(er){dice(er.message);if(van()<1){localStorage.removeItem(K);history.back()}}}},'Acabar y apuntar')));
  pon();
}
async function subir(e){
  await cogeAsigs();
  e.append(h('h1','Subir apuntes'));
  if(!cual())return e.append(vacio('No hay asignaturas',lugar));
  const f=eligeFotos(),t=h('input',{id:'tit',maxlength:80,placeholder:'Si lo dejas vacío, la fecha',autocomplete:'off'}),d=h('select',{id:'don'},h('option',{value:'temario'},'Temario: el Profesor lo tendrá'),h('option',{value:'practicas'},'Prácticas'));
  const b=h('button.b.p.w',{disabled:true,onclick:async()=>{
    const v=f.fotos(),lote=Date.now()+'-'+Math.random().toString(36).slice(2);b.disabled=true;
    try{for(let i=0;i<v.length;i++){b.textContent='Enviando '+(i+1)+' de '+v.length;await sube('foto',{lote},v[i])}
      const r=await api('apuntes',{lote,cod:elegida,donde:d.value,titulo:t.value.trim()});
      dice('Guardado: '+r.archivo);f.vacia();t.value=''}
    catch(er){dice(er.message)}
    f.cambia(f.fotos().length)}},'Enviar');
  f.cambia=n=>{b.disabled=!n;b.textContent=n>1?'Enviar '+n+' fotos en un PDF':n?'Enviar en un PDF':'Enviar'};
  const elige=h('div');const pc=()=>elige.replaceChildren(eligeAsig(pc),h('p.s',cual().nombre));pc();
  e.append(elige,f,h('label',{for:'tit'},'Nombre'),t,h('label',{for:'don'},'Guardar en'),d,b);
}
async function notas(e){
  await cogeAsigs();
  e.append(h('h1','Notas'));
  if(!asigs.length)return e.append(vacio('No hay asignaturas',lugar));
  for(const [n,v] of [['Este cuatrimestre',asigs.filter(a=>a.ahora)],['El otro',asigs.filter(a=>!a.ahora)]])
    if(v.length)e.append(h('h2',n),lista(v.map(a=>fila({t:a.nombre,color:a.color,d:a.lleva||'Sin notas',clase:a.lleva?'':'s',s:a.falta==='hecho'?'Ya tienes el '+a.meta:a.falta==='no'?'Ya no se llega al '+a.meta:a.falta?'Necesitas un '+a.falta+' en lo que queda para el '+a.meta:'Faltan notas por poner'}))));
}
app([{id:'hoy',nombre:'Hoy',icono:'sun',pinta:hoy},{id:'estudiar',nombre:'Estudiar',icono:'brain',pinta:estudiar},{id:'subir',nombre:'Apuntes',icono:'camera',pinta:subir},{id:'notas',nombre:'Notas',icono:'award',pinta:notas}]);
)~~~";
}  // namespace

bool Panel::enMovil(EnMovil& e) {
    e.para = L"Estudia con tests y tarjetas, mira tu día y sube fotos de tus apuntes.";
    e.color = "#6365f2";
    e.letra = 10;
    e.js = PANTALLAS;
    e.iconos = {"sun", "brain", "camera", "images", "award"};
    e.atender = atender;
    e.aparte = delProfesor;
    return true;
}

}  // namespace panel
