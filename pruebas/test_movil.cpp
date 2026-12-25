// test_movil.cpp - El QR, los PDF de fotos y los dias sin clase. Con una carpeta detras, deja alli los QR (.pbm) y un
// PDF para leerlos con otro programa: test_movil.exe carpeta foto.jpg
#include <cstdio>
#include <fstream>
#include <iterator>

#include "Movil.hpp"
#include "Planificador.hpp"

static int fallos = 0, hechas = 0;
static void ver(bool bien, const char* que) {
    ++hechas;
    if (!bien) ++fallos, std::printf("FALLA: %s\n", que);
}
static Fecha dia(int a, int m, int d) {
    Fecha f;
    f.anio = a, f.mes = m, f.dia = d;
    return f;
}

int main(int n, char** v) {
    const std::string textos[] = {"LIS", "http://10.0.0.2:80/#abcdefgh", "http://192.168.100.200:65535/#ABCDEFGHIJKLMNOPQRSTUVWX", std::string(84, 'x'), std::string(106, 'y')};
    int i = 0;
    for (const std::string& t : textos) {
        const auto q = lis::movil::qr(t);
        ver(q.size() >= 21 && q.size() == q[0].size() && (q.size() - 21) % 4 == 0, "talla del QR");
        ver(!q.empty() && q[0][0] && q[6][6] && !q[7][7] && q[q.size() - 8][8], "marcas fijas del QR");
        if (n > 1) {
            std::ofstream f(std::string(v[1]) + "/qr" + std::to_string(i++) + ".pbm");
            f << "P1\n" << (q.size() + 8) << " " << (q.size() + 8) << "\n";
            for (int y = -4; y < (int)q.size() + 4; ++y, f << "\n")
                for (int x = -4; x < (int)q.size() + 4; ++x) f << (y >= 0 && x >= 0 && y < (int)q.size() && x < (int)q.size() && q[(std::size_t)y][(std::size_t)x] ? "1 " : "0 ");
        }
    }
    ver(lis::movil::qr(std::string(107, 'z')).empty(), "lo que no cabe no da un QR a medias");

    int w = 0, h = 0;
    ver(!lis::movil::esJpeg("<html>" + std::string(500, ' '), w, h), "una pagina no es una foto");
    ver(!lis::movil::esJpeg("\xFF\xD8\xFF", w, h), "una foto cortada no vale");
    if (n > 2) {
        std::ifstream f(v[2], std::ios::binary);
        const std::string foto((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        ver(lis::movil::esJpeg(foto, w, h) && w == 1200 && h == 900, "medidas de la foto");
        const std::wstring pdf = gui::aW(std::string(v[1]) + "/fotos.pdf");
        ver(lis::movil::pdfDeFotos({foto, foto}, pdf), "PDF de dos fotos");
        ver(!lis::movil::pdfDeFotos({foto}, pdf), "no pisa un archivo que ya esta");
    }

    ver(plan::diaSinClase(dia(2026, 12, 25)) == "Vacaciones de Navidad", "Navidad");
    ver(plan::diaSinClase(dia(2027, 1, 7)).empty(), "el 7 de enero se vuelve");
    ver(plan::diaSinClase(dia(2027, 3, 26)) == "Semana Santa" && plan::diaSinClase(dia(2027, 3, 29)) == "Semana Santa" && plan::diaSinClase(dia(2027, 3, 30)).empty(), "Semana Santa de 2027");
    ver(plan::diaSinClase(dia(2026, 4, 3)) == "Semana Santa" && plan::diaSinClase(dia(2026, 3, 27)).empty(), "Semana Santa de 2026");
    ver(!plan::diaSinClase(dia(2026, 10, 12)).empty() && !plan::diaSinClase(dia(2026, 12, 8)).empty() && plan::diaSinClase(dia(2026, 12, 9)).empty(), "festivos nacionales");
    Asignatura a;
    Examen e;
    e.nombre = "Practicas", e.ponderacion = 30;
    a.examenes.push_back(e);
    ver(a.notaNecesaria(5) > 4.99 && a.notaNecesaria(5) < 5.01, "con solo un 30 % puesto aun se puede llegar al 5");
    a.examenes[0].calificado = true, a.examenes[0].nota = 10;
    e.nombre = "Final", e.ponderacion = 70;
    a.examenes.push_back(e);
    ver(a.notaNecesaria(5) > 2.85 && a.notaNecesaria(5) < 2.86, "con todo puesto, la cuenta de siempre");
    std::printf("movil: %d comprobaciones, %d fallos\n", hechas, fallos);
    return fallos ? 1 : 0;
}
