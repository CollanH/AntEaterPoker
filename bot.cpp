#include "bot.h"
#include <cstdlib>
#include <cstring>
#include <ctime>

//valid raise amounts matching the GUI raise buttons per the user manual
#define RAISE_COUNT    6
#define ALDRICH_TRIALS 500

static const int RAISE_OPTIONS[RAISE_COUNT] = {5, 10, 25, 50, 100, 500};

//function declarations
int       communityCount(const GameState *gs);
HandScore evalBotHand(const GameState *gs, int seat);
void      shuffleCards(Card *deck, int n);
int       buildRemainingDeck(const GameState *gs, int seat, Card *out);
HandScore evalWithSim(const Card *hole, int holeSize, const Card *comm, GameMode mode);
double    monteCarloWinRate(const GameState *gs, int seat, int trials);
BotAction zottyDecide(int callAmount);
BotAction anitaDecide(const GameState *gs, int seat, int callAmount);
BotAction aldrichDecide(const GameState *gs, int seat, int callAmount);
BotAction antsyDecide(const GameState *gs, int seat);

bool botSeeded;

//returns how many community cards are currently revealed based on the phase
int communityCount(const GameState *gs)
{
    switch (gs->phase)
    {
        case FLOP:     return 3;
        case TURN:     return 4;
        case RIVER:    return 5;
        case SHOWDOWN: return 5;
        default:       return 0;
    }
}

//evaluates the bot's best available hand - mirrors determine_winner hand eval logic
HandScore evalBotHand(const GameState *gs, int seat)
{
    const Player *p;
    int           numComm;
    Card          pool[12];
    int           poolSize;
    int           i;
    int           h1;
    int           h2;
    int           c1;
    int           c2;
    int           c3;
    Card          five[5];
    HandScore     best;
    HandScore     hsPre;
    HandScore     s;
    bool          first;
    int           r0;
    int           r1;

    p        = &gs->players[seat];
    numComm  = communityCount(gs);
    poolSize = 0;
    first    = true;
    memset(&best,  0, sizeof(best));
    memset(&hsPre, 0, sizeof(hsPre));

    switch (gs->game_mode)
    {
        case SEVENSTUD:
            return BestHand((Card *)p->hand, p->hand_size, gs->game_mode);

        case OMAHA:
            //not enough cards yet for the mandatory 2 hole + 3 community rule
            if (numComm < 3 || p->hand_size < 2)
            {
                r0 = (p->hand[0].rank == 1) ? 14 : p->hand[0].rank;
                r1 = (p->hand[1].rank == 1) ? 14 : p->hand[1].rank;
                if (r0 == r1)
                {
                    hsPre.v[0] = PAIR;
                    hsPre.v[1] = r0;
                    return hsPre;
                }
                hsPre.v[0] = HIGH_CARD;
                hsPre.v[1] = r0;
                if (r1 > hsPre.v[1])
                {
                    hsPre.v[1] = r1;
                }
                return hsPre;
            }
            for (h1 = 0; h1 < p->hand_size - 1; h1++)
            {
                for (h2 = h1 + 1; h2 < p->hand_size; h2++)
                {
                    for (c1 = 0; c1 < numComm - 2; c1++)
                    {
                        for (c2 = c1 + 1; c2 < numComm - 1; c2++)
                        {
                            for (c3 = c2 + 1; c3 < numComm; c3++)
                            {
                                five[0] = p->hand[h1];
                                five[1] = p->hand[h2];
                                five[2] = gs->community[c1];
                                five[3] = gs->community[c2];
                                five[4] = gs->community[c3];
                                s = EvalFive(five, gs->game_mode);
                                if (first || s > best)
                                {
                                    best  = s;
                                    first = false;
                                }
                            }
                        }
                    }
                }
            }
            return best;

        default:
            break;
    }

    //Texas Hold'em / Anteater Mode: best 5 from hole cards + community cards
    for (i = 0; i < p->hand_size; i++)
    {
        pool[poolSize++] = p->hand[i];
    }
    for (i = 0; i < numComm; i++)
    {
        pool[poolSize++] = gs->community[i];
    }

    //preflop: not enough cards for best_hand yet, do simple pocket pair check
    if (poolSize < 5)
    {
        r0 = (p->hand[0].rank == 1) ? 14 : p->hand[0].rank;
        r1 = (p->hand[1].rank == 1) ? 14 : p->hand[1].rank;
        if (r0 == r1)
        {
            hsPre.v[0] = PAIR;
            hsPre.v[1] = r0;
            return hsPre;
        }
        hsPre.v[0] = HIGH_CARD;
        hsPre.v[1] = r0;
        if (r1 > hsPre.v[1])
        {
            hsPre.v[1] = r1;
        }
        return hsPre;
    }

    return BestHand(pool, poolSize, gs->game_mode);
}

/*------- Monte Carlo Engine (used by Aldrich) -------*/

//Fisher-Yates shuffle on a card array of length n
void shuffleCards(Card *deck, int n)
{
    int  i;
    int  j;
    Card tmp;

    for (i = n - 1; i > 0; i--)
    {
        j       = rand() % (i + 1);
        tmp     = deck[i];
        deck[i] = deck[j];
        deck[j] = tmp;
    }
}

//fills out[] with every card not yet seen (not in bot's hole or visible community)
int buildRemainingDeck(const GameState *gs, int seat, Card *out)
{
    const Player *p;
    int           numComm;
    int           count;
    int           s;
    int           r;
    int           maxRank;
    int           maxSuit;
    int           i;
    bool          known;

    p       = &gs->players[seat];
    numComm = communityCount(gs);
    count   = 0;
    maxSuit = (gs->game_mode == ANTEATER_MODE) ? 5 : 4;

    for (s = 0; s < maxSuit; s++)
    {
        maxRank = (s == ANTEATER) ? 15 : 13;
        for (r = 1; r <= maxRank; r++)
        {
            known = false;
            for (i = 0; i < p->hand_size && !known; i++)
            {
                if (p->hand[i].suit == s && p->hand[i].rank == r)
                {
                    known = true;
                }
            }
            for (i = 0; i < numComm && !known; i++)
            {
                if (gs->community[i].suit == s && gs->community[i].rank == r)
                {
                    known = true;
                }
            }
            if (!known)
            {
                out[count].suit = s;
                out[count].rank = r;
                count++;
            }
        }
    }
    return count;
}

//evaluates best hand from hole cards against a fully simulated 5-card community board
HandScore evalWithSim(const Card *hole, int holeSize, const Card *comm, GameMode mode)
{
    Card      pool[12];
    int       poolSize;
    HandScore best;
    HandScore s;
    Card      five[5];
    bool      first;
    int       i;
    int       h1;
    int       h2;
    int       c1;
    int       c2;
    int       c3;

    memset(&best, 0, sizeof(best));
    poolSize = 0;
    first    = true;

    if (mode == SEVENSTUD)
    {
        return BestHand((Card *)hole, holeSize, mode);
    }

    if (mode == OMAHA)
    {
        for (h1 = 0; h1 < holeSize - 1; h1++)
        {
            for (h2 = h1 + 1; h2 < holeSize; h2++)
            {
                for (c1 = 0; c1 < 3; c1++)
                {
                    for (c2 = c1 + 1; c2 < 4; c2++)
                    {
                        for (c3 = c2 + 1; c3 < 5; c3++)
                        {
                            five[0] = hole[h1]; five[1] = hole[h2];
                            five[2] = comm[c1]; five[3] = comm[c2]; five[4] = comm[c3];
                            s = EvalFive(five, mode);
                            if (first || s > best)
                            {
                                best  = s;
                                first = false;
                            }
                        }
                    }
                }
            }
        }
        return best;
    }

    //Texas Hold'em / Anteater: best 5 from hole cards + full 5-card simulated board
    for (i = 0; i < holeSize; i++) pool[poolSize++] = hole[i];
    for (i = 0; i < 5;        i++) pool[poolSize++] = comm[i];
    return BestHand(pool, poolSize, mode);
}

//runs ALDRICH_TRIALS simulations, returns fraction of trials where bot beats all active opponents
double monteCarloWinRate(const GameState *gs, int seat, int trials)
{
    const Player *p;
    Card          remaining[67];
    Card          simComm[5];
    Card          oppHand[7];
    HandScore     botScore;
    HandScore     oppScore;
    int           remCount;
    int           numComm;
    int           holeCards;
    int           wins;
    int           i;
    int           s;
    int           h;
    int           idx;
    bool          beaten;

    p       = &gs->players[seat];
    numComm = communityCount(gs);
    wins    = 0;

    switch (gs->game_mode)
    {
        case OMAHA:     holeCards = 4; break;
        case SEVENSTUD: holeCards = 7; break;
        default:        holeCards = 2; break;
    }

    for (i = 0; i < trials; i++)
    {
        remCount = buildRemainingDeck(gs, seat, remaining);
        shuffleCards(remaining, remCount);
        idx = 0;

        //copy known community, fill missing board slots from shuffled unknowns
        for (s = 0; s < 5; s++)
        {
            simComm[s] = gs->community[s];
        }
        if (gs->game_mode != SEVENSTUD)
        {
            for (s = numComm; s < 5; s++)
            {
                simComm[s] = remaining[idx++];
            }
        }

        botScore = evalWithSim(p->hand, p->hand_size, simComm, gs->game_mode);

        beaten = false;
        for (s = 0; s < MAX_PLAYERS && !beaten; s++)
        {
            if (s == seat)                 continue;
            if (!gs->players[s].connected) continue;
            if (gs->players[s].folded)     continue;

            for (h = 0; h < holeCards; h++)
            {
                oppHand[h] = remaining[idx++];
            }

            oppScore = evalWithSim(oppHand, holeCards, simComm, gs->game_mode);

            if (oppScore > botScore)
            {
                beaten = true;
            }
        }

        if (!beaten)
        {
            wins++;
        }
    }

    return (double)wins / (double)trials;
}

/*------- Bot Personalities -------*/

// returns the raise option closest to target without exceeding playerPoints
static int potSizedRaise(int target, int playerPoints)
{
    int best;
    int i;

    if (target <= 0)  return RAISE_OPTIONS[0];
    if (target >= playerPoints) return playerPoints;

    best = RAISE_OPTIONS[0];
    for (i = 0; i < RAISE_COUNT; i++)
    {
        if (RAISE_OPTIONS[i] <= target && RAISE_OPTIONS[i] > best)
            best = RAISE_OPTIONS[i];
    }
    if (best > playerPoints) best = playerPoints;
    return best;
}

//Zotty (The Chaos): random action each turn with no hand evaluation
BotAction zottyDecide(int callAmount)
{
    BotAction action;

    action.amount = 0;

    switch (rand() % 3)
    {
        case 0:
            // never throw away a free check — convert fold to check when no bet pending
            action.type = (callAmount == 0) ? BOT_ACTION_CHECK : BOT_ACTION_FOLD;
            return action;
        case 1:
            action.type = (callAmount == 0) ? BOT_ACTION_CHECK : BOT_ACTION_CALL;
            return action;
        default:
            action.type   = BOT_ACTION_RAISE;
            action.amount = RAISE_OPTIONS[rand() % RAISE_COUNT];
            return action;
    }
}

//rough equity estimates per hand rank — Anita uses these instead of Monte Carlo
static const double ANITA_EQUITY[14] = {
    0.20, //HIGH_CARD
    0.55, //PAIR
    0.70, //TWO_PAIR
    0.80, //THREE_OF_A_KIND
    0.85, //STRAIGHT
    0.85, //FLUSH
    0.88, //ANTEATER_FLUSH
    0.90, //FULL_HOUSE
    0.95, //FOUR_OF_A_KIND
    0.97, //STRAIGHT_FLUSH
    0.98, //ANTEATER_STRAIGHT_FLUSH
    0.99, //ROYAL_FLUSH
    1.00, //ANTEATER_ROYAL_FLUSH
    1.00  //HAND_67
};

//Anita (The Strategist): hand rank + pot odds — smarter than Zotty, no Monte Carlo
BotAction anitaDecide(const GameState *gs, int seat, int callAmount)
{
    BotAction action;
    HandScore score;
    HandRank  rank;
    double    handEquity;
    double    potOdds;
    int       chips;

    score  = evalBotHand(gs, seat);
    rank   = (HandRank)score.v[0];
    chips  = gs->players[seat].points;

    action.amount = 0;
    action.type   = BOT_ACTION_FOLD;

    // high card: fold vs any bet, check for free
    if (rank < PAIR)
    {
        if (callAmount == 0) action.type = BOT_ACTION_CHECK;
        return action;
    }

    // for pair and above: check if pot odds make the call profitable
    potOdds = (callAmount > 0 && gs->pot + callAmount > 0)
              ? (double)callAmount / (double)(gs->pot + callAmount)
              : 0.0;

    handEquity = ANITA_EQUITY[rank];

    if (handEquity < potOdds)
    {
        // not enough equity to call — check for free, fold vs bet
        if (callAmount == 0) action.type = BOT_ACTION_CHECK;
        return action;
    }

    if (rank <= PAIR)
    {
        action.type = (callAmount == 0) ? BOT_ACTION_CHECK : BOT_ACTION_CALL;
        return action;
    }
    if (rank <= TWO_PAIR)
    {
        // small bet: ~1/3 pot
        action.type   = BOT_ACTION_RAISE;
        action.amount = potSizedRaise(gs->pot / 3, chips);
        return action;
    }
    if (rank <= STRAIGHT)
    {
        // medium bet: ~1/2 pot
        action.type   = BOT_ACTION_RAISE;
        action.amount = potSizedRaise(gs->pot / 2, chips);
        return action;
    }
    if (rank <= FOUR_OF_A_KIND)
    {
        // strong bet: ~3/4 pot
        action.type   = BOT_ACTION_RAISE;
        action.amount = potSizedRaise(gs->pot * 3 / 4, chips);
        return action;
    }
    // straight flush and above: full pot bet
    action.type   = BOT_ACTION_RAISE;
    action.amount = potSizedRaise(gs->pot, chips);
    return action;
}

//Aldrich (The Expert): Monte Carlo equity vs pot odds — never calls without justification
BotAction aldrichDecide(const GameState *gs, int seat, int callAmount)
{
    BotAction action;
    double    winRate;
    double    potOdds;
    double    threshold;
    int       chips;
    int       pot;

    winRate = monteCarloWinRate(gs, seat, ALDRICH_TRIALS);
    chips   = gs->players[seat].points;
    pot     = gs->pot;

    //pot odds: minimum equity needed to break even on the call
    potOdds = (callAmount > 0 && pot + callAmount > 0)
              ? (double)callAmount / (double)(pot + callAmount)
              : 0.0;

    //Aldrich won't risk calling with below 25% equity regardless of pot odds
    threshold = (potOdds > 0.25) ? potOdds : 0.25;

    action.amount = 0;
    action.type   = BOT_ACTION_FOLD;

    if (winRate < threshold)
    {
        if (callAmount == 0)
        {
            // always take a free check rather than fold
            action.type = BOT_ACTION_CHECK;
            return action;
        }
        //bluff raise 20% of the time to stay unpredictable
        if (rand() % 5 == 0)
        {
            action.type   = BOT_ACTION_RAISE;
            action.amount = RAISE_OPTIONS[rand() % RAISE_COUNT];
        }
        return action;
    }
    if (winRate < threshold + 0.15)
    {
        action.type = (callAmount == 0) ? BOT_ACTION_CHECK : BOT_ACTION_CALL;
        return action;
    }
    if (winRate < 0.65)
    {
        // thin value: ~1/2 pot
        action.type   = BOT_ACTION_RAISE;
        action.amount = potSizedRaise(pot / 2, chips);
        return action;
    }
    if (winRate < 0.80)
    {
        // strong hand: ~3/4 pot
        action.type   = BOT_ACTION_RAISE;
        action.amount = potSizedRaise(pot * 3 / 4, chips);
        return action;
    }
    //all-in only at 80%+ equity
    action.type   = BOT_ACTION_RAISE;
    action.amount = chips;
    return action;
}

//Antsy (The Gambler): goes all-in every turn, no card evaluation whatsoever
BotAction antsyDecide(const GameState *gs, int seat)
{
    BotAction action;

    action.type   = BOT_ACTION_RAISE;
    action.amount = gs->players[seat].points;
    return action;
}

/*---------------------------------*/

BotAction BotDecide(BotProfile profile, const GameState *gs, int seat, int callAmount)
{
    if (!botSeeded)
    {
        srand((unsigned int)time(NULL));
        botSeeded = true;
    }

    BotAction action;
    switch (profile)
    {
        case BOT_ZOTTY:   action = zottyDecide(callAmount);          break;
        case BOT_ANITA:   action = anitaDecide(gs, seat, callAmount); break;
        case BOT_ALDRICH: action = aldrichDecide(gs, seat, callAmount); break;
        case BOT_ANTSY:   action = antsyDecide(gs, seat);            break;
        default:          action = zottyDecide(callAmount);           break;
    }

    // Before the river, don't fold unless the call exceeds 2/3 of the bot's stack.
    // Bots should see more cards before giving up — only large all-in pressure justifies an early fold.
    if (action.type == BOT_ACTION_FOLD &&
        gs->phase != RIVER && gs->phase != SHOWDOWN)
    {
        int chips = gs->players[seat].points;
        bool hugeBet = (callAmount > 0 && chips > 0 && callAmount > chips * 2 / 3);
        if (!hugeBet)
        {
            action.type   = (callAmount == 0) ? BOT_ACTION_CHECK : BOT_ACTION_CALL;
            action.amount = 0;
        }
    }

    return action;
}
