#include "game.h"
#include <algorithm>
#include <functional>
#include <cstring>
#include <vector>
#include <ctime>

// Ace (rank 1) treated as 14 for comparison and straight detection
static int eff(int rank)
{
    return rank == 1 ? 14 : rank;
}

// evalFiveRaw: evaluates exactly 5 non-joker cards; called by EvalFive after
// wildcard substitution. Never receives rank >= 14.
static HandScore evalFiveRaw(Card cards[5], GameMode mode)
{
    HandScore score = {};
    Card hand[5];
    int suits[5];
    int eranks[5];
    int freq[15] = {};
    int straightHigh;
    int i;
    int r;
    bool isFlush;
    bool isAnteaterFlush;
    bool isStraight;
    bool isRoyal;
    std::vector<int> fours, threes, twos, ones;

    for (i = 0; i < 5; i++) hand[i] = cards[i];

    for (i = 0; i < 5; i++)
    {
        suits[i]  = hand[i].suit;
        eranks[i] = eff(hand[i].rank);
    }
    std::sort(eranks, eranks + 5, std::greater<int>());

    isFlush         = suits[0] == suits[1] && suits[1] == suits[2] &&
                      suits[2] == suits[3] && suits[3] == suits[4];
    isAnteaterFlush = isFlush && suits[0] == ANTEATER;

    isStraight = true;
    for (i = 0; i < 4; i++)
    {
        if (eranks[i] - eranks[i + 1] != 1)
        {
            isStraight = false;
            break;
        }
    }

    // A-2-3-4-5 wheel
    if (!isStraight && eranks[0] == 14 &&
        eranks[1] == 5 && eranks[2] == 4 && eranks[3] == 3 && eranks[4] == 2)
    {
        isStraight  = true;
        eranks[0] = 5; eranks[1] = 4; eranks[2] = 3; eranks[3] = 2; eranks[4] = 1;
    }

    straightHigh = eranks[0];
    isRoyal      = isStraight && straightHigh == 14;

    for (i = 0; i < 5; i++)
    {
        freq[eranks[i]]++;
    }

    for (r = 14; r >= 1; r--)
    {
        if      (freq[r] == 4) { fours.push_back(r); }
        else if (freq[r] == 3) { threes.push_back(r); }
        else if (freq[r] == 2) { twos.push_back(r); }
        else if (freq[r] == 1) { ones.push_back(r); }
    }

    if (mode == ANTEATER_MODE)
    {
        if (isAnteaterFlush && isRoyal)
        {
            score.v[0] = ANTEATER_ROYAL_FLUSH;
        }
        else if (isFlush && isRoyal)
        {
            score.v[0] = ROYAL_FLUSH;
        }
        else if (isAnteaterFlush && isStraight)
        {
            score.v[0] = ANTEATER_STRAIGHT_FLUSH;
            score.v[1] = straightHigh;
        }
        else if (isFlush && isStraight)
        {
            score.v[0] = STRAIGHT_FLUSH;
            score.v[1] = straightHigh;
        }
        else if (!fours.empty())
        {
            score.v[0] = FOUR_OF_A_KIND;
            score.v[1] = fours[0];
            score.v[2] = ones.empty() ? 0 : ones[0];
        }
        else if (!threes.empty() && !twos.empty())
        {
            score.v[0] = FULL_HOUSE;
            score.v[1] = threes[0]; score.v[2] = twos[0];
        }
        else if (isAnteaterFlush)
        {
            score.v[0] = ANTEATER_FLUSH;
            for (i = 0; i < 5; i++)
            {
                score.v[i + 1] = eranks[i];
            }
        }
        else if (isFlush)
        {
            score.v[0] = FLUSH;
            for (i = 0; i < 5; i++)
            {
                score.v[i + 1] = eranks[i];
            }
        }
        else if (isStraight)
        {
            score.v[0] = STRAIGHT; score.v[1] = straightHigh;
        }
        else if (!threes.empty())
        {
            score.v[0] = THREE_OF_A_KIND;
            score.v[1] = threes[0];
            if (ones.size() > 0) { score.v[2] = ones[0]; }
            if (ones.size() > 1) { score.v[3] = ones[1]; }
        }
        else if (twos.size() >= 2)
        {
            score.v[0] = TWO_PAIR;
            score.v[1] = twos[0]; score.v[2] = twos[1];
            score.v[3] = ones.empty() ? 0 : ones[0];
        }
        else if (twos.size() == 1)
        {
            score.v[0] = PAIR;
            score.v[1] = twos[0];
            for (i = 0; i < (int)ones.size() && i < 3; i++)
            {
                score.v[i + 2] = ones[i];
            }
        }
        else
        {
            score.v[0] = HIGH_CARD;
            for (i = 0; i < 5; i++)
            {
                score.v[i + 1] = eranks[i];
            }
        }
    }
    else
    {
        // TEXASHOLDEM, OMAHA, SEVENSTUD — standard rankings
        if (isRoyal && isFlush)
        {
            score.v[0] = ROYAL_FLUSH;
        }
        else if (isFlush && isStraight)
        {
            score.v[0] = STRAIGHT_FLUSH;
            score.v[1] = straightHigh;
        }
        else if (!fours.empty())
        {
            score.v[0] = FOUR_OF_A_KIND;
            score.v[1] = fours[0];
            score.v[2] = ones.empty() ? 0 : ones[0];
        }
        else if (!threes.empty() && !twos.empty())
        {
            score.v[0] = FULL_HOUSE;
            score.v[1] = threes[0]; score.v[2] = twos[0];
        }
        else if (isFlush)
        {
            score.v[0] = FLUSH;
            for (i = 0; i < 5; i++)
            {
                score.v[i + 1] = eranks[i];
            }
        }
        else if (isStraight)
        {
            score.v[0] = STRAIGHT; score.v[1] = straightHigh;
        }
        else if (!threes.empty())
        {
            score.v[0] = THREE_OF_A_KIND;
            score.v[1] = threes[0];
            if (ones.size() > 0) { score.v[2] = ones[0]; }
            if (ones.size() > 1) { score.v[3] = ones[1]; }
        }
        else if (twos.size() >= 2)
        {
            score.v[0] = TWO_PAIR;
            score.v[1] = twos[0]; score.v[2] = twos[1];
            score.v[3] = ones.empty() ? 0 : ones[0];
        }
        else if (twos.size() == 1)
        {
            score.v[0] = PAIR;
            score.v[1] = twos[0];
            for (i = 0; i < (int)ones.size() && i < 3; i++)
            {
                score.v[i + 2] = ones[i];
            }
        }
        else
        {
            score.v[0] = HIGH_CARD;
            for (i = 0; i < 5; i++)
            {
                score.v[i + 1] = eranks[i];
            }
        }
    }

    return score;
}

// EvalFive: public entry point — extracts jokers (rank >= 14), then tries every
// (suit 0-4, rank 1-13) substitution per joker and returns the best score.
// With 1 joker: 65 evals; with 2 jokers: 4,225 evals — negligible at showdown.
HandScore EvalFive(Card cards[5], GameMode mode)
{
    Card      sub[5];
    HandScore best;
    HandScore sc;
    int       jokerSlot[2];
    int       jokerCount;
    int       i;
    int       s;
    int       r;
    int       s2;
    int       r2;
    bool      first;

    jokerCount = 0;
    for (i = 0; i < 5; i++)
    {
        sub[i] = cards[i];
        if (cards[i].rank >= 14)
            jokerSlot[jokerCount++] = i;
    }

    // both jokers in the same 5-card hand in Anteater mode = the 67 hand
    if (jokerCount == 2 && mode == ANTEATER_MODE)
    {
        HandScore s67 = {};
        s67.v[0] = HAND_67;
        return s67;
    }

    if (jokerCount == 0)
        return evalFiveRaw(sub, mode);

    memset(&best, 0, sizeof(best));
    first = true;

    if (jokerCount == 1)
    {
        for (s = 0; s < 5; s++)
        {
            for (r = 1; r <= 13; r++)
            {
                sub[jokerSlot[0]].suit = s;
                sub[jokerSlot[0]].rank = r;
                sc = evalFiveRaw(sub, mode);
                if (first || sc > best) { best = sc; first = false; }
            }
        }
    }
    else
    {
        for (s = 0; s < 5; s++)
        {
            for (r = 1; r <= 13; r++)
            {
                sub[jokerSlot[0]].suit = s;
                sub[jokerSlot[0]].rank = r;
                for (s2 = 0; s2 < 5; s2++)
                {
                    for (r2 = 1; r2 <= 13; r2++)
                    {
                        sub[jokerSlot[1]].suit = s2;
                        sub[jokerSlot[1]].rank = r2;
                        sc = evalFiveRaw(sub, mode);
                        if (first || sc > best) { best = sc; first = false; }
                    }
                }
            }
        }
    }

    return best;
}

HandScore BestHand(Card *cards, int n, GameMode mode)
{
    HandScore best = {};
    HandScore s;
    Card five[5];
    bool first;
    int a;
    int b;
    int c;
    int d;
    int e;

    first = true;
    for (a = 0;   a < n - 4; a++)
    {
        for (b = a+1; b < n - 3; b++)
        {
            for (c = b+1; c < n - 2; c++)
            {
                for (d = c+1; d < n - 1; d++)
                {
                    for (e = d+1; e < n; e++)
                    {
                        five[0] = cards[a]; five[1] = cards[b]; five[2] = cards[c];
                        five[3] = cards[d]; five[4] = cards[e];
                        s = EvalFive(five, mode);
                        if (first || s > best)
                        {
                            best = s; first = false;
                        }
                    }
                }
            }
        }
    }

    return best;
}

HandScore BestFiveCards(Card *cards, int n, GameMode mode, Card out[5])
{
    HandScore best = {};
    HandScore s;
    Card five[5];
    bool first;
    int a, b, c, d, e;

    first = true;
    for (a = 0;   a < n - 4; a++)
    for (b = a+1; b < n - 3; b++)
    for (c = b+1; c < n - 2; c++)
    for (d = c+1; d < n - 1; d++)
    for (e = d+1; e < n;     e++)
    {
        five[0] = cards[a]; five[1] = cards[b]; five[2] = cards[c];
        five[3] = cards[d]; five[4] = cards[e];
        s = EvalFive(five, mode);
        if (first || s > best)
        {
            best = s;
            memcpy(out, five, 5 * sizeof(Card));
            first = false;
        }
    }
    return best;
}


HandScore BestFiveOmaha(const Card *hole, int holeSize, const Card *comm, Card out[5])
{
    HandScore best = {};
    HandScore s;
    Card five[5];
    bool first = true;
    for (int h1 = 0; h1 < holeSize - 1; h1++)
    for (int h2 = h1 + 1; h2 < holeSize; h2++)
    for (int c1 = 0; c1 < 3; c1++)
    for (int c2 = c1 + 1; c2 < 4; c2++)
    for (int c3 = c2 + 1; c3 < 5; c3++)
    {
        five[0] = hole[h1]; five[1] = hole[h2];
        five[2] = comm[c1]; five[3] = comm[c2]; five[4] = comm[c3];
        s = EvalFive(five, OMAHA);
        if (first || s > best) { best = s; memcpy(out, five, 5 * sizeof(Card)); first = false; }
    }
    return best;
}

int DetermineWinner(GameState *gs, int winners[MAX_PLAYERS], int *winnerCount)
{
    HandScore best = {};
    HandScore s;
    HandScore omahaBest;
    HandScore os;
    Card      five[5];
    Card      pool[7];
    bool      first;
    bool      omahaFirst;
    int       seat;
    int       poolSize;
    int       h1;
    int       h2;
    int       c1;
    int       c2;
    int       c3;
    int       i;
    int       share;
    int       remainder;

    *winnerCount = 0;
    first        = true;

    for (seat = 0; seat < MAX_PLAYERS; seat++)
    {
        Player &p = gs->players[seat];
        if (!p.connected || p.folded)
            continue;

        if (gs->game_mode == SEVENSTUD)
        {
            s = BestHand(p.hand, p.hand_size, gs->game_mode);
        }
        else if (gs->game_mode == OMAHA)
        {
            memset(&omahaBest, 0, sizeof(omahaBest));
            omahaFirst = true;
            for (h1 = 0; h1 < p.hand_size - 1; h1++)
            {
                for (h2 = h1 + 1; h2 < p.hand_size; h2++)
                {
                    for (c1 = 0; c1 < 3; c1++)
                    {
                        for (c2 = c1 + 1; c2 < 4; c2++)
                        {
                            for (c3 = c2 + 1; c3 < 5; c3++)
                            {
                                five[0] = p.hand[h1];        five[1] = p.hand[h2];
                                five[2] = gs->community[c1]; five[3] = gs->community[c2];
                                five[4] = gs->community[c3];
                                os = EvalFive(five, gs->game_mode);
                                if (omahaFirst || os > omahaBest)
                                {
                                    omahaBest  = os;
                                    omahaFirst = false;
                                }
                            }
                        }
                    }
                }
            }
            s = omahaBest;
        }
        else
        {
            poolSize = 0;
            for (i = 0; i < p.hand_size; i++) pool[poolSize++] = p.hand[i];
            for (i = 0; i < 5; i++)           pool[poolSize++] = gs->community[i];
            s = BestHand(pool, poolSize, gs->game_mode);
        }

        if (first || s > best)
        {
            // new best hand — clear previous winners
            best          = s;
            winners[0]    = seat;
            *winnerCount  = 1;
            first         = false;
        }
        else if (!(s > best) && !(best > s))
        {
            // exact tie — add to winners list
            winners[(*winnerCount)++] = seat;
        }
    }

    if (*winnerCount == 0)
        return -1;

    // split pot evenly; remainder chips go to the first tied player (standard rule)
    share     = gs->pot / *winnerCount;
    remainder = gs->pot % *winnerCount;
    for (i = 0; i < *winnerCount; i++)
        gs->players[winners[i]].points += share;
    gs->players[winners[0]].points += remainder;
    gs->pot = 0;

    return winners[0];
}

const char* HandRankName(HandRank rank)
{
    switch (rank)
    {
        case HIGH_CARD:              return "High Card";
        case PAIR:                   return "Pair";
        case TWO_PAIR:               return "Two Pair";
        case THREE_OF_A_KIND:        return "Three of a Kind";
        case STRAIGHT:               return "Straight";
        case FLUSH:                  return "Flush";
        case ANTEATER_FLUSH:         return "Anteater Flush";
        case FULL_HOUSE:             return "Full House";
        case FOUR_OF_A_KIND:         return "Four of a Kind";
        case STRAIGHT_FLUSH:         return "Straight Flush";
        case ANTEATER_STRAIGHT_FLUSH:return "Anteater Straight Flush";
        case ROYAL_FLUSH:            return "Royal Flush";
        case ANTEATER_ROYAL_FLUSH:   return "Anteater Royal Flush";
        case HAND_67:                return "67 Hand";
        default:                     return "Unknown";
    }
}

void NextTurn(GameState *gs)
{
    int seat;
    int i;

    seat = (gs->current_seat + 1) % MAX_PLAYERS;
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (gs->players[seat].connected && !gs->players[seat].folded)
        {
            gs->current_seat    = seat;
            gs->turn_start_time = time(nullptr);
            return;
        }
        seat = (seat + 1) % MAX_PLAYERS;
    }
}
