# ==============================================================================
#  Desinstalador - YellowBall (Windows)
#  Remove tudo o que o instalador gerou. O codigo-fonte nao e tocado.
#
#  Uso: powershell -ExecutionPolicy Bypass -File uninstaller.ps1 [-Sim]
#       -Sim : nao pergunta nada (mantem os saves, remove a copia da ROM)
# ==============================================================================
param([switch]$Sim)

[Console]::OutputEncoding = [System.Text.Encoding]::UTF8

$projectRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $projectRoot) { $projectRoot = (Get-Location).Path }
$binDir   = Join-Path $projectRoot "bin"
$savesDir = Join-Path $binDir "saves"

function Confirm-Choice([string]$question, [bool]$default) {
    if ($Sim) { return $default }
    $hint = if ($default) { "S/n" } else { "s/N" }
    $answer = Read-Host "$question ($hint)"
    if ([string]::IsNullOrWhiteSpace($answer)) { return $default }
    return ($answer -match "^[sSyY]")
}

function Remove-IfExists([string]$path) {
    if (Test-Path -LiteralPath $path) {
        Remove-Item -LiteralPath $path -Recurse -Force -ErrorAction Stop
        Write-Host "  [-] Removido: $path" -ForegroundColor Gray
    }
}

Clear-Host
Write-Host "====================================================================" -ForegroundColor Cyan
Write-Host "                  DESINSTALADOR - YELLOWBALL (WINDOWS)              " -ForegroundColor Yellow
Write-Host "====================================================================" -ForegroundColor Cyan
Write-Host ""
Write-Host "Serao removidos: a ROM instalada, os saves (com opcao de backup), a"
Write-Host "configuracao, o atalho da Area de Trabalho e o Jogar_YellowBall.bat."
Write-Host "O instalador e o codigo-fonte NAO serao apagados."
Write-Host ""

if (-not (Confirm-Choice "Deseja desinstalar o YellowBall?" $true)) {
    Write-Host "Desinstalacao cancelada." -ForegroundColor Yellow
    exit 0
}
Write-Host ""

# ------------------------------------------------------------------------------
# 1. Fecha o jogo se estiver aberto (para liberar os arquivos)
# ------------------------------------------------------------------------------
$running = Get-Process -ErrorAction SilentlyContinue | Where-Object {
    $_.Path -and $_.Path.StartsWith($binDir, [System.StringComparison]::OrdinalIgnoreCase)
}
if ($running) {
    Write-Host "[1/4] O jogo esta aberto." -ForegroundColor Yellow
    if (-not (Confirm-Choice "  Fechar o jogo agora? (o progresso nao salvo pode ser perdido)" $true)) {
        Write-Host "Feche o jogo e execute o desinstalador novamente." -ForegroundColor Yellow
        exit 1
    }
    $running | ForEach-Object { $_.CloseMainWindow() | Out-Null }
    Start-Sleep -Seconds 2
    $running | Where-Object { -not $_.HasExited } | Stop-Process -Force -ErrorAction SilentlyContinue
    Write-Host "  [OK] Jogo fechado." -ForegroundColor Green
} else {
    Write-Host "[1/4] O jogo nao esta em execucao." -ForegroundColor Green
}

# ------------------------------------------------------------------------------
# 2. Backup dos saves e da ROM (opcional)
# ------------------------------------------------------------------------------
Write-Host "[2/4] Saves e ROM..." -ForegroundColor Green
$backupDir = Join-Path $projectRoot ("backup_saves_" + (Get-Date -Format "yyyyMMdd_HHmmss"))

$saveFiles = @()
if (Test-Path $savesDir) { $saveFiles = @(Get-ChildItem -Path $savesDir -Filter *.sav -File) }
if ($saveFiles.Count -gt 0) {
    if (Confirm-Choice "  Encontrados $($saveFiles.Count) arquivo(s) de save. Guardar uma copia antes de remover?" $true) {
        New-Item -ItemType Directory -Path $backupDir -Force | Out-Null
        $saveFiles | Copy-Item -Destination $backupDir -Force
        Write-Host "  [OK] Saves copiados para: $backupDir" -ForegroundColor Green
    } else {
        Write-Host "  -> Os saves serao apagados." -ForegroundColor Yellow
    }
} else {
    Write-Host "  -> Nenhum save encontrado." -ForegroundColor Gray
}

$romCopy = Join-Path $binDir "game.gb"
if (Test-Path $romCopy) {
    Write-Host "  A pasta bin\ contem a copia da ROM usada pelo jogo (bin\game.gb)."
    if (Confirm-Choice "  Guardar essa copia da ROM antes de remover?" $false) {
        New-Item -ItemType Directory -Path $backupDir -Force | Out-Null
        Copy-Item $romCopy -Destination $backupDir -Force
        Write-Host "  [OK] ROM copiada para: $backupDir" -ForegroundColor Green
    }
}

# ------------------------------------------------------------------------------
# 3. Atalhos da Area de Trabalho
# ------------------------------------------------------------------------------
# Remove atalhos que apontam para a pasta bin\ deste projeto e tambem atalhos
# quebrados de instalacoes antigas (alvo *Yellow*.exe que nao existe mais).
Write-Host "[3/4] Removendo atalhos..." -ForegroundColor Green
$desktops = @([Environment]::GetFolderPath("Desktop"), [Environment]::GetFolderPath("CommonDesktopDirectory")) |
    Where-Object { $_ -and (Test-Path $_) } | Select-Object -Unique
$wsh = New-Object -ComObject WScript.Shell
$removedShortcuts = 0
foreach ($desk in $desktops) {
    foreach ($lnk in Get-ChildItem -Path $desk -Filter *.lnk -File -ErrorAction SilentlyContinue) {
        try {
            $target = $wsh.CreateShortcut($lnk.FullName).TargetPath
        } catch { continue }
        if (-not $target) { continue }
        $pointsHere = $target.StartsWith($binDir, [System.StringComparison]::OrdinalIgnoreCase)
        $brokenOld  = (-not (Test-Path -LiteralPath $target)) -and ((Split-Path $target -Leaf) -like "*Yellow*.exe")
        if ($pointsHere -or $brokenOld) {
            try {
                Remove-Item -LiteralPath $lnk.FullName -Force -ErrorAction Stop
                Write-Host "  [-] Atalho removido: $($lnk.FullName)" -ForegroundColor Gray
                $removedShortcuts++
            } catch {
                Write-Host "  [AVISO] Nao foi possivel remover $($lnk.FullName): $_" -ForegroundColor Yellow
            }
        }
    }
}
if ($removedShortcuts -eq 0) { Write-Host "  -> Nenhum atalho encontrado." -ForegroundColor Gray }

# ------------------------------------------------------------------------------
# 4. Arquivos gerados pela instalacao
# ------------------------------------------------------------------------------
Write-Host "[4/4] Removendo arquivos da instalacao..." -ForegroundColor Green
# Repositorio clonado (tem src\): bin\ e todo gerado pela compilacao -> apaga tudo.
# Pacote do release (sem src\): os executaveis vieram no .zip -> apaga apenas o
# que a instalacao criou, para que seja possivel reinstalar depois.
$releaseMode = -not (Test-Path (Join-Path $projectRoot "src\main_win32.c"))
if ($releaseMode) {
    $toRemove = @(
        (Join-Path $binDir "game.gb"),
        (Join-Path $binDir "config.ini"),
        $savesDir
    )
} else {
    $toRemove = @(
        $binDir,
        (Join-Path $projectRoot "src\yellowball_icon.res"),
        (Join-Path $projectRoot "src\custom_icon.rc")
    )
}
$toRemove += (Join-Path $projectRoot "Jogar_YellowBall.bat")
$errors = 0
foreach ($path in $toRemove) {
    try { Remove-IfExists $path }
    catch {
        Write-Host "  [ERRO] Nao foi possivel remover $path : $_" -ForegroundColor Red
        $errors++
    }
}

Write-Host ""
if ($errors -eq 0) {
    Write-Host "====================================================================" -ForegroundColor Green
    Write-Host "                DESINSTALACAO CONCLUIDA COM SUCESSO!                " -ForegroundColor Green
    Write-Host "====================================================================" -ForegroundColor Green
    if (Test-Path $backupDir) { Write-Host "Backup mantido em: $backupDir" -ForegroundColor Cyan }
    Write-Host "Para reinstalar, execute o instalador novamente."
    if ($releaseMode) {
        Write-Host "Para remover o YellowBall por completo, apague esta pasta: $projectRoot"
    }
} else {
    Write-Host "Desinstalacao concluida com $errors erro(s). Verifique as mensagens acima." -ForegroundColor Yellow
}
if (-not $Sim) { Write-Host ""; Read-Host "Pressione Enter para sair" | Out-Null }
