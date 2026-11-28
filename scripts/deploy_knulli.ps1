# Copia Tuna Kart a la consola (microSD o Samba) desde Windows.
#   powershell -ExecutionPolicy Bypass -File scripts\deploy_knulli.ps1
#   ... -Datos C:\MKWii\DATA   copia también TU disco extraído (sys\ y files\, ~4 GB)
#   ... -Ports K:\roms\ports   otra ruta (microSD en un lector); por omisión, Samba
param(
  [string]$Ports = "\\KNULLI\share\roms\ports",
  [string]$Datos = ""
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if (-not (Test-Path $Ports)) { throw "No existe $Ports (¿está conectada la consola/microSD?)" }
$dst = Join-Path $Ports "tunakart"
New-Item -ItemType Directory -Force $dst | Out-Null

Write-Host "Lanzador..."
Copy-Item "$root\packaging\portmaster\Tuna Kart.sh" $Ports -Force
Copy-Item -Recurse -Force "$root\packaging\portmaster\tunakart\*" $dst

$build = "$root\build-aarch64"
$bin = "$build\tunakart"
if (Test-Path $bin) {
  Write-Host "Juego: tunakart ($([math]::Round((Get-Item $bin).Length/1MB,1)) MB)"
  Copy-Item $bin "$dst\tunakart" -Force
  foreach ($f in "dsp_coef.bin", "cacert.pem") {
    if (Test-Path "$build\$f") { Copy-Item "$build\$f" $dst -Force } else { Write-Host "AVISO: falta $build\$f" }
  }
  if (Test-Path "$build\wii_bootstrap") { Copy-Item -Recurse -Force "$build\wii_bootstrap" $dst }
} else { Write-Host "AVISO: no hay $bin (compila con scripts/build_aarch64.sh)" }

if ($Datos) {
  if (-not (Test-Path "$Datos\sys\fst.bin")) { throw "En $Datos no está sys\fst.bin (extrae el disco completo con Dolphin)" }
  Write-Host "Disco -> $dst\data (puede tardar bastante por Wi-Fi)..."
  robocopy $Datos "$dst\data" /E /Z /COPY:D /NODCOPY /R:3 /W:5 /NFL /NDL | Out-Host
}

Write-Host "`nListo. Contenido de ${dst}:"
Get-ChildItem $dst | Select-Object Name, Length | Format-Table -AutoSize
