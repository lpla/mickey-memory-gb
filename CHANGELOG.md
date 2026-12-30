# Mickey Memory GB changes

[How to play](README.md#play) · [Card layout](docs/engine.md#fitting-the-lettering-on-a-card)

## Unreleased · 128 KiB cartridge experiment

- Choose sound on or off. The title, finale and every card effect use the handheld sound generators. The sound setting still previews the title when enabled.
- Preserve repeated attacks, rotate the extra title harmonies on the wave channel and spread simultaneous drum hits across one driver tick.
- Store pictures, words and menu graphics in eight ROM banks with lossless compression. The deck sizes, rules, timing targets and two languages are unchanged.
- Build with `make` and inspect `build/banks.txt` for space in each switchable bank. No cartridge RAM or battery is required.

## v1.1.0 · Play by pictures

- The settings show the pairing, layout, players and special cards as pictures. A car stands for objects. The guide opens with **B** at the title.
- The two squares below the board show the cards you turned over. A matching pair gets a tick. The eye and board beside **B** disappear after that player's preview. The STOP sign in pause takes you back to settings.
- A word now has a picture hint by default. To read without hints, select a pairing with **ABC** and press **Select** on the first row. Both the preview and the two squares respect that choice.
- Each board size now uses its own object list. This fixes cases where the right two positions scored a match but the drawing, word and caption disagreed.
- Eight cards use outlined mixed case, fifteen use a large initial, and twenty-four use compact capitals. The build checks the spelling and leaves room for the corners of the cursor.
- The cursor keeps all four corners after a preview. Short button presses are captured while the player is choosing a card.

The same 1 MiB ROM runs in both console modes. A new deal still gives each player one preview of three seconds on eight cards or two seconds on the larger boards.

## [v1.0.0](https://github.com/lpla/mickey-memory-gb/releases/tag/v1.0.0) · First release

Five pairings in Spanish and English, three board sizes, solo play, two players sharing a console and three computer opponents. The sound menu offers PCM, Game Boy or silence. The title and the group photo each play their music once.
