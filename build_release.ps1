# ==============================================================================
#  Gera o pacote de release do YellowBall (dist\YellowBall-v<versao>-Windows-x64.zip)
#
#  Uso: powershell -ExecutionPolicy Bypass -File build_release.ps1 [-Version 1.0.1]
#
#  O pacote sai com os executaveis prontos (quem baixa NAO precisa de GCC).
#  Por seguranca, o build SEMPRE usa o icone padrao (src\yellowball.ico) e
#  ignora src\custom.ico, e o script aborta se encontrar ROM, saves, config.ini
#  ou o icone pessoal dentro do pacote.
# ==============================================================================
param([string]$Version = "1.0.1")

$ErrorActionPreference = "Stop"
$root  = Split-Path -Parent $MyInvocation.MyCommand.Path
$src   = Join-Path $root "src"
$dist  = Join-Path $root "dist"
$name  = "YellowBall-v$Version-Windows-x64"
$stage = Join-Path $dist $name
$stageBin = Join-Path $stage "bin"

function Fail([string]$msg) { Write-Host "[ERRO] $msg" -ForegroundColor Red; exit 1 }
function Step([string]$msg) { Write-Host "-> $msg" -ForegroundColor Cyan }

# ---------------------------------------------------------------- ferramentas --
$gccDirs = @("C:\devkitPro\msys2\mingw64\bin", "C:\msys64\mingw64\bin", "C:\msys64\ucrt64\bin")
$gccDir = $gccDirs | Where-Object { Test-Path (Join-Path $_ "gcc.exe") } | Select-Object -First 1
if (-not $gccDir) {
    $cmd = Get-Command gcc.exe -ErrorAction SilentlyContinue
    if ($cmd) { $gccDir = Split-Path $cmd.Source } else { Fail "GCC (MinGW-w64) nao encontrado." }
}
$env:PATH = "$gccDir;" + $env:PATH
$mingwRoot = Split-Path $gccDir
$sdlInclude = Join-Path $mingwRoot "include"
$sdlLib     = Join-Path $mingwRoot "lib"
$sdlDll     = Join-Path $gccDir "SDL2.dll"
$csc = Join-Path $env:WINDIR "Microsoft.NET\Framework64\v4.0.30319\csc.exe"
if (-not (Test-Path $csc)) { Fail "csc.exe (.NET Framework 4) nao encontrado." }

# ---------------------------------------------------------------- preparacao --
Step "Preparando $stage"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Path $stageBin -Force | Out-Null
$tmp = Join-Path $dist "_build"
if (Test-Path $tmp) { Remove-Item $tmp -Recurse -Force }
New-Item -ItemType Directory -Path $tmp -Force | Out-Null

# Recurso de icone: sempre o padrao, gerado numa pasta temporaria.
Copy-Item (Join-Path $src "yellowball.ico") $tmp
Set-Content -Path (Join-Path $tmp "icon.rc") -Value '1 ICON "yellowball.ico"' -Encoding ASCII
Push-Location $tmp
& windres icon.rc -O coff -o icon.res
Pop-Location
if ($LASTEXITCODE -ne 0) { Fail "windres falhou." }
$res = Join-Path $tmp "icon.res"

# ---------------------------------------------------------------- compilacao --
# SDK de conquistas do RecompLauncher (src\rl_achievements), nos dois executaveis.
# A versao vai junto: o SDK a manda ao launcher na mensagem "hello".
$ach = Join-Path $src "rl_achievements"
if (-not (Test-Path $ach)) { Fail "src\rl_achievements nao encontrado." }
$achArgs = @(
    (Join-Path $ach "src\rl_achievements.c"),
    (Join-Path $ach "third_party\cjson\cJSON.c")
) + (Get-ChildItem (Join-Path $ach "third_party\rcheevos\src") -Recurse -Filter *.c | ForEach-Object { $_.FullName })
foreach ($inc in @("include", "third_party\rcheevos\include", "third_party\rcheevos\src", "third_party\cjson")) {
    $achArgs += "-I"
    $achArgs += Join-Path $ach $inc
}
$achArgs += "-DRC_DISABLE_LUA"
$achArgs += "-DYELLOWBALL_VERSION=$Version"

Step "Compilando YellowBall.exe"
& gcc -O3 -mwindows -static-libgcc (Join-Path $src "main_win32.c") $achArgs $res -o (Join-Path $stageBin "YellowBall.exe") -lwinmm -lgdi32 -lcomdlg32
if ($LASTEXITCODE -ne 0) { Fail "Falha ao compilar main_win32.c" }

if ((Test-Path (Join-Path $sdlInclude "SDL2\SDL.h")) -and (Test-Path $sdlDll)) {
    Step "Compilando YellowBall_SDL2.exe"
    & gcc -O3 -static-libgcc (Join-Path $src "main_sdl2.c") $achArgs $res -o (Join-Path $stageBin "YellowBall_SDL2.exe") -I $sdlInclude -L $sdlLib -lmingw32 -lSDL2main -lSDL2 -lcomdlg32 -mwindows
    if ($LASTEXITCODE -ne 0) { Fail "Falha ao compilar main_sdl2.c" }
    Copy-Item $sdlDll $stageBin
} else {
    Write-Host "   (SDL2 nao encontrado: versao com controle nao sera incluida)" -ForegroundColor Yellow
}

Step "Compilando Instalador.exe"
& $csc -nologo -target:winexe -out:(Join-Path $stage "Instalador.exe") "-win32icon:$(Join-Path $src 'yellowball.ico')" `
    -r:System.Windows.Forms.dll -r:System.Drawing.dll -r:Microsoft.CSharp.dll -r:System.Core.dll (Join-Path $src "Installer.cs") | Out-Null
if ($LASTEXITCODE -ne 0) { Fail "Falha ao compilar Installer.cs" }

# ---------------------------------------------------------------- arquivos --
Step "Copiando arquivos de suporte"
Copy-Item (Join-Path $src "yellowball.ico") $stageBin
foreach ($f in @("recomplauncher.json", "uninstaller.ps1", "Desinstalar.bat", "README.md", "LICENSE", "THIRD_PARTY.txt")) {
    Copy-Item (Join-Path $root $f) $stage
}
Set-Content -Path (Join-Path $stage "Instalar.bat") -Value "@start `"`" `"%~dp0Instalador.exe`"" -Encoding ASCII

# ---------------------------------------------------------- checagem final --
Step "Verificando o conteudo do pacote"
$forbidden = Get-ChildItem $stage -Recurse -File | Where-Object {
    $_.Extension -in ".gb", ".gbc", ".sgb", ".sav" -or $_.Name -in "config.ini", "custom.ico"
}
if ($forbidden) { Fail "Arquivos proibidos no pacote: $($forbidden.FullName -join ', ')" }

$customIco = Join-Path $src "custom.ico"
if (Test-Path $customIco) {
    # Garante que o icone pessoal nao foi embutido em nenhum executavel.
    $needle = [IO.File]::ReadAllBytes($customIco)
    $probe  = [BitConverter]::ToString($needle, [Math]::Min(40, $needle.Length - 64), 64)
    foreach ($f in Get-ChildItem $stage -Recurse -File) {
        $hay = [BitConverter]::ToString([IO.File]::ReadAllBytes($f.FullName))
        if ($hay.Contains($probe)) { Fail "O icone pessoal (src\custom.ico) foi encontrado em $($f.Name)!" }
    }
}

# ---------------------------------------------------------------- zip --
$zip = Join-Path $dist "$name.zip"
if (Test-Path $zip) { Remove-Item $zip -Force }
# Nao usa Compress-Archive: no Windows PowerShell 5.1 ele grava os caminhos com
# "\" (ex.: "bin\YellowBall.exe"), fora do padrao zip. O RecompLauncher e o
# Linux leem isso como um arquivo solto e a pasta bin/ "some". Aqui cada entrada
# e gravada com "/".
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::Open($zip, [IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($f in Get-ChildItem $stage -Recurse -File) {
        $entry = "$name/" + $f.FullName.Substring($stage.Length + 1).Replace('\', '/')
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $f.FullName, $entry, [IO.Compression.CompressionLevel]::Optimal) | Out-Null
    }
} finally {
    $archive.Dispose()
}
Remove-Item $tmp -Recurse -Force

Write-Host ""
Write-Host "[OK] Pacote gerado: $zip" -ForegroundColor Green
Get-ChildItem $stage -Recurse -File | ForEach-Object {
    "   {0,-28} {1,10:N0} bytes" -f $_.FullName.Substring($stage.Length + 1), $_.Length
}
