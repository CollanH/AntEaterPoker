// bot.cpp — Four bot personalities and the Monte Carlo engine they share.
// Exported via bot.h. Depends on game.h (EvalFive, BestHand, HandRank enum).
// Called exclusively by poker_server.cpp pollTick() for bot auto-play,
// and by poker_server.cpp broadcastEquityIfEnabled() for win equity display.

#include "bot.h"
#include <cstdlib>
#include <cstring>
#include <ctime>

//valid raise amounts matching the GUI raise buttons per the user manual
#define RAISE_COUNT      6
#define ALDRICH_TRIALS   500
#define ANITA_MAX_RAISE  100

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

// Returns number of visible community cards for the current phase.
// Used by evalBotHand, buildRemainingDeck, and monteCarloWinRate to know
// how many board cards to include in any evaluation or simulation.
int communityCount(const GameState *gs)
{
    switch (gs->phase)
    {
        case FLOP:     
            return 3;
        case TURN:     
            return 4;
        case RIVER:    
            return 5;
        case SHOWDOWN: 
            return 5;
        default:       
            return 0;
    }
}

// Evaluates the best hand the bot can currently make from its visible cards.
// Mirrors DetermineWinner's per-player logic but works mid-game (not just showdown).
// At preflop (<5 total cards): returns PAIR for pocket pair, HIGH_CARD otherwise.
// For OMAHA with <3 community cards: same preflop fallback (can't evaluate legally yet).
// Called only by anitaDecide to get hand rank for table-lookup equity.
HandScore evalBotHand(const GameState *gs, int seat)
{
    const Player *player;
    HandScore     bestScore;
    HandScore     preflopScore;
    HandScore     currentScore;
    Card          cardPool[12];
    Card          fiveCard[5];
    int           numCommunity;
    int           cardPoolSize;
    int           holeRank0;
    int           holeRank1;
    int           holeIdx1;
    int           holeIdx2;
    int           commIdx1;
    int           commIdx2;
    int           commIdx3;
    int           i;
    bool          foundFirst;

    player       = &gs->players[seat];
    numCommunity = communityCount(gs);
    cardPoolSize = 0;
    foundFirst   = false;
    memset(&bestScore,    0, sizeof(bestScore));
    memset(&preflopScore, 0, sizeof(preflopScore));

    switch (gs->game_mode)
    {
        case SEVENSTUD:
            return BestHand((Card *)player->hand, player->hand_size, gs->game_mode);

        case OMAHA:
            // Omaha requires exactly 2 hole + 3 community — can't evaluate until flop is out
            if (numCommunity < 3 || player->hand_size < 2)
            {
                holeRank0 = (player->hand[0].rank == 1) ? 14 : player->hand[0].rank;
                holeRank1 = (player->hand[1].rank == 1) ? 14 : player->hand[1].rank;
                if (holeRank0 == holeRank1)
                {
                    preflopScore.v[0] = PAIR;
                    preflopScore.v[1] = holeRank0;
                    return preflopScore;
                }
                preflopScore.v[0] = HIGH_CARD;
                preflopScore.v[1] = (holeRank1 > holeRank0) ? holeRank1 : holeRank0;
                return preflopScore;
            }
            for (holeIdx1 = 0; holeIdx1 < player->hand_size - 1; holeIdx1++)
            {
                for (holeIdx2 = holeIdx1 + 1; holeIdx2 < player->hand_size; holeIdx2++)
                {
                    for (commIdx1 = 0; commIdx1 < numCommunity - 2; commIdx1++)
                    {
                        for (commIdx2 = commIdx1 + 1; commIdx2 < numCommunity - 1; commIdx2++)
                        {
                            for (commIdx3 = commIdx2 + 1; commIdx3 < numCommunity; commIdx3++)
                            {
                                fiveCard[0] = player->hand[holeIdx1];
                                fiveCard[1] = player->hand[holeIdx2];
                                fiveCard[2] = gs->community[commIdx1];
                                fiveCard[3] = gs->community[commIdx2];
                                fiveCard[4] = gs->community[commIdx3];
                                currentScore = EvalFive(fiveCard, gs->game_mode);
                                if (!foundFirst || currentScore > bestScore)
                                {
                                    bestScore  = currentScore;
                                    foundFirst = true;
                                }
                            }
                        }
                    }
                }
            }
            return bestScore;

        default:
            break;
    }

    // Texas Hold'em / Anteater: pool all visible cards then find best 5
    for (i = 0; i < player->hand_size; i++)
    {
        cardPool[cardPoolSize++] = player->hand[i];
    }
    for (i = 0; i < numCommunity; i++)
    {
        cardPool[cardPoolSize++] = gs->community[i];
    }

    // preflop only has 2 cards — not enough for BestHand, so check for pocket pair only
    if (cardPoolSize < 5)
    {
        holeRank0 = (player->hand[0].rank == 1) ? 14 : player->hand[0].rank;
        holeRank1 = (player->hand[1].rank == 1) ? 14 : player->hand[1].rank;
        if (holeRank0 == holeRank1)
        {
            preflopScore.v[0] = PAIR;
            preflopScore.v[1] = holeRank0;
            return preflopScore;
        }
        preflopScore.v[0] = HIGH_CARD;
        preflopScore.v[1] = (holeRank1 > holeRank0) ? holeRank1 : holeRank0;
        return preflopScore;
    }

    return BestHand(cardPool, cardPoolSize, gs->game_mode);
}

/*------- Monte Carlo Engine (used by Aldrich) -------*/

// Fisher-Yates in-place shuffle. Called by monteCarloWinRate before each trial
// to randomize the unseen deck so opponent hole cards are dealt randomly.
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

// Builds the pool of cards the bot hasn't seen: excludes its own hole cards and
// all visible community cards. Handles ANTEATER_MODE (67-card deck with jokers).
// Returns count of remaining cards written into out[].
// Called once per Monte Carlo trial by monteCarloWinRate.
int buildRemainingDeck(const GameState *gs, int seat, Card *out)
{
    const Player *p;        // the bot player at this seat
    int           numComm;  // number of visible community cards right now
    int           count;    // how many unknown cards have been added to out[] so far
    int           s;        // current suit being checked (loop index)
    int           r;        // current rank being checked (loop index)
    int           maxRank;  // highest rank for this suit (13 normal, 15 for Anteater suit)
    int           maxSuit;  // number of suits to loop over (4 normal, 5 in Anteater mode)
    int           i;        // inner loop index for checking known cards
    bool          known;    // true if this card is already visible to the bot

    p       = &gs->players[seat];
    numComm = communityCount(gs);
    count   = 0;
    // Anteater mode has a 5th suit; standard modes only have 4
    maxSuit = (gs->game_mode == ANTEATER_MODE) ? 5 : 4;

    // loop every card in the entire deck by suit and rank
    for (s = 0; s < maxSuit; s++)
    {
        // Anteater suit has 15 cards (ranks 1-13 + joker at 14 + rank 15)
        // all other suits have 13 cards (ranks 1-13)
        maxRank = (s == ANTEATER) ? 15 : 13;
        for (r = 1; r <= maxRank; r++)
        {
            known = false;

            // check if this card is one of the bot's own hole cards
            for (i = 0; i < p->hand_size && !known; i++)
            {
                if (p->hand[i].suit == s && p->hand[i].rank == r)
                    known = true;
            }

            // check if this card is already face-up on the community board
            for (i = 0; i < numComm && !known; i++)
            {
                if (gs->community[i].suit == s && gs->community[i].rank == r)
                    known = true;
            }

            // card is unknown — could be in an opponent's hand or still in the deck
            // add it to the remaining pool for Monte Carlo simulation
            if (!known)
            {
                out[count].suit = s;
                out[count].rank = r;
                count++;
            }
        }
    }
    return count;  // total number of unknown cards written into out[]
}

// Evaluates best hand from given hole cards against a fully simulated 5-card board.
// Dispatches to the correct logic per mode: SEVENSTUD uses only hole cards,
// OMAHA applies the 2-hole + 3-community rule, Texas/Anteater pools all cards.
// Used by monteCarloWinRate to score both the bot's hand and simulated opponent hands.
HandScore evalWithSim(const Card *hole, int holeSize, const Card *comm, GameMode mode)
{
    Card      pool[12]; // combined hole + community cards for Texas/Anteater evaluation
    int       poolSize; // how many cards are in pool[]
    HandScore best;     // best HandScore found across all combinations
    HandScore s;        // score for the current combination being tested
    Card      five[5];  // one 5-card hand assembled for Omaha combo evaluation
    bool      first;    // true until at least one combination has been scored
    int       i;        // general loop counter for filling pool[]
    int       h1;       // index of first hole card (Omaha 2+3 rule)
    int       h2;       // index of second hole card (Omaha 2+3 rule)
    int       c1;       // index of first community card (Omaha 2+3 rule)
    int       c2;       // index of second community card (Omaha 2+3 rule)
    int       c3;       // index of third community card (Omaha 2+3 rule)

    memset(&best, 0, sizeof(best));
    poolSize = 0;
    first    = true;

    // 7-Stud has no community cards — evaluate best 5 from hole cards only
    if (mode == SEVENSTUD)
    {
        return BestHand((Card *)hole, holeSize, mode);
    }

    // Omaha: must use exactly 2 hole + 3 community — same 2+3 loop as DetermineWinner
    // comm is always the full 5-card simulated board passed in by monteCarloWinRate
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
                            // assemble exactly 2 hole + 3 community into five[]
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

    // Texas Hold'em / Anteater: combine hole cards + full 5-card simulated board into pool[]
    // then let BestHand try all C(n,5) combinations and return the best score
    for (i = 0; i < holeSize; i++) pool[poolSize++] = hole[i];  // add hole cards
    for (i = 0; i < 5;        i++) pool[poolSize++] = comm[i];  // add simulated board
    return BestHand(pool, poolSize, mode);
}

// Monte Carlo win-rate estimator. Runs `trials` simulations:
// each trial shuffles the unseen deck, fills missing community cards, deals random
// hole cards to each active opponent, then compares hands. Returns wins/trials (0.0-1.0).
// Called by aldrichDecide (500 trials per decision) and by poker_server.cpp
// broadcastEquityIfEnabled (budget split across active human seats, min 100 each).
// Example with bot holding A♠ K♠, flop = Q♠ J♠ 10♥, one opponent, 3 trials:
//
// Trial 1:
//   remaining = [all 47 unseen cards] shuffled randomly
//   simComm   = [Q♠, J♠, 10♥, 2♦, 7♣]   (flop known, turn+river drawn from remaining)
//   botScore  = evalWithSim(A♠ K♠, simComm) = ROYAL_FLUSH
//   oppHand   = next 2 cards from remaining (e.g. 3♥ 5♦)
//   oppScore  = evalWithSim(3♥ 5♦, simComm) = STRAIGHT
//   oppScore > botScore? NO → beaten=false → wins++   (wins=1)
//
// Trial 2:
//   remaining shuffled again (different random order)
//   simComm   = [Q♠, J♠, 10♥, 9♠, 8♠]   (different turn+river this time)
//   botScore  = STRAIGHT_FLUSH (A-high)
//   oppHand   = 9♥ 9♦ (random from remaining)
//   oppScore  = FULL_HOUSE (nines full)
//   oppScore > botScore? NO → wins++   (wins=2)
//
// Trial 3:
//   simComm   = [Q♠, J♠, 10♥, K♦, K♣]
//   botScore  = TWO_PAIR (Aces and Kings)  — royal flush not possible this board
//   oppHand   = Q♥ Q♦
//   oppScore  = FULL_HOUSE (queens full of kings)
//   oppScore > botScore? YES → beaten=true → no win   (wins stays 2)
//
// Result: 2/3 = 0.667 win rate
double monteCarloWinRate(const GameState *gs, int seat, int trials)
{
    const Player *p;          // the bot player at this seat
    Card          remaining[67]; // all cards the bot hasn't seen (built fresh each trial)
    Card          simComm[5];    // simulated 5-card board: known cards + randomly drawn rest
    Card          oppHand[7];    // randomly assigned hole cards for one opponent this trial
    HandScore     botScore;      // bot's best hand score against the simulated board
    HandScore     oppScore;      // one opponent's best hand score against the same board
    int           remCount;      // how many unknown cards are in remaining[]
    int           numComm;       // number of community cards already visible (0,3,4,5)
    int           holeCards;     // how many hole cards each opponent gets (2,4,7 by mode)
    int           wins;          // number of trials where bot was not beaten by anyone
    int           i;             // trial loop counter
    int           s;             // seat loop counter (also used for simComm fill loop)
    int           h;             // hole card loop counter when dealing to opponent
    int           idx;           // next position to read from remaining[] this trial
    bool          beaten;        // true if any opponent beat the bot this trial

    p       = &gs->players[seat];
    numComm = communityCount(gs);
    wins    = 0;

    // how many hole cards to deal to each simulated opponent
    switch (gs->game_mode)
    {
        case OMAHA:     holeCards = 4; break;
        case SEVENSTUD: holeCards = 7; break;
        default:        holeCards = 2; break;
    }

    // run `trials` independent simulations (Aldrich uses 500)
    for (i = 0; i < trials; i++)
    {
        // build the pool of unseen cards and shuffle it randomly
        // this gives a different random order every trial
        remCount = buildRemainingDeck(gs, seat, remaining);
        shuffleCards(remaining, remCount);
        idx = 0;  // start reading from the front of the shuffled remaining[] pool

        // build simComm: copy the real known community cards first
        // then fill any missing slots (turn/river not yet dealt) from remaining[]
        for (s = 0; s < 5; s++)
        {
            simComm[s] = gs->community[s];  // copy known board cards
        }
        if (gs->game_mode != SEVENSTUD)
        {
            for (s = numComm; s < 5; s++)
            {
                simComm[s] = remaining[idx++];  // draw unknown turn/river from shuffled pool
            }
        }

        // evaluate the bot's best hand against the simulated board
        botScore = evalWithSim(p->hand, p->hand_size, simComm, gs->game_mode);

        // deal random hole cards to each active opponent and check if they beat the bot
        beaten = false;
        for (s = 0; s < MAX_PLAYERS && !beaten; s++)
        {
            if (s == seat)                 continue;  // skip the bot's own seat
            if (!gs->players[s].connected) continue;  // skip empty seats
            if (gs->players[s].folded)     continue;  // skip folded players

            // deal this opponent holeCards from the remaining shuffled pool
            for (h = 0; h < holeCards; h++)
            {
                oppHand[h] = remaining[idx++];  // next unseen card goes to opponent
            }

            // evaluate opponent's best hand against the same simulated board
            oppScore = evalWithSim(oppHand, holeCards, simComm, gs->game_mode);

            // if any opponent beats the bot, this trial is a loss — stop checking
            if (oppScore > botScore)
            {
                beaten = true;
            }
        }

        // bot won this trial if nobody beat it
        if (!beaten)
        {
            wins++;
        }
    }

    // return win rate as a fraction 0.0 to 1.0
    // e.g. 400 wins out of 500 trials = 0.80 = 80% chance of winning
    return (double)wins / (double)trials;
}

/*------- Bot Personalities -------*/

// returns the raise option closest to target without exceeding playerPoints
static int potSizedRaise(int target, int playerPoints)
{
    int best;
    int i;

    if (target <= 0) return RAISE_OPTIONS[0];

    best = RAISE_OPTIONS[0];
    for (i = 0; i < RAISE_COUNT; i++)
    {
        if (RAISE_OPTIONS[i] <= target && RAISE_OPTIONS[i] <= playerPoints && RAISE_OPTIONS[i] > best)
            best = RAISE_OPTIONS[i];
    }
    return best;
}

// Zotty (The Chaos): picks a random action with no card evaluation.
// 1/3 fold (or check if free), 1/3 call (or check if free), 1/3 raise random amount.
// Never folds or calls when the action is free — always converts to CHECK.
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

// Anita (The Strategist): uses evalBotHand + a hardcoded ANITA_EQUITY table.
// Folds high card vs any bet. Won't call bets > 100 (ANITA_MAX_RAISE) without a
// straight flush or better. For pair and above, compares hand equity against pot odds.
// Raise size scales with hand strength (1/3 pot for two pair, 1/2 for straight, etc.).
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

    // big bet (all-in or above her raise cap): only stay in with a straight flush or better
    if (callAmount > ANITA_MAX_RAISE && rank < STRAIGHT_FLUSH)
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
        action.type   = BOT_ACTION_RAISE;
        action.amount = potSizedRaise(gs->pot / 3, chips);
        if (action.amount > ANITA_MAX_RAISE) action.amount = ANITA_MAX_RAISE;
        return action;
    }
    if (rank <= STRAIGHT)
    {
        action.type   = BOT_ACTION_RAISE;
        action.amount = potSizedRaise(gs->pot / 2, chips);
        if (action.amount > ANITA_MAX_RAISE) action.amount = ANITA_MAX_RAISE;
        return action;
    }
    if (rank <= FOUR_OF_A_KIND)
    {
        action.type   = BOT_ACTION_RAISE;
        action.amount = potSizedRaise(gs->pot * 3 / 4, chips);
        if (action.amount > ANITA_MAX_RAISE) action.amount = ANITA_MAX_RAISE;
        return action;
    }
    // straight flush and above: bet up to her cap, call any bet including all-in
    action.type   = BOT_ACTION_RAISE;
    action.amount = potSizedRaise(gs->pot, chips);
    if (action.amount > ANITA_MAX_RAISE) action.amount = ANITA_MAX_RAISE;
    return action;
}

// Aldrich (The Expert): runs 500 Monte Carlo trials to get a real simulated win rate,
// then compares against pot odds + a per-street minimum threshold.
// Tightens on early streets (preflop min 40%, flop 35%, turn 30%) and caps raise
// sizes per street to avoid over-committing when board info is limited.
// River-only: 20% bluff chance into small bets when equity is too low to call.
BotAction aldrichDecide(const GameState *gs, int seat, int callAmount)
{
    BotAction action;
    double    winRate;       // simulated win probability 0.0-1.0 from 500 Monte Carlo trials
    double    potOdds;       // minimum equity needed to break even on a call
                             // = callAmount / (pot + callAmount)
                             // e.g. call=10 into pot=30 → 10/40 = 0.25 (need 25% to profit)
    double    minThreshold;  // per-street equity floor — tighter early when board is unknown
    double    threshold;     // final decision threshold = max(potOdds, minThreshold)
    int       streetCap;     // maximum raise amount allowed this street (0 = uncapped)
    int       chips;         // how many chips the bot has
    int       pot;           // current pot size

    // run 500 simulations to get the bot's real win probability this hand
    winRate = monteCarloWinRate(gs, seat, ALDRICH_TRIALS);
    chips   = gs->players[seat].points;
    pot     = gs->pot;

    // per-street thresholds and raise caps:
    // early streets get tighter minimums because Monte Carlo has less board info
    // raise caps prevent over-committing chips before the board is fully revealed
    // example: preflop with 40% threshold — need at least 40% win rate just to stay in
    switch (gs->phase)
    {
        case PREFLOP:
            minThreshold = 0.40;  // need 40% win rate minimum preflop
            streetCap    = 25;    // max raise = 25 chips preflop
            break;
        case FLOP:
            minThreshold = 0.35;  // need 35% win rate minimum on flop
            streetCap    = 50;    // max raise = 50 chips on flop
            break;
        case TURN:
            minThreshold = 0.30;  // need 30% win rate minimum on turn
            streetCap    = 100;   // max raise = 100 chips on turn
            break;
        default:                  // RIVER / SHOWDOWN
            minThreshold = 0.25;  // need 25% win rate minimum on river
            streetCap    = 0;     // uncapped on river — can raise any amount
            break;
    }

    // pot odds = what fraction of the total pot this call represents
    // if winRate > potOdds the call is mathematically profitable
    potOdds = (callAmount > 0 && pot + callAmount > 0)
              ? (double)callAmount / (double)(pot + callAmount)
              : 0.0;

    // use whichever is higher: the pot odds requirement or the street minimum
    // this prevents calling when pot odds are good but the hand is still too weak
    threshold = (potOdds > minThreshold) ? potOdds : minThreshold;

    action.amount = 0;
    action.type   = BOT_ACTION_FOLD;  // default to fold, override below if equity is sufficient

    // --- winRate below threshold: hand too weak to continue ---
    if (winRate < threshold)
    {
        if (callAmount == 0)
        {
            // free action — never fold for free, just check
            action.type = BOT_ACTION_CHECK;
            return action;
        }
        // 20% bluff chance on river into small bets only
        // a river bluff is believable; bluffing preflop just burns chips
        if (gs->phase == RIVER && callAmount <= 50 && rand() % 5 == 0)
        {
            action.type   = BOT_ACTION_RAISE;
            action.amount = 50;
        }
        return action;  // fold (or bluff raise above)
    }

    // --- winRate in threshold to threshold+15%: marginal hand — call or check ---
    // example: threshold=0.40, winRate=0.48 → just call, not strong enough to raise
    if (winRate < threshold + 0.15)
    {
        action.type = (callAmount == 0) ? BOT_ACTION_CHECK : BOT_ACTION_CALL;
        return action;
    }

    // --- winRate 65% or below: decent hand — half-pot raise ---
    // example: winRate=0.60, pot=100 → raise 50
    if (winRate < 0.65)
    {
        action.type   = BOT_ACTION_RAISE;
        action.amount = potSizedRaise(pot / 2, chips);
        if (streetCap > 0 && action.amount > streetCap) action.amount = streetCap;
        return action;
    }

    // --- winRate 65-80%: strong hand — 3/4 pot raise ---
    // example: winRate=0.72, pot=100 → raise 75
    if (winRate < 0.80)
    {
        action.type   = BOT_ACTION_RAISE;
        action.amount = potSizedRaise(pot * 3 / 4, chips);
        if (streetCap > 0 && action.amount > streetCap) action.amount = streetCap;
        return action;
    }

    // --- winRate 80%+: monster hand — full pot raise ---
    // if short-stacked (chips <= 2x the call) just go all-in instead
    // example: winRate=0.95, pot=100 → raise 100; if chips=15 and call=10 → all-in
    action.type   = BOT_ACTION_RAISE;
    action.amount = (chips <= callAmount * 2) ? chips : potSizedRaise(pot, chips);
    if (streetCap > 0 && action.amount > streetCap) action.amount = streetCap;
    return action;
}

// Antsy (The Gambler): always raises all-in. No card evaluation. Useful for stress testing.
BotAction antsyDecide(const GameState *gs, int seat)
{
    BotAction action;

    action.type   = BOT_ACTION_RAISE;
    action.amount = gs->players[seat].points;
    return action;
}

/*---------------------------------*/

// Public entry point. Seeds rand() once, dispatches to the correct personality,
// then applies the fold guard: converts early-street folds to check/call unless
// the bet exceeds 2/3 of the bot's stack (a "huge bet" that justifies early exit).
// Called by poker_server.cpp pollTick() on every bot turn.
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
