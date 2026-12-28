/* Every 1/512 second TIM feeds 32 wave samples. A fractional divider
 * produces the DOS driver's 120 interrupts per second without coupling
 * the music, the effects or the game clock to display refresh. */
enum { SILENT = 255, NATIVE_SONG = 254, FINALE = 5, TITLE_MUSIC = 6, EFFECT_BANK = 60, PACKET_BYTES = 23 };
static volatile uint16_t dos_clock;
static volatile uint8_t track, score_bank;
static volatile uint16_t blocks_left;
static const uint8_t *volatile packet;
static uint8_t fraction;
/* The two arrangements affect the title and finale. The effects share
 * one set of samples. MUTED still advances the 120 Hz game clock. */
enum { PCM, GAME_BOY, MUTED, SOUND_MODES };
uint8_t sound_mode;

static uint16_t now(void) {
    uint16_t t;
    __critical { t = dos_clock; }
    return t;
}

static void quiet(void) {
    track = SILENT; /* Publish first. TIM must not restart a muted DAC. */
    NR12_REG = NR22_REG = NR30_REG = NR42_REG = 0;
}

#include "native.h"

static void trigger(uint8_t n) {
    quiet();
    if (sound_mode == MUTED)
        return;
    if (n < FINALE) {
        /* Solo effects are encoded 8/5 louder so more of the four-bit
         * range carries signal. Five mixer steps undo that gain. */
        NR50_REG = 0x44;
        uint16_t start = cue_offset[n];
        blocks_left = cue_offset[n + 1] - start;
        score_bank = EFFECT_BANK + (start >> 10);
        packet = (const uint8_t *)(0x4000u + ((start & 1023u) << 4));
    } else if (sound_mode == GAME_BOY) {
        NR50_REG = 0x77;
        start_native(n);
        n = NATIVE_SONG;
    } else {
        NR50_REG = 0x77;
        score_bank = n == FINALE ? 16 : 38;
        packet = (const uint8_t *)0x4000;
    }
    track = n; /* TIM can take ownership only after all fields are valid. */
}

/* A separate call boundary lets the compiler preserve the flags in
 * whatever register it chose. Never silently clobber C in inline code. */
static void commit_wave(void) __naked {
    __asm
        ld hl, #_packet
        ld a, (hl+)
        ld h, (hl)
        ld l, a
        ; Stop playback, then restore DAC power after only 12 T-cycles.
        ; Power alone does not start a fetch. Until NR34 triggers CH3,
        ; even DMG can safely address all 16 bytes of idle wave RAM.
        ; Leaving NR30 off for the copy adds a buzz at 512 Hz and its
        ; harmonics. Keep the two writes together and unroll the copy.
        ld bc, #0x801a
        xor a
        ldh (c), a
        ld a, b
        ldh (c), a
        ld c, #0x30
        .rept 16
            ld a, (hl+)
            ldh (c), a
            inc c
        .endm
        ret
    __endasm;
}

/* A music packet starts with 16 wave bytes. Byte 16 selects which pairs
 * of register bytes follow logically (pulse 1, pulse 2, noise). Those
 * six bytes are always present. Effects have only the wave bytes. */
static void next_block(const uint8_t *p) {
    uint8_t flags = track < FINALE ? 0 : p[16];
    if ((flags & 128) || (track < FINALE && !blocks_left)) {
        quiet();
        return;
    }
    /* Stop CH3 only for the actual transfer. During playback a DMG
     * aliases these addresses to its current wave byte. Unrolling gives
     * all 712 packets in the bank the same short transfer window. */
    commit_wave();
    NR32_REG = 0x20;
    NR33_REG = 0x80; /* 2097152 / (2048 - $780) = 16384 Hz */
    NR34_REG = 0x87;

    if (track < FINALE) {
        --blocks_left;
        p = packet + 16;
        if ((uint16_t)p == 0x8000) {
            ++score_bank;
            p = (const uint8_t *)0x4000;
        }
        packet = p;
        return;
    }
    /* Only actual driver writes retrigger an attack. A repeated note
     * can have exactly the same pitch as the previous one. On note-off
     * trigger volume zero with the DAC still on ($08). Turning the DAC
     * off for every rest creates a DC step louder than the bass. */
    p = packet;
    if (flags & 1) {
        uint8_t v = p[18];
        NR11_REG = 0x80;
        NR12_REG = v ? 0x12 : 0x08; /* Lead attack, 2 envelope ticks. */
        NR13_REG = p[17];
        NR14_REG = 0x80 | (v & 7);
    }
    if (flags & 2) {
        uint8_t v = p[20];
        NR21_REG = 0x80;
        NR22_REG = v ? 0x14 : 0x08; /* Give the bass 4 ticks to speak. */
        NR23_REG = p[19];
        NR24_REG = 0x80 | (v & 7);
    }
    if (flags & 4) {
        NR42_REG = p[21];
        NR43_REG = p[22];
        NR44_REG = 0x80;
    }
    p += PACKET_BYTES;
    if ((uint16_t)p == 0x7ff8) {
        ++score_bank;
        p = (const uint8_t *)0x4000;
    }
    packet = p;
}

static void tick(void) {
    /* 60/256 of 512 = 120. Test for overflow before incrementing the
     * byte so the fractional remainder carries across display frames. */
    uint8_t pit = fraction >= 196;
    fraction += 60;
    if (pit)
        ++dos_clock;
    if (track != SILENT && (track != NATIVE_SONG || pit)) {
        /* Do not change GBDK's CURRENT_BANK shadow. A tile copy may have
         * been interrupted at any byte, even in the middle of a bank swap. */
        rROMB0 = score_bank;
        if (track == NATIVE_SONG)
            native_tick(packet);
        else
            next_block(packet);
        rROMB0 = CURRENT_BANK;
    }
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
    quiet();
    sound_mode = PCM;
    __critical {
        add_TIM(tick);
        TMA_REG = TIMA_REG = 248;
        TAC_REG = TACF_4KHZ | TACF_START;
    }
    set_interrupts(TIM_IFLAG | VBL_IFLAG);
}
