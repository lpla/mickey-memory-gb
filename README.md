# Mickey Memory GB

An unofficial Game Boy and Game Boy Color port of **Mickey · Juego para memorizar**, the Spanish MS-DOS game from Disney Software.

Turn over two cards and find the twins. Compare the little pictures below the board, even when a card says **GOOFY** in a language you cannot read. Play alone, pass the Game Boy to a friend or challenge one of three computer opponents.

**[Published version](https://github.com/lpla/mickey-memory-gb/releases/latest/download/Mickey.gb)** · **[Play the published version](https://pacofonix.itch.io/mickey-memory-gb)** · [Controls](#play) · [Reading practice](#reading-practice) · [Build](#build) · [Changes](CHANGELOG.md) · [Inside the game](docs/engine.md)

**128 KiB cartridge experiment.** Build this branch to hear the new arrangement. The links above point to the public game.

![On Game Boy the glove points to two Mickey silhouettes. On Game Boy Color the word Car and the picture of a car match for ten points.](docs/preview.png)

**First deal.** At the title, press **A** twice for eight character cards. Press **B** at the title for a picture guide, or during your turn for one look at the whole board.

**En castellano.** Pulsa **A** dos veces para jugar. Mueve el marco con la cruceta y dale a **A** para levantar una carta. Si las dos imágenes de abajo son iguales, has encontrado la pareja.

## Play

**In a browser**, use the arrows to move, **Z** for A, **X** for B, **Enter** for Start and **Shift** for Select. Press **H** or tap **?** for controls or to restart in monochrome. **M** toggles sound. Touchscreens have an on-screen pad.

**With the download**, open **Mickey.gb** in a Game Boy emulator such as [SameBoy](https://sameboy.github.io/). The same ROM works in monochrome and colour. If you have the source tree, [build the ROM](#build) first.

1. At the title, press **Left** or **Right** for English or Spanish. Spanish is the default. Wait 30 seconds and the settings open automatically.
2. Press **A** to see the settings. Look for two Mickey silhouettes, a grid of eight cards and one player. Those are the defaults. Press **A** again to deal.
3. Move the frame with the D-pad and turn two cards with **A**. A match earns 10 points and clears the pair. Missed cards turn back over.
4. Look for **B**, an eye and a tiny copy of the board. Press **B** to see all the cards for three seconds on the small board or two seconds on the larger boards. The eye disappears when you use it. Each player gets one look per deal.

**Playing before learning to read.** Press **A** at the title, then **A** at the glove. The two question marks below the cards fill in as you play. Two identical pictures and a check mark mean a match. A cross means try again. A trophy marks the winner. At the end, **A** with the circular arrow plays again and **B** with the list goes back to settings. For an illustrated example, press **B** at the title.

| Where | Buttons |
| --- | --- |
| Title | **A** or **Start** opens settings, **B** opens the guide, **Select** shows credits |
| Guide | **Left** goes back a page. **Right**, **A** or **Start** advances to the next page, then settings. **B** returns to the title. |
| Settings | **Up/Down** selects a row, **Left/Right** changes it, **A** or **Start** deals, **B** returns |
| First settings row, when a word or name is shown | **Select** switches between a framed picture (illustrations) and ABC (reading practice) |
| Your turn | D-pad moves, **A** flips, **B** previews, **Start** pauses while choosing |
| Reading a result | **A** or **Start** advances once the cards have opened |
| Pause | **A** or **Start** resumes, **B** beside the STOP sign ends this deal and returns to settings |
| Final score | **A** or **Start** deals again with the same settings, **B** opens settings |

### Reading practice

The little car from the title stands for objects. Mouse ears stand for characters and ABC for words or names. Press Left or Right to try the five combinations in the DOS order. For example, a car beside ABC means matching an object to its name. Picture hints are on by default. Flipping a word shows its picture in the small panel. A preview with **B** shows the picture side of all written cards for the usual two or three seconds.

For a spelling challenge, choose a combination containing ABC and press **Select** on the first row. The framed picture beside Select changes to ABC. Now word cards stay written during previews and the panel shows a neutral ABC tile instead of supplying the picture. The choice lasts until you switch it back or turn off the console.

![A 15-card deal uses a large initial above each word. A monochrome 24-card deal uses short lines of capitals. Both show written cards during the preview.](docs/reading.png)

Try the three sizes with the picture hints off. On eight cards, look for the different endings in **Car** and **Cup**. On fifteen cards, the large initial helps you find the word below. On twenty-four, read the short lines from top to bottom. [See how the letters fit](docs/engine.md#fitting-the-lettering-on-a-card).

### Try a harder deal

- **Five ways to pair.** Match two words, two objects or two characters. In the mixed games, look for the matching word or name. Two different drawings can belong together.
- **Two players.** Pass the console after a miss or a timeout. Keep playing after a match. Two arrows point at the current player. The small pennant beside the score stays visible when you open a card. The computer choices are Goofy, Daisy and Mickey. They remember some of your misses, too.
- **Two clocks.** Show Pair sets how long the two cards stay open after the second flip, from one to three seconds. Timer limits a competitive turn. In Solo the clock measures elapsed time and keeps running during a preview. Pause stops it.
- **A challenge.** Try 24 cards and Character / Name against Mickey. Before you spend your preview, try to recall which unmatched cards he has already seen.

### Special cards

A 15-card deal always has one extra **Luck** card, even in Solo. In a competitive game you can also choose combinations of luck cards and bombs.

| You turn up | What happens |
| --- | --- |
| Luck and an ordinary card | Its partner appears automatically. All three leave the table for 10 points. |
| Two Luck cards | Both disappear for 20 points. |
| A bomb | The turn ends immediately. The bomb disappears, an ordinary card turns back over, and a revealed Luck card is spent. |

The game ends when fewer than two non-bomb cards remain. You can finish with a card still on the table.

### Sound

The title tune plays once. The group photo at the end of a deal moves once and holds its last pose while the music finishes. **A** deals again and **B** opens the settings. Either choice stops the ending music.

Settings open in silence. Move the glove to the last row and press **Left** or **Right**. The musical notes turn sound on and preview the title. The crossed-out speaker mutes music and effects. The choice lasts until you switch off the console.

Listen for the two pitches sliding past each other as a card turns, the three pulses of a match and the downward wobble of a miss. All of these sounds come from the Game Boy's own oscillators. The title sometimes needs more voices than the hardware can sustain, so one oscillator alternates between chord tones. [How the conversion works](docs/engine.md#one-clock-for-seven-cues)

## Build

Install [GBDK-2020 4.5.0](https://github.com/gbdk-2020/gbdk-2020/releases/tag/4.5.0), GNU Make and Python 3.8 or newer. Use a shell with `mkdir` and `rm`. From the directory containing this README run

```sh
make GBDK_HOME=/path/to/gbdk
```

`GBDK_HOME` points to the directory containing `bin/lcc`. If `lcc` is on your PATH, just run `make`. The result is **`build/Mickey.gb`**, a 128 KiB dual-mode MBC5 ROM. `make clean` removes the build directory. This game does not use save RAM.

The repository includes converted artwork and [the seven sound sequences](native/cues.tsv). The build prints available space and writes the placement of each block to `build/banks.txt`. Edit [the word lists](native/words.tsv) to change a name once for both the paper card and its caption. No network connection, DOS installation or Python packages are needed for the build.

## Make a change

[Follow one button press](docs/engine.md) from the D-pad to the rules, the LCD and the sound driver. The guide includes a small first edit and a map of the card data.

When [reporting a bug](https://github.com/lpla/mickey-memory-gb/issues), include the emulator and model, language, board size, pairing mode, opponent, special cards and the last two choices you made. If it only happens during a preview or a pause, say which key was held when play resumed. For a fix, explain what should happen and try the same situation in both monochrome and colour.

## Credits

Original game by **Disney Software**. Game Boy and Game Boy Color port by **Leopoldo Pla ([@lpla](https://github.com/lpla))**, 2026.

This is an independent fan project. The original characters, names, artwork and audio belong to their respective owners.
