# From a button press to a pair

[Back to the game](../README.md) · [Card data](#find-a-picture) · [Sound](#one-clock-for-seven-cues) · [First change](#try-a-small-change)

The rules fit in one portable C file. The Game Boy code has two jobs that the rules never see. It decides when an input can count, then it makes the result visible and audible. This split lets you change how a card turns without changing who gets the points.

## Follow one turn

Open [memory.h](../src/memory.h) beside [main.c](../src/main.c). Three numbers often get confused. A **slot** is a position on the board, an **id** tells you which ordinary cards match and a **deck** tells the renderer how to show that id. In Character / Name, two different decks share the same id.

1. `main()` waits for a display refresh. `keys` contains held buttons. `pressed` contains new presses, including the first short tap caught during a long transfer. `watch_buttons()` restricts those taps to actions valid on the destination screen.
2. In `PLAY`, `playing()` sends an A press to `select_card()`. [`choose()`](../src/memory.c) rejects an unavailable slot. Otherwise it exposes the card, records the slot and returns an event. A first bomb resolves without a second pick.
3. `turning()` hides the outer columns at tick 8, clears the centre at 18, shows the new centre at 25 and restores the whole face at 40. These are elapsed 120 Hz ticks. One slow display frame may cross more than one threshold.
4. `FIRST` returns to play. A decision goes to `READ`. With one Luck card, the rules have already found a third slot. [`card()`](../src/screen.h) keeps it covered until `PARTNER` so the player sees why it goes away.
5. `resolve()` copies the affected slot numbers, then `settle()` updates points, turn and memory and clears the choices. Redraw only the copied slots. A player can win with bombs still in place.

For example, consider a picture in slot 2, its name in slot 6 and a Luck card in slot 1. Choosing 2 then 1 sets `first = 2`, `second = 1` and `automatic = 6`. The event is `WILD`, the score increases once, and the same player chooses again. This is a useful case for checking a change to the flip animation.

## Reproduce a deal

[`deal()`](../src/memory.c) takes a 16-bit seed. `new_game()` mixes button timing with the hardware divider and the display clock. To replay a report, inspect `deal_seed` in a debugger and call `deal()` with that value in a local build. Keep the options and sequence of choices the same.

The three sizes use 8, 14 and 24 possible ordinary identities respectively. A 15-slot board reserves an extra wild card. The shuffle performs 256 swaps, including swaps with the same slot. A random byte outside the requested range is discarded. Replacing that loop with a remainder changes later draws.

[`random.h`](../src/random.h) gives the SM83 register loop and its portable C equivalent. `E:` comments in the rules identify locations in the loaded Spanish executable, `D:` its data segment. These offsets are clues about the rules, never pointers into the Game Boy ROM.

### What the opponent knows

`notice()` remembers slots that turn face down again, with the newest at index 15. It removes repeats. `computer()` tests that history against one row of `chance`. A value of 100 means 100 chances in 256. Even a zero threshold consumes a draw for an available observation. Both choices are planned together, including on a turn that ends with a first-card bomb. Resuming a paused turn must keep that plan.

## Find a picture

[The packer](../tools/cartridge.py) builds eight banks of 16 KiB. Bank zero stays visible at `$0000–$3FFF`. The current switchable bank appears at `$4000–$7FFF`. A tile edit can move a whole block, so read `build/banks.txt` after building. The compiler reads the same addresses from `build/layout.h`.

| Look up this block | What lives there | Code that reads it |
| --- | --- | --- |
| Fixed bank | Main loop, audio interrupt, display and decoder | [main.c](../src/main.c), [audio.h](../src/audio.h), [screen.h](../src/screen.h), [unpack.h](../src/unpack.h) |
| First 2 KiB of bank 1 | Shuffle, matching, settlement and computer turns | [memory.c](../src/memory.c) |
| `CARDS_8`, `CARDS_15`, `CARDS_24` | Portraits, objects and one back per size | `card()`, `example()` |
| `WORDS_8`, `WORDS_15`, `WORDS_24` | Both languages of the paper deck | `draw_board()`, `card()` |
| `PAGES`, `LESSONS`, `VALUES` | Logos, covers, menus, help pages and individual settings | `paper()`, `settings()`, `option_row()` |
| `SPECIAL`, `COMMANDS`, `MINIATURES` | Special cards, board fonts, control strip and picture hints | `scoreboard()`, `example()` |
| `BALLOONS`, `PHOTO`, `CHANGES`, `PATTERNS` | Six speech panels, the ending photo, changes by frame and 287 shared patterns | `balloon()`, `group_photo()`, `animate_group()` |
| `CUE_0` through `CUE_6` | Sound register changes and delays | `trigger()`, `play_event()` |

On eight cards, each large face is 4 × 6 tiles. Its first 384 bytes hold 24 tiles, then 24 bytes give their colour attributes. To find the second portrait, start at byte 408 of `cards-8.bin`. The low and high bitplanes alternate by row. Bit 7 is the leftmost pixel. In the source files the four rows are portrait, name, object and label. The ROM keeps the portrait and object rows and a common back. The two word rows come from the typesetter. A localized special card comes from `SPECIAL`.

**Random access to words.** [The encoder](../tools/codec.py) builds a small dictionary of representative cards. At the start of a deal with words, `draw_board()` expands the dictionary into the first 3,600 bytes of a 4,864-byte buffer. Entry zero in the directory contains that dictionary. Entry one is the first Spanish name. Skip two pools to reach the English set. Each card expands independently after the dictionary, using at most 408 more bytes. A pause borrows the same buffer for a speech panel. Resuming must rebuild the dictionary before revealing an open word.

**Why compression does not change the art.** A stream contains literal bytes and backwards references. Every emitted stream is decoded and checked byte for byte before the build proceeds. The SM83 implementation uses the same format. For a page, the first 720 decoded bytes are two 20 × 18 maps, one for tile indices and one for colour. Decode while the previous screen is visible. With the LCD off, copy the first 128 patterns to `$9000` and the rest to `$8800` because the tile index is signed. The settings page supplies 138 patterns and fills the remaining slots with player labels and option illustrations. During play the LCD stays on and the normal GBDK routines wait for VRAM access.

**Why the whole board can appear at once.** The largest preview needs 24 × 9 = 216 tiles. The last 40 carry the board alphabet. [`draw_board()` and `close_peek()`](../src/screen.h) use the other background map and switch tile addressing. This preserves the ordinary card faces while the preview borrows space from the cursor and control strip. On colour hardware, clear the attribute at the same time as the tile number.

The preview is measured in visible refreshes. At 59.73 Hz, two seconds round to 119 frames and three to 179. Record the low byte of `sys_time` when `flip_map(1)` makes the cards visible. Subtract that byte modulo 256 to tell when to close. Both durations fit, even when the counter starts near 255. The timer interrupt can delay a return from `vsync()` past the end of VBlank. Both directions therefore check the current line and defer the switch if the LCD has already started drawing.

### Why the size belongs to the identity

In the DOS archives, directory 2 is the 8-card board, directory 1 is the 15-card board and directory 0 is the 24-card board. Each has a picture file (TILE_C or TILE_O) and a written companion (TILE_N or TILE_W). Subtract one from the resource number to skip the directory header. The characters share one ordered list. Objects change completely between sizes.

Look up object 4 in [words.tsv](../native/words.tsv). The player should see **Peonza / Top**, **Barco / Boat** or **Escalera / Ladder** depending on the board. Using the first eight entries of the largest list would award points for matching a drawing of a top to the word LADDER. A test of the game rules alone would pass because both IDs are 4.

[decks.py](../tools/decks.py) derives the paper letters and the C strings from that single table. `description()` indexes a block of 70 captions per language. The first 24 are characters, followed by 8, 14 and 24 objects. Each picture in the small panel comes from the same size as the current board. The two smaller deals need 44 miniatures, each containing nine patterns and nine attributes. At 153 bytes each they cost 6,732 bytes in `MINIATURES`. The largest deal reuses the faces in `CARDS_24`.

### Fitting the lettering on a card

The DOS program stores three drawings of a word in TILE_W and three of a name in TILE_N. The block number also changes the lettering. [decks.py](../tools/decks.py) uses the same distinction when it builds each record.

| Board | DOS face | Handheld face | What to look for |
| --- | --- | --- | --- |
| 8 | 60 × 84 | 32 × 48 | Mixed case with a white outline. The C of Car and Cup is ten pixels tall. The p has a three-pixel descender below the common baseline. |
| 15 | 48 × 56 | 24 × 32 | An initial above the caption. Long names need a smaller initial to leave room for every letter below it. |
| 24 | 40 × 41 | 24 × 24 | Uppercase labels. The central rows fit up to 22 pixels of lettering. The corners leave 20 pixels for the lines of a long name. |

Try a word with an accent, such as PÁJARO. In [lettering.py](../tools/lettering.py), `line()` measures actual glyph widths and adds the accent before centring the ink. `label()` aligns the letters with their neighbours and extends the paper upwards for the accent. The upper and lower eight rows share space with the selection frame. `draw()` rejects any letter that would fall under its two-pixel strokes. Keep that check in sync with `focus()` in [screen.h](../src/screen.h).

To change a line break, edit `WRAP` in [decks.py](../tools/decks.py). A slash starts the next line. The packer checks that all the letters from the vocabulary survive. For a new glyph, draw the dots in the appropriate bitmap sheet. The build outputs the same number of tiles and attributes per card. Flipping one costs no runtime typesetting or extra graphics memory.

To inspect the printed deck, choose a mode with ABC, press Select on the first row until ABC replaces the picture, deal and press B. Check the word again after flipping its card. The cursor is visible only in the second view.

### How the DOS controls fit on the handheld

The Spanish program draws a triangle for an object (MAIN.PAK frames 13 and 15). The handheld uses the car from the two title cards and the eight-card object set. It keeps the same symbol at every size. The car describes the category, so changing the size reveals nothing about the next deal. In `cards-8.bin` the car is record 17 (two sets of eight, then object 1). Its 24 attributes select the warm palette. The miniature inherits the same ink when `miniatures()` samples the card.

Three actions need distinct signs.

| Action | How to recognise it | Where to follow it |
| --- | --- | --- |
| Picture hints | A framed drawing or ABC beside Select | `reading_switch()` in [pictures.py](../tools/pictures.py) and `strict_words` in [main.c](../src/main.c) |
| The one look at the board | An eye and the current layout beside B | The DOS **AYUDA** button disappears after use. `table.peek[turn]` controls which strip each player sees. |
| End the current deal | An octagon beside B in pause | DOS asks for confirmation with STOP, OK and Oops. The pause screen already offers this decision. A resumes and B returns to settings. |

The DOS sign in MAIN.PAK frame 39 measures 32 × 26 pixels. Removing the shadow leaves 32 × 24. A background patch fits twelve tiles, while an object that wide needs four sprites on each scanline. The patch also keeps the octagon and its pale rim visible on a grey display. `stop_sign()` paints it on paper for the guide and on the felt for pause. A timeout only has a continue action, so it never draws STOP.

### What can the player know?

- Before the first selection, both boxes contain question marks. Their pixels are independent of the hidden identities. Arrows mark the active seat in a shared game.
- At tick 40 the face is visible. `example()` receives only that open slot. A written card gets its picture or, in reading practice, the same neutral ABC symbol for every word. If the first choice is a bomb, clear both rows of seat markers before showing the result.
- During the one B preview the game may draw every available face. The picture aid maps NAME to PORTRAIT and TEXT_CARD to OBJECT for that temporary display. It never writes to the deal. Try pausing with one word open, then resuming, previewing and checking the same word again.
- A wild match has a separate reveal. Keep the third picture hidden until `PARTNER`, just as the rules keep its physical slot covered.

A useful regression test is to ignore the words and compare the two 24 × 24 squares at LCD coordinates (0, 104) and (136, 104). For ordinary cards with the aid on, equal pixels must agree with the match decision. Only use this test for ordinary cards. The lucky card and the bomb have different rules.

### Fitting the pictures

The settings screen keeps the glove and two arrows in sprite memory. The two localizations share the same menu layout. The static background occupies tiles 0–137. Tiles 138–155 hold the player label, 156–171 the optional reading switch and 172–255 seven patches of twelve tiles each. A direction changes only the affected rows. Labels and graphics are composed at build time in [pictures.py](../tools/pictures.py). [symbols.py](../tools/symbols.py) contains the small silhouettes in editable pixel rows.

The normal board reserves background patterns 0–95 for the card back and up to three faces. Two examples occupy 96–113. Tiles 114–119 carry the grid beside the eye. Both the settings row and this grid come from `stack()`, which draws one mark per card. The command strip and player markers share 120–214. The Spanish Á moves to tile 215 so its old slot can hold the pawn. The English name KIT CLOUDKICKER has fifteen letters including its space. A linked IT in the caption occupies one tile, keeping the whole name between the two illustrations. Neither trick changes the spelling on the paper card.

To check the cursor, start with 24 cards and move to an interior square. The bottom and right edges of every castle have a shadow. The light outer stroke of the cursor covers that shadow and the dark inner stroke crosses the pale paper. The arrows and locks in settings also use the light ink of sprite palette zero on CGB. Changing the colour order without checking those controls can make them disappear.

During a preview, 216 card tiles plus 40 font tiles fill the entire background pattern space. The score, clock and both preview captions never spell V, W, X or Y. With the normal captions hidden, the eye borrows their four slots (238–241). `close_peek()` restores them from the active language before drawing the previously open card's name. If you translate a preview caption, check its glyph indices, including accent substitutions. A regression test can compare the 640 font bytes at `$8D80` before and after B.

Bank 1 starts with a 2 KiB reservation for the four public rule actions. A call saves the current bank, enters the rules and restores the bank on return. Keeping the shuffle loop, its tables and the computer's memory together avoids a bank switch per card. The audio interrupt can borrow the same window and restores the foreground bank even during a shuffle. The packer checks the reserved boundaries before inserting the graphics.


## One clock for seven cues

[`tick()`](../src/audio.h) runs 512 times per second. It adds 60 to an eight-bit accumulator. Each overflow advances the game by one tick, giving 512 × 60 / 256 = 120 ticks per second. Muting the audio leaves this clock and the input latch running. The foreground draws once per vertical blank. Unsigned subtraction keeps a short elapsed interval valid across a 16-bit wrap.

The [source table](../native/cues.tsv) records changes from the Spanish DOS AdLib driver. The tracing points are E:183D (request a cue) and E:1842 (advance the driver). For each tick, apply writes to ports 388h and 389h in order. Preserve every rising key edge, even if a key was released and pressed again at the same pitch within that tick. Only changes appear in the table. The last row gives the duration.

| Cue | Ticks at 120 Hz | Use |
| --- | ---: | --- |
| 0 | 114 | Turn a card. Two slides start two ticks apart. |
| 1 | 227 | Three sweeps in the driver. No caller was found in the game. |
| 2 | 80 | Miss, explosion or timeout |
| 3 | 76 | Match or lucky turn. Three swells share a sustained pitch. |
| 4 | 420 | The one-time peek. A subsequent sound can take over. |
| 5 | 3,570 | Group photo |
| 6 | 3,515 | Title or explicit sound preview |

The six voice columns hold the AdLib block and F-number. Zero denotes a rest. `attack` and `rhythm` are one-tick bit masks. The two level columns preserve the attenuation of the effects. [The arranger](../tools/score.py) converts these values to register periods separately for the pulse and wave oscillators. When two identical notes are separated by a key edge, the next note needs an attack. When a pitch moves during a slide it must keep its phase.

The first pulse follows the melody. The second follows the lowest accompanying voice. On the title up to four other notes compete for the wave channel. Give new entries one tick each, then rotate sustained parts every three ticks. The last part of a six-voice chord can therefore enter 25 ms late. The ending needs just three pitches. A change to the allocator fails the build if a part gets no turn. A wave attack is articulated by lowering the preceding note briefly. The period changes without restarting the active channel.

Each stream fits in one bank. An event starts with four channel flags. For a pulse, send the period and read an envelope only when the high byte requests a trigger. The wave period carries its volume in bits 5 and 6 of the high byte. The fourth flag provides a percussion mask. Send one set bit to the noise generator per timer interrupt, shortest transient first. The largest cluster uses four interrupts, well within one 120 Hz tick. The last byte gives the delay to the next event. A zero delay ends the stream.

Only `trigger()` writes wave RAM. One 16-byte waveform describes a repeating cycle. The effects have stronger upper harmonics than the sustained music part. Stop the previous fetch before changing the waveform and restore DAC power immediately. On DMG, writing while CH3 is running can address the wrong byte. The timer only writes sound registers and borrows the switchable window on event ticks. Restoring `CURRENT_BANK` before returning is essential if a tile transfer or decompression was interrupted.

### What should stop a song?

Follow `cover()`, `settings()` and `result()` in [main.c](../src/main.c). In the Spanish DOS game, the title gives way to setup after about 30 seconds. Pressing a key earlier cuts the title tune. At the end, the cast moves once. The replay question can remain on screen after the music ends. Choosing a new game returns to quiet settings.

The handheld shows the two replay buttons with the photo. The picture, its animation and the audio have separate lifetimes.

- The title uses 3,600 game ticks. Waiting for the final audio event would make the muted title disappear at once. The guide and credits can be read at the player's pace.
- `quiet()` publishes the silent track before stopping the oscillators. Keeping the DACs biased reduces clicks. A second stop while silent writes no sound registers. Call it when entering setup, whichever screen led there. Changing the sound row can explicitly request a new preview.
- `animate_group()` applies 59 sets of changes to the first image, one every 20 ticks. While tiles are being copied, the timer watches A, B and Start. A quick tap can begin and end before the main loop polls again. A held key must still count only once.

To check a change, leave the title untouched, skip it on a second run, then finish a deal. Use B once while the cast moves and once after it stops. Repeat with sound off. Check the first silent screen as well as the first audible note.

## Try a small change

To start with the object deck, change `options.association = CHARACTERS` in [`main()`](../src/main.c) to `options.association = OBJECTS`. Run `make`. The first row should now show a pair of cars. The first board should still have eight cards. Change to Character / Name and confirm the mixed game still works. Revert that one line when done. If a script edits and rebuilds in the same second, older Make versions can miss the change. Use `make clean && make` for a fresh build.

For a change to the rules, check a normal match, a miss, a bomb on either choice and a wild match. For display work, try all three board sizes in both languages on DMG (original Game Boy) and CGB (Game Boy Color). Open a card, preview, pause and resume. The first face, the score and the remaining preview allowance should agree. For sound work, switch sound off, on and off again, then deal. Check that the clock and card flips continue in silence.
