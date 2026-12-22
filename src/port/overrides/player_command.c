/* player_command.c — what the player's buttons ask of the game's state machine.
 *
 * $57DEAC decodes the stick into one command word, and the table behind it picks
 * the move. What the original stick could not say is said here, in that word, right
 * after the decode, so the game's own rules still decide. The host's input state is
 * never touched: writing to it and putting it back loses a release (issue 0055).
 *
 * MODERN  Fire is only the jump button, so on its own it neither lifts nor sets
 *         down a Merry Man, and with Down it drops nothing. Interact does those.
 * ROLL    left/right and down together; one button asks for it. $579A00 is the
 *         roll. The game turns round or stands up first, and does not roll with a
 *         Merry Man on the shoulders.
 * HOP     The original's Up climbs, enters doors and otherwise hops. With modern
 *         controls Up only climbs and enters, and the jump button hops. The game
 *         tests them in that order, so each device takes the branch it means. */
#include "common/state_parts.h"
#include "engine/hw.h"
#include "port/config.h"
#include "port/input.h"
#include "port/overlay_ui.h"
#include "port/port_internal.h"

/* Fields of the player's block (a5). */
#define PLAYER_STATE 0xF70u   /* the move that owns the player, 0 = none     */
#define PLAYER_COMMAND 0xF80u /* decoded stick                              */
#define PLAYER_LOCKED 0x1093u /* bit 0: the game takes no input              */
#define PLAYER_ITEM 0x1094u   /* the item in hand, 0 = none                  */
#define PLAYER_FLAGS 0x10ACu  /* bit 1: faces right, bit 14: carries a man   */
#define PLAYER_POSE 0x10B0u   /* 0 stands, 4 / 12 walk right / left, 8 lies  */
#define POSE_LAST_ON_FOOT 12u /* above: ladders and the like                 */
#define GAME_MODE 0x1Eu       /* 8 = the attract demo plays recorded input   */
#define COMMAND_DOWN 0x02u
#define COMMAND_RIGHT 0x04u
#define COMMAND_UP 0x08u
#define COMMAND_LEFT 0x10u
#define COMMAND_FIRE 0x20u
#define COMMAND_SIDES (COMMAND_LEFT | COMMAND_RIGHT)

#define ROLL_STATE 0x00579A00u
#define LADDER_STATES 0x0057A018u /* from here up: ladders, knockback, death  */
#define UP_HANDLER 0x0057E38Au    /* Up on foot: ladders and doors first...  */
#define HOP_DECISION 0x0057E4EEu  /* ...and here when there is none: the hop */
#define NEUTRAL_TABLE 0x0057DF54u /* the moves of an untouched stick, by pose */

/* A tap outlives the finger until the move begins; then it is forgotten. A roll
 * may have to turn round or land first. Player input, like a held key, so a saved
 * state holds none of this. */
#define ROLL_TAP_FRAMES 25
#define HOP_TAP_FRAMES 6
typedef struct {
    int frames;
    int was_held;
} Tap;
static Tap s_roll, s_hop;
static int s_hop_asked;      /* this command is the jump button's */
static int s_up_only_climbs; /* this command's Up came from a modern device */

static void tap_step(Tap *tap, int held, int frames) {
    if (held && !tap->was_held) {
        tap->frames = frames;
    } else if (tap->frames > 0) {
        tap->frames--;
    }
    tap->was_held = held;
}

/* The decoder returns the command in d7 too, and the move table is picked by it. */
static void set_command(M68KCtx *ctx, uint32_t command) {
    MW16(ctx->A[5] + PLAYER_COMMAND, (uint16_t)command);
    ctx->D[7] = (ctx->D[7] & 0xFFFF0000u) | command;
}

static int device_is_modern(int device) {
    return device == PI_DEV_KB ? pc_modern_kb()
                               : (device == PI_DEV_PAD ? pc_modern_pad() : pc_modern_touch());
}

static int held_on(int modern, int action) {
    for (int device = 0; device < PI_NUM_DEV; device++) {
        if (!device_is_modern(device) == !modern && pc_input_active_dev(device, action)) {
            return 1;
        }
    }
    return 0;
}

/* Interact asks for one frame of fire per press: a held key would throw the man it
 * has just lifted. */
static int s_mm_intent_consumed;

void player_command_state_parts(void) {
    STATE_PART(s_mm_intent_consumed);
}

/* What fire and Down mean on modern devices. The game drops an item on fire+Down,
 * lifts or sets down a Merry Man on fire alone ($57EA76, $579750, always testing for
 * exactly $20), and long-jumps on fire+direction, which stays as it is. */
static uint32_t modern_command(uint32_t command, int carries_item, int lift) {
    const int drop = (hw_get_interact() && (command & COMMAND_DOWN)) || hw_get_drop();
    if (lift) {
        return command | COMMAND_FIRE;
    }
    if (drop) { /* empty-handed: nothing to drop, and no lying down either */
        return carries_item ? command | COMMAND_FIRE | COMMAND_DOWN : command & ~COMMAND_DOWN;
    }
    if (hw_get_fire_vanilla() || !(command & COMMAND_FIRE)) {
        return command;
    }
    if ((command & COMMAND_DOWN) || (command == COMMAND_FIRE && !hw_get_interact())) {
        return command & ~COMMAND_FIRE;
    }
    return command;
}

/* Up without the jump button, from modern devices only. */
static int up_only_climbs(uint32_t command) {
    return (command & COMMAND_UP) && !(command & COMMAND_FIRE) && held_on(1, PI_UP) &&
           !held_on(0, PI_UP) && !held_on(1, PI_HOP);
}

void native_player_command(M68KCtx *ctx) {
    rt_call(ctx, ctx->image, 0x0057DEACu);

    const uint32_t player = ctx->A[5];
    const uint32_t flags = MR16(player + PLAYER_FLAGS);
    const int carries_item = MR16(player + PLAYER_ITEM) != 0;
    const int interact = hw_get_interact();
    uint32_t command = MR16(player + PLAYER_COMMAND);
    const int lift = interact && !s_mm_intent_consumed && !carries_item &&
                     !(command & (COMMAND_SIDES | COMMAND_DOWN));
    s_mm_intent_consumed = interact;
    const int away = pc_freecam_active();
    const int roll = pc_input_active(PI_ROLL) && !away;
    const int jump = (held_on(1, PI_FIRE) || held_on(1, PI_HOP)) && !away;

    tap_step(&s_roll, roll, ROLL_TAP_FRAMES);
    tap_step(&s_hop, jump, HOP_TAP_FRAMES);
    const uint32_t state = MR32(player + PLAYER_STATE);
    if (state == ROLL_STATE) {
        s_roll.frames = 0;
    }
    if (state != 0) {
        s_hop.frames = 0;
    }
    s_hop_asked = s_up_only_climbs = 0;
    if (MR16(GAME_MODE) == 8 || (MR8(player + PLAYER_LOCKED) & 1u)) {
        return;
    }
    if (pc_modern_any()) {
        command = modern_command(command, carries_item, lift);
        set_command(ctx, command);
    }
    if (MR16(player + PLAYER_POSE) > POSE_LAST_ON_FOOT || state >= LADDER_STATES) {
        return;
    }

    if ((roll || s_roll.frames) && !(flags & 0x4000u)) {
        uint32_t side = command & COMMAND_SIDES;
        if (!side) {
            side = (flags & 2u) ? COMMAND_RIGHT : COMMAND_LEFT;
        }
        set_command(ctx, side | COMMAND_DOWN);
    } else if (state != 0) { /* a move is under way: Up and jump are its own to read */
        return;
    } else if (s_hop.frames && !(command & ~COMMAND_FIRE)) {
        s_hop_asked = 1;
        set_command(ctx, COMMAND_UP);
    } else if (held_on(1, PI_HOP) && (command & COMMAND_SIDES) && !(command & COMMAND_FIRE)) {
        set_command(ctx, command | COMMAND_UP);
    } else if (up_only_climbs(command)) {
        if (command & COMMAND_SIDES) { /* a leaning stick walks on */
            set_command(ctx, command & COMMAND_SIDES);
        } else {
            s_up_only_climbs = 1;
        }
    }
}

/* $57E38A — Up on foot. The jump button does not climb or open: it goes straight
 * to the game's hop decision, which still refuses where the original does. */
static void native_up_on_foot(M68KCtx *ctx) {
    if (s_hop_asked) {
        rt_jump(ctx, ctx->image, HOP_DECISION);
    } else {
        rt_continue_original(ctx, ctx->image);
    }
}

/* $57E4EE — nothing to climb or enter, so the original hops. For a modern
 * device's Up there is nothing left to do: what an untouched stick does. */
static void native_hop_decision(M68KCtx *ctx) {
    if (s_up_only_climbs) {
        const uint32_t entry = NEUTRAL_TABLE + (ctx->D[6] & 0xFFFFu);
        rt_jump(ctx, ctx->image, NEUTRAL_TABLE + MR16(entry));
    } else {
        rt_continue_original(ctx, ctx->image);
    }
}

void player_command_register(void) {
    rt_register_override_gp(0x0057DEACu, native_player_command);
    rt_register_override_gp(UP_HANDLER, native_up_on_foot);
    rt_register_override_gp(HOP_DECISION, native_hop_decision);
}
