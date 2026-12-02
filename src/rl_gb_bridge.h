/*
 * rl_gb_bridge.h - liga o Peanut-GB as conquistas do RecompLauncher
 * (Recomp Achievements, SDK em src/rl_achievements).
 *
 * Fora do RecompLauncher (sem RL_SESSION no ambiente) todas as chamadas do SDK
 * nao fazem nada, entao isto vai em todas as builds.
 *
 * Uso, depois de incluir peanut_gb.h:
 *   static rl_gb_mem ach_mem;
 *   rl_gb_ach_start(&ach_mem, &gb, cart_ram, sizeof(cart_ram));  // depois do gb_init
 *   rl_ach_save_loaded();                                         // save carregado
 *   rl_ach_frame();                                               // a cada gb_run_frame
 *   rl_ach_shutdown();                                            // ao sair
 *
 * Enderecos: os mesmos do rcheevos/RetroAchievements para o Game Boy
 * (rc_consoleinfo.c, RC_CONSOLE_GAMEBOY):
 *   0x0000-0xFFFF   o mapa do proprio Game Boy, como a CPU ve (ROM, VRAM, WRAM,
 *                   OAM, I/O, HRAM), exceto 0xA000-0xBFFF
 *   0xA000-0xBFFF   RAM do cartucho, banco 0 (fixo, independe do banco ativo)
 *   0x10000-0x15FFF bancos extras de WRAM do Game Boy Color: o Peanut-GB e so
 *                   DMG, entao nao existem (a regra que usar isso fica "broken")
 *   0x16000-0x33FFF RAM do cartucho, bancos 1-15
 */
#ifndef RL_GB_BRIDGE_H
#define RL_GB_BRIDGE_H

#include <stdint.h>
#include "rl_achievements/include/rl_achievements.h"

#define RL_GB_STR_(x) #x
#define RL_GB_STR(x) RL_GB_STR_(x)

typedef struct {
    struct gb_s *gb;
    const uint8_t *cart_ram;
    uint32_t cart_ram_size;
} rl_gb_mem;

/* Le um byte no endereco do rcheevos. Retorna 0 se o endereco nao existe. */
static int rl_gb_read_byte(const rl_gb_mem *m, uint32_t a, uint8_t *out) {
    uint32_t off;
    if (a <= 0xFFFF && (a < 0xA000 || a >= 0xC000)) {
        /* __gb_read nao tem efeito colateral (o audio_read do apu.h tambem nao). */
        *out = __gb_read(m->gb, (uint16_t)a);
        return 1;
    }
    if (a >= 0xA000 && a <= 0xBFFF) {
        off = a - 0xA000;
    } else if (a >= 0x16000 && a <= 0x33FFF) {
        off = 0x2000 + (a - 0x16000);
    } else {
        return 0;
    }
    /* So a RAM que o cartucho declara ter (num_ram_banks vem do cabecalho). */
    if (off >= (uint32_t)m->gb->num_ram_banks * 0x2000 || off >= m->cart_ram_size) return 0;
    *out = m->cart_ram[off];
    return 1;
}

static uint32_t rl_gb_read(uint32_t address, uint8_t *buffer, uint32_t num_bytes, void *ud) {
    const rl_gb_mem *m = (const rl_gb_mem *)ud;
    uint32_t i;
    for (i = 0; i < num_bytes; i++) {
        if (!rl_gb_read_byte(m, address + i, &buffer[i])) return i;
    }
    return num_bytes;
}

/* Conecta ao RecompLauncher, se o jogo foi aberto por ele. Retorna 1 se conectou. */
static int rl_gb_ach_start(rl_gb_mem *m, struct gb_s *gb, const uint8_t *cart_ram, uint32_t cart_ram_size) {
    m->gb = gb;
    m->cart_ram = cart_ram;
    m->cart_ram_size = cart_ram_size;
#ifdef YELLOWBALL_VERSION
    /* build_release.ps1 passa -DYELLOWBALL_VERSION=1.0.1. O id do catalogo fica
     * de fora (NULL): quem liga a lista ao jogo e o campo "game" da lista, no hub. */
    rl_ach_set_info(NULL, RL_GB_STR(YELLOWBALL_VERSION));
#endif
    return rl_ach_init("gb", rl_gb_read, m);
}

#endif
