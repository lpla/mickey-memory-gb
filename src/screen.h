/* The largest reveal needs 6*4*9=216 distinct background tiles. The
   40 remaining tiles hold the shared digits and preview text. No raster interrupt,
   double-speed mode, scrolling or extra CGB VRAM bank is necessary. */
static const uint8_t card_width[] = {4, 3, 3}, card_height[] = {6, 4, 3};
static const uint8_t margin[] = {0, 0, 1}, stride[] = {5, 4, 3};
static const uint16_t text_start[] = {0, 6528, 12240};
static uint8_t font_start;
#define BOARD_FONT ((const uint8_t *)L(0x4600u, 0x4fc0u))
/* Pixel index 0 is the felt only in board palette 0. Clearing just
 * the tile number on CGB leaves a mosaic of the former card palettes.
 * The window layer is never displayed. Normally both map selectors
 * point at $9800. During peek preparation, window writes instead build
 * the next screen at $9C00 while the LCD still scans the old board. */
static void colorize(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t palette) {
    if (!color)
        return;
    VBK_REG = 1;
    fill_win_rect(x, y, w, h, palette);
    VBK_REG = 0;
}

static void erase(uint8_t x, uint8_t y, uint8_t w, uint8_t h) {
    colorize(x, y, w, h, 0);
    fill_win_rect(x, y, w, h, font_start);
}

static uint8_t flip_attr[24];
/* Each 8×8 corner has a light outer L (ink 3) and a dark inner L
 * (ink 1). On the 24-card back the bottom and right edges already
 * have dark shadows. Reversing these inks hides the outer stroke in
 * the shadow and leaves only yellow on cream at the lower right.
 * OBP0 = 0x1c gives the same contrast order in monochrome. */
static const uint8_t corner[] = {255, 255, 255, 128, 192, 128, 192, 128,
                                 192, 128, 192, 128, 192, 128, 192, 128};
static const uint16_t marker[] = {RGB(31, 31, 31), RGB(1, 1, 1), RGB(31, 9, 2), RGB(31, 29, 4)};
static void hide(void) {
    for (uint8_t i = 0; i < 32; i++)
        hide_sprite(i);
}

static uint8_t glyph(char ch) {
    /* Both font layouts begin with a space, A-Z and 0-9. A linear
       search is only necessary for punctuation and credit lettering. */
    if (font_start == 216 && !english) {
        if (ch == '0')
            return 216 + 15;
        /* Accent slots of the compact 40-glyph board alphabet. */
        if (ch == ']')
            return 215; /* Á, moved out of the pawn slot. */
        if (ch == '#')
            return 216 + 23;
        if (ch == '^')
            return 216 + 24;
        if (ch == '=')
            return 216 + 27;
    }
    if (ch == 1)
        return font_start + 37;
    if (ch == 2)
        return font_start + (font_start == 216 ? 39 : 44);
    if (ch == ' ')
        return font_start;
    if (ch >= 'A' && ch <= 'Z')
        return font_start + 1 + (ch - 'A');
    if (ch >= '0' && ch <= '9')
        return font_start + 27 + (ch - '0');
    uint8_t i = 37;
    while (alphabet[i] && alphabet[i] != ch)
        ++i;
    return alphabet[i] && i < 256u - font_start ? font_start + i : font_start;
}

static uint8_t row_buffer[20];

static void put(uint8_t x, uint8_t y, uint8_t width, const char *s) {
    uint8_t buf[20], i;
    for (i = 0; i < width; i++)
        buf[i] = *s ? glyph(*s++) : font_start;
    set_win_tiles(x, y, width, 1, buf);
}

static void centered(uint8_t y, const char *s) {
    uint8_t n = 0;
    while (n < 20 && s[n])
        n++;
    if (n)
        put((20 - n) >> 1, y, n, s);
}

static void number(uint8_t x, uint8_t y, uint8_t n, uint8_t width) {
    uint8_t buf[3], i = width;
    while (i) {
        uint8_t d = n % 10;
        /* Use the round 0 in Spanish so that Ó has its own tile. */
        buf[--i] = !d && !english && font_start == 216 ? 216 + 15 : font_start + 27 + d;
        n /= 10;
    }
    set_win_tiles(x, y, width, 1, buf);
}

static uint8_t timed(void) {
    return options.players && turn_times[options.clock];
}

static void clock_text(uint8_t x, uint8_t y, uint16_t value) {
    number(x, y, value / 60, 2);
    put(x + 2, y, 1, ":");
    number(x + 3, y, value % 60, 2);
}

static void setup_screen(uint8_t board) {
    DISPLAY_OFF;
    hide();
    if (color)
        set_bkg_palette(0, 8,
                        color_table + (board            ? 128
                                       : scene == GUIDE ? 128
                                       : scene == END   ? 32
                                       : scene == COVER ? 64
                                       : scene == LOGO  ? 0
                                                        : 96));
    if (color && (scene == PAUSE || (scene == GUIDE && leaf == 1))) {
        /* The sign owns palette 7 only on these two pages. Preserve
         * the felt in its corners and a white rim in both models. */
        static const palette_color_t stop[] = {RGB(2, 15, 16), RGB(23, 2, 3), RGB(30, 8, 6),
                                               RGB(31, 31, 30)};
        set_bkg_palette(7, 1, stop);
    }
    font_start = board ? 216 : 200;
    SWITCH_ROM(4);
    if (board) {
        SWITCH_ROM(14);
        set_bkg_data(font_start, 40, BOARD_FONT);
    } else {
        set_bkg_data(font_start, sizeof(alphabet) - 1, (const uint8_t *)(0x4000 + 390 * 17));
    }
    fill_bkg_rect(0, 0, 20, 18, font_start);
    if (color) {
        VBK_REG = 1;
        fill_bkg_rect(0, 0, 20, 18, 0);
        VBK_REG = 0;
    }
}

static void present(void) {
    SHOW_BKG;
    SHOW_SPRITES;
    DISPLAY_ON;
}

/* Each picture is a run of w*h tiles (16 bytes each), then one CGB
 * attribute per tile in the same row order. The attribute plane follows
 * the entire image. Treating this as interleaved records corrupts row 2. */
static void paint(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t tile, const uint8_t *src) {
    uint8_t n = w * h, ids[240], i;
    for (i = 0; i < n; ++i)
        ids[i] = tile + i;
    if (scene == PEEK)
        set_sprite_data(tile, n, src); /* unsigned BG addressing at $8000 */
    else
        set_bkg_data(tile, n, src);
    if (scene == TURNING) {
        /* Load the full pattern into unused slots. Only the centre
         * strip is mapped until tick 40. Never flash the full face
         * for a frame between the narrow and wide phases. */
        uint8_t middle[12], ink[12], at = 0;
        if (color)
            memcpy(flip_attr, src + (uint16_t)n * 16, n);
        for (i = 0; i < h; i++) {
            uint8_t j = i * w + 1;
            middle[at] = ids[j];
            ink[at++] = flip_attr[j];
            if (w == 4) {
                middle[at] = ids[j + 1];
                ink[at++] = flip_attr[j + 1];
            }
        }
        if (color) {
            VBK_REG = 1;
            set_bkg_tiles(x + 1, y, w - 2, h, ink);
            VBK_REG = 0;
        }
        set_bkg_tiles(x + 1, y, w - 2, h, middle);
        return;
    }
    set_win_tiles(x, y, w, h, ids);
    if (color) {
        VBK_REG = 1;
        set_win_tiles(x, y, w, h, src + ((uint16_t)n << 4));
        VBK_REG = 0;
    }
}

static uint8_t card_x(uint8_t i) {
    return margin[options.size] + stride[options.size] * (i % table.columns);
}

static uint8_t card_y(uint8_t i) {
    return card_height[options.size] * (i / table.columns);
}

static void focus(void) {
    uint8_t i, x = 8 + card_x(cursor) * 8, y = 16 + card_y(cursor) * 8;
    for (i = 0; i < 4; i++) {
        set_sprite_tile(i, 0);
        set_sprite_prop(i, (i & 1 ? S_FLIPX : 0) | (i & 2 ? S_FLIPY : 0));
        move_sprite(i, x + (i & 1 ? (card_width[options.size] - 1) * 8 : 0),
                    y + (i & 2 ? (card_height[options.size] - 1) * 8 : 0));
    }
}

/* Visible alternatives have disjoint slots, including the forced third
 * card. All other face-down cells can share one immutable picture. The
 * timed peek still has all 216 slots, one per card in the largest deck. */
static uint8_t face_slot(uint8_t i) {
    return i == table.first ? 24 : i == table.second ? 48 : 72;
}

/* i is a physical board slot. id below is an artwork index. The vector
 * of tile numbers on screen can change independently of both of these. */
static void card(uint8_t i, uint8_t peek) {
    const Card *c = &table.cards[i];
    uint8_t x = card_x(i), y = card_y(i), s = options.size, w = card_width[s], h = card_height[s];
    uint8_t id, hidden = c->state == HIDDEN && !peek, bank = s + 1;
    uint16_t offset;
    if (c->state == TAKEN) {
        erase(x, y, w, h);
        return;
    }
    if (!peek && i == table.automatic && scene == READ)
        hidden = 1;
    uint8_t tile = peek ? i * w * h : hidden ? 0 : face_slot(i);
    if (hidden || c->kind != ORDINARY)
        id = table.pool * 4 + (hidden ? 0 : c->kind);
    else
        id = c->deck * table.pool + c->id;
    offset = (uint16_t)id * w * h * 17;
    if (!hidden && c->kind != ORDINARY) {
        /* The words on a Lucky Card and a Bomb are part of the picture. */
        static const uint16_t special_start[] = {0, 816, 1224};
        bank = 14;
        offset = L(0, 0x9c0u) + special_start[s] + (c->kind - 1) * w * h * 17;
    } else if (!hidden && (c->deck == NAME || c->deck == TEXT_CARD)) {
        /* Use the picture side for the one permitted preview. Flips still
         * show the real word. Strict reading preserves both word faces. */
        if (peek && !strict_words) {
            uint8_t face = c->id + (c->deck == TEXT_CARD ? 2 * table.pool : 0);
            SWITCH_ROM(bank);
            paint(x, y, w, h, tile, (const uint8_t *)(0x4000u + (uint16_t)face * w * h * 17));
            return;
        }
        /* Redrawn words preserve every letter. The original 40x41 bitmap
           letters would otherwise be less than two pixels high. */
        id = c->id + (c->deck == TEXT_CARD ? table.pool : 0);
        offset = text_start[s] + (uint16_t)id * w * h * 17;
        bank = L(5, 8) + (offset >> 14);
        offset &= 0x3fff;
        /* One label may cross the bank boundary. Stream through a small
           buffer only in this case. All other cards upload straight to VRAM. */
        if (offset + w * h * 17u > 16384u) {
            static uint8_t cross[408];
            uint16_t n = w * h * 17u, first = 16384 - offset;
            SWITCH_ROM(bank);
            memcpy(cross, (void *)(0x4000 + offset), first);
            SWITCH_ROM(bank + 1);
            memcpy(cross + first, (void *)0x4000, n - first);
            paint(x, y, w, h, tile, cross);
            return;
        }
    }
    SWITCH_ROM(bank);
    paint(x, y, w, h, tile, (const uint8_t *)(0x4000 + offset));
}

static const char *description(uint8_t i) {
    const Card *c = &table.cards[i];
    if (c->kind == BOMB)
        return L("BOMBA", "BOMB");
    if (c->kind == LUCK)
        return L("SUERTE", "LUCK");
    /* Names share IDs across all three sizes. Objects do not. In
     * TILE_O and TILE_W object 4 can mean top, boat or ladder. */
    static const uint8_t nouns[] = {24, 24 + 8, 24 + 8 + 14};
    return labels[L(0, 70) + c->id + (c->deck >= OBJECT ? nouns[options.size] : 0)];
}

/* A normal turn reserves tiles 96..113 for two 24x24 reminders.
 * These are the same pictures as the large deck. Never consult a
 * concealed identity: the empty slot shows an outline, even after a miss.
 * A strict reading game leaves the word as the only clue. */
static void example(uint8_t right, uint8_t slot) {
    const Card *c = slot == EMPTY ? NULL : &table.cards[slot];
    const uint8_t *picture;
    if (!c || (strict_words && !c->kind && (c->deck == NAME || c->deck == TEXT_CARD))) {
        SWITCH_ROM(14);
        picture = (const uint8_t *)(c ? 0x6099u : 0x6000u);
    } else if (c->kind) {
        SWITCH_ROM(14);
        picture = (const uint8_t *)(L(0x4000u, 0x49c0u) + 1224 + (c->kind - 1) * 153u);
    } else if (options.size == 2) {
        uint8_t id = c->id + (c->deck >= OBJECT ? 48 : 0);
        SWITCH_ROM(3);
        picture = (const uint8_t *)(0x4000u + id * 153u);
    } else {
        /* Miniatures in bank 14 are in deck order, first the two
         * sets of eight, then the two sets of fourteen. */
        uint8_t id = c->id + (options.size ? 16 : 0) + (c->deck >= OBJECT ? table.pool : 0);
        SWITCH_ROM(14);
        picture = (const uint8_t *)(0x6200u + id * 153u);
    }
    paint(right ? 17 : 0, 13, 3, 3, right ? 105 : 96, picture);
}

/* The widest label is KIT CLOUDKICKER. The English font has one
 * otherwise unused tile for the linked IT, keeping both images clear. */
static void caption(uint8_t row, const char *label) {
    uint8_t n = strlen(label);
    memset(row_buffer, font_start, 14);
    for (uint8_t i = 0; i < n; ++i)
        row_buffer[((14 - n) >> 1) + i] = glyph(label[i]);
    set_win_tiles(3, row, 14, 1, row_buffer);
}

/* All 216 face slots can be visible at once. The score and the peek
 * caption never need V, W, X, Y (or their accented replacements).
 * Borrow just those four patterns while the ordinary captions are
 * hidden. The temporary eye is identical to the one beside B. */
enum { PEEK_EYE = 216 + 22 };
static const uint8_t eye_tiles[] = {PEEK_EYE, PEEK_EYE + 1u, PEEK_EYE + 2u, PEEK_EYE + 3u};

/* Bank 14, from command_atlas() in tools/pictures.py. Each board
 * diagram occupies six tiles. Only the diagram for this deal enters
 * VRAM, followed by the shared icons, the accent and the alphabet.
 * The maps select these resident tiles as the turn changes. */
#define BOARD_DIAGRAMS ((const uint8_t *)0x5380u)
#define CONTROL_TILES (BOARD_DIAGRAMS + 3 * 6 * 16)
#define CONTROL_MAPS (CONTROL_TILES + 96 * 16)
#define SEAT_MAPS (CONTROL_MAPS + 8 * 40)
static void scoreboard(void) {
    uint8_t turn = table.player, cpu = turn && options.players >= GOOFY;
    /* Q is the tiny pawn in the board font. The pennant points to
     * the player in control. Neither signal depends on colour. */
    put(0, 12, 20, options.players ? " Q1     Q2" : L(" PUNTOS", " SCORE"));
    if (options.players) {
        put(turn ? 7 : 0, 12, 1, "\1");
        number(11, 12, table.points[1], 3);
    }
    number(options.players ? 4 : 8, 12, table.points[0], 3);
    if (!options.players || timed()) {
        put(14, 12, 1, "\2");
        clock_text(15, 12, options.players ? seconds : solo_seconds);
    }
    if (scene == PEEK) {
        SWITCH_ROM(14);
        set_bkg_data(PEEK_EYE, 4, (const uint8_t *)0x6180u);
        set_win_tiles(9, 13, 2, 2, eye_tiles);
        centered(16, L("MIRA LAS CARTAS", "REMEMBER THE CARDS"));
        return;
    }
    example(0, table.first);
    example(1, table.second);
    caption(13, table.first != EMPTY ? description(table.first) : "");
    caption(15, table.second != EMPTY ? description(table.second) : "");
    uint8_t index = scene == READ ? table.event + 1 : cpu ? 2 : table.peek[turn] ? 0 : 1;
    SWITCH_ROM(14);
    if (options.players && table.first == EMPTY) {
        uint8_t pair = 2 * (options.players - 1) + turn;
        set_bkg_tiles(5, 13, 10, 2, SEAT_MAPS + pair * 20u);
    }
    set_bkg_tiles(0, 16, 20, 2, CONTROL_MAPS + index * 40u);
}

/* Count actual refreshes while the hidden faces are on the LCD.
 * 119 and 179 frames are the nearest whole frames to 2 and 3 seconds
 * at 59.73 Hz. Both fit in the low byte, even across a wrap. */
static uint8_t peek_start;

/* TIM may delay a return from vsync() past line 153. Check both
 * directions of the flip and reserve the last VBlank line as a guard.
 * Only the register write needs protection, never the wait itself. */
static uint8_t flip_map(uint8_t reveal) __critical {
    uint8_t line = LY_REG;
    if (line < 144 || line >= 153)
        return 0;
    if (reveal) {
        LCDC_REG |= LCDCF_BG8000 | LCDCF_BG9C00;
        peek_start = (uint8_t)sys_time;
    } else
        LCDC_REG &= ~(LCDCF_BG8000 | LCDCF_BG9C00 | LCDCF_WIN9C00);
    return 1;
}

/* Normal play uses signed tile numbers: backs and open cards are
 * at $9000..95ff. A reveal can reuse $8000..8d7f for all 216 faces.
 * Only the pointer objects and part of the command atlas overlap that range.
 * The score font at $8d80..8fff is common to both addressing modes.
 * No face, including a previously opened first card, has to be restored. */
static void draw_board(uint8_t peek) {
    if (peek) {
        hide();
        vsync();
        fill_bkg_rect(0, 13, 20, 5, font_start);
        LCDC_REG |= LCDCF_WIN9C00;
        fill_win_rect(0, 0, 20, 18, font_start);
        colorize(0, 0, 20, 12, 0);
    } else
        setup_screen(1);
    for (uint8_t i = 0; i < table.count; i++)
        card(i, peek);
    colorize(0, 12, 20, 6, 2);
    if (!peek) {
        SWITCH_ROM(14);
        set_bkg_data(114, 6, BOARD_DIAGRAMS + options.size * 96u);
        set_bkg_data(120, 96, CONTROL_TILES);
        colorize(0, 16, 20, 2, 4);
    }
    scoreboard();
    if (peek) {
        while (!flip_map(1))
            vsync();
    } else {
        focus();
        present();
    }
}

static void close_peek(void) {
    /* The main loop normally just left vsync(). Only wait again when
     * an intervening clock update has used the rest of VBlank. */
    while (!flip_map(0))
        vsync();
    /* The normal card map survived the reveal. Only restore the cursor
     * and the part of the command atlas that overlaps the other page. */
    set_sprite_data(0, 1, corner);
    SWITCH_ROM(14);
    set_bkg_data(128, 88, CONTROL_TILES + 8 * 16);
    set_bkg_data(PEEK_EYE, 4, BOARD_FONT + (PEEK_EYE - 216) * 16);
    scoreboard();
    focus();
}

/* Full group photograph. Each frame is only a list of changed 8x8 cells.
 * The score player already reads bank 7. Fetch the compact list once from
 * bank 6, then reuse the pattern dictionary in 7 for the whole frame.
 * Streaming only differences keeps the ending inside the original single animation bank. */
static uint8_t next_frame, colors_on_screen[192];
static const uint8_t *changes;
static uint8_t updates[3 * 96];
static void group_photo(void) {
    const uint8_t *picture = (const uint8_t *)(0x4000 + 198u * 17u);
    paint(2, 0, 16, 12, 0, picture);
    if (color)
        memcpy(colors_on_screen, picture + 192u * 16u, 192);
    next_frame = 1;
    changes = (const uint8_t *)CHANGES;
}

static void animate_group(uint16_t elapsed) {
    uint8_t count, i, *item, cell;
    const uint8_t *pattern;
    if (next_frame > FINAL_STEPS || elapsed < 20u * next_frame)
        return;
    ++next_frame;
    SWITCH_ROM(6);
    count = *changes++;
    memcpy(updates, changes, 3u * count);
    changes += 3u * count;
    SWITCH_ROM(7);
    item = updates;
    for (i = 0; i < count; ++i) {
        cell = *item++;
        pattern = (const uint8_t *)(PATTERNS + *(const uint16_t *)item);
        item += 2;
        set_bkg_data(cell, 1, pattern);
        if (color && colors_on_screen[cell] != pattern[16]) {
            colors_on_screen[cell] = pattern[16];
            VBK_REG = 1;
            set_bkg_tile_xy(2 + (cell & 15), cell >> 4, pattern[16]);
            VBK_REG = 0;
        }
    }
}
