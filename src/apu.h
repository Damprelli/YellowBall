/*
 * apu.h - Emulacao do som (APU) do Game Boy DMG para o YellowBall.
 *
 * Implementa os 4 canais do hardware original:
 *   - Canal 1: onda quadrada com sweep de frequencia + envelope
 *   - Canal 2: onda quadrada + envelope
 *   - Canal 3: onda programavel (Wave RAM 0xFF30-0xFF3F)
 *   - Canal 4: ruido (LFSR de 15/7 bits) + envelope
 *
 * Uso:
 *   #define ENABLE_SOUND 1
 *   #include "apu.h"        (antes de peanut_gb.h)
 *   #include "peanut_gb.h"
 *
 *   apu_init();
 *   ... a cada quadro: gb_run_frame(&gb); n = apu_render_frame(buffer);
 *
 * O audio gerado e PCM 16 bits, estereo intercalado (L,R), a APU_SAMPLE_RATE Hz.
 * As escritas nos registradores sao aplicadas imediatamente e o audio do quadro
 * e sintetizado logo apos a emulacao do quadro (granularidade de ~16,7 ms),
 * o que e suficiente porque os jogos atualizam o som uma vez por quadro (VBlank).
 */
#ifndef YELLOWBALL_APU_H
#define YELLOWBALL_APU_H

#include <stdint.h>
#include <string.h>

#define APU_SAMPLE_RATE      48000
#define APU_CPU_CLOCK        4194304
#define APU_CYCLES_PER_FRAME 70224
/* Maximo de amostras (por canal) geradas em um quadro: 70224*48000/4194304 ~= 803.7 */
#define APU_MAX_FRAME_SAMPLES 812

typedef struct {
    int enabled, dac;
    int length, length_en;
    int freq, timer, pos;
    int duty;
    int vol, env_period, env_up, env_timer;
    /* sweep (apenas canal 1) */
    int sw_period, sw_neg, sw_shift, sw_timer, sw_enabled, sw_shadow;
} apu_square_t;

typedef struct {
    int enabled, dac;
    int length, length_en;
    int freq, timer, pos;
    int vol_code;
} apu_wave_t;

typedef struct {
    int enabled, dac;
    int length, length_en;
    int timer;
    int vol, env_period, env_up, env_timer;
    int shift, width7, divisor;
    uint16_t lfsr;
} apu_noise_t;

static struct {
    uint8_t regs[0x30];          /* 0xFF10 - 0xFF3F */
    int power;
    apu_square_t ch1, ch2;
    apu_wave_t ch3;
    apu_noise_t ch4;
    int fs_counter, fs_step;     /* frame sequencer (512 Hz) */
    uint32_t cycle_frac;         /* acumulador fracionario ciclos->amostras */
    uint32_t frame_frac;         /* acumulador fracionario quadro->amostras */
    float hp_cap_l, hp_cap_r;    /* filtro passa-altas (capacitor de saida) */
    float volume;                /* volume mestre 0..1 */
} apu;

static const uint8_t apu_duty_table[4][8] = {
    { 0, 0, 0, 0, 0, 0, 0, 1 }, /* 12,5% */
    { 1, 0, 0, 0, 0, 0, 0, 1 }, /* 25%   */
    { 1, 0, 0, 0, 0, 1, 1, 1 }, /* 50%   */
    { 0, 1, 1, 1, 1, 1, 1, 0 }  /* 75%   */
};

/* Bits que sempre leem como 1 em cada registrador (0xFF10 - 0xFF2F). */
static const uint8_t apu_read_mask[0x20] = {
    0x80, 0x3F, 0x00, 0xFF, 0xBF,  /* NR10-NR14 */
    0xFF, 0x3F, 0x00, 0xFF, 0xBF,  /* ----,NR21-NR24 */
    0x7F, 0xFF, 0x9F, 0xFF, 0xBF,  /* NR30-NR34 */
    0xFF, 0xFF, 0x00, 0x00, 0xBF,  /* ----,NR41-NR44 */
    0x00, 0x00, 0x70,              /* NR50-NR52 */
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
};

#define APU_REG(a) apu.regs[(a) - 0xFF10]

static void apu_init(void) {
    memset(&apu, 0, sizeof(apu));
    apu.power = 1;
    apu.ch4.lfsr = 0x7FFF;
    apu.volume = 1.0f;
    /* Valores de registradores apos o boot do DMG */
    APU_REG(0xFF10) = 0x80; APU_REG(0xFF11) = 0xBF; APU_REG(0xFF12) = 0xF3;
    APU_REG(0xFF14) = 0xBF; APU_REG(0xFF16) = 0x3F; APU_REG(0xFF19) = 0xBF;
    APU_REG(0xFF1A) = 0x7F; APU_REG(0xFF1B) = 0xFF; APU_REG(0xFF1C) = 0x9F;
    APU_REG(0xFF1E) = 0xBF; APU_REG(0xFF20) = 0xFF; APU_REG(0xFF23) = 0xBF;
    APU_REG(0xFF24) = 0x77; APU_REG(0xFF25) = 0xF3; APU_REG(0xFF26) = 0xF1;
    apu.ch1.dac = 1;
}

/* ---------------------------------------------------------------- sweep -- */
static int apu_sweep_calc(void) {
    int delta = apu.ch1.sw_shadow >> apu.ch1.sw_shift;
    int nf = apu.ch1.sw_neg ? apu.ch1.sw_shadow - delta : apu.ch1.sw_shadow + delta;
    if (nf > 2047) apu.ch1.enabled = 0;
    return nf;
}

static void apu_clock_sweep(void) {
    apu_square_t *c = &apu.ch1;
    if (--c->sw_timer > 0) return;
    c->sw_timer = c->sw_period ? c->sw_period : 8;
    if (!c->sw_enabled || !c->sw_period) return;
    int nf = apu_sweep_calc();
    if (nf <= 2047 && c->sw_shift) {
        c->sw_shadow = nf;
        c->freq = nf;
        APU_REG(0xFF13) = nf & 0xFF;
        APU_REG(0xFF14) = (APU_REG(0xFF14) & 0xF8) | ((nf >> 8) & 7);
        apu_sweep_calc();
    }
}

/* ------------------------------------------------------------- envelope -- */
static void apu_clock_env(int *vol, int period, int up, int *timer) {
    if (!period) return;
    if (--*timer > 0) return;
    *timer = period;
    if (up && *vol < 15) (*vol)++;
    else if (!up && *vol > 0) (*vol)--;
}

static void apu_clock_length(int *length, int length_en, int *enabled) {
    if (length_en && *length > 0 && --*length == 0) *enabled = 0;
}

static void apu_frame_sequencer(void) {
    int s = apu.fs_step;
    if ((s & 1) == 0) {
        apu_clock_length(&apu.ch1.length, apu.ch1.length_en, &apu.ch1.enabled);
        apu_clock_length(&apu.ch2.length, apu.ch2.length_en, &apu.ch2.enabled);
        apu_clock_length(&apu.ch3.length, apu.ch3.length_en, &apu.ch3.enabled);
        apu_clock_length(&apu.ch4.length, apu.ch4.length_en, &apu.ch4.enabled);
    }
    if (s == 2 || s == 6) apu_clock_sweep();
    if (s == 7) {
        apu_clock_env(&apu.ch1.vol, apu.ch1.env_period, apu.ch1.env_up, &apu.ch1.env_timer);
        apu_clock_env(&apu.ch2.vol, apu.ch2.env_period, apu.ch2.env_up, &apu.ch2.env_timer);
        apu_clock_env(&apu.ch4.vol, apu.ch4.env_period, apu.ch4.env_up, &apu.ch4.env_timer);
    }
    apu.fs_step = (s + 1) & 7;
}

/* ------------------------------------------------- geracao por canal ---- */
/* Cada funcao avanca o canal 'cycles' ciclos de CPU e devolve a media do
 * nivel digital (0..15) nesse intervalo, o que reduz o aliasing. */
static float apu_run_square(apu_square_t *c, int cycles) {
    int period = (2048 - c->freq) * 4;
    int left = cycles, acc = 0;
    if (period <= 0) period = 4;
    while (left > 0) {
        int run = c->timer < left ? c->timer : left;
        if (run <= 0) run = 1;
        acc += run * (apu_duty_table[c->duty][c->pos] ? c->vol : 0);
        c->timer -= run;
        left -= run;
        if (c->timer <= 0) {
            c->timer += period;
            c->pos = (c->pos + 1) & 7;
        }
    }
    return (float)acc / cycles;
}

static float apu_run_wave(apu_wave_t *c, int cycles) {
    static const int shifts[4] = { 4, 0, 1, 2 };
    int period = (2048 - c->freq) * 2;
    int left = cycles, acc = 0;
    if (period <= 0) period = 2;
    while (left > 0) {
        int run = c->timer < left ? c->timer : left;
        if (run <= 0) run = 1;
        uint8_t byte = APU_REG(0xFF30 + (c->pos >> 1));
        int sample = (c->pos & 1) ? (byte & 0x0F) : (byte >> 4);
        acc += run * (sample >> shifts[c->vol_code]);
        c->timer -= run;
        left -= run;
        if (c->timer <= 0) {
            c->timer += period;
            c->pos = (c->pos + 1) & 31;
        }
    }
    return (float)acc / cycles;
}

static float apu_run_noise(apu_noise_t *c, int cycles) {
    int period = c->divisor << c->shift;
    int left = cycles, acc = 0;
    while (left > 0) {
        int run = c->timer < left ? c->timer : left;
        if (run <= 0) run = 1;
        acc += run * ((~c->lfsr & 1) ? c->vol : 0);
        c->timer -= run;
        left -= run;
        if (c->timer <= 0) {
            c->timer += period;
            if (c->shift < 14) {
                int x = (c->lfsr ^ (c->lfsr >> 1)) & 1;
                c->lfsr = (uint16_t)((c->lfsr >> 1) | (x << 14));
                if (c->width7) c->lfsr = (uint16_t)((c->lfsr & ~(1 << 6)) | (x << 6));
            }
        }
    }
    return (float)acc / cycles;
}

/* Converte nivel digital medio (0..15) para a saida analogica do DAC (-1..1). */
static float apu_dac(int dac_on, int enabled, float level) {
    if (!dac_on) return 0.0f;
    if (!enabled) level = 0.0f;
    return 1.0f - level / 7.5f;
}

/* ------------------------------------------------------- render publico -- */
/* Gera 'samples' amostras estereo intercaladas em 'out'. */
static void apu_render(int16_t *out, int samples) {
    /* Fator do filtro passa-altas por amostra (equivalente ao capacitor do DMG). */
    const float hp = 0.996f;
    for (int i = 0; i < samples; i++) {
        apu.cycle_frac += APU_CPU_CLOCK;
        int cycles = (int)(apu.cycle_frac / APU_SAMPLE_RATE);
        apu.cycle_frac %= APU_SAMPLE_RATE;

        float l = 0.0f, r = 0.0f;
        if (apu.power) {
            apu.fs_counter += cycles;
            while (apu.fs_counter >= 8192) {
                apu.fs_counter -= 8192;
                apu_frame_sequencer();
            }

            float s1 = apu_dac(apu.ch1.dac, apu.ch1.enabled, apu.ch1.enabled ? apu_run_square(&apu.ch1, cycles) : 0);
            float s2 = apu_dac(apu.ch2.dac, apu.ch2.enabled, apu.ch2.enabled ? apu_run_square(&apu.ch2, cycles) : 0);
            float s3 = apu_dac(apu.ch3.dac, apu.ch3.enabled, apu.ch3.enabled ? apu_run_wave(&apu.ch3, cycles) : 0);
            float s4 = apu_dac(apu.ch4.dac, apu.ch4.enabled, apu.ch4.enabled ? apu_run_noise(&apu.ch4, cycles) : 0);

            uint8_t pan = APU_REG(0xFF25);
            uint8_t nr50 = APU_REG(0xFF24);
            if (pan & 0x10) l += s1;
            if (pan & 0x20) l += s2;
            if (pan & 0x40) l += s3;
            if (pan & 0x80) l += s4;
            if (pan & 0x01) r += s1;
            if (pan & 0x02) r += s2;
            if (pan & 0x04) r += s3;
            if (pan & 0x08) r += s4;
            l *= (float)(((nr50 >> 4) & 7) + 1);
            r *= (float)((nr50 & 7) + 1);
        }

        /* Passa-altas: remove o nivel DC, como o capacitor de acoplamento real. */
        float ol = l - apu.hp_cap_l;
        apu.hp_cap_l = l - ol * hp;
        float or_ = r - apu.hp_cap_r;
        apu.hp_cap_r = r - or_ * hp;

        /* Escala: 4 canais * amplitude 1 * volume 8 = 32 no maximo.
         * 600 deixa folga para o pico do filtro passa-altas sem saturar. */
        float k = 600.0f * apu.volume;
        int vl = (int)(ol * k), vr = (int)(or_ * k);
        if (vl > 32767) vl = 32767; else if (vl < -32768) vl = -32768;
        if (vr > 32767) vr = 32767; else if (vr < -32768) vr = -32768;
        out[2 * i] = (int16_t)vl;
        out[2 * i + 1] = (int16_t)vr;
    }
}

/* Gera o audio correspondente a um quadro emulado (70224 ciclos).
 * 'out' deve ter espaco para APU_MAX_FRAME_SAMPLES*2 valores. Retorna o
 * numero de amostras (por canal) geradas. */
static int apu_render_frame(int16_t *out) {
    uint64_t acc = (uint64_t)apu.frame_frac + (uint64_t)APU_CYCLES_PER_FRAME * APU_SAMPLE_RATE;
    int n = (int)(acc / APU_CPU_CLOCK);
    apu.frame_frac = (uint32_t)(acc % APU_CPU_CLOCK);
    if (n > APU_MAX_FRAME_SAMPLES) n = APU_MAX_FRAME_SAMPLES;
    apu_render(out, n);
    return n;
}

/* -------------------------------------------------- registradores ------- */
static void apu_trigger_square(apu_square_t *c, int nrx2) {
    c->enabled = c->dac;
    if (c->length == 0) c->length = 64;
    c->timer = (2048 - c->freq) * 4;
    c->vol = nrx2 >> 4;
    c->env_up = (nrx2 >> 3) & 1;
    c->env_period = nrx2 & 7;
    c->env_timer = c->env_period;
}

uint8_t audio_read(const uint16_t addr) {
    if (addr >= 0xFF30) return APU_REG(addr);
    if (addr == 0xFF26) {
        uint8_t v = (uint8_t)((apu.power ? 0x80 : 0) | 0x70);
        if (apu.ch1.enabled) v |= 1;
        if (apu.ch2.enabled) v |= 2;
        if (apu.ch3.enabled) v |= 4;
        if (apu.ch4.enabled) v |= 8;
        return v;
    }
    return APU_REG(addr) | apu_read_mask[addr - 0xFF10];
}

void audio_write(const uint16_t addr, const uint8_t val) {
    if (addr >= 0xFF30) { APU_REG(addr) = val; return; }

    if (addr == 0xFF26) {
        int on = (val >> 7) & 1;
        if (apu.power && !on) {
            /* Desligar zera todos os registradores de som */
            memset(apu.regs, 0, 0xFF26 - 0xFF10); /* NR10 .. NR51 */
            apu.ch1.enabled = apu.ch2.enabled = apu.ch3.enabled = apu.ch4.enabled = 0;
            apu.ch1.dac = apu.ch2.dac = apu.ch3.dac = apu.ch4.dac = 0;
        } else if (!apu.power && on) {
            apu.fs_step = 0;
            apu.ch1.pos = apu.ch2.pos = apu.ch3.pos = 0;
        }
        apu.power = on;
        APU_REG(addr) = val & 0x80;
        return;
    }
    if (!apu.power) return;
    APU_REG(addr) = val;

    switch (addr) {
    /* ---- Canal 1 ---- */
    case 0xFF10:
        apu.ch1.sw_period = (val >> 4) & 7;
        apu.ch1.sw_neg = (val >> 3) & 1;
        apu.ch1.sw_shift = val & 7;
        break;
    case 0xFF11:
        apu.ch1.duty = val >> 6;
        apu.ch1.length = 64 - (val & 0x3F);
        break;
    case 0xFF12:
        apu.ch1.dac = (val & 0xF8) != 0;
        if (!apu.ch1.dac) apu.ch1.enabled = 0;
        break;
    case 0xFF13:
        apu.ch1.freq = (apu.ch1.freq & 0x700) | val;
        break;
    case 0xFF14:
        apu.ch1.freq = (apu.ch1.freq & 0xFF) | ((val & 7) << 8);
        apu.ch1.length_en = (val >> 6) & 1;
        if (val & 0x80) {
            apu_trigger_square(&apu.ch1, APU_REG(0xFF12));
            apu.ch1.sw_shadow = apu.ch1.freq;
            apu.ch1.sw_timer = apu.ch1.sw_period ? apu.ch1.sw_period : 8;
            apu.ch1.sw_enabled = apu.ch1.sw_period || apu.ch1.sw_shift;
            if (apu.ch1.sw_shift) apu_sweep_calc();
        }
        break;

    /* ---- Canal 2 ---- */
    case 0xFF16:
        apu.ch2.duty = val >> 6;
        apu.ch2.length = 64 - (val & 0x3F);
        break;
    case 0xFF17:
        apu.ch2.dac = (val & 0xF8) != 0;
        if (!apu.ch2.dac) apu.ch2.enabled = 0;
        break;
    case 0xFF18:
        apu.ch2.freq = (apu.ch2.freq & 0x700) | val;
        break;
    case 0xFF19:
        apu.ch2.freq = (apu.ch2.freq & 0xFF) | ((val & 7) << 8);
        apu.ch2.length_en = (val >> 6) & 1;
        if (val & 0x80) apu_trigger_square(&apu.ch2, APU_REG(0xFF17));
        break;

    /* ---- Canal 3 ---- */
    case 0xFF1A:
        apu.ch3.dac = (val >> 7) & 1;
        if (!apu.ch3.dac) apu.ch3.enabled = 0;
        break;
    case 0xFF1B:
        apu.ch3.length = 256 - val;
        break;
    case 0xFF1C:
        apu.ch3.vol_code = (val >> 5) & 3;
        break;
    case 0xFF1D:
        apu.ch3.freq = (apu.ch3.freq & 0x700) | val;
        break;
    case 0xFF1E:
        apu.ch3.freq = (apu.ch3.freq & 0xFF) | ((val & 7) << 8);
        apu.ch3.length_en = (val >> 6) & 1;
        if (val & 0x80) {
            apu.ch3.enabled = apu.ch3.dac;
            if (apu.ch3.length == 0) apu.ch3.length = 256;
            apu.ch3.timer = (2048 - apu.ch3.freq) * 2;
            apu.ch3.pos = 0;
        }
        break;

    /* ---- Canal 4 ---- */
    case 0xFF20:
        apu.ch4.length = 64 - (val & 0x3F);
        break;
    case 0xFF21:
        apu.ch4.dac = (val & 0xF8) != 0;
        if (!apu.ch4.dac) apu.ch4.enabled = 0;
        break;
    case 0xFF22: {
        int r = val & 7;
        apu.ch4.shift = val >> 4;
        apu.ch4.width7 = (val >> 3) & 1;
        apu.ch4.divisor = r ? r * 16 : 8;
        break;
    }
    case 0xFF23:
        apu.ch4.length_en = (val >> 6) & 1;
        if (val & 0x80) {
            int nr42 = APU_REG(0xFF21);
            apu.ch4.enabled = apu.ch4.dac;
            if (apu.ch4.length == 0) apu.ch4.length = 64;
            apu.ch4.timer = apu.ch4.divisor << apu.ch4.shift;
            apu.ch4.lfsr = 0x7FFF;
            apu.ch4.vol = nr42 >> 4;
            apu.ch4.env_up = (nr42 >> 3) & 1;
            apu.ch4.env_period = nr42 & 7;
            apu.ch4.env_timer = apu.ch4.env_period;
        }
        break;
    }
}

#endif /* YELLOWBALL_APU_H */
