#ifndef GAME_H
#define GAME_H

#include "poker_types.hpp"
#include "deck.hpp"

// Higher value beats lower.
// Anteater hands slot just above their regular counterparts — they are rarer
// upgrades, not an unreachable tier that dominates every normal hand.
typedef enum {
    HIGH_CARD = 0,
    PAIR,
    TWO_PAIR,
    THREE_OF_A_KIND,
    STRAIGHT,
    FLUSH,
    ANTEATER_FLUSH,          // 5 Anteater-suit cards — beats flush, loses to full house
    FULL_HOUSE,
    FOUR_OF_A_KIND,
    STRAIGHT_FLUSH,
    ANTEATER_STRAIGHT_FLUSH, // consecutive Anteater suit — beats straight flush, loses to royal
    ROYAL_FLUSH,
    ANTEATER_ROYAL_FLUSH,    // A-K-Q-J-10 all Anteater suit
    HAND_67                  // both jokers in the same 5-card hand (ANTEATER_MODE only)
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
HandScore EvalFive(Card cards[5], GameMode mode);

//finds best 5-card HandScore from n cards (n >= 5) - exposed for unit testing
HandScore BestHand(Card *cards, int n, GameMode mode);

//same as BestHand but also writes the winning 5 cards into out[5]
HandScore BestFiveCards(Card *cards, int n, GameMode mode, Card out[5]);

//Omaha-specific: pick best 2 hole cards + 3 community (exactly 2+3 rule), writes out[5]
HandScore BestFiveOmaha(const Card *hole, int holeSize, const Card *comm, Card out[5]);

//compares all non-folded players' hands, splits pot among tied winners, returns seat of first
//winner or -1 if none. winners[] is filled with winning seat indices; winnerCount receives total.
int DetermineWinner(GameState *gs, int winners[MAX_PLAYERS], int *winnerCount);

//returns a human-readable string for a HandRank value
const char* HandRankName(HandRank rank);

//advances gs->current_seat to next connected, non-folded player and resets gs->turn_start_time
void NextTurn(GameState *gs);

#endif // GAME_H
