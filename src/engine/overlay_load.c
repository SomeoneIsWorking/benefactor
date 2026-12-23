/* overlay_load.c — pure runtime-image loaders (see overlay_load.h).
 *
 * Disk read, ATN! decrunch, and relocation remain one source of truth across
 * product and oracle composition. This unit has no CPU-execution, game-state,
 * or SDL dependency. */
#include "common/log.h"
#include "engine/disk_boot.h"
#include <stdint.h>
#include <string.h>

#include "credits_symbols.h"
#include "gameplay_symbols.h"
#include "loader_symbols.h"
#include "main_symbols.h"
#include "ram_symbols.h"
#include "title_symbols.h"

extern uint8_t *g_mem;

/* main / intro bank: the boot loader's Load(Disk.1 @$1880, $2442E -> $3000) +
 * ATN! decrunch. Mirrors the step in pc_common_bringup. */
void overlay_load_main(void) {
    int got = disk_boot_load(1, 0x1880u, MAIN_intro_start, 0x2442Eu);
    uint32_t m = ((uint32_t)g_mem[MAIN_intro_start] << 24) |
                 ((uint32_t)g_mem[MAIN_intro_start + 1] << 16) |
                 ((uint32_t)g_mem[MAIN_intro_start + 2] << 8) | g_mem[MAIN_intro_start + 3];
    benefactor_log_write(BENEFACTOR_LOG_DEBUG, "overlay",
                         "main image load got=%d magic@3000=$%08X (ATN!=$41544E21)", got, m);
    atn_decrunch(MAIN_intro_start);
}

/* The $6D714 block copy ($6D734 -> $150, $2A08 bytes) relocates the loader
 * body + low-RAM engine state words ($1890.w = $0200 from source $6EE74,
 * etc.). On hardware it runs ONCE, at boot, while $6D734..$7013B still holds
 * the pristine boot-decrunch image. The port re-runs it on every overlay
 * (re)load — level entry, retry/game-over, exit-to-menu — by which time the
 * engine has legitimately reused the source tail ($6E000+ = reloc table, then
 * streamed level data). Copying from THAT poisoned low RAM: $1890 became 0
 * and $59AC38's level-identity gate wild-jumped into object data (the
 * recurring W6L2 / level-60 crash). So the copy must never trust current
 * memory: re-decrunch the boot image first, every time, making each loader
 * self-sufficient instead of contracting "overlay_load_main() must precede". */
static void loader_block_copy(void) {
    overlay_load_main();
    memcpy(g_mem + LOADER_overlay_load, g_mem + MAIN_overlay_loader_body, 0x2A08u);
}

/* gp / title bank: loader block copy, then two title chunks:
 * E1 raw -> $50000, E2 ATN! -> $3330 (decrunch). */
void overlay_load_title(void) {
    loader_block_copy();
    disk_boot_load(1, 0x0F3780u, 0x00050000u, 0x1880u);        /* E1: raw */
    disk_boot_load(1, 0x026270u, TITLE_title_start, 0x2E2E4u); /* E2: ATN! crunched */
    atn_decrunch(TITLE_title_start);
    /* Dest-pointer stack the original loader builds at $100/$104 (big-endian). */
    g_mem[RAM_loaded_chunks] = 0x00;
    g_mem[RAM_loaded_chunks + 1] = 0x05;
    g_mem[RAM_loaded_chunks + 2] = 0x00;
    g_mem[RAM_loaded_chunks + 3] = 0x00;
    g_mem[0x104] = 0x00;
    g_mem[0x105] = 0x00;
    g_mem[0x106] = 0x33;
    g_mem[0x107] = 0x30;
}

/* gpl / gameplay bank. Loader block copy first (the copy MUST come before
 * chunk 0 overwrites its source tail at $6E000), then 3 ATN! chunks (reloc
 * table -> $6E000, code/data -> $3330, code -> $577000), then the two-pass
 * pointer relocation the loader runs. */
void overlay_load_gameplay(void) {
    static const struct {
        uint32_t off, dst, len;
    } ch[3] = {
        {0x0548A0u, 0x06E000u, 0x001D1Au},
        {0x0565BAu, 0x003330u, 0x012404u},
        {0x0689BEu, GAMEPLAY_game_start, 0x012A1Cu},
    };
    loader_block_copy();
    for (int i = 0; i < 3; i++) {
        disk_boot_load(1, ch[i].off, ch[i].dst, ch[i].len);
        atn_decrunch(ch[i].dst);
    }
    g_mem[RAM_loaded_chunks] = 0x00;
    g_mem[RAM_loaded_chunks + 1] = 0x06;
    g_mem[RAM_loaded_chunks + 2] = 0xE0;
    g_mem[RAM_loaded_chunks + 3] = 0x00;
    g_mem[0x104] = 0x00;
    g_mem[0x105] = 0x00;
    g_mem[0x106] = 0x33;
    g_mem[0x107] = 0x30;
    g_mem[0x108] = 0x00;
    g_mem[0x109] = 0x57;
    g_mem[0x10A] = 0x70;
    g_mem[0x10B] = 0x00;

#define RD32(a)                                                                                    \
    (((uint32_t)g_mem[(a)] << 24) | ((uint32_t)g_mem[(a) + 1] << 16) |                             \
     ((uint32_t)g_mem[(a) + 2] << 8) | g_mem[(a) + 3])
#define WR32(a, v)                                                                                 \
    do {                                                                                           \
        uint32_t _v = (v), _a = (a);                                                               \
        g_mem[_a] = _v >> 24;                                                                      \
        g_mem[_a + 1] = _v >> 16;                                                                  \
        g_mem[_a + 2] = _v >> 8;                                                                   \
        g_mem[_a + 3] = _v;                                                                        \
    } while (0)
    /* Two relocation passes (loader $204-$23C): one table at a0=$6E000, all
     * writing into a4=$577000. pass1 base=$577000, pass2 base=$3330; each = 2
     * blocks of [count, base-adjust, offsets...]; *(a4+off) += running base. */
    {
        uint32_t a0 = 0x06E000u, a4 = GAMEPLAY_game_start;
        uint32_t base[2] = {a4, 0x00003330u};
        for (int pass = 0; pass < 2; pass++) {
            uint32_t d1 = base[pass];
            for (int blk = 0; blk < 2; blk++) {
                uint32_t d7 = RD32(a0);
                a0 += 4;
                d1 += RD32(a0);
                a0 += 4;
                for (uint32_t k = 0; k <= d7; k++) {
                    uint32_t off = RD32(a0);
                    a0 += 4;
                    WR32(a4 + off, RD32(a4 + off) + d1);
                }
            }
        }
    }
#undef RD32
#undef WR32
}

/* credits / end-game bank ($150 d0=3): one Disk.3 chunk -> $3330 (ATN!), then
 * jmp via mem[$100] = $3330. Self-contained (no $6D734 block copy). */
void overlay_load_credits(void) {
    disk_boot_load(3, 0x000C7100u, CREDITS_credits_start, 0x0001888Cu);
    atn_decrunch(CREDITS_credits_start);
    g_mem[RAM_loaded_chunks] = 0x00;
    g_mem[RAM_loaded_chunks + 1] = 0x00;
    g_mem[RAM_loaded_chunks + 2] = 0x33;
    g_mem[RAM_loaded_chunks + 3] = 0x30;
}
