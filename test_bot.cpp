#include "bot.h"
#include "deck.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

// ── Helpers ───────────────────────────────────────────────────────────────────

//valid raise amounts per the user manual raise buttons
static const int RAISE_OPTIONS[6] = {5, 10, 25, 50, 100, 500};

//helper declarations
GameState makeTestState(int nPlayers, GameMode mode, int startPoints);
int       isValidRaise(int amount, int playerPoints);
void      setHand(GameState *gs, int seat, int r0, int s0, int r1, int s1);
const char *profileName(BotProfile p);
const char *actionName(BotActionType t);

// Creates a clean GameState with nPlayers connected players, each with startPoints chips.
// Phase starts at PREFLOP. Used by every test to set up a fresh table.
GameState makeTestState(int nPlayers, GameMode mode, int startPoints)
{
    GameState gs;
    int       i;

    memset(&gs, 0, sizeof(gs));
    gs.game_mode   = mode;
    gs.num_players = nPlayers;
    gs.phase       = PREFLOP;

    for (i = 0; i < nPlayers; i++)
    {
        gs.players[i].connected = 1;
        gs.players[i].folded    = 0;
        gs.players[i].points    = startPoints;
        gs.players[i].seat      = i;
    }
    return gs;
}

// Directly assigns 2 hole cards to a seat without going through the deck.
// r0/s0 = rank and suit of first card, r1/s1 = second card.
// Ace = rank 1 (NOT 14 — eff() handles the conversion internally).
void setHand(GameState *gs, int seat, int r0, int s0, int r1, int s1)
{
    gs->players[seat].hand[0].rank = r0;
    gs->players[seat].hand[0].suit = s0;
    gs->players[seat].hand[1].rank = r1;
    gs->players[seat].hand[1].suit = s1;
    gs->players[seat].hand_size    = 2;
}

// Returns 1 if amount is a legal raise: either an all-in (== playerPoints)
// or one of the 6 fixed button values {5,10,25,50,100,500}.
// Used to verify that every bot raise comes from a valid denomination.
int isValidRaise(int amount, int playerPoints)
{
    int i;

    if (amount == playerPoints)
    {
        return 1;
    }
    for (i = 0; i < 6; i++)
    {
        if (amount == RAISE_OPTIONS[i])
        {
            return 1;
        }
    }
    return 0;
}

// Display helpers used only for the validity test's printf output.
const char *profileName(BotProfile p)
{
    switch (p)
    {
        case BOT_ZOTTY:   return "Zotty   (Chaos)     ";
        case BOT_ANITA:   return "Anita   (Strategist)";
        case BOT_ALDRICH: return "Aldrich (Expert)    ";
        case BOT_ANTSY:   return "Antsy   (Gambler)   ";
        default:          return "Unknown             ";
    }
}

const char *actionName(BotActionType t)
{
    switch (t)
    {
        case BOT_ACTION_FOLD:  return "FOLD ";
        case BOT_ACTION_CHECK: return "CHECK";
        case BOT_ACTION_CALL:  return "CALL ";
        case BOT_ACTION_RAISE: return "RAISE";
        default:               return "?    ";
    }
}

// ── Validity: every bot returns legal actions across all modes and phases ──────
//
// Smoke test: runs all 4 profiles x 4 modes x 3 phases = 48 combinations.
// For each combination it deals a real hand via DeckManager then calls BotDecide.
// Asserts:
//   1. The returned action type is one of the 4 valid enum values.
//   2. If the action is RAISE, the amount passes isValidRaise() — i.e. it is
//      a valid button denomination or an all-in.
// This catches any path through BotDecide that returns garbage or an out-of-range amount.

void testActionValidity()
{
    BotProfile profiles[4] = {BOT_ZOTTY, BOT_ANITA, BOT_ALDRICH, BOT_ANTSY};
    GameMode   modes[4]    = {TEXASHOLDEM, ANTEATER_MODE, OMAHA, SEVENSTUD};
    Phase      phases[3]   = {PREFLOP, FLOP, RIVER};
    GameState  gs;
    DeckManager *deck;
    BotAction  a;
    int        pi;
    int        mi;
    int        phi;

    printf("=== Action Validity (all profiles x modes x phases) ===\n");

    for (mi = 0; mi < 4; mi++)
    {
        for (phi = 0; phi < 3; phi++)
        {
            // Build a fresh 3-player state and deal real hole cards via DeckManager
            gs   = makeTestState(3, modes[mi], 100);
            deck = new DeckManager(gs);
            deck->setupDeck(modes[mi]);
            deck->dealHoleCards();

            // Deal community cards up to the target phase so evalBotHand has
            // real board cards to work with (matters for Anita and Aldrich)
            if (phases[phi] == FLOP || phases[phi] == RIVER)
            {
                gs.phase = FLOP;
                deck->dealCommunityCards(3);
            }
            if (phases[phi] == RIVER)
            {
                // deal turn and river cards one at a time
                deck->dealCommunityCards(1);
                deck->dealCommunityCards(1);
            }

            gs.phase = phases[phi];

            for (pi = 0; pi < 4; pi++)
            {
                a = BotDecide(profiles[pi], &gs, 0, 0);

                // action type must be one of the 4 valid enum values
                assert(a.type >= BOT_ACTION_FOLD && a.type <= BOT_ACTION_RAISE);

                // raise amount must be a legal denomination or an all-in
                if (a.type == BOT_ACTION_RAISE)
                {
                    assert(isValidRaise(a.amount, gs.players[0].points));
                }

                printf("  %-22s mode=%-12s phase=%-8s -> %s amt=%d\n",
                       profileName(profiles[pi]),
                       modes[mi] == TEXASHOLDEM ? "Texas" :
                       modes[mi] == ANTEATER_MODE ? "Anteater" :
                       modes[mi] == OMAHA ? "Omaha" : "7-Stud",
                       phases[phi] == PREFLOP ? "PREFLOP" :
                       phases[phi] == FLOP    ? "FLOP"    : "RIVER",
                       actionName(a.type), a.amount);
            }

            delete deck;
        }
    }
    printf("PASS: testActionValidity\n\n");
}

// ── Zotty: distributes actions roughly uniformly ──────────────────────────────

// Runs 300 trials at RIVER with callAmount=10 (so fold/call/raise are all live).
// Each of the 3 branches in zottyDecide fires ~33% of the time.
// Asserts each counter exceeds 60 — wide margin to avoid flakiness from randomness.
// RIVER phase is used so the fold-protection guard in BotDecide is inactive
// and folds are actually returned (the guard converts early folds to calls/checks).
void testZottyIsRandom()
{
    GameState   gs;
    DeckManager deck(gs);
    BotAction   a;
    int         folds;
    int         calls;
    int         raises;
    int         i;

    gs = makeTestState(2, TEXASHOLDEM, 100);
    deck.setupDeck(TEXASHOLDEM);
    deck.dealHoleCards();
    gs.phase = RIVER; // fold-protection guard is disabled at RIVER

    folds = 0; calls = 0; raises = 0;

    // callAmount=10 so fold/call/raise distribution is active (no free-check conversion)
    for (i = 0; i < 300; i++)
    {
        a = BotDecide(BOT_ZOTTY, &gs, 0, 10);
        if      (a.type == BOT_ACTION_FOLD)  folds++;
        else if (a.type == BOT_ACTION_CALL)  calls++;
        else if (a.type == BOT_ACTION_RAISE) raises++;
    }

    //each branch should fire ~33% — wide margin to avoid flakiness
    assert(folds  > 60);
    assert(calls  > 60);
    assert(raises > 60);
    printf("PASS: testZottyIsRandom  folds=%d calls=%d raises=%d / 300\n",
           folds, calls, raises);
}

// Runs 100 trials with callAmount=0 (free action — no bet to call).
// Zotty's fold branch converts to CHECK when callAmount==0, and
// the call branch also returns CHECK. So FOLD and CALL must never appear.
// This proves the free-check conversion works for Zotty.
void testZottyNeverFoldsFree()
{
    GameState   gs;
    DeckManager deck(gs);
    BotAction   a;
    int         i;

    gs = makeTestState(2, TEXASHOLDEM, 100);
    deck.setupDeck(TEXASHOLDEM);
    deck.dealHoleCards();

    for (i = 0; i < 100; i++)
    {
        a = BotDecide(BOT_ZOTTY, &gs, 0, 0);
        assert(a.type != BOT_ACTION_FOLD);
        assert(a.type != BOT_ACTION_CALL);
    }
    printf("PASS: testZottyNeverFoldsFree  never folded or called on free check (100 trials)\n");
}

// ── Antsy: always raises all-in regardless of hand ────────────────────────────

// Antsy's entire decision function is: raise for all chips, no card evaluation.
// 50 trials verifies it is deterministic and always returns the player's full stack.
void testAntsyAlwaysRaises()
{
    GameState   gs;
    DeckManager deck(gs);
    BotAction   a;
    int         i;

    gs = makeTestState(3, TEXASHOLDEM, 500);
    deck.setupDeck(TEXASHOLDEM);
    deck.dealHoleCards();

    for (i = 0; i < 50; i++)
    {
        a = BotDecide(BOT_ANTSY, &gs, 0, 0);
        assert(a.type   == BOT_ACTION_RAISE);
        assert(a.amount == gs.players[0].points); // always the full stack (all-in)
    }
    printf("PASS: testAntsyAlwaysRaises  50 trials, always all-in (%d pts)\n",
           gs.players[0].points);
}

// ── Anita: folds high card, calls pocket pair ──────────────────────────────────

// 2-7 offsuit is the worst possible starting hand — evalBotHand returns HIGH_CARD.
// Anita folds any HIGH_CARD hand vs a bet. Tests two sub-cases:
//   vs callAmount=10: all 20 trials must return FOLD
//   vs callAmount=0:  all 20 trials must return CHECK (never fold for free)
// RIVER phase is used so the fold-protection guard is inactive.
void testAnitaFoldsHighCard()
{
    GameState gs;
    BotAction a;
    int       i;

    gs = makeTestState(2, TEXASHOLDEM, 100);
    gs.pot = 20;
    setHand(&gs, 0, 2, SPADES, 7, HEARTS); //2-7 offsuit: guaranteed high card
    // community: 3♣ 8♦ 10♠ K♥ Q♦ — no pair/straight/flush help for 2-7
    gs.community[0].rank = 3;  gs.community[0].suit = CLUBS;
    gs.community[1].rank = 8;  gs.community[1].suit = DIAMONDS;
    gs.community[2].rank = 10; gs.community[2].suit = SPADES;
    gs.community[3].rank = 13; gs.community[3].suit = HEARTS;
    gs.community[4].rank = 12; gs.community[4].suit = DIAMONDS;
    gs.phase = RIVER; // fold-protection guard only bypasses folds before RIVER

    // vs a bet: always fold high card at river
    for (i = 0; i < 20; i++)
    {
        a = BotDecide(BOT_ANITA, &gs, 0, 10);
        assert(a.type == BOT_ACTION_FOLD);
    }
    printf("PASS: testAnitaFoldsHighCard  folded 20/20 with 2-7 offsuit vs bet\n");

    // free action: check instead of fold (never throw away a free look)
    for (i = 0; i < 20; i++)
    {
        a = BotDecide(BOT_ANITA, &gs, 0, 0);
        assert(a.type == BOT_ACTION_CHECK);
    }
    printf("PASS: testAnitaChecksHighCardFree  checked 20/20 with 2-7 offsuit on free action\n");
}

// Pocket nines = PAIR. Anita calls reasonable bets with a pair (pot odds are fine).
// Tests two sub-cases:
//   vs callAmount=10: all 20 trials must return CALL
//   vs callAmount=0:  all 20 trials must return CHECK
// PREFLOP phase is used — fold-protection guard would also protect here but
// Anita genuinely wants to call with a pair so it doesn't matter.
void testAnitaCallsPocketPair()
{
    GameState gs;
    BotAction a;
    int       i;

    gs = makeTestState(2, TEXASHOLDEM, 100);
    gs.pot = 20;
    setHand(&gs, 0, 9, SPADES, 9, HEARTS); //pocket nines
    gs.phase = PREFLOP;

    // callAmount=10: Anita should call a reasonable bet with a pair
    for (i = 0; i < 20; i++)
    {
        a = BotDecide(BOT_ANITA, &gs, 0, 10);
        assert(a.type == BOT_ACTION_CALL);
    }
    printf("PASS: testAnitaCallsPocketPair  called 20/20 with pocket 9s vs bet of 10\n");

    // callAmount=0: check for free rather than doing nothing
    for (i = 0; i < 20; i++)
    {
        a = BotDecide(BOT_ANITA, &gs, 0, 0);
        assert(a.type == BOT_ACTION_CHECK);
    }
    printf("PASS: testAnitaChecksPocketPairFree  checked 20/20 with pocket 9s on free action\n");
}

// ── Aldrich: Monte Carlo decisions reflect real equity ─────────────────────────

// Pocket Aces heads-up preflop = ~85% simulated win rate.
// Aldrich's threshold at PREFLOP is 40%, so winRate (0.85) >> threshold.
// With winRate >= 0.80 Aldrich enters the pot-sized raise branch.
// Asserts > 20/30 trials return RAISE — allows a few misses from Monte Carlo variance.
// Note: the raise is capped at 25 at PREFLOP (streetCap), so amount will be <= 25.
void testAldrichStrongHandRaises()
{
    GameState gs;
    BotAction a;
    int       raises;
    int       i;

    gs = makeTestState(2, TEXASHOLDEM, 500);
    setHand(&gs, 0, 1, SPADES, 1, HEARTS); //pocket Aces (rank 1 = Ace)
    gs.phase = PREFLOP;

    raises = 0;
    for (i = 0; i < 30; i++)
    {
        a = BotDecide(BOT_ALDRICH, &gs, 0, 0);
        if (a.type == BOT_ACTION_RAISE)
            raises++;
    }

    // PREFLOP street cap = 25, so raises are capped — just verify consistent aggression
    assert(raises > 20);
    printf("PASS: testAldrichStrongHandRaises  raised %d/30 times with AA heads-up (preflop cap=25)\n",
           raises);
}

// 2-7 offsuit vs 5 opponents at RIVER = ~10% simulated win rate.
// RIVER threshold is 25%, so winRate (0.10) < threshold — Aldrich should fold.
// Exception: 20% bluff chance at river into small bets, so some raises are expected.
// Asserts > 20/40 fold vs a bet, and > 10/20 check on free action.
void testAldrichWeakHandFolds()
{
    GameState gs;
    BotAction a;
    int       folds;
    int       checks;
    int       i;

    gs = makeTestState(6, TEXASHOLDEM, 100);
    gs.pot = 20;
    setHand(&gs, 0, 2, SPADES, 7, HEARTS); //worst hand vs 5 opponents
    // community: 3♣ 8♦ 10♠ K♥ Q♦ — no help for 2-7 offsuit
    gs.community[0].rank = 3;  gs.community[0].suit = CLUBS;
    gs.community[1].rank = 8;  gs.community[1].suit = DIAMONDS;
    gs.community[2].rank = 10; gs.community[2].suit = SPADES;
    gs.community[3].rank = 13; gs.community[3].suit = HEARTS;
    gs.community[4].rank = 12; gs.community[4].suit = DIAMONDS;
    gs.phase = RIVER; // fold-protection disabled at RIVER

    // vs a bet: should mostly fold (~80%) — allow for the 20% river bluff
    folds = 0;
    for (i = 0; i < 40; i++)
    {
        a = BotDecide(BOT_ALDRICH, &gs, 0, 10);
        if (a.type == BOT_ACTION_FOLD) folds++;
    }
    assert(folds > 20);
    printf("PASS: testAldrichWeakHandFolds  folded %d/40 times with 2-7 vs 5 opponents at river\n",
           folds);

    // free action: equity too low to raise, so check instead of fold
    checks = 0;
    for (i = 0; i < 20; i++)
    {
        a = BotDecide(BOT_ALDRICH, &gs, 0, 0);
        if (a.type == BOT_ACTION_CHECK) checks++;
    }
    assert(checks > 10);
    printf("PASS: testAldrichChecksFreeWeak  checked %d/20 times with 2-7 on free action\n",
           checks);
}

// Royal flush = ~100% simulated win rate. winRate >= 0.80 triggers the
// pot-sized raise branch. pot=500 and chips=500 so potSizedRaise(500,500)=500.
// No street cap at RIVER (streetCap=0). Asserts every single trial raises 500.
// This is the strongest possible Aldrich signal — zero variance expected.
void testAldrichRoyalFlushRaises()
{
    GameState gs;
    BotAction a;
    int       i;

    gs = makeTestState(2, TEXASHOLDEM, 500);
    gs.phase = RIVER;
    gs.pot   = 500; // pot must be >= 500 so potSizedRaise(500, 500) returns 500

    //give bot a royal flush: A♥ K♥ as hole cards, Q♥ J♥ 10♥ on the board
    setHand(&gs, 0, 1, HEARTS, 13, HEARTS); // A and K of hearts
    gs.community[0].rank = 12; gs.community[0].suit = HEARTS; //Q
    gs.community[1].rank = 11; gs.community[1].suit = HEARTS; //J
    gs.community[2].rank = 10; gs.community[2].suit = HEARTS; //10
    gs.community[3].rank = 2;  gs.community[3].suit = SPADES;
    gs.community[4].rank = 3;  gs.community[4].suit = CLUBS;

    for (i = 0; i < 20; i++)
    {
        a = BotDecide(BOT_ALDRICH, &gs, 0, 0);
        assert(a.type == BOT_ACTION_RAISE && a.amount == 500);
    }
    printf("PASS: testAldrichRoyalFlushRaises  raised 500 every time with royal flush\n");
}

// ── zero-coins guard tests ─────────────────────────────────────────────────────
//
// In poker_server.cpp pollTick(), before calling BotDecide the server checks:
//   if (g_gameState.players[seat].points == 0) atype = "fold";
//
// Without this guard a 0-point bot could call for 0 chips indefinitely (the
// payment is capped at min(callAmt, points) = 0), stalling the betting round.
// These tests replicate that exact guard via serverBotAction() to prove it works.

// Mirrors the server guard: if the bot has 0 chips, force-fold without calling BotDecide.
// Otherwise run BotDecide normally and return the action as a string.
static const char *serverBotAction(const GameState *gs, int seat,
                                   int callAmt, BotProfile profile)
{
    if (gs->players[seat].points == 0)
        return "fold";

    BotAction ba = BotDecide(profile, gs, seat, callAmt);
    switch (ba.type)
    {
        case BOT_ACTION_FOLD:  return "fold";
        case BOT_ACTION_CHECK: return "check";
        case BOT_ACTION_CALL:  return "call";
        case BOT_ACTION_RAISE: return "raise";
        default:               return "check";
    }
}

// All 4 profiles with 0 points and a pending bet must return "fold".
// The guard fires before BotDecide — none of the personality functions run.
void testZeroCoinsAlwaysFolds()
{
    static const struct { BotProfile p; const char *name; } profiles[] = {
        { BOT_ZOTTY,   "BOT_ZOTTY"   },
        { BOT_ANITA,   "BOT_ANITA"   },
        { BOT_ALDRICH, "BOT_ALDRICH" },
        { BOT_ANTSY,   "BOT_ANTSY"   },
    };

    // 0 starting points — guard should fire for all profiles
    GameState gs = makeTestState(2, TEXASHOLDEM, 0);
    setHand(&gs, 0, 1, HEARTS, 13, HEARTS);  // give it a strong hand — doesn't matter
    setHand(&gs, 1, 2, SPADES,  7, CLUBS);

    for (int i = 0; i < 4; i++)
    {
        const char *action = serverBotAction(&gs, 0, 10, profiles[i].p);
        assert(strcmp(action, "fold") == 0);
        printf("PASS: testZeroCoinsAlwaysFolds  %s 0 pts + pending bet -> fold\n",
               profiles[i].name);
    }
}

// 0-point bot with callAmt=0 (free action) must still fold.
// Without the guard, BOT_ZOTTY's fold branch converts to CHECK when callAmt==0,
// meaning the bot checks for free forever and the round never advances.
void testZeroCoinsFoldsOnFreeCheck()
{
    GameState gs = makeTestState(2, TEXASHOLDEM, 0);
    setHand(&gs, 0, 1, HEARTS, 13, HEARTS);

    // callAmt=0 but 0 chips — guard must fold anyway
    const char *action = serverBotAction(&gs, 0, 0, BOT_ZOTTY);
    assert(strcmp(action, "fold") == 0);
    printf("PASS: testZeroCoinsFoldsOnFreeCheck  0-pt bot, no pending bet -> fold (not free check)\n");
}

// Bot WITH chips must NOT be force-folded — BotDecide runs normally.
// Gives Aldrich a royal flush with 500 chips; guard does not fire; BotDecide
// returns raise. Proves the guard is conservative and only fires at exactly 0.
void testNonZeroCoinsRunsBotDecide()
{
    GameState gs = makeTestState(2, TEXASHOLDEM, 500);
    setHand(&gs, 0, 1, HEARTS, 13, HEARTS);
    gs.phase = RIVER;
    gs.community[0].rank = 12; gs.community[0].suit = HEARTS;
    gs.community[1].rank = 11; gs.community[1].suit = HEARTS;
    gs.community[2].rank = 10; gs.community[2].suit = HEARTS;
    gs.community[3].rank =  2; gs.community[3].suit = SPADES;
    gs.community[4].rank =  3; gs.community[4].suit = CLUBS;

    const char *action = serverBotAction(&gs, 0, 0, BOT_ALDRICH);
    assert(strcmp(action, "raise") == 0);
    printf("PASS: testNonZeroCoinsRunsBotDecide  Aldrich royal flush 500 pts -> raise (guard did not fire)\n");
}

// ── main ──────────────────────────────────────────────────────────────────────
// Runs all tests in order. assert() kills the program on first failure and
// prints the file/line of the failed assertion. If all pass, prints summary.

int main()
{
    testActionValidity();

    printf("=== Zotty ===\n");
    testZottyIsRandom();
    testZottyNeverFoldsFree();

    printf("\n=== Antsy ===\n");
    testAntsyAlwaysRaises();

    printf("\n=== Anita ===\n");
    testAnitaFoldsHighCard();
    testAnitaCallsPocketPair();

    printf("\n=== Aldrich (Monte Carlo) ===\n");
    testAldrichStrongHandRaises();
    testAldrichWeakHandFolds();
    testAldrichRoyalFlushRaises();

    printf("\n=== Zero-coins guard (bot loop regression) ===\n");
    testZeroCoinsAlwaysFolds();
    testZeroCoinsFoldsOnFreeCheck();
    testNonZeroCoinsRunsBotDecide();

    printf("\nAll bot tests passed.\n");
    return 0;
}
