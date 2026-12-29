$ErrorActionPreference = 'Stop'

$binDir = "c:\Code\1\tool\w64devkit\bin"
$gcc = Join-Path $binDir "gcc.exe"
$windres = Join-Path $binDir "windres.exe"
$objdump = Join-Path $binDir "objdump.exe"
$tempDir = "c:\Code\1\temp"
$outDir = "c:\Code\1\output"
$stageExe = Join-Path $tempDir "wififence_stage.exe"
$finalExe = Join-Path $outDir "wififence.exe"

if (-not (Test-Path $gcc)) {
    throw "gcc.exe not found at $gcc"
}

Write-Host "=== 1. Compiling resources (app.rc -> app.res) ==="
Push-Location $tempDir
try {
    & $windres -i app.rc -o app.res -O coff
    if ($LASTEXITCODE -ne 0) { throw "windres failed ($LASTEXITCODE)" }

    Write-Host "=== 2. Compiling & linking wififence_stage.exe ==="
    & $gcc -std=c11 -Wall -Wextra -Os -s -ffunction-sections `
        -finput-charset=UTF-8 -fexec-charset=UTF-8 `
        -DUNICODE -D_UNICODE -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 `
        main.c wifi_core.c app.res `
        -o $stageExe `
        -mwindows -municode "-Wl,--gc-sections" `
        -luser32 -lgdi32 -lshell32 -ladvapi32 -lcomctl32 -lcomdlg32 -lole32 -loleaut32 -luuid -liphlpapi
    if ($LASTEXITCODE -ne 0) { throw "gcc failed ($LASTEXITCODE)" }
} finally {
    Pop-Location
}

$sizeBytes = (Get-Item $stageExe).Length
Write-Host ("Built size: {0} bytes ({1:N1} KB)" -f $sizeBytes, ($sizeBytes / 1024))

Write-Host "=== 3. Checking imported DLLs ==="
$dlls = & $objdump -p $stageExe | Select-String "DLL Name:" | ForEach-Object { ($_ -replace '.*DLL Name:\s*', '').Trim() }
$dlls | ForEach-Object { Write-Host "  - $_" }

$forbidden = $dlls | Where-Object { $_ -match "^(wlanapi|libgcc|libstdc\+\+|libwinpthread|msvc)" -and $_ -notmatch "^msvcrt\.dll$" }
if ($forbidden) {
    throw "Unexpected external DLL dependency: $($forbidden -join ', ')"
}

Write-Host "=== 4. Copying deliverable to output folder ==="
if (-not (Test-Path $outDir)) { New-Item -ItemType Directory -Path $outDir | Out-Null }
Copy-Item -Path $stageExe -Destination $finalExe -Force
Write-Host "Deliverable ready: $finalExe ($sizeBytes bytes)"
