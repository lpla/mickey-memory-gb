/* The DOS routine at 0075:00BF keeps four bytes at load segment + 0408h. Three
 * additions feed their carries forward, then the whole counter advances
 * once. The result is its new high byte. Keep those two steps separate.
 *
 * The caller rejects bytes >= limit. A limit of zero stands for 256.
 * The upper bound for the eight-card board is small. A shuffle takes
 * about 16,384 draws there, so rejection stays inside the register loop.
 * The portable version at the bottom describes each carry. When editing
 * the SM83 loop compare both implementations on the same initial seed. */
static uint8_t bytes[4];
static void seed_draws(uint16_t seed) {
    bytes[0] = (uint8_t)seed;
    bytes[1] = (uint8_t)(seed >> 8);
    bytes[2] = bytes[3] = 0;
}
#ifdef __SDCC
/* SDCC for SM83 passes and returns a byte in A. B,C,D,E are the four
 * bytes, least significant first. L holds the inclusive ceiling. The
 * timer interrupt can run during the loop. It never uses this state. */
static uint8_t draw(uint8_t limit) __naked {
    limit;
    // clang-format off
    __asm
        push bc
        push de
        dec a
        ld l,a
        ld a,(_bytes)
        ld b,a
        ld a,(_bytes+1)
        ld c,a
        ld a,(_bytes+2)
        ld d,a
        ld a,(_bytes+3)
        ld e,a
00001$:
        ld a,b
        add a,c
        ld c,a
        adc a,d
        ld d,a
        adc a,e
        ld e,a
        inc b
        jr nz,00002$
        inc c
        jr nz,00002$
        inc d
        jr nz,00002$
        inc e
00002$:
        ld a,l
        cp e
        jr c,00001$
        ld a,b
        ld (_bytes),a
        ld a,c
        ld (_bytes+1),a
        ld a,d
        ld (_bytes+2),a
        ld a,e
        ld (_bytes+3),a
        pop de
        pop bc
        ret
    __endasm;
    // clang-format on
}
#else
static uint8_t draw(uint8_t limit) {
    do {
        uint16_t sum = bytes[0] + bytes[1];
        bytes[1] = (uint8_t)sum;
        sum = bytes[1] + bytes[2] + (sum >> 8);
        bytes[2] = (uint8_t)sum;
        bytes[3] += bytes[2] + (sum >> 8);
        if (!++bytes[0] && !++bytes[1] && !++bytes[2])
            ++bytes[3];
    } while (limit && bytes[3] >= limit);
    return bytes[3];
}
#endif
