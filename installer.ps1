# ==============================================================================
#  Instalador & Compilador Nativo - YellowBall (Windows)
# ==============================================================================
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8

Clear-Host
Write-Host "====================================================================" -ForegroundColor Cyan
Write-Host "       INSTALADOR & COMPILADOR NATIVO - YELLOWBALL (WINDOWS)    " -ForegroundColor Yellow
Write-Host "====================================================================" -ForegroundColor Cyan
Write-Host ""
Write-Host "Este instalador compila o projeto diretamente no seu computador a"
Write-Host "partir do codigo-fonte em C, exigindo a sua propria ROM original."
Write-Host ""

$projectRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $projectRoot) { $projectRoot = Get-Location }
Set-Location $projectRoot

# ------------------------------------------------------------------------------
# 1. INDICAÇÃO DO CAMINHO DA ROM
# ------------------------------------------------------------------------------
Write-Host "[1/5] Selecao da ROM do usuario..." -ForegroundColor Green
$romPath = ""

# Verifica se foi passado como argumento de linha de comando
if ($args.Count -gt 0 -and (Test-Path $args[0])) {
    $romPath = (Resolve-Path $args[0]).Path
    Write-Host "  -> ROM informada por argumento: $romPath" -ForegroundColor Gray
}

# Se nao foi passado, procura se ha uma ROM padrao no diretorio para sugerir
if (-not $romPath) {
    $foundRoms = Get-ChildItem -Path $projectRoot -Filter "*.gb*" -File | Where-Object { $_.Name -notmatch "res$" }
    
    Add-Type -AssemblyName System.Windows.Forms
    $dialog = New-Object System.Windows.Forms.OpenFileDialog
    $dialog.Title = "Selecione a ROM do Game Boy (.gb ou .gbc)"
    $dialog.Filter = "ROMs Game Boy (*.gb;*.gbc)|*.gb;*.gbc|Todos os Arquivos (*.*)|*.*"
    $dialog.InitialDirectory = $projectRoot

    if ($foundRoms.Count -gt 0) {
        Write-Host "  ROM detectada na pasta atual: $($foundRoms[0].Name)" -ForegroundColor Yellow
        $choice = Read-Host "  Deseja usar esta ROM detectada? (S/N ou pressione Enter para [S])"
        if ($choice -match "^[nN]") {
            Write-Host "  Abrindo janela de selecao de arquivo..." -ForegroundColor Cyan
            if ($dialog.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK) {
                $romPath = $dialog.FileName
            }
        } else {
            $romPath = $foundRoms[0].FullName
        }
    } else {
        Write-Host "  Abrindo janela de selecao de arquivo do Windows..." -ForegroundColor Cyan
        if ($dialog.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK) {
            $romPath = $dialog.FileName
        }
    }
}

# Fallback para entrada de texto se o dialogo nao tiver sido usado
while (-not $romPath -or -not (Test-Path $romPath)) {
    Write-Host ""
    $romPath = Read-Host "  Por favor, digite ou cole o caminho completo para a sua ROM (.gb/.gbc)"
    if ($romPath) {
        $romPath = $romPath.Trim('"').Trim("'")
    }
    if (-not (Test-Path $romPath)) {
        Write-Host "  [ERRO] Arquivo nao encontrado! Tente novamente." -ForegroundColor Red
        $romPath = ""
    }
}

Write-Host "  [OK] ROM selecionada: $romPath" -ForegroundColor Green
Write-Host ""

# ------------------------------------------------------------------------------
# 2. VALIDAÇÃO TÉCNICA DA ROM
# ------------------------------------------------------------------------------
Write-Host "[2/5] Validando integridade do cabecalho da ROM..." -ForegroundColor Green
try {
    $stream = [System.IO.File]::OpenRead($romPath)
    $headerBytes = New-Object byte[] 512
    $bytesRead = $stream.Read($headerBytes, 0, 512)
    $fileLen = $stream.Length
    $stream.Close()

    # Extrai titulo (0x134 a 0x143)
    $titleBytes = $headerBytes[0x134..0x143]
    $title = [System.Text.Encoding]::ASCII.GetString($titleBytes).Trim([char]0, ' ')
    $cartType = $headerBytes[0x147]
    $romSizeCode = $headerBytes[0x148]
    $hdrChecksum = $headerBytes[0x14D]

    # Valida checksum do cabecalho
    $calcChk = 0
    for ($i = 0x134; $i -le 0x14C; $i++) {
        $calcChk = ($calcChk - $headerBytes[$i] - 1) -band 0xFF
    }
    $isValidChecksum = ($calcChk -eq $hdrChecksum)

    Write-Host "  -> Titulo do Jogo:     $title" -ForegroundColor Cyan
    Write-Host "  -> Tamanho do Arquivo: $fileLen bytes ($([math]::Round($fileLen / 1MB, 2)) MB)" -ForegroundColor Cyan
    Write-Host "  -> Tipo de Hardware:   0x$($cartType.ToString('X2'))" -ForegroundColor Cyan
    Write-Host "  -> Checksum:           0x$($hdrChecksum.ToString('X2')) (Valido: $isValidChecksum)" -ForegroundColor Cyan

    if (-not $isValidChecksum) {
        Write-Host "  [AVISO] O checksum do cabecalho nao corresponde ao padrao oficial." -ForegroundColor Yellow
        $cont = Read-Host "  Deseja continuar a instalacao mesmo assim? (S/N)"
        if ($cont -notmatch "^[sS]") {
            Write-Host "Instalacao cancelada pelo usuario." -ForegroundColor Red
            exit 1
        }
    } else {
        Write-Host "  [OK] ROM autentica e integra!" -ForegroundColor Green
    }
} catch {
    Write-Host "  [ERRO] Falha ao inspecionar a ROM: $_" -ForegroundColor Red
    exit 1
}
Write-Host ""

# ------------------------------------------------------------------------------
# 3. DETECÇÃO DO COMPILADOR C
# ------------------------------------------------------------------------------
Write-Host "[3/5] Detectando compilador C nativo (GCC)..." -ForegroundColor Green
$gccPath = ""

# Verifica se o GCC ja esta no PATH
$cmdGcc = Get-Command gcc.exe -ErrorAction SilentlyContinue
if ($cmdGcc) {
    $gccPath = $cmdGcc.Source
} else {
    # Procura nos diretorios comuns do MinGW / devkitPro / MSYS2
    $possiblePaths = @(
        "C:\devkitPro\msys2\mingw64\bin\gcc.exe",
        "C:\devkitPro\msys2\ucrt64\bin\gcc.exe",
        "C:\msys64\mingw64\bin\gcc.exe",
        "C:\msys64\ucrt64\bin\gcc.exe",
        "C:\MinGW\bin\gcc.exe",
        "C:\TDM-GCC-64\bin\gcc.exe"
    )
    foreach ($p in $possiblePaths) {
        if (Test-Path $p) {
            $gccPath = $p
            $gccDir = Split-Path -Parent $p
            $env:PATH = "$gccDir;" + $env:PATH
            break
        }
    }
}

if (-not $gccPath) {
    Write-Host "  [ERRO] Compilador GCC nao encontrado no sistema." -ForegroundColor Red
    Write-Host "  Por favor, certifique-se de que o MinGW ou devkitPro esteja instalado." -ForegroundColor Yellow
    exit 1
}

$gccVer = (& $gccPath -dumpversion) 2>$null
Write-Host "  [OK] Compilador encontrado: $gccPath (Versao $gccVer)" -ForegroundColor Green
Write-Host ""

# ------------------------------------------------------------------------------
# 4. RECOMPILAÇÃO DO PROJETO A PARTIR DO CÓDIGO-FONTE
# ------------------------------------------------------------------------------
Write-Host "[4/5] Recompilando o projeto a partir do codigo-fonte..." -ForegroundColor Green
$binDir = Join-Path $projectRoot "bin"
if (-not (Test-Path $binDir)) {
    New-Item -ItemType Directory -Path $binDir -Force | Out-Null
}

$srcWin32 = Join-Path $projectRoot "src\main_win32.c"
$outWin32 = Join-Path $binDir "YellowBall.exe"
$resIcon = Join-Path $projectRoot "src\yellowball_icon.res"

# Compila o recurso de icone. Se existir src\custom.ico (icone pessoal, fora do
# git), ele tem prioridade sobre o icone padrao src\yellowball.ico.
$customIcon = Join-Path $projectRoot "src\custom.ico"
$srcIcon = Join-Path $projectRoot "src\yellowball.ico"
$rcName = "yellowball_icon.rc"
if (Test-Path $customIcon) {
    $srcIcon = $customIcon
    $rcName = "custom_icon.rc"
    Set-Content -Path (Join-Path $projectRoot "src\$rcName") -Value '1 ICON "custom.ico"' -Encoding ASCII
    Write-Host "  -> Usando icone personalizado: src\custom.ico" -ForegroundColor Cyan
}
if (Test-Path $resIcon) { Remove-Item $resIcon -Force }
if (Test-Path $srcIcon) {
    Push-Location (Join-Path $projectRoot "src")
    & windres $rcName -O coff -o yellowball_icon.res
    Pop-Location
}

# SDK de conquistas do RecompLauncher (src\rl_achievements): compilado junto
# com os dois executaveis. Fora do launcher ele nao faz nada.
$achDir = Join-Path $projectRoot "src\rl_achievements"
$achArgs = @()
if (Test-Path $achDir) {
    $achArgs += Join-Path $achDir "src\rl_achievements.c"
    $achArgs += Join-Path $achDir "third_party\cjson\cJSON.c"
    $achArgs += Get-ChildItem (Join-Path $achDir "third_party\rcheevos\src") -Recurse -Filter *.c | ForEach-Object { $_.FullName }
    foreach ($inc in @("include", "third_party\rcheevos\include", "third_party\rcheevos\src", "third_party\cjson")) {
        $achArgs += "-I"
        $achArgs += Join-Path $achDir $inc
    }
    $achArgs += "-DRC_DISABLE_LUA"
}

Write-Host "  -> Compilando executavel nativo Win32 (Otimizacao -O3)..." -ForegroundColor Cyan
if (Test-Path $resIcon) {
    & gcc -O3 -mwindows "$srcWin32" $achArgs "$resIcon" -o "$outWin32" -lwinmm -lgdi32 -lcomdlg32
} else {
    & gcc -O3 -mwindows "$srcWin32" $achArgs -o "$outWin32" -lwinmm -lgdi32 -lcomdlg32
}
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $outWin32)) {
    Write-Host "  [ERRO] Falha durante a compilacao do executavel Win32." -ForegroundColor Red
    exit 1
}
Write-Host "  [OK] YellowBall.exe compilado com sucesso com icone!" -ForegroundColor Green

# Tenta compilar tambem a versao SDL2 se a biblioteca estiver presente
$srcSdl2 = Join-Path $projectRoot "src\main_sdl2.c"
$outSdl2 = Join-Path $binDir "YellowBall_SDL2.exe"
$sdlInclude = "C:\devkitPro\msys2\mingw64\include"
$sdlLib = "C:\devkitPro\msys2\mingw64\lib"

if ((Test-Path $srcSdl2) -and (Test-Path $sdlInclude)) {
    Write-Host "  -> Compilando executavel SDL2 com suporte a Gamepad..." -ForegroundColor Cyan
    if (Test-Path $resIcon) {
        & gcc -O3 "$srcSdl2" $achArgs "$resIcon" -o "$outSdl2" -I "$sdlInclude" -L "$sdlLib" -lmingw32 -lSDL2main -lSDL2 -lcomdlg32 -mwindows
    } else {
        & gcc -O3 "$srcSdl2" $achArgs -o "$outSdl2" -I "$sdlInclude" -L "$sdlLib" -lmingw32 -lSDL2main -lSDL2 -lcomdlg32 -mwindows
    }
    if ($LASTEXITCODE -eq 0 -and (Test-Path $outSdl2)) {
        Write-Host "  [OK] YellowBall_SDL2.exe compilado com sucesso!" -ForegroundColor Green
        # Copia SDL2.dll se necessario
        $sdlDllSrc = Join-Path $projectRoot "SDL2.dll"
        if (Test-Path $sdlDllSrc) {
            Copy-Item $sdlDllSrc -Destination $binDir -Force
        }
    }
}
Write-Host ""

# ------------------------------------------------------------------------------
# 5. CONFIGURAÇÃO DA INSTALAÇÃO & ATALHOS
# ------------------------------------------------------------------------------
Write-Host "[5/5] Configurando instalacao e arquivos de suporte..." -ForegroundColor Green

# 1. Copia a ROM do usuario para a pasta bin com o nome game.gb
$destRom = Join-Path $binDir "game.gb"
Copy-Item $romPath -Destination $destRom -Force
Write-Host "  -> ROM instalada em: $destRom" -ForegroundColor Cyan

# 2. Copia o icone para a pasta bin
$destIcon = Join-Path $binDir "yellowball.ico"
if (Test-Path $srcIcon) {
    Copy-Item $srcIcon -Destination $destIcon -Force
    Write-Host "  -> Icone instalado em: $destIcon" -ForegroundColor Cyan
}

# 3. Cria arquivo de configuracao
$configIni = Join-Path $binDir "config.ini"
@"
[Game]
rom_path=$destRom
title=$title
installed_at=$(Get-Date -Format "yyyy-MM-dd HH:mm:ss")
"@ | Set-Content -Path $configIni -Encoding UTF8
Write-Host "  -> Arquivo de configuracao gerado em: $configIni" -ForegroundColor Cyan

# 4. Cria pasta de saves
$savesDir = Join-Path $binDir "saves"
if (-not (Test-Path $savesDir)) {
    New-Item -ItemType Directory -Path $savesDir -Force | Out-Null
}

# 5. Cria script de execucao rapida na raiz e no bin
@"
@echo off
title YellowBall
start "" "%~dp0bin\YellowBall.exe"
exit
"@ | Set-Content -Path (Join-Path $projectRoot "Jogar_YellowBall.bat") -Encoding ASCII

@"
@echo off
title YellowBall
start "" "%~dp0YellowBall.exe"
exit
"@ | Set-Content -Path (Join-Path $binDir "Jogar.bat") -Encoding ASCII

# 6. Pergunta sobre atalho na Area de Trabalho
Write-Host ""
$createShortcut = Read-Host "Deseja criar um atalho no Desktop (Area de Trabalho)? (S/N ou Enter para [S])"
if ($createShortcut -notmatch "^[nN]") {
    try {
        $desktopPath = [Environment]::GetFolderPath("Desktop")
        $shortcutPath = Join-Path $desktopPath "YellowBall.lnk"
        $wshShell = New-Object -ComObject WScript.Shell
        $shortcut = $wshShell.CreateShortcut($shortcutPath)
        $shortcut.TargetPath = $outWin32
        $shortcut.WorkingDirectory = $binDir
        $shortcut.Description = "YellowBall (Nativo)"
        if (Test-Path $destIcon) {
            $shortcut.IconLocation = "$destIcon,0"
        } elseif (Test-Path $outWin32) {
            $shortcut.IconLocation = "$outWin32,0"
        }
        $shortcut.Save()
        Write-Host "  [OK] Atalho criado na Area de Trabalho com o icone: $shortcutPath" -ForegroundColor Green
    } catch {
        Write-Host "  [AVISO] Nao foi possivel criar o atalho automaticamente: $_" -ForegroundColor Yellow
    }
}

Write-Host ""
Write-Host "====================================================================" -ForegroundColor Green
Write-Host "                 INSTALACAO CONCLUIDA COM SUCESSO!                  " -ForegroundColor Green
Write-Host "====================================================================" -ForegroundColor Green
Write-Host ""
Write-Host "O projeto foi totalmente recompilado e vinculado a sua ROM."
Write-Host "Para jogar, voce pode:"
Write-Host "  1. Clicar duas vezes em 'Jogar_YellowBall.bat' na pasta principal"
Write-Host "  2. Clicar no atalho criado na Area de Trabalho (se selecionado)"
Write-Host "  3. Executar direto 'bin\YellowBall.exe'"
Write-Host ""

$playNow = Read-Host "Deseja iniciar o jogo agora? (S/N ou Enter para [S])"
if ($playNow -notmatch "^[nN]") {
    Start-Process -FilePath $outWin32 -WorkingDirectory $binDir
}
