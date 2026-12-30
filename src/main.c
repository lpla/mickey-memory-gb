/* Mickey · Juego para memorizar (Spanish DOS edition).
   One frame pump for menu, timers, AI and graphics on both DMG and CGB.
   Scoring and turn decisions are independent of hardware, in memory.c. */
#include <gb/gb.h>
#include <gb/cgb.h>
#include <stdint.h>
#include <string.h>
#include "memory.h"
#include "media.h"
#include "labels.h"
#include "layout.h"
#include "unpack.h"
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
static uint8_t flip_stage, keys, pressed, feedback_due, logo_index, computer_slot, repeat_frames,
    direction;
/* All three timestamps are in 1/120 s units. The cursor repeat delay
 * and the card preview count refreshes. Pause moves both active deadlines. */
static uint16_t scene_start, turn_tick, cpu_start;

/* Localized captions are independent of pictorial assistance.
 * Switching language never changes which pictures form a match. */
uint8_t english, leaf;
/* The first game is accessible without a trip to settings. Readers can
 * hide the picture hints without affecting any rule, score or timer. */
uint8_t strict_words;
#define L(es, en) (english ? (en) : (es))
static const char *const mode_labels[2][5] = {
    {"PALABRA / PALABRA", "OBJETO / OBJETO", "DOS PERSONAJES", "OBJETO / PALABRA",
     "PERSONAJE / NOMBRE"},
    {"TWO WORDS", "TWO OBJECTS", "TWO CHARACTERS", "OBJECT / WORD", "CHARACTER / NAME"}};
#define modes (mode_labels[english])
#include "screen.h"

/* The six speech panels share a border and palette layout. */
static void balloon(void) {
    uint8_t page = scene == CREDITS ? 1 : scene == TIMEOUT ? 2 : 0;
    SWITCH_ROM(BALLOONS_BANK);
    picture(BALLOONS, 3 * english + page, canvas);
    paint(0, 0, 20, 4, 0, canvas);
}

/* One row = one native-size example. Leave all seven examples resident.
 * Moving the glove changes OAM only, so a held direction cannot leave
 * ghost letters from the previous row. See tools/pictures.py for the
 * two static pages and their replaceable windows. */
enum { HAND = 2, VALUE_TILE = 172 };
/* The menu occupies 3472 bytes. Keep its four shared tile strips and
 * the current value in the tail of the same 4864-byte page buffer. */
#define VALUE_BASE (canvas + PREFIX_SIZE)
#define VALUE_STRIP (VALUE_BASE + 4 * 192)
static uint8_t has_words(void) {
    return options.association == WORDS || options.association >= OBJECT_WORD;
}

/* Index into the 47 settings illustrations. Rows 3 and 5 reflect the
 * effective rules: solo cannot change them, and 15 needs a wild card. */
static uint8_t option_picture(uint8_t row) {
    switch (row) {
    case 0:
        return options.association;
    case 1:
        return 5 + options.size;
    case 2:
        return 8 + options.players;
    case 3:
        return (options.size == 1 ? 19 : 13) + (options.players ? options.special : 0);
    case 4:
        return 25 + options.reading;
    case 5:
        return options.players ? 28 + options.clock : 44;
    default:
        return 45 + sound_mode;
    }
}

static void option_row(uint8_t row) {
    SWITCH_ROM(VALUES_BANK);
    picture(VALUES, 1 + option_picture(row), VALUE_STRIP);
    set_bkg_data(VALUE_TILE + 12 * row, 12, VALUE_STRIP);
    if (row == 2) {
        uint8_t name = options.players < GOOFY ? english : options.players;
        SWITCH_ROM(OPPONENTS_BANK);
        set_bkg_data(138, 18, OPPONENTS + 288u * name);
    }
    if (row)
        return;

    /* Only offer the reading switch on decks with text. */
    SWITCH_ROM(READING_BANK);
    if (has_words()) {
        set_bkg_data(156, 16, READING + (strict_words ? 256u : 0u));
        set_bkg_tiles(2, 4, 8, 2, READING + 512);
    } else {
        set_bkg_tiles(2, 4, 8, 2, READING + 528 + english * 16u);
    }
}

static void menu_marker(void) {
    uint8_t y = 48 + menu_row * 16;
    for (uint8_t i = 0; i < 4; i++) {
        set_sprite_tile(i, HAND + i);
        set_sprite_prop(i, 1);
        move_sprite(i, 8 + 8 * (i & 1), y + 4 * (i & 2));
    }
    /* A closed lock replaces both arrows for the two fixed solo rows. */
    uint8_t fixed = !options.players && (menu_row == 3 || menu_row == 5);
    OBP1_REG = 0; /* Arrows must remain light on the dark DMG gutter. */
    for (uint8_t i = 4; i <= 5; i++) {
        set_sprite_tile(i, fixed ? 6 : 1);
        set_sprite_prop(i, S_PALETTE | (!fixed && i == 4 ? S_FLIPX : 0));
        move_sprite(i, i == 4 ? 96 : 156, y + 4);
    }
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

/* The LCD is off between setup_screen() and present(). During that
 * interval the CPU owns both VRAM banks, so the complete page needs
 * no per-byte STAT checks. Signed tile indices wrap at pattern 128.
 * The two map planes start at canvas[0] and canvas[360]. Only 20 of
 * the 32 columns of a hardware row are visible. */
static void upload_page(uint8_t patterns_after_wrap) __naked {
    patterns_after_wrap;
    __asm
        ld c, a
        ld hl, #(_canvas + 720)
        ld de, #0x9000
        ld b, #128
        call 1$
        ld de, #0x8800
        ld b, c
    1$:
        .rept 16
            ld a, (hl+)
            ld (de), a
            inc de
        .endm
        dec b
        jr nz, 1$
        ret
    __endasm;
}

static void page_map(const uint8_t *src) {
    uint8_t *row = (uint8_t *)0x9800;
    for (uint8_t y = 0; y < 18; ++y) {
        memcpy(row, src, 20);
        row += 32;
        src += 20;
    }
}

static void full_page(uint8_t high_tiles) {
    setup_screen(0);
    upload_page(high_tiles);
    page_map(canvas);
    if (color) {
        VBK_REG = 1;
        page_map(canvas + 360);
        VBK_REG = 0;
    }
}

/* On DOS the title and the group photo each play one cue. The setup
 * screen is quiet, even if the player leaves either cue halfway through.
 * Keep this boundary here so the guide and the pause exit behave alike.
 * The sound row can still request an explicit preview in configure(). */
static void settings(void) {
    /* Palette 5 belongs only to the sample pair. The windows and
     * outlined wheels read as a car even without its red paint. */
    static const palette_color_t sample[] = {RGB(30, 31, 30), RGB(15, 24, 28), RGB(28, 5, 6),
                                             RGB(1, 3, 5)};
    static const palette_color_t glove[] = {RGB(31, 31, 31), RGB(1, 1, 2), RGB(20, 21, 21),
                                            RGB(31, 31, 31)};
    /* The arrow and lock share the cursor palette. Repeat each row
     * in both bitplanes to select its light outer ink (3) on CGB. */
    static const uint8_t arrows[] = {
        0x00, 0x00, 0x40, 0x40, 0x60, 0x60, 0x70, 0x70,
        0x78, 0x78, 0x70, 0x70, 0x60, 0x60, 0x40, 0x40,
        0x38, 0x38, 0x44, 0x44, 0x44, 0x44, 0xfe, 0xfe,
        0xee, 0xee, 0xee, 0xee, 0xfe, 0xfe, 0x00, 0x00,
    };
    quiet();
    if (scene == COVER || scene == GUIDE)
        watch_buttons(J_A | J_START | J_B);
    scene = SETTINGS;
    SWITCH_ROM(PAGES_BANK);
    picture(PAGES, 4 + english, canvas);
    SWITCH_ROM(VALUES_BANK);
    picture(VALUES, 0, VALUE_BASE);
    full_page(10); /* 138 patterns plus the variable labels and values. */
    if (color) {
        set_sprite_palette(1, 1, glove);
        set_bkg_palette(5, 1, sample);
    }
    /* A preview borrows sprite VRAM. Reload the markers on every visit. */
    SWITCH_ROM(GLOVE_BANK);
    set_sprite_data(HAND, 4, GLOVE);
    set_sprite_data(1, 1, arrows);
    set_sprite_data(6, 1, arrows + 16);
    for (uint8_t i = 0; i < 7; i++)
        option_row(i);
    menu_marker();
    present();
}

/* Decode while the previous screen is still visible. All pages share
 * a 20x18 map, a matching CGB attribute plane and 256 tile slots.
 * The final 48 bytes of each 4864-byte slot are padding. */
static void paper(uint8_t guide, uint8_t slot) {
    if (guide) {
        SWITCH_ROM(LESSONS_BANK);
        picture(LESSONS, 3 * english + slot, canvas);
    } else {
        SWITCH_ROM(PAGES_BANK);
        picture(PAGES, slot, canvas);
    }
    full_page(128);
    present();
}

/* Measured from the first title image to setup in the Spanish version.
 * The clock runs at 120 Hz in all sound modes. Waiting for the final audio
 * event instead would make the muted title disappear immediately. */
enum { COVER_TICKS = 30 * 120 };

static void cover(void) {
    /* Stop a preview before drawing the cover. Otherwise a last attack
     * can slip through just before the new downbeat on CGB. */
    quiet();
    scene = COVER;
    paper(0, 2 + english);
    trigger(TITLE_MUSIC);
    scene_start = now();
}

static void lesson(uint8_t n) {
    watch_buttons(J_B | J_A | J_START);
    scene = GUIDE;
    leaf = n;
    paper(1, n);
}

/* A photograph can use 192 patterns and the alphabet takes another 56.
 * Keep its icons in the separate OBJ region. Each 16x16 badge takes four
 * objects and two per scanline. At most four badges share a line here.
 * Sprite tile zero is always the board cursor, including after a pause. */
enum Badge {
    A_CAP,
    B_CAP,
    CUP,
    WATCH,
    PERSON,
    BREAK,
    SAND,
    CONTINUE,
    RETURN,
    REPLAY,
    LIST,
    GOOFY_FACE,
    DAISY_FACE,
    MICKEY_FACE
};
static uint8_t object;
static void load_badges(void) {
    static const palette_color_t colors[] = {RGB(0, 0, 0), RGB(31, 31, 30), RGB(31, 25, 4),
                                             RGB(1, 2, 4)};
    SWITCH_ROM(BADGES_BANK);
    set_sprite_data(1, 56, BADGES);
    if (color)
        set_sprite_palette(2, 1, colors);
    OBP1_REG = 0xd0; /* White keys, light grey symbols, black lettering. */
    object = 0;
}

static void badge(uint8_t kind, uint8_t x, uint8_t y) {
    for (uint8_t i = 0; i < 4; ++i) {
        set_sprite_tile(object, 1 + 4 * kind + i);
        set_sprite_prop(object, 2 | S_PALETTE);
        move_sprite(object, x + 8 + (i & 1) * 8, y + 16 + (i & 2) * 4);
        ++object;
    }
}

static void action(uint8_t cap, uint8_t sign, uint8_t x, uint8_t row) {
    uint8_t y = 8 * row - 4;
    badge(cap, x, y);
    badge(sign, x + 16, y);
}

static void credits(void) {
    scene = CREDITS;
    setup_screen(0);
    balloon();
    colorize(0, 4, 20, 2, 6);
    centered(4, L("JUEGO PARA MEMORIZAR", "MEMORY GAME"));
    centered(6, "DISNEY SOFTWARE");
    centered(7, L("MS-DOS / ESPA$OL", "MS-DOS / SPANISH"));
    centered(10, L("ADAPTACI=N GB Y GBC", "GB AND GBC PORT"));
    colorize(0, 11, 20, 2, 4);
    centered(11, "LEOPOLDO PLA (@lpla)");
    centered(12, "2026");
    centered(14, L("VERSI=N NO OFICIAL", "UNOFFICIAL VERSION"));
    load_badges();
    action(B_CAP, RETURN, 36, 16);
    put(9, 16, 6, L("VOLVER", "BACK"));
    present();
}

static void intro_logo(uint8_t n) {
    scene = LOGO;
    logo_index = n;
    paper(0, n);
    scene_start = now();
}

static void result(void) {
    scene = END;
    quiet();
    setup_screen(0);
    group_photo();
    load_badges();
    if (options.players) {
        centered(12, table.points[0] == table.points[1]  ? L("EMPATE", "DRAW")
                     : table.points[0] > table.points[1] ? L("GANA JUGADOR 1", "PLAYER 1 WINS")
                                                         : L("GANA JUGADOR 2", "PLAYER 2 WINS"));
        /* A draw awards both cups. Left and right keep their seats even
         * when the second player is a computer-controlled character. */
        if (table.points[1] >= table.points[0])
            badge(CUP, 80, 108);
        badge(options.players == LOCAL ? PERSON : GOOFY_FACE + options.players - GOOFY, 96, 108);
        put(14, 14, 1, "2");
        number(16, 14, table.points[1], 3);
    } else {
        centered(12, L("BIEN HECHO!", "WELL DONE!"));
        badge(WATCH, 88, 108);
        clock_text(14, 14, solo_seconds);
    }
    if (!options.players || table.points[0] >= table.points[1])
        badge(CUP, 0, 108);
    badge(PERSON, 16, 108);
    put(4, 14, 1, "1");
    number(6, 14, table.points[0], 3);
    action(A_CAP, REPLAY, 0, 16);
    put(4, 16, 7, L("REPETIR", "AGAIN"));
    action(B_CAP, LIST, 94, 16);
    put(16, 16, 4, L("MEN%", "MENU"));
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
    load_badges();
    colorize(0, 4, 20, 1, 6);
    centered(4, lost ? L("TIEMPO AGOTADO", "TIME IS UP!") : L("PARTIDA EN PAUSA", "GAME PAUSED"));
    centered(6, modes[options.association]);
    badge(lost ? SAND : BREAK, 22, 60);
    if (options.players)
        centered(8, table.player ? L("JUGADOR 2", "PLAYER 2") : L("JUGADOR 1", "PLAYER 1"));
    else
        clock_text(7, 8, solo_seconds);
    colorize(0, 10, 20, 3, 6);
    badge(A_CAP, 6, 84);
    badge(CONTINUE, 32, 84);
    put(8, 11, 12, L("CONTINUAR", "CONTINUE"));
    if (!lost) {
        /* DOS puts STOP before its OK / Oops question. Here Start
         * already opens that choice. Put the octagon only beside B,
         * the action that actually ends the deal. The first 80 tiles
         * belong to Mickey's speech balloon, the alphabet starts at 200. */
        badge(B_CAP, 6, 116);
        SWITCH_ROM(SIGN_BANK);
        paint(3, 14, 4, 3, 80, SIGN);
        put(8, 15, 12, L("IR AL MEN%", "MAIN MENU"));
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
    trigger(FLIP);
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
        /* A bomb can end a turn on the very first card. Both paths
         * replace row 13. Clear the feet of the two seat markers too. */
        if (options.players && table.second == EMPTY)
            fill_bkg_rect(5, 14, 10, 1, font_start);
        if (table.event == FIRST) {
            scene = PLAY;
            computer_slot = EMPTY;
            cpu_start = scene_start;
            /* No points, prompt or clock changed. Updating the whole
             * panel here can cost a frame before the second CPU click. */
            example(0, table.first);
            caption(13, description(table.first));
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
            trigger(MISS);
            pause_game(1);
            return;
        }
        clock_text(15, 12, seconds);
    }
    if (pressed & J_START) {
        pause_game(0);
        return;
    }
    if (options.players >= GOOFY && table.player) {
        if (computer_slot == EMPTY &&
            (uint16_t)(t - cpu_start) >= (table.first == EMPTY ? 80 : 1)) {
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
        trigger(PREVIEW);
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
        rotate(&menu_row, 7);
        menu_marker();
        return;
    }
    if ((pressed & J_SELECT) && !menu_row && has_words()) {
        strict_words ^= 1;
        option_row(0);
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
        /* Switching sound back on previews the title immediately.
         * Moving the glove over this row must leave the song alone. */
        rotate(&sound_mode, SOUND_MODES);
        trigger(TITLE_MUSIC);
        break;
    }
    /* The odd deck forces a wild card. Human/CPU selection also
       controls both the special cards and the per-turn timer. */
    watch_buttons(J_A | J_START | J_B);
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
    /* The page flip must fit in this VBlank even when TIM dispatches
     * an audio event. The solo clock can wait for the next board refresh. */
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
        clock_text(15, 12, solo_seconds);
        if (scene == PEEK) {
            /* The hidden table will return in one refresh. Keep its
             * clock current so it never jumps back by three seconds. */
            LCDC_REG &= ~LCDCF_WIN9C00;
            clock_text(15, 12, solo_seconds);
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
            paper(0, 2 + english);
            scene_start = now();
        } else if (pressed & J_B)
            lesson(0);
        break;
    case GUIDE:
        if (pressed & J_B) {
            scene = COVER;
            paper(0, 2 + english);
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
        /* A tap as short as a refresh can fall between consecutive
         * polls. Arm the timer only after playing() has left us on a
         * stable board. Never queue a flip during a deal, an animation
         * or a computer turn. Start can pause either player's turn. */
        if (scene == PLAY)
            watch_buttons(table.player && options.players >= GOOFY ? J_START : J_START | J_A | J_B);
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
            trigger(table.event == EXPLOSION || table.event == MISMATCH ? MISS : MATCH);
            feedback_due = 0;
        }
        if (elapsed >= (3 - options.reading) * 120u || (elapsed >= 8 && ok)) {
            /* DOS shows the forced twin in a separate phase after
               reading the first two cards (about 162 extra ticks). */
            if (table.event == WILD) {
                scene = PARTNER;
                scene_start = t;
                card(table.automatic, 0);
                example(1, table.automatic);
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
