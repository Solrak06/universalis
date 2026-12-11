# Crea un acceso directo en el Escritorio que abre Universalis.
# Lo invoca crear_acceso_directo.bat, que le pasa la carpeta del proyecto.
param([string]$Carpeta)

try {
    if ([string]::IsNullOrWhiteSpace($Carpeta)) {
        $Carpeta = Split-Path -Parent $MyInvocation.MyCommand.Path
    }
    $Carpeta = (Resolve-Path -LiteralPath $Carpeta).Path.TrimEnd('\')

    # 1) version nueva (Electron): el acceso directo abre electron.exe con la carpeta app
    #    (sin ventana negra). 2) si no esta instalada, la version clasica.
    $electron = Join-Path $Carpeta 'app\node_modules\electron\dist\electron.exe'
    $exe = Join-Path $Carpeta 'gestor_gui.exe'
    $bat = Join-Path $Carpeta 'Universalis.bat'
    $argumentos = ''
    $nombre = 'Universalis'
    $icono = Join-Path $Carpeta 'gestor.ico'

    if (Test-Path -LiteralPath $electron) {
        $objetivo = $electron
        $argumentos = '"' + (Join-Path $Carpeta 'app') + '"'
    } elseif (Test-Path -LiteralPath $bat) {
        $objetivo = $bat
    } elseif (Test-Path -LiteralPath $exe) {
        $objetivo = $exe
        $icono = $exe
        $nombre = 'Gestor de Asignaturas'
    } else {
        Write-Host ""
        Write-Host "ERROR: no encuentro la aplicacion en:" -ForegroundColor Red
        Write-Host "  $Carpeta"
        exit 1
    }
    if (-not (Test-Path -LiteralPath $icono)) { $icono = "$env:SystemRoot\System32\shell32.dll,43" }

    $escritorio = [Environment]::GetFolderPath('Desktop')
    $destino = Join-Path $escritorio ($nombre + '.lnk')

    $shell = New-Object -ComObject WScript.Shell
    $acceso = $shell.CreateShortcut($destino)
    $acceso.TargetPath       = $objetivo
    $acceso.Arguments        = $argumentos
    $acceso.WorkingDirectory = $Carpeta
    $acceso.IconLocation     = $icono
    $acceso.Description      = 'Gestor de asignaturas de la universidad'
    $acceso.Save()

    if (Test-Path -LiteralPath $destino) {
        Write-Host ""
        Write-Host "Acceso directo creado correctamente:" -ForegroundColor Green
        Write-Host "  $destino"
        Write-Host "  apunta a: $objetivo"
        Write-Host ""
        Write-Host "Busca el icono '$nombre' en tu Escritorio."
        exit 0
    }

    Write-Host "ERROR: el acceso directo no se llego a crear." -ForegroundColor Red
    exit 1
}
catch {
    Write-Host ""
    Write-Host "ERROR al crear el acceso directo:" -ForegroundColor Red
    Write-Host $_.Exception.Message
    exit 1
}
