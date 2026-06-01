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

HandScore eval_five(Card cards[5], GameMode mode)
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

    // Jokers (rank 14 or 15) treated as Ace of Anteater suit
    for (i = 0; i < 5; i++)
    {
        hand[i] = cards[i];
        if (hand[i].rank >= 14)
        {
            hand[i].rank = 1;
            hand[i].suit = ANTEATER;
        }
    }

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

HandScore best_hand(Card *cards, int n, GameMode mode)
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
                        s = eval_five(five, mode);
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

void deal_cards(GameState *gs)
{
    int perPlayer;
    int round;
    int seat;

    switch (gs->game_mode) {
        case OMAHA:     perPlayer = 4; break;
        case SEVENSTUD: perPlayer = 7; break;
        default:        perPlayer = 2; break; // TEXASHOLDEM, ANTEATER_MODE
    }

    // deal one card at a time per player so order matches real poker dealing
    for (round = 0; round < perPlayer; round++)
    {
        for (seat = 0; seat < MAX_PLAYERS; seat++)
        {
            Player &p = gs->players[seat];
            if (!p.connected || p.folded)
            {
                continue;
            }
            if (gs->deck_size == 0)
            {
                return;
            }
            p.hand[p.hand_size++] = gs->deck[--gs->deck_size];
        }
    }
}

int determine_winner(GameState *gs)
{
    int winner;
    HandScore best = {};
    HandScore s;
    HandScore omahaBest;
    HandScore os;
    Card five[5];
    Card pool[7];
    bool first;
    bool omahaFirst;
    int seat;
    int poolSize;
    int h1;
    int h2;
    int c1;
    int c2;
    int c3;
    int i;

    winner = -1;
    first  = true;
    for (seat = 0; seat < MAX_PLAYERS; seat++)
    {
        Player &p = gs->players[seat];
        if (!p.connected || p.folded)
        {
            continue;
        }

        if (gs->game_mode == SEVENSTUD)
        {
            s = best_hand(p.hand, p.hand_size, gs->game_mode);
        }
        else if (gs->game_mode == OMAHA)
        {
            // must use exactly 2 hole cards + exactly 3 community cards
            memset(&omahaBest, 0, sizeof(omahaBest));
            omahaFirst = true;
            for (h1 = 0;    h1 < p.hand_size - 1; h1++)
            {
                for (h2 = h1+1; h2 < p.hand_size; h2++)
                {
                    for (c1 = 0; c1 < 3; c1++)
                    {
                        for (c2 = c1+1; c2 < 4; c2++)
                        {
                            for (c3 = c2+1; c3 < 5; c3++)
                            {
                                five[0] = p.hand[h1];          five[1] = p.hand[h2];
                                five[2] = gs->community[c1];   five[3] = gs->community[c2];
                                five[4] = gs->community[c3];
                                os = eval_five(five, gs->game_mode);
                                if (omahaFirst || os > omahaBest)
                                {
                                    omahaBest = os; omahaFirst = false;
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
            // TEXASHOLDEM / ANTEATER_MODE: best 5 from 2 hole + 5 community
            poolSize = 0;
            for (i = 0; i < p.hand_size; i++)
            {
                pool[poolSize++] = p.hand[i];
            }
            for (i = 0; i < 5; i++)
            {
                pool[poolSize++] = gs->community[i];
            }
            s = best_hand(pool, poolSize, gs->game_mode);
        }

        if (first || s > best)
        {
            best = s; winner = seat; first = false;
        }
    }

    if (winner >= 0)
    {
        gs->players[winner].points += gs->pot;
        gs->pot = 0;
    }

    return winner;
}

void next_turn(GameState *gs)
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
