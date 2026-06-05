#include "bot.h"
#include "deck.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

//valid raise amounts per the user manual raise buttons
static const int RAISE_OPTIONS[6] = {5, 10, 25, 50, 100, 500};

//helper declarations
GameState makeTestState(int nPlayers, GameMode mode, int startPoints);
int       isValidRaise(int amount, int playerPoints);
void      setHand(GameState *gs, int seat, int r0, int s0, int r1, int s1);
const char *profileName(BotProfile p);
const char *actionName(BotActionType t);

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

//sets two hole cards for a player without using the deck
void setHand(GameState *gs, int seat, int r0, int s0, int r1, int s1)
{
    gs->players[seat].hand[0].rank = r0;
    gs->players[seat].hand[0].suit = s0;
    gs->players[seat].hand[1].rank = r1;
    gs->players[seat].hand[1].suit = s1;
    gs->players[seat].hand_size    = 2;
}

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

// ── Validity: every bot returns legal actions across all modes and phases ─────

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
            gs   = makeTestState(3, modes[mi], 100);
            deck = new DeckManager(gs);
            deck->setupDeck(modes[mi]);
            deck->dealHoleCards();

            if (phases[phi] == FLOP || phases[phi] == RIVER)
            {
                gs.phase = FLOP;
                deck->dealCommunityCards(3);
            }
            if (phases[phi] == RIVER)
            {
                deck->dealCommunityCards(1);
                deck->dealCommunityCards(1);
            }

            gs.phase = phases[phi];

            for (pi = 0; pi < 4; pi++)
            {
                a = BotDecide(profiles[pi], &gs, 0, 0);

                assert(a.type >= BOT_ACTION_FOLD && a.type <= BOT_ACTION_RAISE);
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

// ── Antsy: always raises all-in regardless of hand ───────────────────────────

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
        assert(a.amount == gs.players[0].points);
    }
    printf("PASS: testAntsyAlwaysRaises  50 trials, always all-in (%d pts)\n",
           gs.players[0].points);
}

// ── Anita: folds high card, calls pocket pair ─────────────────────────────────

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

    // free action: check instead of fold
    for (i = 0; i < 20; i++)
    {
        a = BotDecide(BOT_ANITA, &gs, 0, 0);
        assert(a.type == BOT_ACTION_CHECK);
    }
    printf("PASS: testAnitaChecksHighCardFree  checked 20/20 with 2-7 offsuit on free action\n");
}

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

    // callAmount=0: Anita should check for free rather than fold
    for (i = 0; i < 20; i++)
    {
        a = BotDecide(BOT_ANITA, &gs, 0, 0);
        assert(a.type == BOT_ACTION_CHECK);
    }
    printf("PASS: testAnitaChecksPocketPairFree  checked 20/20 with pocket 9s on free action\n");
}

// ── Aldrich: Monte Carlo decisions reflect real equity ────────────────────────

//AA heads-up preflop ~85% equity -> should raise consistently (street cap = 25 preflop)
void testAldrichStrongHandRaises()
{
    GameState gs;
    BotAction a;
    int       raises;
    int       i;

    gs = makeTestState(2, TEXASHOLDEM, 500);
    setHand(&gs, 0, 1, SPADES, 1, HEARTS); //pocket Aces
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

//2-7 vs 5 opponents at river ~10% equity -> should mostly fold, occasionally bluff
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

    // vs a bet: should mostly fold (~80%) or bluff-raise (20% chance at river)
    folds = 0;
    for (i = 0; i < 40; i++)
    {
        a = BotDecide(BOT_ALDRICH, &gs, 0, 10);
        if (a.type == BOT_ACTION_FOLD) folds++;
    }
    assert(folds > 20);
    printf("PASS: testAldrichWeakHandFolds  folded %d/40 times with 2-7 vs 5 opponents at river\n",
           folds);

    // free action: should check instead of fold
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

//royal flush vs 1 opponent: Aldrich must raise 500 every single time
void testAldrichRoyalFlushRaises()
{
    GameState gs;
    BotAction a;
    int       i;

    gs = makeTestState(2, TEXASHOLDEM, 500);
    gs.phase = RIVER;
    gs.pot   = 500; // pot must be >= 500 so potSizedRaise(500, 500) returns 500

    //give bot a royal flush in hearts on the board
    setHand(&gs, 0, 1, HEARTS, 13, HEARTS); //A, K of hearts as hole cards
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

// ── zero-coins guard tests ────────────────────────────────────────────────────
// Replicates the exact guard added in poker_server.cpp pollTick:
//   if (g_gameState.players[seat].points == 0) atype = "fold";
//
// Before the fix, BotDecide ran even with 0 points and the bot would
// "call" for free (payment capped at 0), stalling the round indefinitely.

// mirrors the server guard: force-fold if broke, otherwise run BotDecide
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

// 0-point bot is force-folded for all four profiles
void testZeroCoinsAlwaysFolds()
{
    static const struct { BotProfile p; const char *name; } profiles[] = {
        { BOT_ZOTTY,   "BOT_ZOTTY"   },
        { BOT_ANITA,   "BOT_ANITA"   },
        { BOT_ALDRICH, "BOT_ALDRICH" },
        { BOT_ANTSY,   "BOT_ANTSY"   },
    };

    GameState gs = makeTestState(2, TEXASHOLDEM, 0);
    setHand(&gs, 0, 1, HEARTS, 13, HEARTS);
    setHand(&gs, 1, 2, SPADES,  7, CLUBS);

    for (int i = 0; i < 4; i++)
    {
        const char *action = serverBotAction(&gs, 0, 10, profiles[i].p);
        assert(strcmp(action, "fold") == 0);
        printf("PASS: testZeroCoinsAlwaysFolds  %s 0 pts + pending bet -> fold\n",
               profiles[i].name);
    }
}

// 0-point bot folds even when call_amt == 0 (no pending bet)
// before the fix it would check for free, which stalled the round
void testZeroCoinsFoldsOnFreeCheck()
{
    GameState gs = makeTestState(2, TEXASHOLDEM, 0);
    setHand(&gs, 0, 1, HEARTS, 13, HEARTS);

    const char *action = serverBotAction(&gs, 0, 0, BOT_ZOTTY);
    assert(strcmp(action, "fold") == 0);
    printf("PASS: testZeroCoinsFoldsOnFreeCheck  0-pt bot, no pending bet -> fold (not free check)\n");
}

// bot WITH chips is not force-folded — BotDecide runs normally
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

// ── main ─────────────────────────────────────────────────────────────────────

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
