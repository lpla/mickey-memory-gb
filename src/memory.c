/* Spanish MS-DOS memory game, independent of the screen and input device.
   References E: are offsets within the loaded EXE. D: denotes its data segment.
   Replacing a blitter should not change who plays, which cards disappear or
   whether a player earns another turn. The display owns the delays. */
/* Only the rule engine needs a full call in the switchable window.
 * Keep the shuffle, the card tables and the AI together, so no loop
 * over a deck switches banks. Native test builds ignore placement. */
#ifdef __SDCC
#pragma bank 10
#endif
#include "memory.h"
#include <string.h>
#include "random.h"

Table table;
Options options;
uint16_t deal_seed;
static const uint8_t counts[] = {8, 15, 24}, pools[] = {8, 14, 24};
const uint8_t special[6][2] = {{0, 0}, {0, 2}, {0, 4}, {2, 0}, {2, 2}, {4, 0}};
static const uint8_t deck[5][2] = {{TEXT_CARD, TEXT_CARD},
                                   {OBJECT, OBJECT},
                                   {PORTRAIT, PORTRAIT},
                                   {OBJECT, TEXT_CARD},
                                   {PORTRAIT, NAME}};
/* E:393E checks a random byte for every observation. The surprising
   threshold 100 at index 7 is also present in the running DOS program.
   Compare with a uniform byte (0..255), so 100 means 100/256. */
static const uint8_t chance[3][16] = {{0, 0, 0, 0, 0, 0, 0, 100, 0, 0, 0, 0, 0, 0, 0, 76},
                                      {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 51, 102, 153, 204},
                                      {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 25, 76, 127, 178, 229}};
static void reset_choices(void) {
    table.first = table.second = table.automatic = EMPTY;
    table.event = IGNORE;
}

void deal(uint16_t seed) GAME_ACTION {
    uint8_t i, j, k, used[24] = {0}, lucky, bombs;
    uint8_t variant = options.players ? options.special : 0;
    /* The button timing supplies entropy on the handheld. Retain the
       initial value so a test runner can reproduce a deal from a trace. */
    deal_seed = seed;
    seed_draws(seed);
    memset(&table, 0, sizeof(table));
    memset(table.observed, EMPTY, sizeof(table.observed));
    table.count = counts[options.size];
    table.pool = pools[options.size];
    table.columns = 4 + options.size;
    table.peek[0] = table.peek[1] = 1;
    reset_choices();
    lucky = special[variant][0] + (table.count & 1);
    bombs = special[variant][1];
    /* E:48C0 picks distinct ordinary identities. The odd board gets one
       extra lucky card. Bombs never have a matching twin. */
    for (i = 0; i < table.count - lucky - bombs; i += 2) {
        do
            j = draw(table.pool);
        while (used[j]);
        used[j] = 1;
        table.cards[i].id = table.cards[i + 1].id = j;
        table.cards[i].deck = deck[options.association][0];
        table.cards[i + 1].deck = deck[options.association][1];
    }
    for (; i < table.count; i++)
        table.cards[i].kind = i < table.count - bombs ? LUCK : BOMB;
    /* E:497F performs 256 independent swaps. Even swapping a card with
       itself is valid. Rejecting high bytes preserves the DOS sequence. */
    i = 0;
    do {
        Card temp;
        j = draw(table.count);
        k = draw(table.count);
        temp = table.cards[j];
        table.cards[j] = table.cards[k];
        table.cards[k] = temp;
    } while (++i);
}

uint8_t available(uint8_t i) {
    return i < table.count && table.cards[i].state == HIDDEN;
}

uint8_t remaining(void) {
    uint8_t i, n = 0;
    for (i = 0; i < table.count; i++)
        if (table.cards[i].state != TAKEN && table.cards[i].kind != BOMB)
            n++;
    return n;
}

/* E:38EB. The newest slot goes at index 15. A known slot moves there,
   a new one evicts the oldest. Each slot has a fixed identity for this
   deal, so the handheld stores only the slot number. */
static void notice(uint8_t i) {
    uint8_t j = 0;
    while (j < 15 && table.observed[j] != i)
        j++;
    if (table.observed[j] != i)
        j = 0;
    for (; j < 15; j++)
        table.observed[j] = table.observed[j + 1];
    table.observed[15] = i;
}

/* Only expose cards here. The reading scene needs to see every affected
 * slot, including the hidden partner of a wild match. resolve() in main.c
 * takes a copy of those indices before settle() clears the choices. */
uint8_t choose(uint8_t i) GAME_ACTION {
    Card *a, *b;
    uint8_t j;
    if (!available(i) || table.over || table.event > FIRST)
        return IGNORE;
    table.cards[i].state = VISIBLE;
    if (table.first == EMPTY) {
        table.first = i;
        table.event = table.cards[i].kind == BOMB ? EXPLOSION : FIRST;
        return table.event;
    }
    table.second = i;
    a = &table.cards[table.first];
    b = &table.cards[i];
    if (b->kind == BOMB)
        table.event = EXPLOSION;
    else if (a->kind == LUCK && b->kind == LUCK)
        table.event = DOUBLE_LUCK;
    else if (a->kind == LUCK || b->kind == LUCK) {
        /* The normal card's other half is revealed automatically. */
        uint8_t wanted = a->kind == LUCK ? b->id : a->id;
        for (j = 0; j < table.count; j++) {
            Card *c = &table.cards[j];
            if (available(j) && c->kind == ORDINARY && c->id == wanted) {
                table.automatic = j;
                c->state = VISIBLE;
                break;
            }
        }
        table.event = WILD;
    } else
        table.event = a->id == b->id ? PAIR : MISMATCH;
    return table.event;
}

/* Commit a displayed event. On timeout there may be no first card at
 * all. Only an explosion guarantees a valid first slot in the else-if. */
void settle(void) GAME_ACTION {
    uint8_t i;
    uint8_t won = table.event == PAIR || table.event == WILD || table.event == DOUBLE_LUCK;
    if (table.event <= FIRST)
        return;
    /* E:3F40, E:3DA2. Only observations that turn face down again
       enter memory. A win never pushes an older miss out of the list.
       An ordinary card followed by a bomb contributes one observation. */
    if (table.event == MISMATCH) {
        notice(table.first);
        notice(table.second);
    } else if (table.event == EXPLOSION && table.cards[table.first].kind == ORDINARY) {
        notice(table.first);
    }
    for (i = 0; i < table.count; i++) {
        Card *c = &table.cards[i];
        if (c->state == VISIBLE)
            c->state = won || (table.event == EXPLOSION && c->kind != ORDINARY) ? TAKEN : HIDDEN;
    }
    if (won)
        table.points[table.player] += table.event == DOUBLE_LUCK ? 20 : 10;
    else if (options.players)
        table.player ^= 1;
    /* E:3FDE ends with fewer than two non-bombs. Waiting for an empty
       board makes a finish with two bombs or one unused lucky card hang. */
    table.over = remaining() < 2;
    reset_choices();
}

/* E:39D7 and E:3A47. The retry budget is charged only when a playable
 * but remembered card comes up. The eighth such draw is accepted. */
static uint8_t explore(const uint8_t *known, uint8_t avoid) {
    uint8_t attempts = 8;
    for (;;) {
        uint8_t slot = draw(table.count);
        if (slot == avoid || !available(slot))
            continue;
        if (!known[slot])
            return slot;
        if (--attempts == 0)
            return slot;
    }
}

/* E:393E prepares BOTH choices at once. The player sees them one at a
 * time. It is important to decide the order before a potential first
 * bomb, even though in that case we never use the second choice. */
uint8_t computer(void) GAME_ACTION {
    uint8_t i, k, first = EMPTY, second = EMPTY;
    uint8_t known[24] = {0}, partner[24];
    uint8_t rank = options.players - GOOFY;
    if (rank >= 3 || table.over)
        return EMPTY;
    if (table.first != EMPTY)
        return table.planned;

    /* Only ordinary missed cards can be remembered. Walk from oldest
       to newest, consuming a random byte even at threshold zero. Each
       later pair supersedes the last, as in the reverse scan at E:3983. */
    memset(partner, EMPTY, sizeof(partner));
    for (i = 0; i < 16; ++i) {
        k = table.observed[i];
        if (available(k) && draw(0) < chance[rank][i]) {
            uint8_t id = table.cards[k].id;
            known[k] = 1;
            if (partner[id] != EMPTY) {
                first = k;
                second = partner[id];
            }
            partner[id] = k;
        }
    }
    if (first == EMPTY) {
        first = explore(known, EMPTY);
        /* E:3A1D. A lucky card has its own identity in DOS. It cannot
           match a remembered ordinary card here, even one with ID 0. */
        if (table.cards[first].kind == ORDINARY)
            second = partner[table.cards[first].id];
        if (second == EMPTY || second == first)
            second = explore(known, first);
    }
    /* E:3AC4 swaps the two positions when the random sign bit is clear. */
    if (draw(0) < 128) {
        table.planned = first;
        return second;
    }
    table.planned = second;
    return first;
}
