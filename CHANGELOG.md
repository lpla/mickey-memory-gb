# Mickey Memory GB changes

[How to play](README.md#play) · [Card layout](docs/engine.md#fitting-the-lettering-on-a-card)

## [v1.1.0](https://github.com/lpla/mickey-memory-gb/releases/tag/v1.1.0) · Play by pictures

- The settings show the pairing, layout, players and special cards as pictures. A car stands for objects. The guide opens with **B** at the title.
- The two squares below the board show the cards you turned over. A matching pair gets a tick. The eye and board beside **B** disappear after that player's preview. The STOP sign in pause takes you back to settings.
- A word now has a picture hint by default. To read without hints, select a pairing with **ABC** and press **Select** on the first row. Both the preview and the two squares respect that choice.
- Each board size now uses its own object list. This fixes cases where the right two positions scored a match but the drawing, word and caption disagreed.
- Eight cards use outlined mixed case, fifteen use a large initial, and twenty-four use compact capitals. The build checks the spelling and leaves room for the corners of the cursor.
- The cursor keeps all four corners after a preview. Short button presses are captured while the player is choosing a card.

Each player gets one preview per deal. It lasts three seconds on eight cards or two seconds on the larger boards.

### Sound and cartridge size

- Both songs and all card effects use the Game Boy sound generators. The last row switches sound on or off. Turning it on previews the title.
- Repeated notes keep their attacks. Extra chord tones alternate on the wave channel during the title, and the noise channel shares simultaneous drum hits within a single driver tick.
- Lossless image compression, shared artwork and the new sound driver bring the ROM from 1 MiB to **128 KiB** for both console models. No cartridge RAM or battery is required.
- The [engine guide](docs/engine.md) explains how the graphics and sound data are packed. Run `make` and inspect `build/banks.txt` to see the space in each switchable bank.

## [v1.0.0](https://github.com/lpla/mickey-memory-gb/releases/tag/v1.0.0) · First release

Five pairings in Spanish and English, three board sizes, solo play, two players sharing a console and three computer opponents. The sound menu offers PCM, Game Boy or silence. The title and the group photo each play their music once.
