/* Mickey · Juego para memorizar (Spanish DOS edition).
   One frame pump for menu, timers, AI and graphics on both DMG and CGB.
   Scoring and turn decisions are independent of hardware, in memory.c. */
#include <gb/gb.h>
#include <gb/cgb.h>
#include <stdint.h>
#include <string.h>
#include "memory.h"
#include "media.h"
/* Shared with TIMA only between a slow screen change and the next frame. */
static volatile uint8_t watch_mask, last_buttons, transfer_press;
#include "audio.h"
enum Scene {
    COVER,
    SETTINGS,
    PLAY,
    READ,
    PEEK,
    TIMEOUT,
    PAUSE,
    END,
    CREDITS,
    LOGO,
    TURNING,
    PARTNER,
    GUIDE
};
uint8_t scene, cursor, color, menu_row;
static uint16_t seconds, last_solo_tick;
uint16_t solo_seconds;
static uint8_t flip_stage, keys, pressed, feedback_due, logo_index, computer_slot, repeat_frames, direction;
/* All three timestamps are in 1/120 s units. The cursor repeat delay
 * and the card preview count refreshes. Pause moves both active deadlines. */
static uint16_t scene_start, turn_tick, cpu_start;

/* ES is the DOS default. Keep the hardware button codes distinct
 * from the letters in words (two special 8x8 patterns per font). */
uint8_t english, leaf;
#define L(es, en) (english ? (en) : (es))
#define KEY_A "\1"
#define KEY_B "\2"
static const char *const mode_labels[2][5] = {
    {"PALABRA / PALABRA", "OBJETO / OBJETO", "DOS PERSONAJES", "OBJETO / PALABRA",
     "PERSONAJE / NOMBRE"},
    {"TWO WORDS", "TWO OBJECTS", "TWO CHARACTERS", "OBJECT / WORD", "CHARACTER / NAME"}};
static const char *const rival_labels[2][5] = {
    {"SOLO", "DOS JUGADORES", "GOOFY", "DAISY", "MICKEY"},
    {"SOLO", "TWO PLAYERS", "GOOFY", "DAISY", "MICKEY"}};
#define modes (mode_labels[english])
#define rivals (rival_labels[english])
#include "screen.h"

/* Bank 4 holds the cover reference, finale, type and menu artwork. */
#define BANNER ((const uint8_t *)(0x4000u + 390u * 17u + (sizeof(alphabet) - 1u) * 16u))
static void balloon(void) {
    SWITCH_ROM(4);
    paint(0, 0, 20, 4, 0, BANNER);
    set_bkg_data(80, 1, BANNER + 80u * 17u);
    if (scene != SETTINGS) {
        uint8_t page = scene == CREDITS ? 1 : scene == TIMEOUT ? 2 : 0;
        SWITCH_ROM(english ? 10 : 7);
        set_bkg_data(0, 80, (const uint8_t *)(L(BUBBLES, 0x4000u) + 1280u * page));
    }
}

/* Tiles 0..79 contain the gesturing pose and balloon, 80 the bevel.
 * Two 20-tile inscriptions alternate. Update the invisible copy first,
 * then publish it with one name-table transfer. Keep the LCD on for
 * every D-pad press, including changes to the number of players. */
enum { MESSAGE_A = 81, MESSAGE_B = 101, INVERSE = 142, HAND = 2 };
static uint8_t message, last_help;
static void advice(void) {
    uint8_t index = menu_row;
    if (!options.players) {
        if (menu_row == 3)
            index = 7;
        if (menu_row == 5)
            index = 8;
    }
    if (index == last_help)
        return;
    last_help = index;
    uint8_t map[20];
    message = message == MESSAGE_A ? MESSAGE_B : MESSAGE_A;
    for (uint8_t i = 0; i < 20; i++)
        map[i] = message + i;
    SWITCH_ROM(english ? 10 : 7);
    set_bkg_data(message, 20, (const uint8_t *)(L(BUBBLES, 0x4000u) + 3840u + 320u * index));
    set_bkg_tiles(9, 1, 10, 2, map);
}

static void option_row(uint8_t row) {
    uint8_t y = 4 + 2 * row, active = row == menu_row;
    /* The menu has the same 56 glyphs in both sets. A single text
       writer can therefore also clear the old highlight on the DMG. */
    option_line = row_buffer;
    if (!color && active)
        font_start = INVERSE;
    colorize(0, y, 20, 1, active ? 4 : 0);
    put(0, y, 20, "");
    switch (row) {
    case 0:
        put(2, y, 18, modes[options.association]);
        break;
    case 1:
        put(2, y, 9, L("CARTAS", "CARDS"));
        number(15, y, options.size == 0 ? 8 : options.size == 1 ? 15 : 24, 2);
        break;
    case 2:
        put(2, y, 18, rivals[options.players]);
        break;
    case 3: {
        uint8_t special_set = options.players ? options.special : 0;
        put(2, y, 7, L("SUERTE", "LUCK"));
        number(9, y, special[special_set][0] + (options.size == 1), 1);
        put(11, y, 6, L("BOMBA", "BOMBS"));
        number(18, y, special[special_set][1], 1);
        break;
    }
    case 4:
        put(2, y, 10, L("LECTURA", "READ TIME"));
        number(15, y, 3 - options.reading, 1);
        put(17, y, 1, "S");
        break;
    case 5:
        put(2, y, 10, L("RELOJ", "TIMER"));
        if (timed())
            clock_text(13, y, turn_times[options.clock]);
        else
            put(11, y, 9, options.players ? L("LIBRE", "NO LIMIT") : L("CRONO", "ELAPSED"));
        break;
    case 6: {
        put(2, y, 6, L("SONIDO", "SOUND"));
        const char *label = sound_mode == PCM ? "PCM"
                            : sound_mode == GAME_BOY ? "GAME BOY" : L("NO", "OFF");
        uint8_t width = strlen(label);
        put(19 - width, y, width, label);
        break;
    }
    }
    option_line = NULL;
    set_bkg_tiles(0, y, 20, 1, row_buffer);
    font_start = 200;
}

static void menu_marker(void) {
    for (uint8_t i = 0; i < 4; i++) {
        set_sprite_tile(i, HAND + i);
        set_sprite_prop(i, 1);
        move_sprite(i, 8 + 8 * (i & 1), 44 + menu_row * 16 + 4 * (i & 2));
    }
    advice();
}

/* A complete tap can fit inside a redraw or the DOS shuffle. Give TIMA
 * temporary ownership of JOYP, starting with the keys that took us here.
 * Only accept buttons valid on the destination screen. In particular,
 * never let an impatient A reveal an unseen card. */
static void watch_buttons(uint8_t allowed) {
    /* A tap latched by TIM can be missing from the simultaneous JOYP
     * poll. Treat that edge as held until a release is sampled, or the
     * same START can open pause and immediately resume on a page flip. */
    last_buttons = keys | pressed;
    watch_mask = allowed;
}

/* On DOS the title and the group photo each play one cue. The setup
 * screen is quiet, even if the player leaves either cue halfway through.
 * Keep this boundary here so the guide and the pause exit behave alike.
 * The sound row can still request an explicit preview in configure(). */
static void settings(void) {
    static const palette_color_t glove[] = {RGB(31, 31, 31), RGB(1, 1, 2), RGB(20, 21, 21),
                                            RGB(31, 31, 31)};
    quiet();
    if (scene == COVER || scene == GUIDE)
        watch_buttons(J_A | J_START | J_B);
    scene = SETTINGS;
    setup_screen(0);
    balloon();
    SWITCH_ROM(6);
    if (color)
        set_sprite_palette(1, 1, glove);
    else
        set_bkg_data(INVERSE, sizeof(alphabet) - 1, (const uint8_t *)0x7400);
    set_sprite_data(HAND, 4, (const uint8_t *)(0x7400u + (sizeof(alphabet) - 1u) * 16u));
    for (uint8_t i = 5; i < 16; i += 2) {
        fill_bkg_rect(0, i, 20, 1, 80);
        colorize(0, i, 20, 1, 5);
    }
    for (uint8_t i = 0; i < 7; i++)
        option_row(i);
    /* Patterns 121..140 fit between the double-buffered balloon and
       tile 142. Each key has its own label, including the way back. */
    uint8_t legend[20];
    for (uint8_t i = 0; i < 20; i++)
        legend[i] = 121 + i;
    SWITCH_ROM(14);
    set_bkg_data(121, 20, (const uint8_t *)L(0x4880u, 0x5240u));
    set_bkg_tiles(0, 17, 20, 1, legend);
    colorize(0, 17, 20, 1, 6);
    last_help = 255;
    menu_marker();
    present();
}

/* One complete pre-typeset page fits in a 0x1300-byte slot. Loading
 * 256 patterns with GBDK means passing a count of zero. The map uses
 * the signed BG address mode, leaving sprite tiles at 8000 untouched. */
static void paper(uint8_t bank, uint8_t slot) {
    setup_screen(0);
    SWITCH_ROM(bank);
    const uint8_t *map = (const uint8_t *)(0x4000u + 0x1300u * slot);
    set_bkg_data(0, 0, map + 720);
    set_bkg_tiles(0, 0, 20, 18, map);
    if (color) {
        VBK_REG = 1;
        set_bkg_tiles(0, 0, 20, 18, map + 360);
        VBK_REG = 0;
    }
    present();
}

/* Measured from the first title image to setup in the Spanish version.
 * The clock runs at 120 Hz in all sound modes. Waiting for the last audio
 * packet instead would make the muted title disappear immediately. */
enum { COVER_TICKS = 30 * 120 };

static void cover(void) {
    /* Stop a preview before drawing the cover. Otherwise a last attack
     * can slip through just before the new downbeat on CGB. */
    quiet();
    scene = COVER;
    paper(11, english);
    trigger(TITLE_MUSIC);
    scene_start = now();
}

static void lesson(uint8_t n) {
    watch_buttons(J_B | J_A | J_START);
    scene = GUIDE;
    leaf = n;
    paper(12 + english, n);
}

static void credits(void) {
    scene = CREDITS;
    setup_screen(0);
    balloon();
    colorize(0, 4, 20, 2, 6);
    centered(4, L("JUEGO PARA MEMORIZAR", "MEMORY GAME"));
    centered(7, "DISNEY SOFTWARE");
    centered(8, L("MS-DOS / ESPA$OL", "MS-DOS / SPANISH"));
    centered(11, L("ADAPTACI=N GB Y GBC", "GB AND GBC PORT"));
    colorize(0, 12, 20, 2, 4);
    centered(12, "LEOPOLDO PLA (@lpla)");
    centered(13, "2026");
    centered(15, L("VERSI=N NO OFICIAL", "UNOFFICIAL VERSION"));
    centered(17, L(KEY_B " VOLVER", KEY_B " BACK"));
    present();
}

static void intro_logo(uint8_t n) {
    scene = LOGO;
    logo_index = n;
    paper(15, n);
    scene_start = now();
}

static void result(void) {
    scene = END;
    quiet();
    setup_screen(0);
    group_photo();
    if (!options.players)
        clock_text(12, 14, solo_seconds);
    if (options.players) {
        centered(12, table.points[0] == table.points[1]  ? L("EMPATE", "DRAW")
                     : table.points[0] > table.points[1] ? L("GANA JUGADOR 1", "PLAYER 1 WINS")
                                                         : L("GANA JUGADOR 2", "PLAYER 2 WINS"));
        put(11, 14, 2, L("J2", "P2"));
        number(15, 14, table.points[1], 3);
    } else
        centered(12, L("BIEN HECHO!", "WELL DONE!"));
    put(2, 14, 2, L("J1", "P1"));
    number(5, 14, table.points[0], 3);
    centered(16, L(KEY_A " REPETIR  " KEY_B " MEN%", KEY_A " AGAIN   " KEY_B " MENU"));
    present();
    trigger(FINALE);
    scene_start = now();
}

static void pause_game(uint8_t lost) {
    if (!lost)
        watch_buttons(J_A | J_START | J_B);
    scene = lost ? TIMEOUT : PAUSE;
    setup_screen(0);
    balloon();
    colorize(0, 4, 20, 1, 6);
    colorize(1, 10, 18, 1, 4);
    centered(4, lost ? L("TIEMPO AGOTADO", "TIME IS UP!") : L("PARTIDA EN PAUSA", "GAME PAUSED"));
    centered(6, modes[options.association]);
    if (options.players)
        centered(8, table.player ? L("JUGADOR 2", "PLAYER 2") : L("JUGADOR 1", "PLAYER 1"));
    else
        clock_text(7, 8, solo_seconds);
    centered(10, L(KEY_A " CONTINUAR", KEY_A " CONTINUE"));
    if (!lost) {
        centered(12, L(KEY_B " VOLVER AL MEN%", KEY_B " MAIN MENU"));
    }
    present();
    scene_start = now();
}

static void next_turn(void) {
    scene = PLAY;
    seconds = turn_times[options.clock];
    turn_tick = now();
    computer_slot = EMPTY;
    cpu_start = turn_tick;
}

static void new_game(void) {
    quiet();
    watch_buttons(J_START);
    deal(now() ^ ((uint16_t)DIV_REG << 8) ^ sys_time);
    cursor = solo_seconds = 0;
    next_turn();
    draw_board(0);
    last_solo_tick = turn_tick = now();
}

static void move_cursor(void) {
    uint8_t next = cursor, d = keys & (J_LEFT | J_RIGHT | J_UP | J_DOWN);
    if (!d) {
        direction = 0;
        return;
    }
    if (direction == d && repeat_frames) {
        --repeat_frames;
        return;
    }
    repeat_frames = d == direction ? 4 : 13;
    direction = d;
    if (d & J_LEFT) {
        if (cursor % table.columns)
            --next;
    } else if (d & J_RIGHT) {
        if ((cursor + 1) % table.columns)
            ++next;
    } else if (d & J_UP) {
        if (cursor >= table.columns)
            next -= table.columns;
    } else if (cursor + table.columns < table.count)
        next += table.columns;
    cursor = next;
    focus();
}

/* A DOS turn takes about 40 PIT ticks from the click to phase 1/2.
 * Reveal the centre of the card before its edges, using the existing
 * tile slots. Do not copy four complete card images for every click. */
static void select_card(uint8_t i) {
    if (choose(i) == IGNORE)
        return;
    trigger(0);
    scene_start = now();
    scene = TURNING;
    flip_stage = 0;
}

static void turning(uint16_t elapsed) {
    uint8_t x = card_x(cursor), y = card_y(cursor);
    uint8_t w = card_width[options.size], h = card_height[options.size];
    if (!flip_stage && elapsed >= 8) {
        erase(x, y, 1, h);
        erase(x + w - 1, y, 1, h);
        ++flip_stage;
    }
    if (flip_stage == 1 && elapsed >= 18) {
        erase(x + 1, y, w - 2, h);
        ++flip_stage;
    }
    if (flip_stage == 2 && elapsed >= 25) {
        card(cursor, 0);
        ++flip_stage;
    }
    if (elapsed >= 40) {
        /* 'card' already loaded the patterns and CGB palettes. Only
         * restore the map indices in the columns we temporarily hid. */
        uint8_t indices[24];
        for (uint8_t i = 0; i < w * h; ++i)
            indices[i] = face_slot(cursor) + i;
        if (color) {
            VBK_REG = 1;
            set_bkg_tiles(x, y, w, h, flip_attr);
            VBK_REG = 0;
        }
        set_bkg_tiles(x, y, w, h, indices);
        scene_start += 40;
        if (table.event == FIRST) {
            scene = PLAY;
            computer_slot = EMPTY;
            cpu_start = scene_start;
            /* No points, prompt or clock changed. Updating the whole
             * panel here can cost a frame before the second CPU click. */
            caption(14, description(table.first));
        } else {
            scene = READ;
            feedback_due = 1;
            scoreboard();
        }
    }
}

static void resolve(void) {
    uint8_t first = table.first, second = table.second, extra = table.automatic;
    settle();
    if (table.over) {
        result();
        return;
    }
    next_turn();
    if (first != EMPTY)
        card(first, 0);
    if (second != EMPTY)
        card(second, 0);
    if (extra != EMPTY)
        card(extra, 0);
    scoreboard();
    focus();
    turn_tick = now();
}

static void playing(uint16_t t) {
    /* Multiplayer clocks stop for the reading window. One-player games
       ignore the turn deadline, as in the 99:59 path through the EXE. */
    if (timed() && (uint16_t)(t - turn_tick) >= 120) {
        turn_tick += 120;
        if (--seconds == 0) {
            trigger(2);
            pause_game(1);
            return;
        }
        clock_text(15, 13, seconds);
    }
    if (pressed & J_START) {
        pause_game(0);
        return;
    }
    if (options.players >= GOOFY && table.player) {
        if (computer_slot == EMPTY && (uint16_t)(t - cpu_start) >= (table.first == EMPTY ? 80 : 1)) {
            computer_slot = computer();
            cursor = computer_slot;
            if (cursor != EMPTY)
                focus();
        }
        /* At fast reading speed the DOS trace gives 285 ticks from
         * a human miss to the next click and 46 between CPU clicks.
         * The first includes the 40-tick flip, 120 ticks of reading,
         * 124 of thinking and the frame boundary. The second includes
         * just the 40-tick flip and the remaining six ticks. */
        const uint8_t delay = table.first == EMPTY ? 124 : 6;
        if (computer_slot != EMPTY && (uint16_t)(t - cpu_start) >= delay)
            select_card(computer_slot);
        return;
    }
    if ((pressed & J_B) && table.peek[table.player]) {
        --table.peek[table.player];
        scene = PEEK;
        draw_board(1);
        /* Time the visible page, including sound setup. An interrupt
         * during trigger() must not move the start into the next tick. */
        scene_start = now();
        trigger(4);
        return;
    }
    move_cursor();
    if (pressed & J_A)
        select_card(cursor);
}

static void rotate(uint8_t *v, uint8_t count) {
    if (pressed & (J_LEFT | J_UP))
        *v = *v ? *v - 1 : count - 1;
    else
        *v = *v + 1 == count ? 0 : *v + 1;
}

static void configure(void) {
    if (pressed & J_B) {
        cover();
        return;
    }
    if (pressed & (J_A | J_START)) {
        new_game();
        return;
    }
    if (pressed & (J_UP | J_DOWN)) {
        uint8_t old = menu_row;
        rotate(&menu_row, 7);
        option_row(old);
        option_row(menu_row);
        menu_marker();
        return;
    }
    if (!(pressed & (J_LEFT | J_RIGHT)))
        return;
    switch (menu_row) {
    case 0:
        rotate(&options.association, 5);
        break;
    case 1:
        rotate(&options.size, 3);
        break;
    case 2:
        rotate(&options.players, 5);
        break;
    case 3:
        if (options.players)
            rotate(&options.special, 6);
        break;
    case 4:
        rotate(&options.reading, 3);
        break;
    case 5:
        if (options.players)
            rotate(&options.clock, 16);
        break;
    case 6:
        /* Restart the same phrase on every change. Merely moving the
         * hand here must not restart a song already in progress. */
        rotate(&sound_mode, SOUND_MODES);
        trigger(TITLE_MUSIC);
        break;
    }
    /* The odd deck forces a wild card. Human/CPU selection also
       controls both the special cards and the per-turn timer. */
    option_row(menu_row);
    if (menu_row == 1 || menu_row == 2)
        option_row(3);
    if (menu_row == 2)
        option_row(5);
}

/* Follow an A press through PLAY -> TURNING -> PLAY (first card) or
 * READ (decision). READ may visit PARTNER before resolve() gives control
 * back. Timing here uses unsigned subtraction even across a clock wrap. */
static void update(uint16_t t) {
    uint16_t elapsed = t - scene_start;
    uint8_t ok = pressed & (J_A | J_START);
    /* The page flip must fit in this VBlank even when TIM also feeds
     * the DAC. The solo clock can wait for the next board refresh. */
    if (scene == PEEK && (uint8_t)(sys_time - peek_start) >= (options.size ? 119 : 179)) {
        watch_buttons(J_START);
        scene = PLAY;
        close_peek();
        turn_tick += now() - scene_start;
        cpu_start = now();
        return;
    }
    /* The DOS one-player clock counts up even during the preview.
     * Keep its epoch separate from the per-turn timer and flip epoch.
     * Unsigned deltas survive the 16-bit PIT counter wrapping. */
    if (!options.players &&
        (scene == PLAY || scene == TURNING || scene == READ || scene == PEEK || scene == PARTNER) &&
        (uint16_t)(t - last_solo_tick) >= 120) {
        last_solo_tick += 120;
        if (solo_seconds < 5999)
            ++solo_seconds;
        clock_text(15, 13, solo_seconds);
        if (scene == PEEK) {
            /* The hidden table will return in one refresh. Keep its
             * clock current so it never jumps back by three seconds. */
            LCDC_REG &= ~LCDCF_WIN9C00;
            clock_text(15, 13, solo_seconds);
            LCDC_REG |= LCDCF_WIN9C00;
        }
    }
    switch (scene) {
    case LOGO:
        if (ok || (logo_index && elapsed >= 200))
            cover();
        else if (elapsed >= 200)
            intro_logo(1);
        break;
    case COVER:
        if (ok || (!pressed && elapsed >= COVER_TICKS)) {
            menu_row = 0;
            settings();
        } else if (pressed & J_SELECT)
            credits();
        else if (pressed & (J_LEFT | J_RIGHT)) {
            english ^= 1;
            paper(11, english);
            scene_start = now();
        } else if (pressed & J_B)
            lesson(0);
        break;
    case GUIDE:
        if (pressed & J_B) {
            scene = COVER;
            paper(11, english);
            scene_start = now();
        } else if (leaf && (pressed & J_LEFT))
            lesson(leaf - 1);
        else if (ok || (pressed & J_RIGHT)) {
            if (leaf == 2) {
                menu_row = 0;
                settings();
            } else
                lesson(leaf + 1);
        }
        break;
    case CREDITS:
        if (pressed)
            cover();
        break;
    case SETTINGS:
        configure();
        /* A quick comparison tap may fall between two foreground polls.
         * Treat a latched direction as held for this refresh and arm only
         * released directions. Contact bounce must not skip the next mix. */
        if (scene == SETTINGS && menu_row == 6) {
            keys |= pressed & (J_LEFT | J_RIGHT);
            watch_buttons((J_LEFT | J_RIGHT) & ~keys);
        }
        break;
    case PLAY:
        playing(t);
        /* The first normal frame after restoring the cards can straddle
         * a short START tap as well. Keep the timer listening between
         * board polls, without accepting actions during a flip. */
        if (scene == PLAY)
            watch_buttons(J_START);
        break;
    case TURNING:
        turning(elapsed);
        break;
    case PARTNER:
        if (elapsed >= 160 || (elapsed >= 8 && ok))
            resolve();
        break;
    case READ:
        /* 60 PIT ticks before feedback. The original accepts early
           confirmation from tick eight, even at the slow reading speed. */
        if (feedback_due && (elapsed >= 60 || (elapsed >= 8 && ok))) {
            trigger(table.event == EXPLOSION || table.event == MISMATCH ? 2 : 3);
            feedback_due = 0;
        }
        if (elapsed >= (3 - options.reading) * 120u || (elapsed >= 8 && ok)) {
            /* DOS shows the forced twin in a separate phase after
               reading the first two cards (about 162 extra ticks). */
            if (table.event == WILD) {
                scene = PARTNER;
                scene_start = t;
                card(table.automatic, 0);
                caption(15, description(table.automatic));
            } else
                resolve();
        }
        break;
    case PEEK:
        break;
    case TIMEOUT:
        if (ok) {
            table.event = OUT_OF_TIME;
            settle();
            next_turn();
            draw_board(0);
            turn_tick = now();
        }
        break;
    case PAUSE:
        if (ok) {
            scene = PLAY;
            draw_board(0);
            /* A paused CPU keeps its chosen pair and the remaining wait. */
            uint16_t paused = now() - scene_start;
            last_solo_tick += paused;
            turn_tick += paused;
            cpu_start += paused;
        } else if (pressed & J_B)
            settings();
        break;
    case END:
        if (ok)
            new_game();
        else if (pressed & J_B)
            settings();
        else if (next_frame <= FINAL_STEPS) {
            /* DOS holds the last pose while the music plays out.
             * A large tile change can span several refreshes on DMG.
             * Catch a quick replay or exit even if the player releases
             * the button before the next foreground poll. */
            watch_buttons(J_A | J_START | J_B);
            animate_group(elapsed);
        }
        break;
    }
}

void main(void) {
    static const uint8_t arrow[] = {0,   0,   64,  64,  96, 96, 112, 112,
                                    120, 120, 112, 112, 96, 96, 64,  64};
    uint8_t old;
    DISPLAY_OFF;
    /* GBDK starts the unused window on the other page. Our drawing
     * routines address $9800 through both selectors until a peek. */
    LCDC_REG &= ~LCDCF_WIN9C00;
    BGP_REG = 0x1b;
    OBP0_REG = 0x1c;
    color = _cpu == CGB_TYPE;
    if (color) {
        set_sprite_palette(0, 1, marker);
    }
    set_sprite_data(0, 1, corner);
    set_sprite_data(1, 1, arrow);
    options.association = CHARACTERS;
    options.clock = 4;
    options.reading = 1;
    audio_init();
    DISPLAY_ON;
    intro_logo(0);
    for (;;) {
        vsync();
        /* Stop the interrupt reader before calling joypad() ourselves. */
        watch_mask = 0;
        old = keys;
        keys = joypad();
        pressed = (keys & ~old) | transfer_press;
        transfer_press = 0;
        uint16_t t = now();
        update(t);
    }
}
