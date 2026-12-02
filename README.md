# YellowBall — Pokémon Yellow nativo para Windows

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

Pokémon Yellow nativo para Windows, sobre um núcleo de emulação de Game Boy, com instalador gráfico e compilação na própria máquina. O YellowBall roda **só** o Pokémon Yellow americano: a ROM é conferida pelo SHA-1 (`cc7d03262ebfaf2f06772c1a480c7d9d5f4a38e1`, a mesma do projeto [pret/pokeyellow](https://github.com/pret/pokeyellow)), e qualquer outra ROM é recusada.

- **Nenhuma ROM incluída**: este repositório contém apenas código-fonte. Você precisa fornecer sua própria ROM do Pokémon Yellow (EUA), obtida legalmente a partir de um cartucho que você possui (modo *BYOR — Bring Your Own ROM*).
- **Instalador gráfico** (`src/Installer.cs`): interface em Dark Mode, Drag & Drop, barra de progresso e log de compilação em tempo real.
- **Compilação on-the-fly**: o instalador detecta o GCC (MinGW) e compila o código-fonte durante a instalação.

---

## 📦 Download (recomendado)

1. Baixe o arquivo **`YellowBall-vX.Y.Z-Windows-x64.zip`** na página de [Releases](../../releases). Não use o "Source code (zip)", que contém só o código-fonte.
2. Extraia o `.zip` inteiro numa pasta (por exemplo `C:\Jogos\YellowBall`).
3. Abra o **`Instalador.exe`**, escolha a sua ROM e clique em **INSTALAR**. Não é preciso compilador: os executáveis já vêm prontos.

> **"O Windows protegeu o computador"**: os executáveis não têm assinatura digital paga, então o SmartScreen pode mostrar esse aviso. Clique em **Mais informações → Executar assim mesmo**. Se preferir, compile você mesmo a partir do código (abaixo).

### Pelo RecompLauncher

O YellowBall também funciona com o [RecompLauncher](https://recomplauncher.com): ele instala e atualiza o emulador, pede a sua ROM do Pokémon Yellow (`.gb` ou `.gbc`) uma única vez e inicia o jogo direto pelo botão Play, sem passar pelo `Instalador.exe`. Os saves ficam em `bin\saves` e entram nos backups do launcher. Tudo isso vem do arquivo `recomplauncher.json`, que vai em cada release.

**Conquistas:** o YellowBall reporta conquistas ao RecompLauncher pelo SDK [Recomp Achievements](https://github.com/elripalda/RecompAchievements) (`src/rl_achievements`). As regras ficam numa lista hospedada pelo launcher e leem a memória do Game Boy, nos mesmos endereços do rcheevos/RetroAchievements. O `src/pokeyellow_ach.h` lê a RAM do jogo e dispara os eventos da lista cadastrada no launcher (ginásios, Liga, Pokédex e outros). Fora do launcher, o SDK não faz nada. Usar o **turbo** faz as conquistas daquela sessão contarem como *Casual*, e não como *Ranked*.

## 🛠️ Compilar a partir do código-fonte

Para quem clonou o repositório e tem o GCC (MinGW-w64) instalado:

1. Rode o script `installer.ps1` (`powershell -ExecutionPolicy Bypass -File installer.ps1`), **ou** compile o instalador gráfico `src/Installer.cs` como `Instalador.exe` na raiz do projeto e abra-o (ou use o `Instalar.bat`).
2. Na janela que se abrir:
   - Clique em **📁 Procurar...** para selecionar sua ROM do Pokémon Yellow (EUA), ou **arraste e solte o arquivo** na janela.
   - O instalador confere o SHA-1 da ROM e recusa qualquer outra.
   - Clique em **⚡ INSTALAR E RECOMPILAR**.
3. O progresso e o log do GCC aparecem em tempo real.
4. Ao concluir, o jogo pode ser iniciado pelo botão **🎮 JOGAR**, pelo `Jogar_YellowBall.bat` ou pelo atalho criado na Área de Trabalho.

### Ícone personalizado
Coloque qualquer arquivo `.ico` seu em `src/custom.ico` e reinstale: ele passa a ser usado no executável e no atalho no lugar do ícone padrão. Esse arquivo é ignorado pelo git e nunca vai para o repositório.

### Desinstalar
Dê dois cliques em **`Desinstalar.bat`** (ou rode `uninstaller.ps1`). Ele:
- fecha o jogo, se estiver aberto;
- oferece guardar uma cópia dos saves (e, se você quiser, da ROM) numa pasta `backup_saves_<data>`;
- remove o atalho da Área de Trabalho, a pasta `bin/` e o `Jogar_YellowBall.bat`.

O código-fonte não é apagado. Para não ter nenhuma pergunta: `Desinstalar.bat -Sim` (mantém os saves e remove a cópia da ROM).

### Gerar um release
```powershell
powershell -ExecutionPolicy Bypass -File build_release.ps1 -Version 1.0.2
```
Gera `dist/YellowBall-v1.0.2-Windows-x64.zip` com os executáveis prontos e o `recomplauncher.json` na raiz do pacote (sem `-Version`, usa a versão atual, 1.0.2). O script sempre usa o ícone padrão e aborta se encontrar ROM, saves, `config.ini` ou `src/custom.ico` no pacote.

### Requisitos (para compilar)
- Windows 10/11 x64
- GCC (MinGW-w64) no `PATH`
- SDL2 (opcional, apenas para a versão com suporte a controle)

---

## 🎮 Controles

| Ação Game Boy | Teclado Principal | Alternativo | Controle Xbox / USB |
| :--- | :--- | :--- | :--- |
| **D-Pad (Mover)** | **Setas** (Cima, Baixo, Esq, Dir) | **W, A, S, D** | D-Pad ou Analógico Esquerdo |
| **Botão A** | **Z** | **J** | Botão **A** |
| **Botão B** | **X** | **K** | Botão **B** ou **X** |
| **START** | **Enter** | - | **Start** |
| **SELECT** | **Shift** ou **Backspace** | - | **Back / Select** |
| **Modo TURBO (4x)** | **Espaço** (Segurar) | **Tab** | Gatilho **RB / R1** |
| **Alternar Paleta** | **P** (*Yellow*, *DMG Verde*, *Pocket*, *Light*) | - | - |
| **Resetar Jogo** | **R** | - | - |
| **Som Liga/Desliga** | **M** | - | - |
| **Tela Cheia** | **F11** ou **Alt+Enter** | - | - |

---

## 📁 Estrutura de arquivos

```
YellowBall/
├── installer.ps1           <- Instalador/compilador em PowerShell
├── Instalar.bat            <- Abre o Instalador.exe (compilado a partir de src/Installer.cs)
├── build_release.ps1       <- Gera o .zip do release em dist/
├── recomplauncher.json     <- Suporte ao RecompLauncher (vai na raiz de cada release)
├── docs/doacao.png         <- QR code de doação
├── uninstaller.ps1         <- Desinstalador
├── Desinstalar.bat         <- Atalho para o uninstaller.ps1
├── src/                    <- Código-fonte (SEM ROM embutida)
│   ├── main_win32.c        <- Frontend Win32 GDI puro (zero dependências)
│   ├── main_sdl2.c         <- Frontend com aceleração SDL2 e suporte a Gamepad
│   ├── peanut_gb.h         <- Núcleo de emulação (Peanut-GB, licença MIT)
│   ├── apu.h               <- Emulação do som (4 canais do Game Boy)
│   ├── rom_check.h         <- Aceita só a ROM do Pokémon Yellow (EUA), pelo SHA-1
│   ├── rl_gb_bridge.h      <- Liga o emulador às conquistas do RecompLauncher
│   ├── pokeyellow_ach.h    <- Eventos de conquista do Pokémon Yellow (EUA)
│   ├── rl_achievements/    <- SDK Recomp Achievements (com rcheevos e cJSON)
│   ├── yellowball.ico      <- Ícone do aplicativo
│   ├── yellowball_icon.rc  <- Recurso de ícone do Windows
│   └── Installer.cs        <- Código-fonte do instalador gráfico
└── bin/                    <- Gerado pelo instalador (não versionado)
    ├── YellowBall.exe      <- Binário compilado na sua máquina
    ├── game.gb             <- Sua ROM
    ├── config.ini          <- Configurações de inicialização
    └── saves/              <- Salvamentos (.sav)
```

---

## 💛 Apoie o projeto

O YellowBall é gratuito e de código aberto. Se ele foi útil para você e quiser contribuir com qualquer valor, é só escanear o QR code abaixo. Toda ajuda é bem-vinda!

<p align="center">
  <img src="docs/doacao.png" alt="QR code para doação" width="240">
</p>

---

## 📜 Créditos e avisos legais

- Núcleo de emulação: [Peanut-GB](https://github.com/deltabeard/Peanut-GB), © Mahyar Koshkouei — licença MIT (ver cabeçalho de `src/peanut_gb.h`), com trechos do [SameBoy](https://github.com/LIJI32/SameBoy) © Lior Halphon (MIT).
- Este projeto não é afiliado, associado ou endossado pela Nintendo. "Game Boy" é marca registrada da Nintendo.
- Nenhuma ROM, BIOS ou outro material protegido por direitos autorais é distribuído neste repositório.
