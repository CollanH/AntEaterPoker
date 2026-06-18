// game.cpp — Hand evaluation and game state logic.
// Exported via game.h and used by poker_server.cpp (showdown),
// bot.cpp (hand strength for decisions), and test_game.cpp (unit tests).
// Does NOT depend on bot.h, network.hpp, or any GUI headers.

#include "game.h"
#include <algorithm>
#include <functional>
#include <cstring>
#include <vector>
#include <ctime>

// Maps Ace (stored as rank 1) to 14 so it ranks high for comparisons and
// straight detection. All other ranks pass through unchanged.
// Must be called before any rank comparison — never store the result back.
static int eff(int rank)//ace is stored as 1 but comparison needs 14 to outrank king
{
    return rank == 1 ? 14 : rank;
}

// Core classifier for exactly 5 non-joker cards. Answers one question:
// "what hand do these 5 cards make?" and packs the result into a HandScore
// so two hands can be compared with operator>.
//
// Step 1 — convert ranks to comparable numbers (Ace 1→14 via eff()), sort high to low
// Step 2 — flush check: all 5 suits identical?
// Step 3 — straight check: each consecutive rank differs by exactly 1? (wheel special case)
// Step 4 — count how many cards share each rank (freq[] scoreboard)
// Step 5 — sort those counts into groups: fours/threes/twos/ones (high to low so [0] = best)
// Step 6 — pattern match the groups to name the hand, fill v[] with type + tiebreaker ranks
//
// Called by EvalFive after wildcard substitution — never receives rank >= 14.
// In ANTEATER_MODE adds ANTEATER_FLUSH / ANTEATER_STRAIGHT_FLUSH / ANTEATER_ROYAL_FLUSH
// above the standard flush ranks.
static HandScore evalFiveRaw(Card cards[5], GameMode mode)
{
    HandScore score = {};
    Card hand[5];
    int suits[5];   // suit of each card (SPADES/CLUBS/HEARTS/DIAMONDS/ANTEATER)
    int eranks[5];  // effective rank of each card — Ace mapped to 14 via eff()
    int freq[15] = {};  // freq[r] = how many cards have effective rank r (index 1-14)
    int straightHigh;   // highest rank in the straight (used as tiebreaker)
    int i;  // loop counter
    int r;  // rank value (14 down to 1) when bucketing frequencies
    bool isFlush;
    bool isAnteaterFlush;
    bool isStraight;
    bool isRoyal;
    // buckets filled high-to-low so [0] is always the highest rank in each group
    std::vector<int> fours, threes, twos, ones;

    for (i = 0; i < 5; i++) hand[i] = cards[i]; //creates hand copy

    //extracts all ranks to an int level 1-14 14 being ace, and gets all suits
    for (i = 0; i < 5; i++)
    {
        suits[i]  = hand[i].suit; //suits follow enum 0-4
        eranks[i] = eff(hand[i].rank);  // Ace(1) → 14, all others unchanged
    }
    std::sort(eranks, eranks + 5, std::greater<int>());  // e.g. [14,13,7,3,2]

    // --- Step 2: flush check — all 5 suits identical ---
    isFlush         = suits[0] == suits[1] && suits[1] == suits[2] &&
                      suits[2] == suits[3] && suits[3] == suits[4];
    isAnteaterFlush = isFlush && suits[0] == ANTEATER;  // all 5 are the Anteater suit

    // --- Step 3: straight check — each consecutive sorted rank differs by exactly 1 ---
    isStraight = true;
    for (i = 0; i < 4; i++)
    {
        if (eranks[i] - eranks[i + 1] != 1)
        {
            isStraight = false;
            break;
        }
    }

    // Special case: A-2-3-4-5 "wheel" straight.
    // After eff(), Ace is 14 so the sorted ranks look like [14,5,4,3,2] which
    // fails the gap check above. Detect it explicitly and remap Ace back to 1
    // so straightHigh becomes 5 (not 14).
    if (!isStraight && eranks[0] == 14 &&
        eranks[1] == 5 && eranks[2] == 4 && eranks[3] == 3 && eranks[4] == 2)
    {
        isStraight  = true;
        eranks[0] = 5; eranks[1] = 4; eranks[2] = 3; eranks[3] = 2; eranks[4] = 1;
    }

    straightHigh = eranks[0];                      // highest rank in the straight
    isRoyal      = isStraight && straightHigh == 14; // 10-J-Q-K-A straight


    //suit doesnt matter at step 4
    // --- Step 4: count how many cards share each rank ---
    // freq is indexed by effective rank value (1-14)
    for (i = 0; i < 5; i++)
    {
        freq[eranks[i]]++;  //frequency of card rank
    }

    // --- Step 5: sort ranks into buckets (high-to-low so [0] = best tiebreaker) ---
    // r iterates 14 down to 1 so the first push_back in each bucket is always
    // the highest rank that appears with that frequency.
    for (r = 14; r >= 1; r--)
    {
        if      (freq[r] == 4) { fours.push_back(r); }   // 4 of a kind
        else if (freq[r] == 3) { threes.push_back(r); }  // 3 of a kind
        else if (freq[r] == 2) { twos.push_back(r); }    // pair
        else if (freq[r] == 1) { ones.push_back(r); }    // kicker/high card rank
    }

    // --- Step 6: classify the hand, best-to-worst ---
    // score.v[0] = HandRank enum (the hand type)
    // score.v[1..5] = tiebreaker values compared left-to-right by operator>

    if (mode == ANTEATER_MODE)
    {
        // Anteater mode inserts three extra hand ranks above standard flush ranks.
        // Order from best: Anteater Royal > Royal > Anteater SF > SF > Quads > ...
        //                  > Full House > Anteater Flush > Flush > ...
        if (isAnteaterFlush && isRoyal)
        {
            score.v[0] = ANTEATER_ROYAL_FLUSH;  // A-K-Q-J-10 all in Anteater suit
        }
        else if (isFlush && isRoyal)
        {
            score.v[0] = ROYAL_FLUSH;
        }
        else if (isAnteaterFlush && isStraight)
        {
            score.v[0] = ANTEATER_STRAIGHT_FLUSH;
            score.v[1] = straightHigh;  // tiebreaker: high card of the straight
        }
        else if (isFlush && isStraight)
        {
            score.v[0] = STRAIGHT_FLUSH;
            score.v[1] = straightHigh;
        }
        else if (!fours.empty())
        {
            score.v[0] = FOUR_OF_A_KIND;
            score.v[1] = fours[0];              // rank of the quad
            score.v[2] = ones.empty() ? 0 : ones[0]; // kicker
        }
        else if (!threes.empty() && !twos.empty())
        {
            score.v[0] = FULL_HOUSE;
            score.v[1] = threes[0]; score.v[2] = twos[0]; // trip rank, pair rank
        }
        else if (isAnteaterFlush)
        {
            score.v[0] = ANTEATER_FLUSH;
            for (i = 0; i < 5; i++)
            {
                score.v[i + 1] = eranks[i]; // all 5 ranks as kickers (high to low)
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
            score.v[1] = threes[0];                          // trip rank
            if (ones.size() > 0) { score.v[2] = ones[0]; }  // top kicker
            if (ones.size() > 1) { score.v[3] = ones[1]; }  // second kicker
        }
        else if (twos.size() >= 2)
        {
            score.v[0] = TWO_PAIR;
            score.v[1] = twos[0]; score.v[2] = twos[1];       // high pair, low pair
            score.v[3] = ones.empty() ? 0 : ones[0];           // kicker
        }
        else if (twos.size() == 1)
        {
            score.v[0] = PAIR;
            score.v[1] = twos[0];  // pair rank
            for (i = 0; i < (int)ones.size() && i < 3; i++)
            {
                score.v[i + 2] = ones[i]; // up to 3 kickers, high to low
            }
        }
        else
        {
            score.v[0] = HIGH_CARD;
            for (i = 0; i < 5; i++)
            {
                score.v[i + 1] = eranks[i]; // all 5 ranks as kickers
            }
        }
    }
    else
    {
        // TEXASHOLDEM, OMAHA, SEVENSTUD — standard poker rankings only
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
            score.v[2] = ones.empty() ? 0 : ones[0]; // kicker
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
                score.v[i + 1] = eranks[i]; // all 5 ranks as tiebreakers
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
                score.v[i + 2] = ones[i]; // up to 3 kickers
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

    return score; //returns enum value of hand type in v[0] and tiebreaker ranks in v[1..5]
}

// Public entry point for 5-card evaluation. Handles joker wildcards (rank >= 14).
// With no jokers: directly calls evalFiveRaw (fast path).
// With 1 joker: tries all 5 suits x 13 ranks = 65 substitutions, returns best.
// With 2 jokers in ANTEATER_MODE: immediately returns HAND_67 (no substitution needed).
// With 2 jokers otherwise: tries 65 x 65 = 4,225 substitutions, returns best.
// Called by BestHand, BestFiveCards, BestFiveOmaha, and bot.cpp's evalWithSim.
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

// Finds the best HandScore from any pool of n cards by trying every C(n,5) combination.
// Returns the score only — does not track which cards formed the best hand.
// Use BestFiveCards() instead when you also need the winning card set.
// Called by DetermineWinner (Texas/Anteater/7-Stud) and bot.cpp's evalBotHand/evalWithSim.
HandScore BestHand(Card *cards, int n, GameMode mode)
{
    HandScore best = {};  // best score found so far across all combinations
    HandScore s;          // score for the current 5-card combination being tested
    Card five[5];         // the 5 cards picked by a,b,c,d,e for this combination
    bool first;           // true until at least one combination has been evaluated
    int a;                // index of card 1 — always the smallest index
    int b;                // index of card 2 — always > a
    int c;                // index of card 3 — always > b
    int d;                // index of card 4 — always > c
    int e;                // index of card 5 — always the largest index

    // 5 nested loops pick every unique group of 5 from the n-card pool.
    // each index is always strictly greater than the one above it (b > a, c > b, etc.)
    // so no card is picked twice and no combination is repeated.
    // with 7 cards (Texas Hold'em) this runs C(7,5) = 21 times.
    first = true;
    for (a = 0;   a < n - 4; a++)         // card 1: positions 0 to n-5
    {
        for (b = a+1; b < n - 3; b++)     // card 2: always after card 1
        {
            for (c = b+1; c < n - 2; c++) // card 3: always after card 2
            {
                for (d = c+1; d < n - 1; d++) // card 4: always after card 3
                {
                    for (e = d+1; e < n; e++) // card 5: always after card 4
                    {
                        // assemble the 5 picked cards and evaluate them
                        five[0] = cards[a]; five[1] = cards[b]; five[2] = cards[c];
                        five[3] = cards[d]; five[4] = cards[e];
                        s = EvalFive(five, mode);
                        // keep the best score seen so far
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

// Same exhaustive C(n,5) search as BestHand but also writes the 5 winning cards
// into out[]. Used by poker_server.cpp at showdown to build the WIN/SPLIT message
// (needs the actual cards to display, not just the score).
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


// Omaha-specific evaluator enforcing the "exactly 2 hole + 3 community" rule.
// Tries all C(holeSize,2) x C(5,3) = 6x10 = 60 combinations for a 4-card Omaha hand.
// Using more or fewer hole cards is illegal in Omaha — this function structurally
// prevents it by only ever picking pairs from hole[] and triples from comm[].
// Used by DetermineWinner (OMAHA path) and poker_server.cpp showdown display.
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

// Showdown resolver. Evaluates every connected non-folded player, finds the best
// hand(s), fills winners[] with the winning seat indices, and distributes the pot.
// Handles all four game modes. Supports ties: pot splits evenly with floor division;
// remainder chips go to winners[0] (standard poker rule).
// Sets gs->pot = 0 after awarding chips. Returns winners[0] (-1 if no players).
// Called only by serverNextPhase() in poker_server.cpp at SHOWDOWN.
int DetermineWinner(GameState *gs, int winners[MAX_PLAYERS], int *winnerCount)
{
    HandScore best = {};    // best HandScore seen so far across all players
    HandScore s;            // HandScore for the current player being evaluated
    HandScore omahaBest;    // best HandScore for current player in Omaha (tries all 2+3 combos)
    HandScore os;           // one Omaha combo score, compared against omahaBest each iteration
    Card      five[5];      // one 5-card hand assembled for Omaha combo evaluation
    Card      pool[7];      // Texas/Anteater: hole cards + community combined into one pool
    bool      first;        // true until we have evaluated at least one player
    bool      omahaFirst;   // same but scoped to the inner Omaha combo loop per player
    int       seat;         // current seat index in the outer loop (0 to MAX_PLAYERS-1)
    int       poolSize;     // how many cards are in pool[] (hole + community count)
    int       h1;           // index of first hole card picked (Omaha 2+3 rule)
    int       h2;           // index of second hole card picked (Omaha 2+3 rule)
    int       c1;           // index of first community card picked (Omaha 2+3 rule)
    int       c2;           // index of second community card picked (Omaha 2+3 rule)
    int       c3;           // index of third community card picked (Omaha 2+3 rule)
    int       i;            // general loop counter
    int       share;        // chips each winner receives (pot / winnerCount)
    int       remainder;    // leftover chips after floor division (goes to winners[0])

    *winnerCount = 0;
    first        = true;

    // --- Part 1: evaluate every active player's best hand ---
    // loop all 7 seats; skip anyone folded or disconnected
    for (seat = 0; seat < MAX_PLAYERS; seat++)
    {
        Player &p = gs->players[seat];
        if (!p.connected || p.folded)
            continue;

        // build HandScore s for this player depending on game mode
        if (gs->game_mode == SEVENSTUD)
        {
            // 7-Stud: no community cards — best 5 from the player's own 7 cards
            s = BestHand(p.hand, p.hand_size, gs->game_mode);
        }
        else if (gs->game_mode == OMAHA)
        {
            // Omaha: must use exactly 2 hole cards + 3 community cards
            // try all C(4,2) x C(5,3) = 60 combinations, keep the best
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
                                // assemble exactly 2 hole + 3 community into five[]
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
            // Texas / Anteater: combine hole cards + 5 community into pool[]
            // then find best 5 from the pool (C(7,5) = 21 combinations)
            poolSize = 0;
            for (i = 0; i < p.hand_size; i++) pool[poolSize++] = p.hand[i];
            for (i = 0; i < 5; i++)           pool[poolSize++] = gs->community[i];
            s = BestHand(pool, poolSize, gs->game_mode);
        }

        // --- Part 2: compare this player's score against the current best ---
        if (first || s > best)
        {
            // this player beats everyone seen so far — reset winners list to just them
            best          = s;
            winners[0]    = seat;
            *winnerCount  = 1;
            first         = false;
        }
        else if (!(s > best) && !(best > s))
        {
            // neither hand beats the other (all 6 v[] slots equal) — exact tie
            // add this seat to the winners list for a split pot
            winners[(*winnerCount)++] = seat;
        }
        // if best > s: this player loses, do nothing
    }

    if (*winnerCount == 0)
        return -1;  // no eligible players (everyone folded or disconnected)

    // --- Part 3: split the pot among all winners ---
    // floor division gives each winner an equal share
    // remainder chips (e.g. pot=101 split 2 ways → 1 leftover) go to winners[0]
    share     = gs->pot / *winnerCount;
    remainder = gs->pot % *winnerCount;
    for (i = 0; i < *winnerCount; i++)
        gs->players[winners[i]].points += share;
    gs->players[winners[0]].points += remainder;  // standard poker odd-chip rule
    gs->pot = 0; //resets pot to 0

    return winners[0];
}

// Maps a HandRank enum value to its display string for the WIN/SPLIT overlay.
// Called by poker_server.cpp serverNextPhase() when building the winner message.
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

// Advances gs->current_seat to the next connected, non-folded player (wraps around).
// Also resets turn_start_time for the new seat.
// NOTE: poker_server.cpp does NOT call this during live gameplay — it uses its own
// serverAdvanceTurn() which is aware of bet state. NextTurn is used by unit tests only.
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
