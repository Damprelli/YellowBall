/*
 * rom_check.h - o YellowBall so roda o Pokemon Yellow (EUA).
 *
 * A ROM e identificada pelo SHA-1 do arquivo inteiro, o mesmo da ROM de
 * referencia do projeto pret/pokeyellow:
 *   cc7d03262ebfaf2f06772c1a480c7d9d5f4a38e1
 * Qualquer outra ROM (outra regiao, outra revisao, outro jogo ou ROM alterada)
 * e recusada.
 */
#ifndef ROM_CHECK_H
#define ROM_CHECK_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define YB_ROM_SHA1 "cc7d03262ebfaf2f06772c1a480c7d9d5f4a38e1"
#define YB_ROM_SIZE 0x100000u  /* 1 MiB */
#define YB_ROM_NAME "Pokemon Yellow (EUA)"

/* Codigo de saida quando a ROM nao e a certa (ver exit_codes no recomplauncher.json). */
#define YB_EXIT_WRONG_ROM 2

/* ---- SHA-1 (FIPS 180-4) ---------------------------------------------------- */
static uint32_t yb_rol(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }

static void yb_sha1_block(uint32_t h[5], const uint8_t *p) {
    uint32_t w[80], a, b, c, d, e, f, k, t;
    int i;
    for (i = 0; i < 16; i++)
        w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (i = 16; i < 80; i++) w[i] = yb_rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    a = h[0]; b = h[1]; c = h[2]; d = h[3]; e = h[4];
    for (i = 0; i < 80; i++) {
        if (i < 20)      { f = (b & c) | (~b & d);          k = 0x5A827999; }
        else if (i < 40) { f = b ^ c ^ d;                   k = 0x6ED9EBA1; }
        else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
        else             { f = b ^ c ^ d;                   k = 0xCA62C1D6; }
        t = yb_rol(a, 5) + f + e + k + w[i];
        e = d; d = c; c = yb_rol(b, 30); b = a; a = t;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}

/* Escreve o SHA-1 de data em hex (40 caracteres + \0). */
static void yb_sha1_hex(const uint8_t *data, size_t size, char out[41]) {
    uint32_t h[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
    uint8_t tail[128];
    size_t full = size & ~(size_t)63, rest = size - full, n, i;
    uint64_t bits = (uint64_t)size * 8;
    for (i = 0; i < full; i += 64) yb_sha1_block(h, data + i);
    memset(tail, 0, sizeof tail);
    memcpy(tail, data + full, rest);
    tail[rest] = 0x80;
    n = (rest < 56) ? 64 : 128;
    for (i = 0; i < 8; i++) tail[n - 1 - i] = (uint8_t)(bits >> (8 * i));
    yb_sha1_block(h, tail);
    if (n == 128) yb_sha1_block(h, tail + 64);
    for (i = 0; i < 5; i++) snprintf(out + i * 8, 9, "%08x", (unsigned)h[i]);
}

/* ---- verificacao ----------------------------------------------------------- */
static int yb_rom_is_yellow(const uint8_t *data, size_t size) {
    char hex[41];
    if (!data || size != YB_ROM_SIZE) return 0;
    yb_sha1_hex(data, size, hex);
    return strcmp(hex, YB_ROM_SHA1) == 0;
}

static int yb_file_is_yellow(const char *path) {
    FILE *f = fopen(path, "rb");
    uint8_t *buf;
    long size;
    int ok = 0;
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) == 0 && (size = ftell(f)) == (long)YB_ROM_SIZE && fseek(f, 0, SEEK_SET) == 0) {
        buf = (uint8_t *)malloc(YB_ROM_SIZE);
        if (buf) {
            ok = fread(buf, 1, YB_ROM_SIZE, f) == YB_ROM_SIZE && yb_rom_is_yellow(buf, YB_ROM_SIZE);
            free(buf);
        }
    }
    fclose(f);
    return ok;
}

/* Aberto pelo RecompLauncher? La a mensagem de erro vem do exit_codes do manifesto. */
static int yb_started_by_launcher(void) {
    const char *v = getenv("RECOMPLAUNCHER");
    return v && *v;
}

#endif
