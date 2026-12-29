#ifndef MEMORY_DOS_RULES_H
#define MEMORY_DOS_RULES_H
#include <stdint.h>
/* The order of these five entries follows the table in the Spanish executable.
   The same identity is used across both banks of a mixed pair. */
enum Association { WORDS, OBJECTS, CHARACTERS, OBJECT_WORD, CHARACTER_NAME };
enum Deck { PORTRAIT, NAME, OBJECT, TEXT_CARD };
enum Opponent { SOLO, LOCAL, GOOFY, DAISY, MICKEY };
enum CardState { HIDDEN, VISIBLE, TAKEN };
enum Kind { ORDINARY, LUCK, BOMB };
enum Event { IGNORE, FIRST, PAIR, MISMATCH, EXPLOSION, DOUBLE_LUCK, WILD, OUT_OF_TIME };
/* EMPTY never aliases a real slot (0..23). Check available() before
 * indexing a card with a remembered position or a computer choice. */
enum { EMPTY = 255 };
typedef struct {
    uint8_t id;    /* Ordinary pair identity, shared by a picture and its word. */
    uint8_t deck;  /* Which representation of that identity to draw. */
    uint8_t state; /* Hidden, temporarily visible, or permanently removed. */
    uint8_t kind;  /* Test this before id. Luck and bombs have no ordinary id. */
} Card;
typedef struct {
    uint8_t size;         /* Index into counts[] and pools[], never a card count. */
    uint8_t association;  /* Which two representations form a pair. */
    uint8_t players;      /* An Opponent value. Zero means solo. */
    uint8_t special;      /* Row in special[][luck, bombs]. */
    uint8_t reading;      /* Show the result for 3 minus this value in seconds. */
    uint8_t clock;        /* Index into turn_times[] in native/media.h. */
} Options;
typedef struct {
    Card cards[24];
    uint8_t count, columns, pool; /* Physical slots, row width, possible identities. */
    uint8_t player, points[2], peek[2]; /* Current seat, scores and unused previews. */
    uint8_t first, second, automatic;  /* Slots. Only a wild match needs a third. */
    uint8_t event, over; /* Result awaiting settlement and end-of-deal flag. */
    uint8_t observed[16]; /* Missed slots, oldest first. EMPTY pads the front. */
    uint8_t planned; /* Computer's second slot, chosen before the first flip. */
} Table;
extern uint16_t deal_seed;
extern Options options;
extern Table table;
extern const uint8_t special[6][2];
/* Lifecycle: deal once, choose one or two slots, show the event, then
 * settle once. An explosion on the first pick skips the second choice. */
/* Public game actions cross into ROM bank 10. Standard C callers
 * use ordinary function calls when replaying the same deal on a host. */
#ifdef __SDCC
#define GAME_ACTION __banked
#else
#define GAME_ACTION
#endif
void deal(uint16_t seed) GAME_ACTION;
uint8_t choose(uint8_t slot) GAME_ACTION;
void settle(void) GAME_ACTION;
uint8_t computer(void) GAME_ACTION;
uint8_t remaining(void);
uint8_t available(uint8_t i);
#endif
