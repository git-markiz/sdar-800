# Сборка скетча recup_124 для ESP32 (Arduino-ESP32).
# Первый запуск может долго качать ядро и toolchain.
$ErrorActionPreference = "Stop"
$SketchDir = $PSScriptRoot
$Cli = Join-Path ${env:ProgramFiles} "Arduino CLI\arduino-cli.exe"
if (-not (Test-Path $Cli)) {
  $Cli = "arduino-cli"
}

Write-Host "arduino-cli: $Cli"
& $Cli version

# huge_app: прошивка > default partition (см. recup-124-context-handoff, DOCS)
$Fqbn = "esp32:esp32:esp32:PartitionScheme=huge_app"
$cores = & $Cli core list 2>&1
if ($cores -notmatch "esp32:esp32") {
  Write-Host "Устанавливаю ядро esp32:esp32 (нужен интернет)..."
  & $Cli core update-index --additional-urls "https://espressif.github.io/arduino-esp32/package_esp32_index.json"
  & $Cli core install esp32:esp32 --additional-urls "https://espressif.github.io/arduino-esp32/package_esp32_index.json"
}

Write-Host "Компиляция: $SketchDir -> $Fqbn"
& $Cli compile -b $Fqbn --verbose $SketchDir
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Host "OK: сборка успешна."
