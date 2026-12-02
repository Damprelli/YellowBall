#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include <windows.h>
#include <commdlg.h>
#include <SDL2/SDL.h>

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
    { 0xFFFFFEEB, 0xFFFEC040, 0xFF904000, 0xFF201000 },
    { 0xFFE0F8D0, 0xFF88C070, 0xFF346856, 0xFF081820 },
    { 0xFFFFFFFF, 0xFFAAAAAA, 0xFF555555, 0xFF000000 },
    { 0xFF38F8B8, 0xFF20B888, 0xFF107050, 0xFF083820 }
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

static void gb_error(struct gb_s *gb, const enum gb_error_e err, const uint16_t addr) {}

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

static bool pick_rom_file(char *out_path, DWORD max_len) {
    OPENFILENAMEA ofn;
    char file_buf[MAX_PATH] = "";
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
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

static bool resolve_rom_path(int argc, char **argv) {
    if (argc > 1 && argv[1] && strlen(argv[1]) > 0) {
        if (GetFileAttributesA(argv[1]) != INVALID_FILE_ATTRIBUTES) {
            strncpy(g_rom_path, argv[1], sizeof(g_rom_path));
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
    while (pick_rom_file(g_rom_path, sizeof(g_rom_path))) {
        if (yb_file_is_yellow(g_rom_path)) {
            WritePrivateProfileStringA("Game", "rom_path", g_rom_path, config_path);
            return true;
        }
        MessageBoxA(NULL, YB_WRONG_ROM_MSG, "YellowBall", MB_ICONWARNING);
    }

    return false;
}

int main(int argc, char **argv) {
    get_executable_directory();

    if (!resolve_rom_path(argc, argv)) {
        MessageBoxA(NULL, "Nenhuma ROM selecionada. Operacao cancelada.", "YellowBall", MB_ICONWARNING);
        return 0;
    }

    FILE *f = fopen(g_rom_path, "rb");
    if (!f) {
        fprintf(stderr, "Cannot open ROM: %s\n", g_rom_path);
        return 1;
    }
    fseek(f, 0, SEEK_END);
    rom_size = ftell(f);
    fseek(f, 0, SEEK_SET);

    rom_data = (uint8_t*)malloc(rom_size);
    if (!rom_data) {
        fclose(f);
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

    struct gb_s gb;
    enum gb_init_error_e err = gb_init(&gb, gb_rom_read, gb_cart_ram_read, gb_cart_ram_write, gb_error, NULL);
    if (err != GB_INIT_NO_ERROR) {
        fprintf(stderr, "gb_init failed (%d)\n", err);
        return 1;
    }
    gb_init_lcd(&gb, lcd_draw_line);
    apu_init();

    // Conquistas do RecompLauncher (nao faz nada fora dele).
    static rl_gb_mem ach_mem;
    rl_gb_ach_start(&ach_mem, &gb, cart_ram, sizeof(cart_ram));
    if (had_save) rl_ach_save_loaded();
    py_ach_init(rom_data, rom_size);  // conquistas de Pokemon Yellow (so com essa ROM)
    bool ach_turbo_reported = false;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    // Audio: fila do SDL alimentada pela thread principal (sem callback).
    SDL_AudioDeviceID audio_dev = 0;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) == 0) {
        SDL_AudioSpec want, have;
        SDL_zero(want);
        want.freq = APU_SAMPLE_RATE;
        want.format = AUDIO_S16SYS;
        want.channels = 2;
        want.samples = 1024;
        audio_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
        if (audio_dev) SDL_PauseAudioDevice(audio_dev, 0);
    }
    // ~50 ms de audio na fila: ritmo da emulacao e ditado pela placa de som.
    const Uint32 audio_target_bytes = (APU_SAMPLE_RATE / 20) * 2 * sizeof(int16_t);
    static int16_t frame_audio[APU_MAX_FRAME_SAMPLES * 2];
    static int16_t silence[APU_MAX_FRAME_SAMPLES * 2];
    bool muted = false;

    SDL_Window *window = SDL_CreateWindow(
        "YellowBall [SDL2 Hardware Accelerated]",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        GAME_WIDTH * DEFAULT_SCALE, GAME_HEIGHT * DEFAULT_SCALE,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_SHOWN
    );

    SDL_Renderer *renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) {
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    SDL_RenderSetLogicalSize(renderer, GAME_WIDTH, GAME_HEIGHT);

    SDL_Texture *texture = SDL_CreateTexture(
        renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
        GAME_WIDTH, GAME_HEIGHT
    );

    SDL_GameController *controller = NULL;
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (SDL_IsGameController(i)) {
            controller = SDL_GameControllerOpen(i);
            if (controller) break;
        }
    }

    bool running = true;
    bool fast_forward = false;
    uint32_t last_save_time = SDL_GetTicks();
    uint32_t fps_timer = SDL_GetTicks();
    int frame_count = 0;

    SDL_Event event;

    while (running) {
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
                case SDL_QUIT:
                    running = false;
                    break;

                case SDL_KEYDOWN:
                case SDL_KEYUP: {
                    bool down = (event.type == SDL_KEYDOWN);
                    switch (event.key.keysym.sym) {
                        case SDLK_RIGHT:
                        case SDLK_d:
                            gb.direct.joypad_bits.right = !down;
                            break;
                        case SDLK_LEFT:
                        case SDLK_a:
                            gb.direct.joypad_bits.left = !down;
                            break;
                        case SDLK_UP:
                        case SDLK_w:
                            gb.direct.joypad_bits.up = !down;
                            break;
                        case SDLK_DOWN:
                        case SDLK_s:
                            gb.direct.joypad_bits.down = !down;
                            break;
                        case SDLK_z:
                        case SDLK_j:
                            gb.direct.joypad_bits.a = !down;
                            break;
                        case SDLK_x:
                        case SDLK_k:
                            gb.direct.joypad_bits.b = !down;
                            break;
                        case SDLK_RETURN:
                            gb.direct.joypad_bits.start = !down;
                            break;
                        case SDLK_BACKSPACE:
                        case SDLK_RSHIFT:
                        case SDLK_LSHIFT:
                            gb.direct.joypad_bits.select = !down;
                            break;
                        case SDLK_SPACE:
                        case SDLK_TAB:
                            fast_forward = down;
                            break;
                        case SDLK_p:
                            if (down && !event.key.repeat) {
                                current_palette = (current_palette + 1) % PALETTE_COUNT;
                            }
                            break;
                        case SDLK_r:
                            if (down && !event.key.repeat) {
                                save_save_file();
                                apu_init();
                                gb_init(&gb, gb_rom_read, gb_cart_ram_read, gb_cart_ram_write, gb_error, NULL);
                                gb_init_lcd(&gb, lcd_draw_line);
                                rl_ach_save_loaded();  // o jogo reinicia lendo o save
                            }
                            break;
                        case SDLK_m:
                            if (down && !event.key.repeat) {
                                muted = !muted;
                            }
                            break;
                    }
                    break;
                }

                case SDL_CONTROLLERBUTTONDOWN:
                case SDL_CONTROLLERBUTTONUP: {
                    bool down = (event.type == SDL_CONTROLLERBUTTONDOWN);
                    switch (event.cbutton.button) {
                        case SDL_CONTROLLER_BUTTON_A:
                            gb.direct.joypad_bits.a = !down;
                            break;
                        case SDL_CONTROLLER_BUTTON_B:
                        case SDL_CONTROLLER_BUTTON_X:
                            gb.direct.joypad_bits.b = !down;
                            break;
                        case SDL_CONTROLLER_BUTTON_START:
                            gb.direct.joypad_bits.start = !down;
                            break;
                        case SDL_CONTROLLER_BUTTON_BACK:
                            gb.direct.joypad_bits.select = !down;
                            break;
                        case SDL_CONTROLLER_BUTTON_DPAD_UP:
                            gb.direct.joypad_bits.up = !down;
                            break;
                        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                            gb.direct.joypad_bits.down = !down;
                            break;
                        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
                            gb.direct.joypad_bits.left = !down;
                            break;
                        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
                            gb.direct.joypad_bits.right = !down;
                            break;
                        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
                            fast_forward = down;
                            break;
                    }
                    break;
                }
            }
        }

        // Turbo conta como acelerar o jogo: dai em diante as conquistas da
        // sessao valem como Casual, nao Ranked.
        if (fast_forward && !ach_turbo_reported) {
            rl_ach_casual("turbo");
            ach_turbo_reported = true;
        }

        int frames = fast_forward ? 4 : 1;
        int audio_count = 0;
        for (int i = 0; i < frames; i++) {
            gb_run_frame(&gb);
            rl_ach_frame();
            py_ach_frame(&gb);
            audio_count = apu_render_frame(frame_audio);
        }
        if (audio_dev) {
            Uint32 queued = SDL_GetQueuedAudioSize(audio_dev);
            if (queued < audio_target_bytes * 3) {  // evita acumular latencia
                SDL_QueueAudio(audio_dev, muted ? silence : frame_audio,
                               (Uint32)(audio_count * 2 * sizeof(int16_t)));
            }
        }

        SDL_UpdateTexture(texture, NULL, screen_buffer, GAME_WIDTH * sizeof(uint32_t));
        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, NULL, NULL);
        SDL_RenderPresent(renderer);

        frame_count += frames;

        uint32_t now = SDL_GetTicks();
        if (now - fps_timer >= 1000) {
            char title[256];
            snprintf(title, sizeof(title),
                     "YellowBall [SDL2] | %d FPS | %s%s%s",
                     frame_count, palette_names[current_palette], fast_forward ? " | TURBO" : "",
                     !audio_dev ? " | SEM AUDIO" : (muted ? " | MUDO (M)" : ""));
            SDL_SetWindowTitle(window, title);
            frame_count = 0;
            fps_timer = now;
        }

        if (now - last_save_time >= 5000) {
            save_save_file();
            last_save_time = now;
        }

        if (!fast_forward) {
            if (audio_dev) {
                // Espera a placa de som consumir o audio: mantem ~59,7 FPS
                // mesmo em monitores de 120/144 Hz.
                while (SDL_GetQueuedAudioSize(audio_dev) > audio_target_bytes) {
                    SDL_Delay(1);
                }
            } else {
                SDL_Delay(1);
            }
        }
    }

    save_save_file();
    rl_ach_shutdown();
    if (audio_dev) SDL_CloseAudioDevice(audio_dev);

    if (controller) SDL_GameControllerClose(controller);
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    free(rom_data);
    return 0;
}
