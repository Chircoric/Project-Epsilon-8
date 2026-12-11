# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
#
# Empaqueta Nebulosa (Epsilon Infinite) para repartirla: out\paquete\Nebulosa\ y su .zip.
#
#   powershell -ExecutionPolicy Bypass -File tools\empaquetar.ps1
#   powershell -ExecutionPolicy Bypass -File tools\empaquetar.ps1 -Preset x64-sdl-release -SinZip
#
# Antes hay que compilar el preset (cmake --build out\build\x64-sdl-release). El script no compila,
# no toca el codigo y no sube nada a ningun sitio.
#
# Que lleva el paquete:
#   - epsilon_game.exe y SOLO las DLL que necesita de verdad (se averiguan con dumpbin /dependents,
#     de forma recursiva): las de vcpkg (SDL3) y las del runtime de Visual C++ (vcruntime140,
#     vcruntime140_1, msvcp140), copiadas de la carpeta Redist de Visual Studio. Las del sistema
#     (api-ms-win-crt-*, kernel32, d3d12...) no se copian: ya estan en Windows 10 y 11.
#   - Los recursos que el juego abre: fonts\, modelos\, imagenes\ y audio\ui\ de game\assets, solo con
#     las extensiones que el juego lee (.ttf .gltf .bin .png .wav .txt). Nada de .blend, .py, .sav...
#   - Las licencias: LICENSE, LICENCIAS.md, LICENSES\ (con las de las librerias de terceros) y las OFL
#     de las fuentes y los LICENCIA*.txt de los recursos, cada uno junto a lo suyo.
#   - LEEME.txt para el jugador y diagnostico.bat.
#   - variantes.txt, los ajustes de las variantes de planetas (game\assets\variantes.txt).

[CmdletBinding()]
param(
    [string]$Preset = 'x64-sdl-release',
    [switch]$SinZip
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 3

$raiz = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path          # EpsilonEngine
$compilado = Join-Path $raiz "out\build\$Preset"
$vcpkgBin = Join-Path $raiz 'out\vcpkg_installed\x64-windows\bin'
$vcpkgShare = Join-Path $raiz 'out\vcpkg_installed\x64-windows\share'
$salida = Join-Path $raiz 'out\paquete'
$carpeta = Join-Path $salida 'Nebulosa'
$utf8Bom = New-Object System.Text.UTF8Encoding($true)

function Fallo([string]$mensaje) {
    Write-Host "ERROR: $mensaje" -ForegroundColor Red
    exit 1
}

# --- Version: vcpkg.json + commit (+ "modificado" si hay cambios sin confirmar) ---------------------
$version = (Get-Content (Join-Path $raiz 'vcpkg.json') -Raw | ConvertFrom-Json).version
$git = 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\TeamFoundation\Team Explorer\Git\cmd\git.exe'
if (-not (Test-Path $git)) {
    $comando = Get-Command git -ErrorAction SilentlyContinue
    $git = if ($comando) { $comando.Source } else { $null }
}
$etiqueta = $version
$commit = ''
$modificado = $false
if ($git) {
    Push-Location $raiz
    try {
        $commit = (& $git rev-parse --short HEAD 2>$null)
        if ($LASTEXITCODE -ne 0) { $commit = '' }
        if ($commit) {
            $etiqueta = "$version-$commit"
            if (& $git status --porcelain 2>$null) {
                $modificado = $true
                $etiqueta += '-modificado'
            }
        }
    } finally { Pop-Location }
}

Write-Host "== Empaquetando Nebulosa $etiqueta (preset $Preset) =="
$exe = Join-Path $compilado 'epsilon_game.exe'
if (-not (Test-Path $exe)) { Fallo "no existe $exe. Compila antes: cmake --build out\build\$Preset" }
if ($modificado) { Write-Host 'Aviso: hay cambios sin confirmar en git; el paquete no corresponde a un commit exacto.' -ForegroundColor Yellow }

# --- Carpeta de salida desde cero ------------------------------------------------------------------
if (Test-Path $carpeta) { Remove-Item $carpeta -Recurse -Force }
New-Item -ItemType Directory -Path $carpeta -Force | Out-Null
Copy-Item $exe $carpeta

# --- DLL: cierre de dependencias con dumpbin -------------------------------------------------------
$dumpbin = Get-ChildItem 'C:\Program Files\Microsoft Visual Studio\18\*\VC\Tools\MSVC\*\bin\Hostx64\x64\dumpbin.exe' -ErrorAction SilentlyContinue |
    Sort-Object FullName -Descending | Select-Object -First 1
if (-not $dumpbin) { Fallo 'no encuentro dumpbin.exe de Visual Studio 18.' }
$redist = Get-ChildItem 'C:\Program Files\Microsoft Visual Studio\18\*\VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT' -Directory -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -notmatch 'onecore|debug_nonredist' } | Sort-Object FullName -Descending | Select-Object -First 1
if (-not $redist) { Fallo 'no encuentro las DLL redistribuibles de Visual C++ (VC\Redist\MSVC\...\x64\Microsoft.VC*.CRT).' }

function Dependientes([string]$archivo) {
    $texto = & $dumpbin.FullName /nologo /dependents $archivo
    if ($LASTEXITCODE -ne 0) { Fallo "dumpbin no pudo leer $archivo" }
    $texto | ForEach-Object { if ($_ -match '^\s+(\S+\.dll)\s*$') { $Matches[1] } }
}

$sistema = Join-Path $env:windir 'System32'
$dlls = [ordered]@{}        # nombre en minusculas -> ruta de origen
$pendientes = New-Object System.Collections.Queue
$pendientes.Enqueue($exe)
$delSistema = @()
while ($pendientes.Count -gt 0) {
    $actual = $pendientes.Dequeue()
    foreach ($nombre in Dependientes $actual) {
        $clave = $nombre.ToLower()
        if ($dlls.Contains($clave) -or $delSistema -contains $clave) { continue }
        if ($clave -like 'api-ms-win-*' -or $clave -like 'ext-ms-*') { $delSistema += $clave; continue }
        $origen = $null
        foreach ($sitio in $compilado, $vcpkgBin, $redist.FullName) {
            $candidato = Join-Path $sitio $nombre
            if (Test-Path $candidato) { $origen = $candidato; break }
        }
        if ($origen) {
            $dlls[$clave] = $origen
            $pendientes.Enqueue($origen)
        } elseif (Test-Path (Join-Path $sistema $nombre)) {
            $delSistema += $clave
        } else {
            Fallo "no encuentro $nombre (lo pide $(Split-Path $actual -Leaf))."
        }
    }
}
foreach ($par in $dlls.GetEnumerator()) { Copy-Item $par.Value $carpeta }
Write-Host ("DLL incluidas: {0}" -f (($dlls.Values | ForEach-Object { Split-Path $_ -Leaf }) -join ', '))
Write-Host ("DLL del sistema (no se copian): {0}" -f $delSistema.Count)

# --- Recursos: solo lo que el juego abre -----------------------------------------------------------
# Las mismas cuatro carpetas que copia CMakeLists.txt junto al ejecutable.
$permitidas = '.ttf', '.gltf', '.bin', '.png', '.wav', '.txt'
$recursos = @(
    @{ De = 'game\assets\fonts';    A = 'fonts' },
    @{ De = 'game\assets\modelos';  A = 'modelos' },
    @{ De = 'game\assets\imagenes'; A = 'imagenes' },
    @{ De = 'game\assets\audio\ui'; A = 'audio\ui' },
    @{ De = 'game\assets\audio\musica'; A = 'audio\musica' }
)
foreach ($r in $recursos) {
    $origen = Join-Path $raiz $r.De
    if (-not (Test-Path $origen)) { Fallo "falta la carpeta de recursos $($r.De)" }
    $destino = Join-Path $carpeta $r.A
    foreach ($archivo in Get-ChildItem $origen -Recurse -File) {
        if ($permitidas -notcontains $archivo.Extension.ToLower()) { continue }
        $relativo = $archivo.FullName.Substring($origen.Length).TrimStart('\')
        $final = Join-Path $destino $relativo
        New-Item -ItemType Directory -Path (Split-Path $final) -Force | Out-Null
        Copy-Item $archivo.FullName $final
    }
}
foreach ($imprescindible in 'fonts\EpsilonBasics-Regular.ttf', 'fonts\EpsilonHolo-Regular.ttf', 'fonts\EpsilonXeno-Regular.ttf',
                            'modelos\nave.gltf', 'modelos\puente.gltf', 'imagenes\menu_nebulosa.png', 'audio\ui\ui_click.wav') {
    if (-not (Test-Path (Join-Path $carpeta $imprescindible))) { Fallo "falta $imprescindible en el paquete" }
}
Copy-Item (Join-Path $raiz 'game\diagnostico.bat') $carpeta
# Los ajustes de las variantes de planetas: sin ellos el juego usa la tabla del codigo, pero asi viajan los afinados.
Copy-Item (Join-Path $raiz 'game\assets\variantes.txt') $carpeta

# --- Licencias -------------------------------------------------------------------------------------
Copy-Item (Join-Path $raiz 'LICENSE') $carpeta
Copy-Item (Join-Path $raiz 'LICENCIAS.md') $carpeta
Copy-Item (Join-Path $raiz 'LICENSES') $carpeta -Recurse
# Las librerias de terceros (SDL3 zlib; Dear ImGui, cgltf y ENet MIT): sus avisos de copyright, tal
# como los deja vcpkg, porque el ejecutable las lleva dentro o al lado.
$terceros = Join-Path $carpeta 'LICENSES\terceros'
New-Item -ItemType Directory -Path $terceros -Force | Out-Null
foreach ($libreria in 'sdl3', 'imgui', 'cgltf', 'enet') {
    $aviso = Join-Path $vcpkgShare "$libreria\copyright"
    if (Test-Path $aviso) { Copy-Item $aviso (Join-Path $terceros "$libreria-copyright.txt") }
    else { Write-Host "Aviso: vcpkg no deja el copyright de $libreria ($aviso)" -ForegroundColor Yellow }
}

# --- Comprobaciones de contenido -------------------------------------------------------------------
# Bahnschrift es de Microsoft y no se puede redistribuir: ni el ejecutable ni las DLL propias la nombran.
$latin1 = [Text.Encoding]::GetEncoding(28591)
foreach ($binario in Get-ChildItem $carpeta -File | Where-Object { $_.Extension -in '.exe', '.dll' }) {
    $texto = $latin1.GetString([IO.File]::ReadAllBytes($binario.FullName))
    if ($texto -match '(?i)bahnschrift') { Fallo "$($binario.Name) menciona Bahnschrift (fuente no redistribuible)." }
}
$prohibidos = Get-ChildItem $carpeta -Recurse -File | Where-Object { $_.Extension -in '.blend', '.blend1', '.py', '.sav', '.pdb', '.pdf', '.ilk' }
if ($prohibidos) { Fallo ("archivos que no deben ir: " + (($prohibidos | ForEach-Object { $_.Name }) -join ', ')) }

# --- LEEME.txt -------------------------------------------------------------------------------------
$tamano = (Get-ChildItem $carpeta -Recurse -File | Measure-Object Length -Sum).Sum
$disco = [math]::Ceiling($tamano / 1MB / 50) * 50
$leeme = @"
NEBULOSA (Epsilon Infinite) - versión $etiqueta
================================================

Un juego de exploración, minería y combate espacial en la Nebulosa Naranja, con distancias,
energías y masas en unidades reales. Es de la línea Epsilon (Epsilon-0 a Epsilon Infinite).

ESTADO: EN DESARROLLO
---------------------
Esta versión está en desarrollo. Las cifras de juego (costes, daños, tiempos, dificultad) son
provisionales y cambiarán. Faltan cosas y puede haber fallos. De momento solo está en español y
no tiene soporte de mando: se juega con teclado y ratón.
Las partidas de una versión anterior pueden no cargarse en una nueva: una partida guardada solo se
abre con la versión del juego que la creó, y no se convierten.

REQUISITOS MÍNIMOS
------------------
- Windows 10 o Windows 11, de 64 bits.
- Una tarjeta gráfica con Direct3D 12 y shaders de modelo 6.0 (en general, de 2015 en adelante) y el
  controlador al día. El juego NO funciona con Direct3D 11 ni sin tarjeta gráfica real.
- Teclado y ratón.
- Unos $disco MB libres en disco.
- Memoria: en una prueba corta el juego llegó a usar unos 0,5 GB de RAM. No se ha medido en
  partidas largas ni en equipos modestos, así que estos requisitos son provisionales.
- Procesador: el límite de velocidad está en el procesador más que en la tarjeta. La potencia
  necesaria está sin medir en equipos distintos del de desarrollo (se midieron 180 FPS en calidad Baja
  con una Radeon RX 6600 y un Xeon de 14 núcleos).

Si el juego no arranca, ejecute diagnostico.bat: dice qué tarjeta tiene su equipo, si el juego puede
abrirla y cuántos fotogramas por segundo da. El informe queda en diagnostico.txt.

INSTALAR Y EJECUTAR
-------------------
No hay instalador. Descomprima la carpeta entera, en un sitio donde pueda escribir, y haga doble
clic en epsilon_game.exe. Las carpetas fonts, modelos, imagenes y audio tienen que quedarse junto
al .exe, y las .dll también.
Si Windows muestra «SmartScreen» o un antivirus avisa, es porque el ejecutable aún no está firmado.

CÓMO SE JUEGA
-------------
Al empezar elige un modo (teclas 1 a 5 en el menú). El primer sistema trae un tutorial con
diálogos de la IA de a bordo; cada paso espera a que lo haga.

  Ratón, W A S D     Apuntar el rumbo (la nave lo sigue con retraso)
  Q, E               Girar sobre el eje de la nave
  R, F               Subir o bajar el mando (cuánto empuja el motor)
  Espacio            Frenar
  T o botón central  Rueda de opciones (escáner, ir, órbita, atracar, drones, central...)
  M                  Mapa de sistemas
  G                  Disparar al objetivo
  Tab                Siguiente objetivo de los sensores
  C                  Activar o quitar el cursor en la interfaz
  I                  Levantarse de los mandos y andar por dentro de la nave
  H                  Mostrar u ocultar las teclas en pantalla
  Esc                Pausa
  F1                 Consola de comandos (escriba «ayuda»)

Las teclas que sirven en cada momento salen en la barra inferior.

PARTIDAS Y AJUSTES
------------------
Se guardan en:   %APPDATA%\Epsilon\Nebulosa
(pegue esa ruta en la barra del Explorador de archivos). Allí están la carpeta de la partida
(mundo.sav y jugadores\) y ajustes.txt. Para empezar de cero basta con borrar esa carpeta.

LICENCIA Y CÓDIGO FUENTE
------------------------
El código del juego y del motor es software libre bajo la licencia GNU AGPL v3
(AGPL-3.0-only). Tiene derecho a recibir el código fuente, a estudiarlo, modificarlo y
repartirlo bajo esa misma licencia:

    https://github.com/Chircoric/Project-Epsilon-8

Los modelos, texturas y sonidos son propios y van bajo CC BY-SA 4.0. Las tres fuentes
tipográficas (Epsilon Basics, Epsilon Holo y Epsilon Xeno) son propias y van bajo SIL OFL 1.1.
SDL3 va bajo zlib; Dear ImGui, cgltf y ENet, bajo MIT. Los textos completos están en LICENSE, en la
carpeta LICENSES y en LICENCIAS.md, y las licencias de las fuentes, junto a ellas, en fonts.

Las bibliotecas de Visual C++ (vcruntime140*.dll y msvcp140.dll) son de Microsoft y se reparten
tal cual, junto al juego, con el permiso de la licencia de Visual Studio.

Copyright (C) 2026 Chircoric.
"@
[IO.File]::WriteAllText((Join-Path $carpeta 'LEEME.txt'), ($leeme -replace "`r?`n", "`r`n"), $utf8Bom)

# --- Zip -------------------------------------------------------------------------------------------
$zip = $null
if (-not $SinZip) {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = Join-Path $salida "Nebulosa-$etiqueta-win64.zip"
    if (Test-Path $zip) { Remove-Item $zip -Force }
    [IO.Compression.ZipFile]::CreateFromDirectory($carpeta, $zip, [IO.Compression.CompressionLevel]::Optimal, $true)
    $hash = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()
    [IO.File]::WriteAllText("$zip.sha256", "$hash  $(Split-Path $zip -Leaf)`n")
}

# --- Resumen ---------------------------------------------------------------------------------------
$archivos = @(Get-ChildItem $carpeta -Recurse -File)
Write-Host ''
Write-Host '== Resumen del paquete =='
Write-Host ("Version:   {0}" -f $etiqueta)
Write-Host ("Carpeta:   {0}" -f $carpeta)
Write-Host ("Archivos:  {0}" -f $archivos.Count)
Write-Host ("Tamano:    {0:N1} MB sin comprimir" -f (($archivos | Measure-Object Length -Sum).Sum / 1MB))
if ($zip) {
    Write-Host ("Zip:       {0} ({1:N1} MB)" -f $zip, ((Get-Item $zip).Length / 1MB))
    Write-Host ("SHA-256:   {0}" -f $hash)
}
Write-Host 'DLL incluidas:'
foreach ($dll in Get-ChildItem $carpeta -Filter *.dll -File) { Write-Host ("  {0} ({1:N0} KB)" -f $dll.Name, ($dll.Length / 1KB)) }
