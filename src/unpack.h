/* One screen owns this buffer at a time. A page needs at most 4864
 * bytes. A deal keeps a 3600-byte dictionary here, followed by space
 * for one word card (408 bytes at most). Neither interrupts nor the
 * rule engine use this memory. No extra cartridge RAM is required. */
static uint8_t canvas[4864];

/* tools/codec.py checks every stream against the uncompressed picture.
 * HL reads the stream, DE advances through work RAM. The length counter
 * is one byte. Never mask TIM during decompression.
 *
 *   00             end of picture
 *   01..7f         copy this many literal bytes
 *   1lll dddd dd   copy lll+3 bytes from DE plus a negative 12-bit offset
 *                  (lll=7 takes a separate length byte after the offset)
 * Walking forwards also handles a run whose source overlaps its output.
 */
static void unpack(const uint8_t *source, uint8_t *destination) __naked {
    source;
    destination;
    __asm
        ; SDCC sm83 register convention passes the first pointer in DE
        ; and the second in BC. Use HL for auto-incrementing reads.
        ld h, d
        ld l, e
        ld d, b
        ld e, c
    1$:
        ld a, (hl+)
        or a
        ret z
        ld b, a
        bit 7, a
        jr nz, 3$
    2$:
        ld a, (hl+)
        ld (de), a
        inc de
        dec b
        jr nz, 2$
        jr 1$
    3$:
        ld a, (hl+)
        ld c, a
        ld a, b
        and #0x70
        swap a
        add a, #3
        cp #10
        jr nz, 4$
        ld a, (hl+)
    4$:
        push hl
        ld h, b
        ld l, c
        ld b, a
        ld a, h
        or #0xf0
        ld h, a
        add hl, de
    5$:
        ld a, (hl+)
        ld (de), a
        inc de
        dec b
        jr nz, 5$
        pop hl
        jr 1$
    __endasm;
}

/* Each directory uses little-endian offsets relative to its own start.
 * Select the bank first, including when revisiting a cached dictionary. */
static void picture(const uint8_t *series, uint8_t index, uint8_t *dest) {
    unpack(series + ((const uint16_t *)series)[index], dest);
}
