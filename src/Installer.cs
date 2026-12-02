using System;
using System.IO;
using System.Text;
using System.Drawing;
using System.Diagnostics;
using System.Windows.Forms;
using System.ComponentModel;
using System.Collections.Generic;

namespace YellowBallInstaller
{
    public class InstallerForm : Form
    {
        private TextBox txtRomPath;
        private Button btnBrowse;
        private Label lblRomInfo;
        private Label lblCompilerInfo;
        private CheckBox chkDesktopShortcut;
        private CheckBox chkSdl2;
        private ProgressBar progressBar;
        private TextBox txtLog;
        private Button btnAction;

        private string projectRoot = "";
        private string detectedGcc = "";
        private bool isRomValid = false;
        // A unica ROM aceita: Pokemon Yellow (EUA), a mesma do projeto pret/pokeyellow.
        private const string RomSha1 = "cc7d03262ebfaf2f06772c1a480c7d9d5f4a38e1";
        private bool isInstalled = false;
        private string installedExePath = "";

        public InstallerForm()
        {
            InitializeComponent();
            DetermineProjectRoot();
            DetectCompiler();
            CheckForLocalRom();

            try {
                string icoPath = Path.Combine(projectRoot, "src", "custom.ico");
                if (!File.Exists(icoPath)) icoPath = Path.Combine(projectRoot, "src", "yellowball.ico");
                if (File.Exists(icoPath)) {
                    this.Icon = new Icon(icoPath);
                }
            } catch {}
        }

        private void InitializeComponent()
        {
            this.Text = "YellowBall - Instalador & Compilador Nativo";
            this.Size = new Size(720, 660);
            this.StartPosition = FormStartPosition.CenterScreen;
            this.FormBorderStyle = FormBorderStyle.FixedSingle;
            this.MaximizeBox = false;
            this.BackColor = Color.FromArgb(24, 24, 32);
            this.ForeColor = Color.White;
            this.Font = new Font("Segoe UI", 9.5f, FontStyle.Regular);
            this.AllowDrop = true;
            this.DragEnter += InstallerForm_DragEnter;
            this.DragDrop += InstallerForm_DragDrop;

            // 1. Header Panel
            Panel headerPanel = new Panel();
            headerPanel.Dock = DockStyle.Top;
            headerPanel.Height = 85;
            headerPanel.BackColor = Color.FromArgb(18, 18, 24);
            headerPanel.Paint += (s, e) => {
                using (Pen p = new Pen(Color.FromArgb(45, 45, 60))) {
                    e.Graphics.DrawLine(p, 0, headerPanel.Height - 1, headerPanel.Width, headerPanel.Height - 1);
                }
            };

            Label lblTitle = new Label();
            lblTitle.Text = "YELLOWBALL - POKÉMON YELLOW";
            lblTitle.Font = new Font("Segoe UI", 13f, FontStyle.Bold);
            lblTitle.ForeColor = Color.FromArgb(255, 204, 0); // YellowBall
            lblTitle.Location = new Point(24, 18);
            lblTitle.AutoSize = true;
            headerPanel.Controls.Add(lblTitle);

            Label lblSubtitle = new Label();
            lblSubtitle.Text = "Instalador Nativo & Compilação On-The-Fly para Windows (Modo BYOR - Bring Your Own ROM)";
            lblSubtitle.Font = new Font("Segoe UI", 9f);
            lblSubtitle.ForeColor = Color.FromArgb(170, 170, 190);
            lblSubtitle.Location = new Point(25, 46);
            lblSubtitle.AutoSize = true;
            headerPanel.Controls.Add(lblSubtitle);
            this.Controls.Add(headerPanel);

            // Main Content Container
            Panel content = new Panel();
            content.Location = new Point(24, 95);
            content.Size = new Size(656, 520);
            this.Controls.Add(content);

            int currentY = 10;

            // 2. ROM Selection
            Label lblRomPrompt = new Label();
            lblRomPrompt.Text = "Selecione o arquivo da sua ROM original (.gb ou .gbc):";
            lblRomPrompt.Font = new Font("Segoe UI", 9.5f, FontStyle.Bold);
            lblRomPrompt.Location = new Point(0, currentY);
            lblRomPrompt.AutoSize = true;
            content.Controls.Add(lblRomPrompt);

            currentY += 26;

            txtRomPath = new TextBox();
            txtRomPath.Location = new Point(0, currentY);
            txtRomPath.Size = new Size(530, 30);
            txtRomPath.BackColor = Color.FromArgb(36, 36, 48);
            txtRomPath.ForeColor = Color.White;
            txtRomPath.BorderStyle = BorderStyle.FixedSingle;
            txtRomPath.Font = new Font("Segoe UI", 9.5f);
            txtRomPath.TextChanged += (s, e) => ValidateRom(txtRomPath.Text);
            content.Controls.Add(txtRomPath);

            btnBrowse = new Button();
            btnBrowse.Text = "📁 Procurar...";
            btnBrowse.Location = new Point(540, currentY - 1);
            btnBrowse.Size = new Size(116, 28);
            btnBrowse.BackColor = Color.FromArgb(50, 50, 68);
            btnBrowse.ForeColor = Color.White;
            btnBrowse.FlatStyle = FlatStyle.Flat;
            btnBrowse.FlatAppearance.BorderColor = Color.FromArgb(70, 70, 95);
            btnBrowse.Cursor = Cursors.Hand;
            btnBrowse.Click += BtnBrowse_Click;
            content.Controls.Add(btnBrowse);

            currentY += 34;

            // ROM Info Card
            Panel pnlRomInfo = new Panel();
            pnlRomInfo.Location = new Point(0, currentY);
            pnlRomInfo.Size = new Size(656, 48);
            pnlRomInfo.BackColor = Color.FromArgb(28, 28, 38);
            pnlRomInfo.Paint += (s, e) => {
                using (Pen p = new Pen(Color.FromArgb(55, 55, 75))) {
                    e.Graphics.DrawRectangle(p, 0, 0, pnlRomInfo.Width - 1, pnlRomInfo.Height - 1);
                }
            };

            lblRomInfo = new Label();
            lblRomInfo.Text = "Aguardando seleção da ROM (você também pode arrastar o arquivo .gb para cá)...";
            lblRomInfo.ForeColor = Color.FromArgb(160, 160, 180);
            lblRomInfo.Location = new Point(12, 14);
            lblRomInfo.AutoSize = true;
            pnlRomInfo.Controls.Add(lblRomInfo);
            content.Controls.Add(pnlRomInfo);

            currentY += 56;

            // Compiler Status
            lblCompilerInfo = new Label();
            lblCompilerInfo.Text = "Detectando compilador...";
            lblCompilerInfo.ForeColor = Color.FromArgb(170, 170, 190);
            lblCompilerInfo.Location = new Point(0, currentY);
            lblCompilerInfo.AutoSize = true;
            content.Controls.Add(lblCompilerInfo);

            currentY += 26;

            // Options
            chkDesktopShortcut = new CheckBox();
            chkDesktopShortcut.Text = "Criar atalho na Área de Trabalho (Desktop)";
            chkDesktopShortcut.Checked = true;
            chkDesktopShortcut.Location = new Point(0, currentY);
            chkDesktopShortcut.AutoSize = true;
            content.Controls.Add(chkDesktopShortcut);

            chkSdl2 = new CheckBox();
            chkSdl2.Text = "Compilar versão SDL2 com suporte a Controle / Gamepad";
            chkSdl2.Checked = true;
            chkSdl2.Location = new Point(330, currentY);
            chkSdl2.AutoSize = true;
            content.Controls.Add(chkSdl2);

            currentY += 30;

            // Progress Bar
            progressBar = new ProgressBar();
            progressBar.Location = new Point(0, currentY);
            progressBar.Size = new Size(656, 12);
            progressBar.Value = 0;
            content.Controls.Add(progressBar);

            currentY += 18;

            // Log Console Box
            txtLog = new TextBox();
            txtLog.Location = new Point(0, currentY);
            txtLog.Size = new Size(656, 140);
            txtLog.Multiline = true;
            txtLog.ScrollBars = ScrollBars.Vertical;
            txtLog.ReadOnly = true;
            txtLog.BackColor = Color.FromArgb(14, 14, 20);
            txtLog.ForeColor = Color.FromArgb(140, 240, 160); // Matrix green
            txtLog.Font = new Font("Consolas", 8.5f);
            txtLog.BorderStyle = BorderStyle.FixedSingle;
            content.Controls.Add(txtLog);

            currentY += 148;

            // Action Button
            btnAction = new Button();
            btnAction.Text = "⚡ INSTALAR E RECOMPILAR";
            btnAction.Location = new Point(0, currentY);
            btnAction.Size = new Size(656, 44);
            btnAction.BackColor = Color.FromArgb(255, 204, 0); // YellowBall
            btnAction.ForeColor = Color.Black;
            btnAction.Font = new Font("Segoe UI", 11f, FontStyle.Bold);
            btnAction.FlatStyle = FlatStyle.Flat;
            btnAction.FlatAppearance.BorderSize = 0;
            btnAction.Cursor = Cursors.Hand;
            btnAction.Click += BtnAction_Click;
            content.Controls.Add(btnAction);

            AppendLog("Instalador iniciado com sucesso.");
            AppendLog(CanCompile() ? "O codigo-fonte em C sera compilado nativamente no seu computador." : "Modo pacote: os executaveis ja vem prontos, basta escolher a ROM.");
        }

        private void DetermineProjectRoot()
        {
            string baseDir = AppDomain.CurrentDomain.BaseDirectory;
            if (Directory.Exists(Path.Combine(baseDir, "src"))) {
                projectRoot = baseDir;
            } else if (Directory.Exists(Path.Combine(baseDir, "..\\src"))) {
                projectRoot = Path.GetFullPath(Path.Combine(baseDir, ".."));
            } else {
                projectRoot = baseDir;
            }
        }

        private void DetectCompiler()
        {
            string[] searchPaths = new string[] {
                "gcc.exe",
                "C:\\devkitPro\\msys2\\mingw64\\bin\\gcc.exe",
                "C:\\devkitPro\\msys2\\ucrt64\\bin\\gcc.exe",
                "C:\\msys64\\mingw64\\bin\\gcc.exe",
                "C:\\msys64\\ucrt64\\bin\\gcc.exe",
                "C:\\MinGW\\bin\\gcc.exe",
                "C:\\TDM-GCC-64\\bin\\gcc.exe"
            };

            foreach (string p in searchPaths) {
                if (p == "gcc.exe") {
                    try {
                        ProcessStartInfo psi = new ProcessStartInfo("gcc.exe", "--version");
                        psi.RedirectStandardOutput = true;
                        psi.UseShellExecute = false;
                        psi.CreateNoWindow = true;
                        using (Process proc = Process.Start(psi)) {
                            string ver = proc.StandardOutput.ReadLine();
                            proc.WaitForExit();
                            detectedGcc = "gcc.exe";
                            lblCompilerInfo.Text = "✔ Compilador detectado no PATH: " + ver;
                            lblCompilerInfo.ForeColor = Color.FromArgb(50, 215, 100);
                            return;
                        }
                    } catch { }
                } else if (File.Exists(p)) {
                    detectedGcc = p;
                    lblCompilerInfo.Text = "✔ Compilador nativo encontrado: MinGW-w64 GCC (" + p + ")";
                    lblCompilerInfo.ForeColor = Color.FromArgb(50, 215, 100);
                    return;
                }
            }

            if (HasPrebuilt()) {
                lblCompilerInfo.Text = "✔ Executáveis pré-compilados encontrados (compilador não é necessário).";
                lblCompilerInfo.ForeColor = Color.FromArgb(50, 215, 100);
            } else {
                lblCompilerInfo.Text = "⚠ Executáveis não encontrados em bin\\ e GCC não instalado. Extraia o .zip do release completo.";
                lblCompilerInfo.ForeColor = Color.FromArgb(255, 160, 60);
            }
        }

        private void CheckForLocalRom()
        {
            string[] files = Directory.GetFiles(projectRoot, "*.gb*");
            foreach (string f in files) {
                if (!f.EndsWith(".exe", StringComparison.OrdinalIgnoreCase) &&
                    !f.EndsWith(".res", StringComparison.OrdinalIgnoreCase)) {
                    txtRomPath.Text = f;
                    break;
                }
            }
        }

        private void InstallerForm_DragEnter(object sender, DragEventArgs e)
        {
            if (e.Data.GetDataPresent(DataFormats.FileDrop)) {
                e.Effect = DragDropEffects.Copy;
            }
        }

        private void InstallerForm_DragDrop(object sender, DragEventArgs e)
        {
            string[] files = (string[])e.Data.GetData(DataFormats.FileDrop);
            if (files != null && files.Length > 0) {
                txtRomPath.Text = files[0];
            }
        }

        private void BtnBrowse_Click(object sender, EventArgs e)
        {
            using (OpenFileDialog ofd = new OpenFileDialog()) {
                ofd.Title = "Selecione a ROM do Pokémon Yellow (EUA)";
                ofd.Filter = "ROMs de Game Boy (*.gb;*.gbc)|*.gb;*.gbc|Todos os Arquivos (*.*)|*.*";
                ofd.InitialDirectory = projectRoot;
                if (ofd.ShowDialog() == DialogResult.OK) {
                    txtRomPath.Text = ofd.FileName;
                }
            }
        }

        private void ValidateRom(string path)
        {
            if (string.IsNullOrEmpty(path) || !File.Exists(path)) {
                lblRomInfo.Text = "Aguardando seleção da ROM...";
                lblRomInfo.ForeColor = Color.FromArgb(160, 160, 180);
                isRomValid = false;
                return;
            }

            try {
                using (FileStream fs = File.OpenRead(path)) {
                    byte[] header = new byte[512];
                    int read = fs.Read(header, 0, 512);
                    long fileLen = fs.Length;

                    if (read < 0x150) {
                        lblRomInfo.Text = "❌ Arquivo muito pequeno para ser uma ROM de Game Boy.";
                        lblRomInfo.ForeColor = Color.FromArgb(240, 80, 80);
                        isRomValid = false;
                        return;
                    }

                    // Extract title
                    byte[] titleBytes = new byte[16];
                    Array.Copy(header, 0x134, titleBytes, 0, 16);
                    string title = Encoding.ASCII.GetString(titleBytes).Trim('\0', ' ');

                    // O YellowBall so roda o Pokemon Yellow (EUA): SHA-1 do arquivo inteiro.
                    fs.Position = 0;
                    string sha1;
                    using (var hasher = System.Security.Cryptography.SHA1.Create()) {
                        sha1 = BitConverter.ToString(hasher.ComputeHash(fs)).Replace("-", "").ToLowerInvariant();
                    }

                    if (sha1 == RomSha1) {
                        lblRomInfo.Text = string.Format("✔ Pokémon Yellow (EUA) | {0:F1} MB | SHA-1 conferido", (double)fileLen / (1024 * 1024));
                        lblRomInfo.ForeColor = Color.FromArgb(50, 220, 100);
                        isRomValid = true;
                    } else {
                        lblRomInfo.Text = string.Format("❌ \"{0}\" não é a ROM do Pokémon Yellow (EUA). O YellowBall só roda esse jogo.", title);
                        lblRomInfo.ForeColor = Color.FromArgb(240, 80, 80);
                        isRomValid = false;
                    }
                }
            } catch (Exception ex) {
                lblRomInfo.Text = "❌ Erro ao ler arquivo: " + ex.Message;
                lblRomInfo.ForeColor = Color.FromArgb(240, 80, 80);
                isRomValid = false;
            }
        }

        private void AppendLog(string message)
        {
            if (this.InvokeRequired) {
                this.Invoke(new Action<string>(AppendLog), message);
                return;
            }
            txtLog.AppendText(string.Format("[{0}] {1}\r\n", DateTime.Now.ToString("HH:mm:ss"), message));
            txtLog.SelectionStart = txtLog.Text.Length;
            txtLog.ScrollToCaret();
        }

        private void SetProgress(int percent)
        {
            if (this.InvokeRequired) {
                this.Invoke(new Action<int>(SetProgress), percent);
                return;
            }
            progressBar.Value = Math.Max(0, Math.Min(100, percent));
        }

        private void BtnAction_Click(object sender, EventArgs e)
        {
            if (isInstalled) {
                // Launch game!
                if (File.Exists(installedExePath)) {
                    ProcessStartInfo psi = new ProcessStartInfo(installedExePath);
                    psi.WorkingDirectory = Path.GetDirectoryName(installedExePath);
                    Process.Start(psi);
                    this.Close();
                }
                return;
            }

            if (!isRomValid || !File.Exists(txtRomPath.Text)) {
                MessageBox.Show("Por favor, selecione a ROM do Pokémon Yellow (EUA) antes de iniciar a instalação.",
                    "ROM Necessária", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }

            if (!CanCompile() && !HasPrebuilt()) {
                MessageBox.Show("Os executáveis do jogo não foram encontrados na pasta bin\\ e o compilador GCC não está instalado.\n\nBaixe novamente o pacote do release (.zip) e extraia todos os arquivos.",
                    "Arquivos não encontrados", MessageBoxButtons.OK, MessageBoxIcon.Error);
                return;
            }

            // Start background compile and install
            btnAction.Enabled = false;
            btnAction.Text = "⏳ RECOMPILANDO E INSTALANDO...";
            btnBrowse.Enabled = false;
            txtRomPath.Enabled = false;

            BackgroundWorker bw = new BackgroundWorker();
            bw.DoWork += Bw_DoWork;
            bw.RunWorkerCompleted += Bw_RunWorkerCompleted;
            bw.RunWorkerAsync(txtRomPath.Text);
        }

        // Compila a partir do codigo-fonte quando ha GCC e a pasta src/ (repositorio
        // clonado). Caso contrario usa os executaveis pre-compilados do release.
        private bool CanCompile()
        {
            return !string.IsNullOrEmpty(detectedGcc) &&
                   File.Exists(Path.Combine(projectRoot, "src", "main_win32.c"));
        }

        private bool HasPrebuilt()
        {
            return File.Exists(Path.Combine(projectRoot, "bin", "YellowBall.exe"));
        }

        private void Bw_DoWork(object sender, DoWorkEventArgs e)
        {
            string romPath = (string)e.Argument;
            string binDir = Path.Combine(projectRoot, "bin");
            string srcDir = Path.Combine(projectRoot, "src");
            string outWin32 = Path.Combine(binDir, "YellowBall.exe");
            string srcIco = Path.Combine(srcDir, "yellowball.ico");

            if (!Directory.Exists(binDir)) {
                Directory.CreateDirectory(binDir);
            }

            if (!CanCompile()) {
                AppendLog("1/5: Compilador não necessário: usando os executáveis pré-compilados do pacote.");
                AppendLog("2/5: ✔ bin/YellowBall.exe encontrado.");
                AppendLog(File.Exists(Path.Combine(binDir, "YellowBall_SDL2.exe"))
                    ? "3/5: ✔ bin/YellowBall_SDL2.exe encontrado (suporte a controle)."
                    : "3/5: Versão SDL2 não incluída no pacote (opcional).");
                SetProgress(70);
            } else if (!CompileFromSource(binDir, srcDir, outWin32, ref srcIco)) {
                e.Result = false;
                return;
            }

            InstallFiles(romPath, binDir, outWin32, srcIco);
            installedExePath = outWin32;
            e.Result = true;
        }

        // Fontes e flags do SDK de conquistas do RecompLauncher (src/rl_achievements),
        // compilado junto com os dois executaveis. Vazio se a pasta nao existir.
        private static string AchievementsGccArgs(string srcDir)
        {
            string ach = Path.Combine(srcDir, "rl_achievements");
            if (!Directory.Exists(ach)) return "";
            List<string> files = new List<string>();
            string tp = Path.Combine(ach, "third_party");
            files.Add(Path.Combine(Path.Combine(ach, "src"), "rl_achievements.c"));
            files.Add(Path.Combine(Path.Combine(tp, "cjson"), "cJSON.c"));
            files.AddRange(Directory.GetFiles(Path.Combine(Path.Combine(tp, "rcheevos"), "src"), "*.c", SearchOption.AllDirectories));
            StringBuilder sb = new StringBuilder();
            foreach (string f in files) sb.Append(" \"").Append(f).Append("\"");
            string[] incs = {
                Path.Combine(ach, "include"),
                Path.Combine(Path.Combine(tp, "rcheevos"), "include"),
                Path.Combine(Path.Combine(tp, "rcheevos"), "src"),
                Path.Combine(tp, "cjson")
            };
            foreach (string inc in incs)
                sb.Append(" -I \"").Append(inc).Append("\"");
            sb.Append(" -DRC_DISABLE_LUA");
            return sb.ToString();
        }

        private bool CompileFromSource(string binDir, string srcDir, string outWin32, ref string srcIco)
        {
            AppendLog("1/5: Iniciando processo de instalação e compilação...");
            SetProgress(15);

            // Add GCC directory to PATH if not already in system PATH
            if (detectedGcc != "gcc.exe" && File.Exists(detectedGcc)) {
                string gccDir = Path.GetDirectoryName(detectedGcc);
                string curPath = Environment.GetEnvironmentVariable("PATH");
                if (!curPath.Contains(gccDir)) {
                    Environment.SetEnvironmentVariable("PATH", gccDir + ";" + curPath);
                }
            }

            // Prepara o recurso de icone. src/custom.ico (icone pessoal, fora do git)
            // tem prioridade sobre o icone padrao src/yellowball.ico.
            string rcName = "yellowball_icon.rc";
            string customIco = Path.Combine(srcDir, "custom.ico");
            if (File.Exists(customIco)) {
                srcIco = customIco;
                rcName = "custom_icon.rc";
                File.WriteAllText(Path.Combine(srcDir, rcName), "1 ICON \"custom.ico\"\r\n");
                AppendLog("Usando ícone personalizado: src/custom.ico");
            }
            string resIcon = Path.Combine(srcDir, "yellowball_icon.res");
            try { if (File.Exists(resIcon)) File.Delete(resIcon); } catch {}
            if (File.Exists(srcIco)) {
                try {
                    ProcessStartInfo psiRes = new ProcessStartInfo("windres.exe", rcName + " -O coff -o yellowball_icon.res");
                    psiRes.WorkingDirectory = srcDir;
                    psiRes.CreateNoWindow = true;
                    psiRes.UseShellExecute = false;
                    using (Process pRes = Process.Start(psiRes)) {
                        pRes.WaitForExit();
                    }
                } catch {}
            }

            // Step 2: Compile Win32 Native executable
            AppendLog("2/5: Compilando YellowBall.exe a partir de src/main_win32.c...");
            string srcWin32 = Path.Combine(srcDir, "main_win32.c");

            string iconArg = File.Exists(resIcon) ? ("\"" + resIcon + "\"") : "";
            string achArgs = AchievementsGccArgs(srcDir);
            string gccArgs = string.Format("-O3 -mwindows \"{0}\"{3} {2} -o \"{1}\" -lwinmm -lgdi32 -lcomdlg32", srcWin32, outWin32, iconArg, achArgs);
            ProcessStartInfo psi = new ProcessStartInfo("gcc.exe", gccArgs);
            psi.RedirectStandardOutput = true;
            psi.RedirectStandardError = true;
            psi.UseShellExecute = false;
            psi.CreateNoWindow = true;

            using (Process p = Process.Start(psi)) {
                string err = p.StandardError.ReadToEnd();
                p.WaitForExit();
                if (p.ExitCode != 0 || !File.Exists(outWin32)) {
                    AppendLog("ERRO na compilação Win32: " + err);
                    return false;
                }
            }
            AppendLog("✔ YellowBall.exe compilado com sucesso com ícone!");
            SetProgress(45);

            // Step 3: Compile SDL2 version if selected
            if (chkSdl2.Checked) {
                AppendLog("3/5: Compilando YellowBall_SDL2.exe (suporte a Controle)...");
                string srcSdl2 = Path.Combine(srcDir, "main_sdl2.c");
                string outSdl2 = Path.Combine(binDir, "YellowBall_SDL2.exe");
                string sdlInc = "C:\\devkitPro\\msys2\\mingw64\\include";
                string sdlLib = "C:\\devkitPro\\msys2\\mingw64\\lib";

                if (File.Exists(srcSdl2) && Directory.Exists(sdlInc)) {
                    string sdlArgs = string.Format("-O3 \"{0}\"{5} {4} -o \"{1}\" -I \"{2}\" -L \"{3}\" -lmingw32 -lSDL2main -lSDL2 -lcomdlg32 -mwindows",
                        srcSdl2, outSdl2, sdlInc, sdlLib, iconArg, achArgs);
                    ProcessStartInfo psiSdl = new ProcessStartInfo("gcc.exe", sdlArgs);
                    psiSdl.RedirectStandardError = true;
                    psiSdl.UseShellExecute = false;
                    psiSdl.CreateNoWindow = true;
                    using (Process p2 = Process.Start(psiSdl)) {
                        // Le o stderr antes de esperar: se o GCC escrever muito e
                        // ninguem ler, o pipe enche e os dois ficam travados.
                        p2.StandardError.ReadToEnd();
                        p2.WaitForExit();
                        if (p2.ExitCode == 0 && File.Exists(outSdl2)) {
                            AppendLog("✔ YellowBall_SDL2.exe compilado com sucesso!");
                            string sdlDll = Path.Combine(projectRoot, "SDL2.dll");
                            if (File.Exists(sdlDll)) {
                                File.Copy(sdlDll, Path.Combine(binDir, "SDL2.dll"), true);
                            }
                        }
                    }
                }
            }
            SetProgress(70);
            return true;
        }

        private void InstallFiles(string romPath, string binDir, string outWin32, string srcIco)
        {
            // Step 4: Install ROM, icon and generate config
            AppendLog("4/5: Configurando ROM e arquivos do jogo...");
            string destRom = Path.Combine(binDir, "game.gb");
            File.Copy(romPath, destRom, true);
            AppendLog("✔ ROM vinculada em bin/game.gb");

            string destIco = Path.Combine(binDir, "yellowball.ico");
            if (File.Exists(srcIco) && !string.Equals(Path.GetFullPath(srcIco), Path.GetFullPath(destIco), StringComparison.OrdinalIgnoreCase)) {
                File.Copy(srcIco, destIco, true);
                AppendLog("✔ Ícone yellowball.ico instalado em bin/yellowball.ico");
            }

            string configIni = Path.Combine(binDir, "config.ini");
            string iniContent = string.Format("[Game]\r\nrom_path={0}\r\ninstalled_at={1}\r\n", destRom, DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss"));
            File.WriteAllText(configIni, iniContent, Encoding.UTF8);

            string savesDir = Path.Combine(binDir, "saves");
            if (!Directory.Exists(savesDir)) {
                Directory.CreateDirectory(savesDir);
            }

            // Create launcher batch files
            string launcherBat = Path.Combine(projectRoot, "Jogar_YellowBall.bat");
            File.WriteAllText(launcherBat, "@echo off\r\nstart \"\" \"%~dp0bin\\YellowBall.exe\"\r\nexit\r\n");

            SetProgress(85);

            // Step 5: Desktop Shortcut
            if (chkDesktopShortcut.Checked) {
                AppendLog("5/5: Criando atalho na Área de Trabalho com ícone...");
                try {
                    string desktop = Environment.GetFolderPath(Environment.SpecialFolder.Desktop);
                    string shortcutPath = Path.Combine(desktop, "YellowBall.lnk");

                    Type shellType = Type.GetTypeFromProgID("WScript.Shell");
                    dynamic shell = Activator.CreateInstance(shellType);
                    dynamic shortcut = shell.CreateShortcut(shortcutPath);
                    shortcut.TargetPath = outWin32;
                    shortcut.WorkingDirectory = binDir;
                    shortcut.Description = "YellowBall - Edição Nativa para Windows";
                    if (File.Exists(destIco)) {
                        shortcut.IconLocation = destIco + ",0";
                    } else if (File.Exists(outWin32)) {
                        shortcut.IconLocation = outWin32 + ",0";
                    }
                    shortcut.Save();
                    AppendLog("✔ Atalho criado no Desktop com o ícone!");
                } catch (Exception ex) {
                    AppendLog("Aviso sobre atalho: " + ex.Message);
                }
            }

            SetProgress(100);
            AppendLog("=================================================");
            AppendLog("INSTALAÇÃO CONCLUÍDA COM SUCESSO!");
            AppendLog("=================================================");
        }

        private void Bw_RunWorkerCompleted(object sender, RunWorkerCompletedEventArgs e)
        {
            if (e.Result is bool && (bool)e.Result) {
                isInstalled = true;
                btnAction.Enabled = true;
                btnAction.BackColor = Color.FromArgb(34, 197, 94); // Modern emerald green
                btnAction.ForeColor = Color.White;
                btnAction.Text = "🎮 JOGAR YELLOWBALL AGORA";

                MessageBox.Show(
                    "YellowBall foi instalado com sucesso na sua máquina!\n\nVocê já pode jogar clicando no botão verde ou através do atalho criado na Área de Trabalho.",
                    "Instalação Concluída", MessageBoxButtons.OK, MessageBoxIcon.Information);
            } else {
                btnAction.Enabled = true;
                btnAction.Text = "TENTAR INSTALAR NOVAMENTE";
                btnBrowse.Enabled = true;
                txtRomPath.Enabled = true;

                MessageBox.Show("Ocorreu um erro durante a instalação. Verifique as mensagens no painel de log.",
                    "Falha na Instalação", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        [STAThread]
        public static void Main()
        {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new InstallerForm());
        }
    }
}
