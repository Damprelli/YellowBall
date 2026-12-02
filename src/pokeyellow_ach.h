/*
 * pokeyellow_ach.h - conquistas de Pokemon Yellow (EUA) no RecompLauncher.
 *
 * A lista de conquistas cadastrada no RecompLauncher e de eventos: este modulo
 * le a RAM do jogo a cada quadro e chama rl_ach_event() com os nomes de evento
 * da lista. So liga com a ROM exata (cabecalho + checksum global; SHA-1
 * cc7d03262ebfaf2f06772c1a480c7d9d5f4a38e1) e quando o jogo foi aberto pelo
 * launcher. Com qualquer outra ROM, ou fora do launcher, nao faz nada.
 *
 * Enderecos e constantes: desmontagem pret/pokeyellow (pokeyellow.sym e
 * constants/<nome>_constants.asm, commit b452f2a), conferidos contra a ROM.
 *
 * Tres tipos de deteccao:
 *  - Progresso (emblemas, Campeao, Pokedex...): amostras a cada 30 quadros. Uma
 *    mudanca so conta se o ID do jogador ficou igual na amostra anterior, nas
 *    duas da mudanca e na seguinte. Assim, carregar um save (o jogo copia o save
 *    para a RAM, trocando o ID) nao dispara nada.
 *  - Batalhas: acompanhadas quadro a quadro; a condicao e avaliada quando a
 *    batalha termina com vitoria.
 *  - Percursos (Mt. Moon, Torre, Silph Co., Elite dos 4): pelas trocas de mapa
 *    durante a sessao. Fechar o jogo no meio recomeca a tentativa.
 *
 * Uso, depois de incluir peanut_gb.h e rl_gb_bridge.h:
 *   py_ach_init(rom_data, rom_size);   // uma vez, depois do rl_gb_ach_start
 *   py_ach_frame(&gb);                 // a cada gb_run_frame
 */
#ifndef POKEYELLOW_ACH_H
#define POKEYELLOW_ACH_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

/* ---- RAM (pokeyellow.sym) ------------------------------------------------ */
#define PY_wPlayerMonNumber    0xCC2F
#define PY_wPlayerUsedMove     0xCCF1  /* golpe que o jogador acabou de usar; zerado no inicio da batalha */
#define PY_wBattleResult       0xCF0B  /* 0 vitoria, 1 derrota, 2 empate/fuga/captura */
#define PY_wEnemyMonHP         0xCFE5
#define PY_wEnemyMonLevel      0xCFF2
#define PY_wBattleMonSpecies   0xD013
#define PY_wBattleMonHP        0xD014
#define PY_wBattleMonType1     0xD018
#define PY_wBattleMonType2     0xD019
#define PY_wBattleMonMaxHP     0xD022
#define PY_wIsInBattle         0xD056  /* 0 nenhuma, 1 selvagem, 2 treinador */
#define PY_wCurOpponent        0xD058  /* o jogo zera no fim da batalha */
#define PY_wCriticalHitOrOHKO  0xD05D
#define PY_wEscapedFromBattle  0xD077
#define PY_wCapturedMonSpecies 0xD11B
#define PY_wPartyCount         0xD162
#define PY_wPartyMons          0xD16A
#define PY_wPokedexOwned       0xD2F6
#define PY_wNumBagItems        0xD31C
#define PY_wBagItems           0xD31D
#define PY_wObtainedBadges     0xD355
#define PY_wPlayerID           0xD358
#define PY_wCurMap             0xD35D
#define PY_wPikachuHappiness   0xD46F
#define PY_wEventFlags         0xD746
#define PY_hWhoseTurn          0xFFF3  /* 0 = vez do jogador */

/* Estrutura de cada Pokemon da equipe (44 bytes). */
#define PY_MON_SIZE   0x2C
#define PY_MON_HP     0x01
#define PY_MON_TYPE1  0x05
#define PY_MON_TYPE2  0x06
#define PY_MON_LEVEL  0x21
#define PY_MON_MAXHP  0x22

/* Tabela de golpes na ROM (Moves, banco $0E): 6 bytes por golpe, tipo no byte 3. */
#define PY_ROM_MOVES  0x38000u

/* ---- constantes (constants/<nome>_constants.asm) ---------------------------------------- */
enum {
    PY_TYPE_GROUND = 4, PY_TYPE_BUG = 7, PY_TYPE_GHOST = 8,
    PY_TYPE_WATER = 21, PY_TYPE_GRASS = 22
};
enum {
    PY_OPP_GIOVANNI = 229, PY_OPP_BRUNO = 233, PY_OPP_BROCK = 234, PY_OPP_MISTY = 235,
    PY_OPP_LT_SURGE = 236, PY_OPP_ERIKA = 237, PY_OPP_KOGA = 238, PY_OPP_BLAINE = 239,
    PY_OPP_SABRINA = 240, PY_OPP_RIVAL3 = 243, PY_OPP_LORELEI = 244
};
enum {
    PY_MAP_ROUTE_4 = 15, PY_MAP_VIRIDIAN_GYM = 45, PY_MAP_MT_MOON_B1F = 60,
    PY_MAP_LANCES_ROOM = 113, PY_MAP_CHAMPIONS_ROOM = 120,
    PY_MAP_POKEMON_TOWER_1F = 142, PY_MAP_POKEMON_TOWER_7F = 148,
    PY_MAP_CINNABAR_LAB_FOSSIL_ROOM = 170,
    PY_MAP_CERULEAN_CAVE_2F = 226, PY_MAP_CERULEAN_CAVE_B1F = 227, PY_MAP_CERULEAN_CAVE_1F = 228,
    PY_MAP_LORELEIS_ROOM = 245, PY_MAP_BRUNOS_ROOM = 246, PY_MAP_AGATHAS_ROOM = 247
};
enum {
    PY_EV_BEAT_VIRIDIAN_GYM_TRAINER_0 = 82,   /* ... _7 = 89 */
    PY_EV_BEAT_POKEMONTOWER_7_JESSIE_JAMES = 275,
    PY_EV_GAVE_GOLD_TEETH = 569,
    PY_EV_BEAT_MT_MOON_3_JESSIE_JAMES = 1402,
    PY_EV_BEAT_ROCKET_HIDEOUT_4_JESSIE_JAMES = 1698,
    PY_EV_BEAT_SILPH_CO_RIVAL = 1856,
    PY_EV_BEAT_SILPH_CO_11F_JESSIE_JAMES = 1924,
    PY_EV_BEAT_SILPH_CO_GIOVANNI = 1935,
    PY_EV_GOT_HM03 = 2176,
    PY_EV_BEAT_CHAMPION_RIVAL = 2305
};
/* Erika: Tangela 30, Weepinbell 32, Gloom 32 (data/trainers/parties.asm). */
#define PY_ERIKA_MAX_LEVEL 32

static const uint8_t py_pokecenters[] = {
    41, 58, 64, 68, 81, 89, 133, 141, 154, 171, 182,
    174 /* INDIGO_PLATEAU_LOBBY, que tambem cura */
};
static const uint8_t py_silph_maps[] = {
    181, 207, 208, 209, 210, 211, 212, 213, 233, 234, 235, 236  /* 1F..11F e elevador */
};
/* Itens de cura de HP e de status (item_constants.asm). */
static const uint8_t py_heal_items[] = {
    0x14 /* POTION */, 0x13 /* SUPER_POTION */, 0x12 /* HYPER_POTION */, 0x11 /* MAX_POTION */,
    0x10 /* FULL_RESTORE */, 0x0B /* ANTIDOTE */, 0x0C /* BURN_HEAL */, 0x0D /* ICE_HEAL */,
    0x0E /* AWAKENING */, 0x0F /* PARLYZ_HEAL */, 0x34 /* FULL_HEAL */, 0x35 /* REVIVE */,
    0x36 /* MAX_REVIVE */, 0x3C /* FRESH_WATER */, 0x3D /* SODA_POP */, 0x3E /* LEMONADE */
};
/* Eventos dos 8 ginasios, na ordem dos bits de wObtainedBadges. */
static const char *const py_gym_events[8] = {
    "gym_pewter_win", "gym_cerulean_win", "gym_vermilion_win", "gym_celadon_win",
    "gym_fuchsia_win", "gym_saffron_win", "gym_cinnabar_win", "gym_viridian_win"
};

/* ---- estado ---------------------------------------------------------------- */
typedef struct {
    uint16_t id;
    uint8_t badges, map, happy, dex;
    uint8_t champion, trio, fossil, safari, jessie_james;
} py_snap;

typedef struct {
    int active;
    uint8_t kind, opp, map;
    int used_water, used_grass, sent_bug_ghost, had_ground, switched;
    int first_set; uint8_t first_mon;
    int heal_start;
    uint8_t max_level_start;
    int viridian_clean;
    int captured; uint8_t captured_level;
    int escaped;
    int alive;      /* Pokemon de pe no ultimo quadro da batalha */
    int alone_low;
    uint16_t prev_enemy_hp;
} py_battle;

static struct {
    int enabled;
    const uint8_t *rom; size_t rom_size;
    struct gb_s *gb;
    uint32_t frame;
    py_snap ring[4]; int ring_n;
    uint16_t last_id; uint32_t id_stable;  /* quadros desde a ultima troca de ID */
    uint8_t prev_in_battle, prev_map;
    py_battle bt;
    int tower_active, tower_dirty;
    int silph_active, silph_clean, silph_rival, silph_gio;
    uint8_t silph_prev_rival, silph_prev_gio;
    int e4_active, e4_heal_start;
} py;

/* ---- leitura --------------------------------------------------------------- */
static uint8_t py_rd(uint16_t a) {
    if (a >= 0xC000 && a < 0xE000) return py.gb->wram[a - 0xC000];
    if (a >= 0xFF00) return py.gb->hram_io[a - 0xFF00];
    return 0;
}
static uint16_t py_rd16(uint16_t a) { return (uint16_t)((py_rd(a) << 8) | py_rd(a + 1)); }
static int py_event(int ev) { return (py_rd((uint16_t)(PY_wEventFlags + ev / 8)) >> (ev % 8)) & 1; }
static int py_owned(int dex) { return (py_rd((uint16_t)(PY_wPokedexOwned + (dex - 1) / 8)) >> ((dex - 1) % 8)) & 1; }
static uint16_t py_mon(int i, int off) { return (uint16_t)(PY_wPartyMons + i * PY_MON_SIZE + off); }

static int py_in_list(uint8_t v, const uint8_t *list, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) if (list[i] == v) return 1;
    return 0;
}
static int py_in_tower(uint8_t m) { return m >= PY_MAP_POKEMON_TOWER_1F && m <= PY_MAP_POKEMON_TOWER_7F; }
static int py_in_cave(uint8_t m) { return m >= PY_MAP_CERULEAN_CAVE_2F && m <= PY_MAP_CERULEAN_CAVE_1F; }
static int py_in_silph(uint8_t m) { return py_in_list(m, py_silph_maps, sizeof py_silph_maps); }
static int py_in_center(uint8_t m) { return py_in_list(m, py_pokecenters, sizeof py_pokecenters); }
static int py_in_e4(uint8_t m) {
    return m == PY_MAP_LORELEIS_ROOM || m == PY_MAP_BRUNOS_ROOM || m == PY_MAP_AGATHAS_ROOM ||
           m == PY_MAP_LANCES_ROOM || m == PY_MAP_CHAMPIONS_ROOM;
}

static int py_move_type(uint8_t move) {
    size_t at = PY_ROM_MOVES + (size_t)(move - 1) * 6 + 3;
    if (move == 0 || at >= py.rom_size) return -1;
    return py.rom[at];
}

static int py_party_count(void) {
    int n = py_rd(PY_wPartyCount);
    return n > 6 ? 6 : n;
}

/* Soma das quantidades de itens de cura na mochila. */
static int py_heal_count(void) {
    int n = py_rd(PY_wNumBagItems), i, total = 0;
    if (n > 20) n = 20;
    for (i = 0; i < n; i++) {
        uint8_t item = py_rd((uint16_t)(PY_wBagItems + i * 2));
        if (item == 0xFF) break;
        if (py_in_list(item, py_heal_items, sizeof py_heal_items))
            total += py_rd((uint16_t)(PY_wBagItems + i * 2 + 1));
    }
    return total;
}

static void py_fire(const char *name) { rl_ach_event(name); }

/* ---- progresso: amostras --------------------------------------------------- */
static py_snap py_take(void) {
    py_snap s;
    int i, dex = 0;
    memset(&s, 0, sizeof s);
    s.id = py_rd16(PY_wPlayerID);
    s.badges = py_rd(PY_wObtainedBadges);
    s.map = py_rd(PY_wCurMap);
    s.happy = py_rd(PY_wPikachuHappiness);
    for (i = 0; i < 19; i++) {
        uint8_t b = py_rd((uint16_t)(PY_wPokedexOwned + i));
        while (b) { dex += b & 1; b >>= 1; }
    }
    s.dex = (uint8_t)(dex > 255 ? 255 : dex);
    s.champion = (uint8_t)py_event(PY_EV_BEAT_CHAMPION_RIVAL);
    s.trio = (uint8_t)(py_owned(1) && py_owned(4) && py_owned(7));  /* Bulbasaur, Charmander, Squirtle */
    s.fossil = (uint8_t)(py_owned(138) | (py_owned(140) << 1) | (py_owned(142) << 2)); /* Omanyte, Kabuto, Aerodactyl */
    s.safari = (uint8_t)(py_event(PY_EV_GOT_HM03) && py_event(PY_EV_GAVE_GOLD_TEETH));
    s.jessie_james = (uint8_t)(py_event(PY_EV_BEAT_MT_MOON_3_JESSIE_JAMES) &&
                               py_event(PY_EV_BEAT_ROCKET_HIDEOUT_4_JESSIE_JAMES) &&
                               py_event(PY_EV_BEAT_POKEMONTOWER_7_JESSIE_JAMES) &&
                               py_event(PY_EV_BEAT_SILPH_CO_11F_JESSIE_JAMES));
    return s;
}

/* Compara a -> b (amostras seguidas, ID estavel em volta). */
static void py_progress(const py_snap *a, const py_snap *b) {
    int i;
    for (i = 0; i < 8; i++)
        if (!(a->badges & (1 << i)) && (b->badges & (1 << i))) py_fire(py_gym_events[i]);
    if (!a->champion && b->champion) py_fire("league_champion_win");
    if (!a->trio && b->trio) py_fire("kanto_starters_trio");
    if (a->dex < 100 && b->dex >= 100) py_fire("pokedex_100_owned");
    if ((b->fossil & ~a->fossil) &&
        (a->map == PY_MAP_CINNABAR_LAB_FOSSIL_ROOM || b->map == PY_MAP_CINNABAR_LAB_FOSSIL_ROOM))
        py_fire("fossil_revived_cinnabar");
    if (!a->safari && b->safari) py_fire("safari_zone_master");
    if (!a->jessie_james && b->jessie_james) py_fire("jessie_james_all_defeated");
    if (a->happy < 255 && b->happy == 255) py_fire("pikachu_max_happiness");
}

static void py_sample(void) {
    py_snap *r = py.ring;
    if (py.ring_n == 4) { memmove(r, r + 1, 3 * sizeof *r); py.ring_n = 3; }
    r[py.ring_n++] = py_take();
    if (py.ring_n == 4 && r[0].id == r[1].id && r[1].id == r[2].id && r[2].id == r[3].id)
        py_progress(&r[1], &r[2]);
}

/* ---- batalhas -------------------------------------------------------------- */
static void py_battle_start(uint8_t kind) {
    py_battle *b = &py.bt;
    int i, n = py_party_count();
    memset(b, 0, sizeof *b);
    b->active = 1;
    b->kind = kind;
    b->opp = py_rd(PY_wCurOpponent);
    b->map = py_rd(PY_wCurMap);
    b->heal_start = py_heal_count();
    b->prev_enemy_hp = py_rd16(PY_wEnemyMonHP);
    for (i = 0; i < n; i++) {
        uint8_t lv = py_rd(py_mon(i, PY_MON_LEVEL));
        if (py_rd(py_mon(i, PY_MON_TYPE1)) == PY_TYPE_GROUND || py_rd(py_mon(i, PY_MON_TYPE2)) == PY_TYPE_GROUND)
            b->had_ground = 1;
        if (lv > b->max_level_start) b->max_level_start = lv;
    }
    b->viridian_clean = 1;
    for (i = 0; i < 8; i++)
        if (!py_event(PY_EV_BEAT_VIRIDIAN_GYM_TRAINER_0 + i)) b->viridian_clean = 0;
    /* Elite dos 4: a sequencia comeca na luta com a Lorelei. */
    if (kind == 2 && b->opp == PY_OPP_LORELEI && b->map == PY_MAP_LORELEIS_ROOM) {
        py.e4_active = 1;
        py.e4_heal_start = b->heal_start;
    }
}

static void py_battle_frame(void) {
    py_battle *b = &py.bt;
    uint8_t move = py_rd(PY_wPlayerUsedMove), mon;
    uint16_t hp;
    int t;
    if (!b->opp) b->opp = py_rd(PY_wCurOpponent);
    if (move) {
        t = py_move_type(move);
        if (t == PY_TYPE_WATER) b->used_water = 1;
        if (t == PY_TYPE_GRASS) b->used_grass = 1;
    }
    if (py_rd(PY_wBattleMonSpecies)) {
        uint8_t t1 = py_rd(PY_wBattleMonType1), t2 = py_rd(PY_wBattleMonType2);
        int i, n = py_party_count(), alive = 0, low = 0;
        if (t1 == PY_TYPE_BUG || t2 == PY_TYPE_BUG || t1 == PY_TYPE_GHOST || t2 == PY_TYPE_GHOST)
            b->sent_bug_ghost = 1;
        mon = py_rd(PY_wPlayerMonNumber);
        if (!b->first_set) { b->first_set = 1; b->first_mon = mon; }
        else if (mon != b->first_mon) b->switched = 1;
        /* Quantos estao de pe; o ativo usa o HP da batalha (a equipe so e
         * atualizada na troca ou no fim). */
        for (i = 0; i < n; i++) {
            uint16_t cur = (i == mon) ? py_rd16(PY_wBattleMonHP) : py_rd16(py_mon(i, PY_MON_HP));
            uint16_t max = (i == mon) ? py_rd16(PY_wBattleMonMaxHP) : py_rd16(py_mon(i, PY_MON_MAXHP));
            if (cur > 0) { alive++; low = (uint32_t)cur * 4 < max; }
        }
        b->alive = alive;
        b->alone_low = (alive == 1 && low);
    }
    if (py_rd(PY_wCapturedMonSpecies) && !b->captured) {
        b->captured = 1;
        b->captured_level = py_rd(PY_wEnemyMonLevel);
    }
    if (py_rd(PY_wEscapedFromBattle)) b->escaped = 1;
    /* Nocaute com golpe critico: o HP do oponente zera na vez do jogador. */
    hp = py_rd16(PY_wEnemyMonHP);
    if (b->prev_enemy_hp > 0 && hp == 0 && py_rd(PY_wCriticalHitOrOHKO) == 1 && py_rd(PY_hWhoseTurn) == 0)
        py_fire("critical_hit_ko");
    b->prev_enemy_hp = hp;
}

static void py_battle_end(void) {
    py_battle *b = &py.bt;
    uint8_t result = py_rd(PY_wBattleResult);
    /* Na derrota, o blackout zera wBattleResult junto com wIsInBattle: por isso
     * a vitoria tambem exige alguem de pe no ultimo quadro. */
    int won = (result == 0 && b->alive > 0);
    b->active = 0;
    if (b->kind == 1) {
        if (py_in_tower(b->map) && ((result == 2 && !b->captured) || b->escaped)) py.tower_dirty = 1;
        if (b->captured && b->captured_level >= 60 && py_in_cave(b->map) && py_event(PY_EV_BEAT_CHAMPION_RIVAL))
            py_fire("cerulean_cave_lv60_catch");
        return;
    }
    if (!won) {
        if (py_in_e4(b->map)) py.e4_active = 0;
        return;
    }
    switch (b->opp) {
    case PY_OPP_BROCK:
        if (!b->used_water && !b->used_grass) py_fire("boss_pewter_plus");
        break;
    case PY_OPP_LT_SURGE:
        if (!b->had_ground) py_fire("boss_vermilion_plus");
        break;
    case PY_OPP_ERIKA:
        if (b->max_level_start <= PY_ERIKA_MAX_LEVEL) py_fire("boss_celadon_plus");
        break;
    case PY_OPP_KOGA:
        if (py_heal_count() >= b->heal_start) py_fire("boss_fuchsia_plus");
        break;
    case PY_OPP_SABRINA:
        if (!b->sent_bug_ghost) py_fire("boss_saffron_plus");
        break;
    case PY_OPP_BLAINE:
        if (!b->used_water) py_fire("boss_cinnabar_plus");
        break;
    case PY_OPP_GIOVANNI:
        if (b->map == PY_MAP_VIRIDIAN_GYM && b->viridian_clean) py_fire("boss_viridian_plus");
        break;
    case PY_OPP_RIVAL3:
        if (b->map != PY_MAP_CHAMPIONS_ROOM) break;
        if (b->alone_low) py_fire("rival_final_low_hp");
        if (py.e4_active && py.e4_heal_start - py_heal_count() <= 10) py_fire("elite4_max_10_heals");
        py.e4_active = 0;
        break;
    }
    if (!b->switched && b->first_set &&
        (b->opp == PY_OPP_BROCK || b->opp == PY_OPP_MISTY || b->opp == PY_OPP_LT_SURGE ||
         b->opp == PY_OPP_ERIKA || b->opp == PY_OPP_KOGA || b->opp == PY_OPP_SABRINA ||
         b->opp == PY_OPP_BLAINE || (b->opp == PY_OPP_GIOVANNI && b->map == PY_MAP_VIRIDIAN_GYM)))
        py_fire("gym_solo_pokemon");
}

/* ---- percursos ------------------------------------------------------------- */
static void py_map_change(uint8_t from, uint8_t to) {
    /* Mt. Moon: a saida leste e o warp de B1F para a Route 4. Escape Rope e Dig
     * levam a outro lugar, entao sair andando por ali e a conquista. */
    if (from == PY_MAP_MT_MOON_B1F && to == PY_MAP_ROUTE_4) py_fire("mt_moon_no_warp");

    /* Torre Pokemon: a tentativa comeca ao entrar vinda de fora. */
    if (py_in_tower(to) && !py_in_tower(from)) { py.tower_active = 1; py.tower_dirty = 0; }
    if (!py_in_tower(to)) py.tower_active = 0;
    if (to == PY_MAP_POKEMON_TOWER_7F && py.tower_active && !py.tower_dirty) {
        py_fire("pokemon_tower_no_run");
        py.tower_active = 0;
    }

    /* Silph Co.: entrar de fora comeca uma tentativa (ou continua a atual, se
     * ainda nao passou por um Centro Pokemon). */
    if (py_in_silph(to) && !py_in_silph(from) && !(py.silph_active && py.silph_clean)) {
        py.silph_active = 1; py.silph_clean = 1; py.silph_rival = 0; py.silph_gio = 0;
        py.silph_prev_rival = (uint8_t)py_event(PY_EV_BEAT_SILPH_CO_RIVAL);
        py.silph_prev_gio = (uint8_t)py_event(PY_EV_BEAT_SILPH_CO_GIOVANNI);
    }
    if (py_in_center(to)) py.silph_clean = 0;

    /* Elite dos 4: sair das salas encerra a sequencia. */
    if (!py_in_e4(to)) py.e4_active = 0;
}

static void py_silph_frame(void) {
    uint8_t r = (uint8_t)py_event(PY_EV_BEAT_SILPH_CO_RIVAL), g = (uint8_t)py_event(PY_EV_BEAT_SILPH_CO_GIOVANNI);
    if (!py.silph_active || !py.silph_clean) return;
    if (r && !py.silph_prev_rival) py.silph_rival = 1;
    if (g && !py.silph_prev_gio) py.silph_gio = 1;
    py.silph_prev_rival = r;
    py.silph_prev_gio = g;
    if (py.silph_rival && py.silph_gio) {
        py_fire("silph_co_single_run");
        py.silph_active = 0;
    }
}

static void py_reset_runs(void) {
    memset(&py.bt, 0, sizeof py.bt);
    py.tower_active = py.silph_active = py.e4_active = 0;
}

/* ---- API ------------------------------------------------------------------- */
static void py_ach_init(const uint8_t *rom, size_t rom_size) {
    memset(&py, 0, sizeof py);
    py.rom = rom;
    py.rom_size = rom_size;
    /* "POKEMON YELLOW", destino EUA/Europa (01), versao 0, checksum global $047C. */
    py.enabled = rom_size >= 0x40000 && memcmp(rom + 0x134, "POKEMON YELLOW", 14) == 0 &&
                 rom[0x14A] == 0x01 && rom[0x14C] == 0x00 && rom[0x14E] == 0x04 && rom[0x14F] == 0x7C;
}

static void py_ach_frame(struct gb_s *gb) {
    uint8_t in_battle, map;
    uint16_t id;
    if (!py.enabled || !rl_ach_connected()) return;
    py.gb = gb;
    py.frame++;

    id = py_rd16(PY_wPlayerID);
    if (id != py.last_id) { py.last_id = id; py.id_stable = 0; py_reset_runs(); }
    else if (py.id_stable < 0xFFFFFFFFu) py.id_stable++;

    if (py.frame % 30 == 0) py_sample();

    /* Batalhas: so as que comecaram com o jogo rodando (0 -> 1 ou 2). */
    in_battle = py_rd(PY_wIsInBattle);
    if (py.prev_in_battle == 0 && (in_battle == 1 || in_battle == 2)) py_battle_start(in_battle);
    else if (py.bt.active && (in_battle == 1 || in_battle == 2)) py_battle_frame();
    else if (py.bt.active) py_battle_end();
    py.prev_in_battle = in_battle;

    /* Mapas: ignora as trocas logo depois de um save ser carregado. */
    map = py_rd(PY_wCurMap);
    if (map != py.prev_map && py.id_stable > 120) py_map_change(py.prev_map, map);
    py.prev_map = map;

    py_silph_frame();
}

#endif
