/* Bank 7 contains the two scores of the original GB conversion.
 * CH1 and CH2 have different duty cycles and decays. CH3 repeats
 * a 32-sample triangle. CH4 supplies the three percussion colours.
 * An event changes the current chord. It is not a new attack for
 * voices whose key stayed down across that change. */
static uint8_t last_key[3];
static uint16_t song_tick;

static void start_native(uint8_t cue) {
    /* PCM overwrites every byte of wave RAM. Restore the oscillator
     * only once per song, while quiet() still owns all four DACs. */
    for (uint8_t i = 0; i < 16; ++i)
        AUD3WAVE[i] = i < 8 ? 0x22 * i : 0xff - 0x22 * (i - 8);
    last_key[0] = last_key[1] = last_key[2] = 0;
    song_tick = 0;
    score_bank = 7;
    packet = (const uint8_t *)native_start[cue - FINALE];
}

static void note(uint8_t channel, uint8_t key) {
    uint16_t f;
    if (last_key[channel] == key)
        return;
    last_key[channel] = key;
    f = pitch[key];
    if (!channel) {
        NR12_REG = 0;
        if (!key)
            return;
        NR11_REG = 0x80;
        NR12_REG = 0x73;
        NR13_REG = f;
        NR14_REG = 0x80 | (f >> 8);
    } else if (channel == 1) {
        NR22_REG = 0;
        if (!key)
            return;
        NR21_REG = 0x40;
        NR22_REG = 0x43;
        NR23_REG = f;
        NR24_REG = 0x80 | (f >> 8);
    } else {
        NR30_REG = 0;
        if (!key)
            return;
        f = 1024 + (f >> 1);
        NR30_REG = 0x80;
        NR32_REG = 0x40;
        NR33_REG = f;
        NR34_REG = 0x80 | (f >> 8);
    }
}

/* Called exactly once per DOS tick with bank 7 mapped. The converter
 * coalesces all changes at a tick, so at most one row is due. */
static void native_tick(const uint8_t *row) {
    if (song_tick++ != *(const uint16_t *)row)
        return;
    uint8_t drum = row[5];
    if (drum == 255) {
        quiet();
        return;
    }
    for (uint8_t i = 0; i < 3; ++i)
        note(i, row[i + 2]);
    if (drum) {
        NR41_REG = 47;
        NR42_REG = 0x31;
        NR43_REG = drum == 6 ? 0x65 : drum == 7 ? 0x33 : 0x13;
        NR44_REG = 0xc0;
    }
    packet = row + 6;
}
