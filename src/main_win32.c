#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#define ENABLE_LCD 1
#define ENABLE_SOUND 1
#include "apu.h"
#include "peanut_gb.h"
#include "rl_gb_bridge.h"
#include "pokeyellow_ach.h"
#include "rom_check.h"

#define YB_WRONG_ROM_MSG \
    "Esta ROM nao e o Pokemon Yellow (EUA).\n\n" \
    "O YellowBall so roda a ROM americana do Pokemon Yellow, copiada de um cartucho seu " \
    "(SHA-1 " YB_ROM_SHA1 ")."

#define GAME_WIDTH    160
#define GAME_HEIGHT   144
#define DEFAULT_SCALE 3

static char g_rom_path[MAX_PATH] = "";
static char g_save_path[MAX_PATH] = "";
static char g_exe_dir[MAX_PATH] = "";

static uint8_t *rom_data = NULL;
static size_t rom_size = 0;
static uint8_t cart_ram[32768];
static bool cart_ram_dirty = false;

static uint32_t screen_buffer[GAME_HEIGHT][GAME_WIDTH];
static BITMAPINFO bmi;

// Color Palettes (XRGB 8888)
enum PaletteType {
    PALETTE_YELLOW = 0,
    PALETTE_DMG_GREEN,
    PALETTE_GRAYSCALE,
    PALETTE_GB_LIGHT,
    PALETTE_COUNT
};

static int current_palette = PALETTE_YELLOW;
static const char *palette_names[PALETTE_COUNT] = {
    "YellowBall SGB",
    "Classic DMG Green",
    "Pocket Grayscale",
    "Game Boy Light"
};

static const uint32_t palettes[PALETTE_COUNT][4] = {
    // 0: YellowBall SGB Warm
    { 0xFFFEEB, 0xFEC040, 0x904000, 0x201000 },
    // 1: Classic DMG Green
    { 0xE0F8D0, 0x88C070, 0x346856, 0x081820 },
    // 2: Pocket Grayscale
    { 0xFFFFFF, 0xAAAAAA, 0x555555, 0x000000 },
    // 3: Game Boy Light
    { 0x38F8B8, 0x20B888, 0x107050, 0x083820 }
};

static uint8_t gb_rom_read(struct gb_s *gb, const uint_fast32_t addr) {
    if (addr < rom_size) return rom_data[addr];
    return 0xFF;
}

static uint8_t gb_cart_ram_read(struct gb_s *gb, const uint_fast32_t addr) {
    return cart_ram[addr & 0x7FFF];
}

static void gb_cart_ram_write(struct gb_s *gb, const uint_fast32_t addr, const uint8_t val) {
    cart_ram[addr & 0x7FFF] = val;
    cart_ram_dirty = true;
}

static void gb_error(struct gb_s *gb, const enum gb_error_e err, const uint16_t addr) {
}

static void lcd_draw_line(struct gb_s *gb, const uint8_t *pixels, const uint_fast8_t line) {
    const uint32_t *pal = palettes[current_palette];
    for (int x = 0; x < GAME_WIDTH; x++) {
        uint8_t c = pixels[x] & 0x03;
        screen_buffer[line][x] = pal[c];
    }
}

static void get_executable_directory() {
    GetModuleFileNameA(NULL, g_exe_dir, MAX_PATH);
    char *last_slash = strrchr(g_exe_dir, '\\');
    if (last_slash) *last_slash = '\0';
}

static void setup_save_path() {
    char saves_dir[MAX_PATH];
    snprintf(saves_dir, sizeof(saves_dir), "%s\\saves", g_exe_dir);
    CreateDirectoryA(saves_dir, NULL);
    snprintf(g_save_path, sizeof(g_save_path), "%s\\yellowball.sav", saves_dir);
}

// Retorna true se havia um save no disco.
static bool load_save_file() {
    FILE *f = fopen(g_save_path, "rb");
    if (f) {
        fread(cart_ram, 1, sizeof(cart_ram), f);
        fclose(f);
        cart_ram_dirty = false;
        return true;
    }
    memset(cart_ram, 0xFF, sizeof(cart_ram));
    return false;
}

static void save_save_file() {
    if (!cart_ram_dirty || g_save_path[0] == '\0') return;
    FILE *f = fopen(g_save_path, "wb");
    if (f) {
        fwrite(cart_ram, 1, sizeof(cart_ram), f);
        fclose(f);
        cart_ram_dirty = false;
    }
}

static bool pick_rom_file(HWND hwnd, char *out_path, DWORD max_len) {
    OPENFILENAMEA ofn;
    char file_buf[MAX_PATH] = "";
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = "Game Boy ROM (*.gb;*.gbc)\0*.gb;*.gbc\0Todos os Arquivos (*.*)\0*.*\0";
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = "Selecione a ROM do Pokemon Yellow (EUA)";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;

    if (GetOpenFileNameA(&ofn)) {
        strncpy(out_path, file_buf, max_len);
        return true;
    }
    return false;
}

static bool resolve_rom_path(const char *cmd_line) {
    // 1. Argument passed in command line
    if (cmd_line && strlen(cmd_line) > 0) {
        char temp[MAX_PATH];
        strncpy(temp, cmd_line, sizeof(temp));
        // Strip quotes
        char *start = temp;
        if (*start == '"') {
            start++;
            char *end = strrchr(start, '"');
            if (end) *end = '\0';
        }
        if (GetFileAttributesA(start) != INVALID_FILE_ATTRIBUTES) {
            strncpy(g_rom_path, start, sizeof(g_rom_path));
            return true;
        }
    }

    // 2. config.ini ao lado do exe (so se ainda for a ROM certa)
    char config_path[MAX_PATH];
    snprintf(config_path, sizeof(config_path), "%s\\config.ini", g_exe_dir);
    if (GetFileAttributesA(config_path) != INVALID_FILE_ATTRIBUTES) {
        char ini_rom[MAX_PATH] = "";
        GetPrivateProfileStringA("Game", "rom_path", "", ini_rom, sizeof(ini_rom), config_path);
        if (strlen(ini_rom) > 0 && yb_file_is_yellow(ini_rom)) {
            strncpy(g_rom_path, ini_rom, sizeof(g_rom_path));
            return true;
        }
    }

    // 3. game.gb ao lado do exe
    char default_local[MAX_PATH];
    snprintf(default_local, sizeof(default_local), "%s\\game.gb", g_exe_dir);
    if (yb_file_is_yellow(default_local)) {
        strncpy(g_rom_path, default_local, sizeof(g_rom_path));
        return true;
    }

    // 4. Janela para escolher a ROM, ate escolher a certa ou cancelar
    while (pick_rom_file(NULL, g_rom_path, sizeof(g_rom_path))) {
        if (yb_file_is_yellow(g_rom_path)) {
            WritePrivateProfileStringA("Game", "rom_path", g_rom_path, config_path);
            return true;
        }
        MessageBoxA(NULL, YB_WRONG_ROM_MSG, "YellowBall", MB_ICONWARNING);
    }

    return false;
}

// ---------------------------------------------------------------------------
// Saida de audio (waveOut). Cada buffer guarda o audio de um quadro emulado.
// ---------------------------------------------------------------------------
#define AUDIO_BUFFERS     8
#define AUDIO_MAX_QUEUED  5   // limite de quadros enfileirados (~83 ms de latencia)

static HWAVEOUT g_wave = NULL;
static WAVEHDR g_wave_hdr[AUDIO_BUFFERS];
static int16_t g_wave_mem[AUDIO_BUFFERS][APU_MAX_FRAME_SAMPLES * 2];
static int g_wave_next = 0;
static bool g_muted = false;

static void audio_open(void) {
    WAVEFORMATEX wf;
    memset(&wf, 0, sizeof(wf));
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = 2;
    wf.nSamplesPerSec = APU_SAMPLE_RATE;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = wf.nChannels * wf.wBitsPerSample / 8;
    wf.nAvgBytesPerSec = wf.nSamplesPerSec * wf.nBlockAlign;
    if (waveOutOpen(&g_wave, WAVE_MAPPER, &wf, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        g_wave = NULL;  // sem dispositivo de audio: o jogo roda mudo
    }
    memset(g_wave_hdr, 0, sizeof(g_wave_hdr));
}

static int audio_queued(void) {
    int n = 0;
    for (int i = 0; i < AUDIO_BUFFERS; i++) {
        if ((g_wave_hdr[i].dwFlags & WHDR_PREPARED) && !(g_wave_hdr[i].dwFlags & WHDR_DONE)) n++;
    }
    return n;
}

static void audio_submit(const int16_t *samples, int count) {
    if (!g_wave || count <= 0) return;
    WAVEHDR *h = &g_wave_hdr[g_wave_next];
    if ((h->dwFlags & WHDR_PREPARED) && !(h->dwFlags & WHDR_DONE)) return;  // fila cheia
    if (h->dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(g_wave, h, sizeof(WAVEHDR));

    memcpy(g_wave_mem[g_wave_next], samples, (size_t)count * 2 * sizeof(int16_t));
    memset(h, 0, sizeof(WAVEHDR));
    h->lpData = (LPSTR)g_wave_mem[g_wave_next];
    h->dwBufferLength = (DWORD)(count * 2 * sizeof(int16_t));
    waveOutPrepareHeader(g_wave, h, sizeof(WAVEHDR));
    waveOutWrite(g_wave, h, sizeof(WAVEHDR));
    g_wave_next = (g_wave_next + 1) % AUDIO_BUFFERS;
}

// Envia o audio de um quadro, mantendo uma pequena reserva para evitar estalos.
static void audio_push_frame(const int16_t *samples, int count) {
    static int16_t silence[APU_MAX_FRAME_SAMPLES * 2];
    if (!g_wave) return;
    int queued = audio_queued();
    if (queued >= AUDIO_MAX_QUEUED) return;          // atrasado: descarta este quadro
    if (queued == 0) audio_submit(silence, count);   // esvaziou: recria a reserva
    if (g_muted) audio_submit(silence, count);
    else audio_submit(samples, count);
}

static void audio_close(void) {
    if (!g_wave) return;
    waveOutReset(g_wave);
    for (int i = 0; i < AUDIO_BUFFERS; i++) {
        if (g_wave_hdr[i].dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(g_wave, &g_wave_hdr[i], sizeof(WAVEHDR));
    }
    waveOutClose(g_wave);
    g_wave = NULL;
}

static struct gb_s gb;
static HWND g_hwnd = NULL;
static bool fast_forward = false;
static bool is_fullscreen = false;
static RECT prev_window_rect;

static void update_window_title(int fps) {
    char title[256];
    snprintf(title, sizeof(title),
             "YellowBall [Windows Native] | %d FPS | %s%s%s",
             fps, palette_names[current_palette], fast_forward ? " | TURBO (Espaco)" : "",
             !g_wave ? " | SEM AUDIO" : (g_muted ? " | MUDO (M)" : ""));
    SetWindowTextA(g_hwnd, title);
}

static void toggle_fullscreen(HWND hwnd) {
    DWORD dwStyle = GetWindowLong(hwnd, GWL_STYLE);
    if (!is_fullscreen) {
        GetWindowRect(hwnd, &prev_window_rect);
        SetWindowLong(hwnd, GWL_STYLE, dwStyle & ~WS_OVERLAPPEDWINDOW);
        SetWindowPos(hwnd, HWND_TOP, 0, 0,
                     GetSystemMetrics(SM_CXSCREEN),
                     GetSystemMetrics(SM_CYSCREEN),
                     SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        is_fullscreen = true;
    } else {
        SetWindowLong(hwnd, GWL_STYLE, dwStyle | WS_OVERLAPPEDWINDOW);
        SetWindowPos(hwnd, NULL,
                     prev_window_rect.left, prev_window_rect.top,
                     prev_window_rect.right - prev_window_rect.left,
                     prev_window_rect.bottom - prev_window_rect.top,
                     SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        is_fullscreen = false;
    }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_DESTROY:
            save_save_file();
            PostQuitMessage(0);
            return 0;

        case WM_KEYDOWN:
        case WM_KEYUP: {
            bool down = (msg == WM_KEYDOWN);
            switch (wParam) {
                case VK_RIGHT:
                case 'D':
                    gb.direct.joypad_bits.right = !down;
                    break;
                case VK_LEFT:
                case 'A':
                    gb.direct.joypad_bits.left = !down;
                    break;
                case VK_UP:
                case 'W':
                    gb.direct.joypad_bits.up = !down;
                    break;
                case VK_DOWN:
                case 'S':
                    gb.direct.joypad_bits.down = !down;
                    break;
                case 'Z':
                case 'J':
                    gb.direct.joypad_bits.a = !down;
                    break;
                case 'X':
                case 'K':
                    gb.direct.joypad_bits.b = !down;
                    break;
                case VK_RETURN:
                    gb.direct.joypad_bits.start = !down;
                    break;
                case VK_BACK:
                case VK_SHIFT:
                    gb.direct.joypad_bits.select = !down;
                    break;
                case VK_SPACE:
                case VK_TAB:
                    fast_forward = down;
                    break;
                case 'P':
                    if (down && !(lParam & (1 << 30))) {
                        current_palette = (current_palette + 1) % PALETTE_COUNT;
                    }
                    break;
                case 'R':
                    if (down && !(lParam & (1 << 30))) {
                        save_save_file();
                        apu_init();
                        gb_init(&gb, gb_rom_read, gb_cart_ram_read, gb_cart_ram_write, gb_error, NULL);
                        gb_init_lcd(&gb, lcd_draw_line);
                        rl_ach_save_loaded();  // o jogo reinicia lendo o save
                    }
                    break;
                case 'M':
                    if (down && !(lParam & (1 << 30))) {
                        g_muted = !g_muted;
                    }
                    break;
                case VK_F11:
                    if (down && !(lParam & (1 << 30))) {
                        toggle_fullscreen(hwnd);
                    }
                    break;
            }
            return 0;
        }

        case WM_SYSKEYDOWN:
            if (wParam == VK_RETURN && (lParam & (1 << 29))) {
                toggle_fullscreen(hwnd);
                return 0;
            }
            break;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            int win_w = rc.right - rc.left;
            int win_h = rc.bottom - rc.top;

            int draw_w = win_w;
            int draw_h = (draw_w * GAME_HEIGHT) / GAME_WIDTH;
            if (draw_h > win_h) {
                draw_h = win_h;
                draw_w = (draw_h * GAME_WIDTH) / GAME_HEIGHT;
            }
            int offset_x = (win_w - draw_w) / 2;
            int offset_y = (win_h - draw_h) / 2;

            if (offset_x > 0 || offset_y > 0) {
                HBRUSH br = (HBRUSH)GetStockObject(BLACK_BRUSH);
                FillRect(hdc, &rc, br);
            }

            SetStretchBltMode(hdc, COLORONCOLOR);
            StretchDIBits(hdc,
                          offset_x, offset_y, draw_w, draw_h,
                          0, 0, GAME_WIDTH, GAME_HEIGHT,
                          screen_buffer, &bmi,
                          DIB_RGB_COLORS, SRCCOPY);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    get_executable_directory();

    if (!resolve_rom_path(lpCmdLine)) {
        MessageBoxA(NULL,
                    "Nenhuma ROM selecionada.\n\nPara jogar, informe o caminho de uma ROM valida de Game Boy (.gb ou .gbc).",
                    "YellowBall - Cancelado", MB_ICONWARNING);
        return 0;
    }

    FILE *f = fopen(g_rom_path, "rb");
    if (!f) {
        char err[512];
        snprintf(err, sizeof(err), "Falha ao abrir a ROM no caminho:\n%s", g_rom_path);
        MessageBoxA(NULL, err, "Erro ao abrir ROM", MB_ICONERROR);
        return 1;
    }
    fseek(f, 0, SEEK_END);
    rom_size = ftell(f);
    fseek(f, 0, SEEK_SET);

    rom_data = (uint8_t*)malloc(rom_size);
    if (!rom_data) {
        fclose(f);
        MessageBoxA(NULL, "Memoria insuficiente para carregar a ROM.", "Erro", MB_ICONERROR);
        return 1;
    }
    fread(rom_data, 1, rom_size, f);
    fclose(f);

    // So o Pokemon Yellow (EUA). Pelo RecompLauncher, a mensagem vem do exit_codes do manifesto.
    if (!yb_rom_is_yellow(rom_data, rom_size)) {
        if (!yb_started_by_launcher()) MessageBoxA(NULL, YB_WRONG_ROM_MSG, "YellowBall", MB_ICONERROR);
        free(rom_data);
        return YB_EXIT_WRONG_ROM;
    }

    setup_save_path();
    bool had_save = load_save_file();

    apu_init();
    enum gb_init_error_e err = gb_init(&gb, gb_rom_read, gb_cart_ram_read, gb_cart_ram_write, gb_error, NULL);
    if (err != GB_INIT_NO_ERROR) {
        char err_msg[256];
        snprintf(err_msg, sizeof(err_msg), "Falha na inicializacao do emulador (codigo %d).\nO arquivo pode nao ser uma ROM valida de Game Boy.", err);
        MessageBoxA(NULL, err_msg, "Erro de Validacao", MB_ICONERROR);
        free(rom_data);
        return 1;
    }
    gb_init_lcd(&gb, lcd_draw_line);

    // Conquistas do RecompLauncher (nao faz nada fora dele).
    static rl_gb_mem ach_mem;
    rl_gb_ach_start(&ach_mem, &gb, cart_ram, sizeof(cart_ram));
    if (had_save) rl_ach_save_loaded();
    py_ach_init(rom_data, rom_size);  // conquistas de Pokemon Yellow (so com essa ROM)
    bool ach_turbo_reported = false;

    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = GAME_WIDTH;
    bmi.bmiHeader.biHeight = -GAME_HEIGHT;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    const char *CLASS_NAME = "YellowBallWin32Class";
    WNDCLASSEXA wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = CLASS_NAME;

    // Carrega o icone (Resource 1 ou yellowball.ico local)
    wc.hIcon = LoadIconA(hInstance, MAKEINTRESOURCEA(1));
    if (!wc.hIcon) {
        char ico_path[MAX_PATH];
        snprintf(ico_path, sizeof(ico_path), "%s\\yellowball.ico", g_exe_dir);
        wc.hIcon = (HICON)LoadImageA(NULL, ico_path, IMAGE_ICON, 0, 0, LR_LOADFROMFILE | LR_DEFAULTSIZE);
    }
    wc.hIconSm = (HICON)LoadImageA(hInstance, MAKEINTRESOURCEA(1), IMAGE_ICON,
                                  GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
    if (!wc.hIconSm) {
        wc.hIconSm = wc.hIcon;
    }

    RegisterClassExA(&wc);

    RECT wr = { 0, 0, GAME_WIDTH * DEFAULT_SCALE, GAME_HEIGHT * DEFAULT_SCALE };
    AdjustWindowRectEx(&wr, WS_OVERLAPPEDWINDOW, FALSE, 0);

    g_hwnd = CreateWindowExA(
        0, CLASS_NAME, "YellowBall [Windows Native]",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT,
        wr.right - wr.left, wr.bottom - wr.top,
        NULL, NULL, hInstance, NULL
    );

    if (!g_hwnd) {
        free(rom_data);
        return 1;
    }

    if (wc.hIcon) {
        SendMessage(g_hwnd, WM_SETICON, ICON_BIG, (LPARAM)wc.hIcon);
    }
    if (wc.hIconSm) {
        SendMessage(g_hwnd, WM_SETICON, ICON_SMALL, (LPARAM)wc.hIconSm);
    }

    timeBeginPeriod(1);
    audio_open();
    static int16_t frame_audio[APU_MAX_FRAME_SAMPLES * 2];

    LARGE_INTEGER perf_freq, perf_last, perf_now;
    QueryPerformanceFrequency(&perf_freq);
    QueryPerformanceCounter(&perf_last);

    double target_frame_s = 1.0 / 59.7275;
    int frame_count = 0;
    LARGE_INTEGER fps_last = perf_last;
    int current_fps = 60;
    DWORD last_save_time = GetTickCount();

    MSG msg;
    bool running = true;

    while (running) {
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        if (!running) break;

        // No turbo, o audio de todos os quadros e sintetizado (para manter o
        // estado da APU coerente), mas so o ultimo e enviado a placa de som.
        // Turbo conta como acelerar o jogo: dai em diante as conquistas da
        // sessao valem como Casual, nao Ranked.
        if (fast_forward && !ach_turbo_reported) {
            rl_ach_casual("turbo");
            ach_turbo_reported = true;
        }

        int frames_to_run = fast_forward ? 4 : 1;
        int audio_count = 0;
        for (int i = 0; i < frames_to_run; i++) {
            gb_run_frame(&gb);
            rl_ach_frame();
            py_ach_frame(&gb);
            audio_count = apu_render_frame(frame_audio);
        }
        audio_push_frame(frame_audio, audio_count);

        InvalidateRect(g_hwnd, NULL, FALSE);
        UpdateWindow(g_hwnd);

        frame_count += frames_to_run;

        QueryPerformanceCounter(&perf_now);
        double elapsed_fps = (double)(perf_now.QuadPart - fps_last.QuadPart) / perf_freq.QuadPart;
        if (elapsed_fps >= 1.0) {
            current_fps = (int)(frame_count / elapsed_fps);
            update_window_title(current_fps);
            frame_count = 0;
            fps_last = perf_now;
        }

        if (GetTickCount() - last_save_time >= 5000) {
            save_save_file();
            last_save_time = GetTickCount();
        }

        if (!fast_forward) {
            QueryPerformanceCounter(&perf_now);
            double frame_time = (double)(perf_now.QuadPart - perf_last.QuadPart) / perf_freq.QuadPart;
            if (frame_time < target_frame_s) {
                DWORD sleep_ms = (DWORD)((target_frame_s - frame_time) * 1000.0);
                if (sleep_ms > 1) {
                    Sleep(sleep_ms - 1);
                }
                while (1) {
                    QueryPerformanceCounter(&perf_now);
                    if ((double)(perf_now.QuadPart - perf_last.QuadPart) / perf_freq.QuadPart >= target_frame_s) {
                        break;
                    }
                }
            }
            perf_last = perf_now;
        } else {
            perf_last = perf_now;
        }
    }

    audio_close();
    timeEndPeriod(1);
    save_save_file();
    rl_ach_shutdown();
    free(rom_data);
    return 0;
}
