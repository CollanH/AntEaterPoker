#ifndef GAME_H
#define GAME_H

#include "poker_types.hpp"
#include "deck.hpp"

// Higher value beats lower
typedef enum {
    HIGH_CARD = 0,
    PAIR,
    TWO_PAIR,
    THREE_OF_A_KIND,
    STRAIGHT,
    FLUSH,
    FULL_HOUSE,
    FOUR_OF_A_KIND,
    STRAIGHT_FLUSH,
    ROYAL_FLUSH,
    ANTEATER_FLUSH,          // any 5 Anteater suit cards (ANTEATER_MODE only)
    ANTEATER_STRAIGHT_FLUSH, // 5 consecutive Anteater suit cards
    ANTEATER_ROYAL_FLUSH     // A-K-Q-J-10 all Anteater suit
} HandRank;

// Compare v[0] first (hand rank), then v[1]-v[5] as tiebreakers in order
typedef struct HandScore {
    int v[6];

    bool operator>(const HandScore &o) const
    {
        int i;
        for (i = 0; i < 6; i++)
        {
            if (v[i] != o.v[i])
            {
                return v[i] > o.v[i];
            }
        }
        return false;
    }
    bool operator==(const HandScore &o) const
    {
        int i;
        for (i = 0; i < 6; i++)
        {
            if (v[i] != o.v[i])
            {
                return false;
            }
        }
        return true;
    }
    bool operator<(const HandScore &o) const
    {
        return o > *this;
    }
} HandScore;

//evaluates exactly 5 cards - exposed for unit testing
HandScore eval_five(Card cards[5], GameMode mode);

//finds best 5-card HandScore from n cards (n >= 5) - exposed for unit testing
HandScore best_hand(Card *cards, int n, GameMode mode);

//deals hole cards to all connected, non-folded players; count depends on gs->game_mode
void deal_cards(GameState *gs);

//compares all non-folded players' hands, awards pot to winner, returns winning seat or -1
int determine_winner(GameState *gs);

//advances gs->current_seat to next connected, non-folded player and resets gs->turn_start_time
void next_turn(GameState *gs);

#endif // GAME_H
