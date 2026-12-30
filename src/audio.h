/* One sequencer for the two songs and all five AdLib effects. The DOS
 * driver starts a new cue by replacing the previous one. There is no
 * mixer, sample buffer or background song underneath the board sounds. */
enum { FLIP = 0, MISS = 2, MATCH = 3, PREVIEW = 4, FINALE = 5, TITLE_MUSIC = 6, SILENT = 255 };
enum { GAME_BOY, MUTED, SOUND_MODES };
uint8_t sound_mode;
static volatile uint16_t dos_clock;
static volatile uint8_t track, score_bank, delay_ticks, percussion;
static const uint8_t *volatile event;
static uint8_t fraction;

static uint16_t now(void) {
    uint16_t t;
    __critical { t = dos_clock; }
    return t;
}

static void quiet(void) {
    /* In Off mode even a zero-volume trigger can make a short click on
     * CGB. Once idle, leave every sound register alone. */
    if (track == SILENT)
        return;
    track = SILENT; /* Publish first. TIM must not restart a muted cue. */
    percussion = 0;
    /* Dropping four DACs at once makes a large DC step, especially on
     * CGB. Trigger silent pulses and noise for two length ticks.
     * Gate CH3 without retriggering it. Keep all four DACs biased. */
    NR12_REG = NR22_REG = NR42_REG = 0x08;
    NR11_REG = NR21_REG = 0xbe;
    NR41_REG = 0x3e;
    NR14_REG = NR24_REG = NR44_REG = 0xc0;
    NR32_REG = 0;
    NR31_REG = 0xfe;
    NR34_REG = 0x40;
}

static void trigger(uint8_t cue) {
    quiet();
    if (sound_mode == MUTED)
        return;
    /* Load one periodic shape with CH3 idle. Bends only change pitch. */
    const uint8_t *shape = cue < FINALE ? effect_wave : music_wave;
    /* Power cycling stops the previous fetch. Restore bias immediately
     * so copying sixteen bytes does not create an audible DC pulse.
     * Enabling the DAC alone leaves the channel idle until NR34. */
    NR30_REG = 0;
    NR30_REG = 0x80;
    for (uint8_t i = 0; i < 16; ++i)
        AUD3WAVE[i] = shape[i];
    delay_ticks = 1;
    score_bank = cue_bank[cue];
    event = (const uint8_t *)cue_address[cue];
    track = cue; /* TIM can take ownership only after all fields are valid. */
}

/* AdLib can hit several drum instruments at once. CH4 cannot. Dispatch
 * one set bit per TIM interrupt, shortest transient first and bass last.
 * Even the four-hit accent fits inside one 120 Hz tick (4/512 < 1/120).
 * Values are the noise envelope and polynomial counter respectively. */
static void strike(void) {
    uint8_t mask = percussion;
    percussion = mask & (mask - 1);
    if (mask & 1) { /* hi-hat */
        NR42_REG = 0x21;
        NR43_REG = 0x13;
    } else if (mask & 2) { /* cymbal */
        NR42_REG = 0x32;
        NR43_REG = 0x22;
    } else if (mask & 4) { /* tom */
        NR42_REG = 0x32;
        NR43_REG = 0x54;
    } else if (mask & 8) { /* snare */
        NR42_REG = 0x41;
        NR43_REG = 0x34;
    } else { /* bass drum */
        NR42_REG = 0x42;
        NR43_REG = 0x67;
    }
    NR44_REG = 0x80;
}

/* tools/score.py emits changes in channel order. Each pulse has a
 * little-endian period and, only on trigger, an envelope byte. Do not
 * retrigger on a glide or skip a repeated key with unchanged period. */
static void play_event(const uint8_t *p) {
    uint8_t flags = *p++;
    if (flags & 1) {
        uint8_t lo = *p++, hi = *p++;
        if (hi & 128)
            NR12_REG = *p++;
        NR13_REG = lo;
        NR14_REG = hi;
    }
    if (flags & 2) {
        uint8_t lo = *p++, hi = *p++;
        if (hi & 128)
            NR22_REG = *p++;
        NR23_REG = lo;
        NR24_REG = hi;
    }
    if (flags & 4) {
        uint8_t lo = *p++, hi = *p++;
        NR32_REG = hi & 0x60;
        NR33_REG = lo;
        hi &= 7;
        /* Once started, CH3 keeps its phase across notes and rests.
         * Triggering a running channel can corrupt wave RAM on DMG. */
        if (!(NR52_REG & 4))
            hi |= 0x80;
        NR34_REG = hi;
    }
    if (flags & 8)
        percussion = *p++;
    delay_ticks = *p++;
    if (delay_ticks)
        event = p;
    else
        quiet();
}

static void tick(void) {
    /* 60/256 of 512 = 120. Keep this running even with sound off.
     * The fractional remainder carries across display refreshes. */
    uint8_t pit = fraction >= 196;
    fraction += 60;
    if (pit) {
        ++dos_clock;
        if (track != SILENT && !--delay_ticks) {
            /* Borrow the switchable window without changing GBDK's
             * CURRENT_BANK. A tile copy may be halfway through a row. */
            rROMB0 = score_bank;
            play_event(event);
            rROMB0 = CURRENT_BANK;
        }
    }
    if (percussion)
        strike();
    /* A tap may fit entirely inside a slow redraw. Latch its first edge. */
    if (watch_mask && !transfer_press) {
        uint8_t down = joypad() & watch_mask;
        transfer_press = down & ~last_buttons;
        last_buttons = down;
    }
}

static void audio_init(void) {
    NR52_REG = 0x80;
    NR50_REG = 0x77;
    NR51_REG = 0xff;
    NR10_REG = 0;
    NR30_REG = 0x80;
    quiet();
    sound_mode = GAME_BOY;
    __critical {
        add_TIM(tick);
        TMA_REG = TIMA_REG = 248;
        TAC_REG = TACF_4KHZ | TACF_START;
    }
    set_interrupts(TIM_IFLAG | VBL_IFLAG);
}
