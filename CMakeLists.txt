cmake_minimum_required(VERSION 3.16)
project(universalis CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# Las cuentas y los datos, sin ventanas: los comparten las dos versiones
set(NUCLEO
        src/Json.cpp
        src/Fecha.cpp
        src/Rutas.cpp
        src/Modelo.cpp
        src/Almacen.cpp
        src/Utilidades.cpp
        src/Calendario.cpp
        src/ExportadorHtml.cpp
        src/Planificador.cpp
        src/Expediente.cpp
        src/Ics.cpp
)

# ---------------------------------------------------------------- consola
add_executable(gestor_asignaturas ${NUCLEO} src/main.cpp)

# ---------------------------------------------------------------- ventana
if(WIN32)
    enable_language(RC)
    add_executable(gestor_gui WIN32
        ${NUCLEO}
        lis/Dibujo.cpp
        lis/Ventana.cpp
        lis/Iconos.cpp
        lis/Ficha.cpp
        lis/GuiUtil.cpp
        lis/GuiAccesible.cpp
        lis/Agenda.cpp
        lis/Movil.cpp
        src/Telefono.cpp
        src/GuiMain.cpp
        src/GuiPanel.cpp
        src/GuiPanelHoy.cpp
        src/GuiPanelCarta.cpp
        src/GuiPanelFoco.cpp
        src/GuiPanelSemana.cpp
        src/GuiPanelNotas.cpp
        src/GuiPanelExpediente.cpp
        src/GuiPanelDatos.cpp
        src/GuiPanelBuscar.cpp
        src/Colores.cpp
        src/GuiProfesor.cpp
        src/GuiProfesorEstudio.cpp
        src/GuiProfesorHerramientas.cpp
        src/GuiProfesorEnfoque.cpp
        src/GuiProfesorComandos.cpp
        src/GuiProfesorTemario.cpp
        src/GuiProfesorAmbiente.cpp
        src/GuiAjustes.cpp
        src/Musica.cpp
        src/ProfesorMotor.cpp
        src/Spotify.cpp
        recursos/universalis.rc
    )
    target_link_libraries(gestor_gui PRIVATE gdiplus oleacc oleaut32 comctl32 comdlg32 shell32 shlwapi windowscodecs ole32 uuid gdi32 msimg32 advapi32 winmm winhttp bcrypt ws2_32 iphlpapi uxtheme dwmapi user32)
endif()

foreach(destino gestor_asignaturas gestor_gui)
    if(TARGET ${destino})
        target_include_directories(${destino} PRIVATE include lis)
        target_compile_definitions(${destino} PRIVATE UNICODE _UNICODE _WIN32_WINNT=0x0A00)
        target_precompile_headers(${destino} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:${CMAKE_SOURCE_DIR}/lis/todo.hpp>)
        if(MSVC)
            target_compile_options(${destino} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /utf-8>)
        else()
            target_compile_options(${destino} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>)
        endif()
        if(WIN32)
            target_link_libraries(${destino} PRIVATE shell32)
            if(NOT MSVC)
                target_link_options(${destino} PRIVATE -static -static-libgcc -static-libstdc++)
            endif()
        endif()
        # Los .exe quedan en la raiz del proyecto, junto a datos/
        set_target_properties(${destino} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}" RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_SOURCE_DIR}" RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_SOURCE_DIR}")
    endif()
endforeach()
