# make            -> gestor_gui.exe (la ventana)
# make consola    -> gestor_asignaturas.exe (los menus de texto)
# make pruebas    -> compila y pasa las pruebas de C++
# Con O=carpeta los .o van a otro sitio (por defecto obj/)
CXX = g++
O ?= obj
OPT ?= -O2
CXXFLAGS = -std=c++17 $(OPT) -Wall -Wextra -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -Iinclude -Ilis
LIBS = -static -static-libgcc -static-libstdc++ -lgdiplus -loleacc -loleaut32 -lcomctl32 -lcomdlg32 -lshell32 -lshlwapi -lwindowscodecs -lole32 -luuid -lgdi32 -lmsimg32 -ladvapi32 -lwinmm -lwinhttp -lbcrypt -lws2_32 -liphlpapi -luxtheme -ldwmapi -luser32
LIS = Dibujo Ventana Iconos Ficha GuiUtil GuiAccesible Agenda Movil
NUCLEO = Json Fecha Rutas Modelo Almacen Utilidades Calendario ExportadorHtml Planificador Expediente Ics
APP = GuiMain GuiPanel GuiPanelHoy GuiPanelCarta GuiPanelFoco GuiPanelSemana GuiPanelNotas GuiPanelExpediente GuiPanelDatos GuiPanelBuscar Colores \
 GuiProfesor GuiProfesorEstudio GuiProfesorHerramientas GuiProfesorEnfoque GuiProfesorComandos GuiProfesorTemario GuiProfesorAmbiente \
 GuiAjustes Musica ProfesorMotor Spotify Telefono
EXE ?= gestor_gui.exe
CON ?= gestor_asignaturas.exe

$(EXE): $(LIS:%=$(O)/%.o) $(NUCLEO:%=$(O)/%.o) $(APP:%=$(O)/%.o) $(O)/recursos.res | $(O)/default-manifest.o
	$(CXX) -mwindows -s -B$(O) -o $@ $^ $(LIBS)

consola: $(CON)
$(CON): $(NUCLEO:%=$(O)/%.o) $(O)/main.o
	$(CXX) -s -o $@ $^ -static -static-libgcc -static-libstdc++ -lshell32

$(O)/default-manifest.o: recursos/default-manifest.cpp | $(O)
	$(CXX) -c $< -o $@

# La cabecera precompilada va en $(O); si no valiera, g++ sigue buscando y usa la normal de lis/
PCH = $(O)/todo.hpp.gch
$(PCH): lis/todo.hpp $(wildcard lis/*.hpp) | $(O)
	$(CXX) $(CXXFLAGS) -x c++-header $< -o $@

$(O)/%.o: lis/%.cpp $(PCH)
	$(CXX) $(CXXFLAGS) -I$(O) -include todo.hpp -MMD -MP -c $< -o $@

$(O)/%.o: src/%.cpp $(PCH)
	$(CXX) $(CXXFLAGS) -I$(O) -include todo.hpp -MMD -MP -c $< -o $@

$(O)/recursos.res: recursos/universalis.rc $(wildcard recursos/* recursos/letras/*) | $(O)
	windres -I recursos -O coff -o $@ $<

$(O)/test_%.exe: pruebas/test_%.cpp $(LIS:%=$(O)/%.o) $(NUCLEO:%=$(O)/%.o) $(O)/Musica.o $(O)/Colores.o
	$(CXX) $(CXXFLAGS) -I$(O) -include todo.hpp -o $@ $^ $(LIBS)

PRUEBAS = plan historial musica curso movil
pruebas-exe: $(PRUEBAS:%=$(O)/test_%.exe)
pruebas: $(PRUEBAS:%=pasa-%)
pasa-%: $(O)/test_%.exe
	$<

$(O):
	mkdir -p $@

-include $(wildcard $(O)/*.d)
.PHONY: pruebas pruebas-exe consola
