#include "game.h"
#include "deck.hpp"
#include <cassert>
#include <cstring>
#include <cstdio>

// ── Helpers ──────────────────────────────────────────────────────────────────

Card makeCard(int rank, int suit)
{
    Card c;
    c.rank = rank;
    c.suit = suit;
    return c;
}

GameState makeState(int nPlayers, GameMode mode)
{
    GameState gs = {};
    int i;

    gs.game_mode   = mode;
    gs.num_players = nPlayers;
    for (i = 0; i < nPlayers; i++)
    {
        gs.players[i].connected = 1;
        gs.players[i].folded    = 0;
        gs.players[i].points    = 100;
        gs.players[i].hand_size = 0;
    }
    return gs;
}


// ── EvalFive tests ───────────────────────────────────────────────────────────

void testEvalRoyalFlush()
{
    Card hand[5];
    HandScore s;

    hand[0] = makeCard(1,  HEARTS);
    hand[1] = makeCard(13, HEARTS);
    hand[2] = makeCard(12, HEARTS);
    hand[3] = makeCard(11, HEARTS);
    hand[4] = makeCard(10, HEARTS);
    s = EvalFive(hand, TEXASHOLDEM);
    assert(s.v[0] == ROYAL_FLUSH);
    printf("PASS: testEvalRoyalFlush\n");
}

void testEvalStraightFlush()
{
    Card hand[5];
    HandScore s;

    hand[0] = makeCard(9, CLUBS); hand[1] = makeCard(8, CLUBS); hand[2] = makeCard(7, CLUBS);
    hand[3] = makeCard(6, CLUBS); hand[4] = makeCard(5, CLUBS);
    s = EvalFive(hand, TEXASHOLDEM);
    assert(s.v[0] == STRAIGHT_FLUSH);
    assert(s.v[1] == 9);
    printf("PASS: testEvalStraightFlush\n");
}

void testEvalFourOfAKind()
{
    Card hand[5];
    HandScore s;

    hand[0] = makeCard(7, SPADES); hand[1] = makeCard(7, CLUBS);
    hand[2] = makeCard(7, HEARTS); hand[3] = makeCard(7, DIAMONDS);
    hand[4] = makeCard(3, SPADES);
    s = EvalFive(hand, TEXASHOLDEM);
    assert(s.v[0] == FOUR_OF_A_KIND);
    assert(s.v[1] == 7);
    printf("PASS: testEvalFourOfAKind\n");
}

void testEvalFullHouse()
{
    Card hand[5];
    HandScore s;

    hand[0] = makeCard(10, SPADES); hand[1] = makeCard(10, CLUBS); hand[2] = makeCard(10, HEARTS);
    hand[3] = makeCard(5,  SPADES); hand[4] = makeCard(5,  CLUBS);
    s = EvalFive(hand, TEXASHOLDEM);
    assert(s.v[0] == FULL_HOUSE);
    assert(s.v[1] == 10);
    assert(s.v[2] == 5);
    printf("PASS: testEvalFullHouse\n");
}

void testEvalFlush()
{
    Card hand[5];
    HandScore s;

    hand[0] = makeCard(2,  DIAMONDS); hand[1] = makeCard(5,  DIAMONDS);
    hand[2] = makeCard(7,  DIAMONDS); hand[3] = makeCard(9,  DIAMONDS);
    hand[4] = makeCard(11, DIAMONDS);
    s = EvalFive(hand, TEXASHOLDEM);
    assert(s.v[0] == FLUSH);
    printf("PASS: testEvalFlush\n");
}

void testEvalStraight()
{
    Card hand[5];
    HandScore s;

    hand[0] = makeCard(5, SPADES);  hand[1] = makeCard(6, HEARTS); hand[2] = makeCard(7, CLUBS);
    hand[3] = makeCard(8, DIAMONDS); hand[4] = makeCard(9, SPADES);
    s = EvalFive(hand, TEXASHOLDEM);
    assert(s.v[0] == STRAIGHT);
    assert(s.v[1] == 9);
    printf("PASS: testEvalStraight\n");
}

void testEvalLowStraight()
{
    Card hand[5];
    HandScore s;

    hand[0] = makeCard(1, SPADES); hand[1] = makeCard(2, HEARTS); hand[2] = makeCard(3, CLUBS);
    hand[3] = makeCard(4, DIAMONDS); hand[4] = makeCard(5, SPADES);
    s = EvalFive(hand, TEXASHOLDEM);
    assert(s.v[0] == STRAIGHT);
    assert(s.v[1] == 5);
    printf("PASS: testEvalLowStraight\n");
}

void testEvalThreeOfAKind()
{
    Card hand[5];
    HandScore s;

    hand[0] = makeCard(8, SPADES); hand[1] = makeCard(8, CLUBS); hand[2] = makeCard(8, HEARTS);
    hand[3] = makeCard(3, SPADES); hand[4] = makeCard(6, DIAMONDS);
    s = EvalFive(hand, TEXASHOLDEM);
    assert(s.v[0] == THREE_OF_A_KIND);
    assert(s.v[1] == 8);
    printf("PASS: testEvalThreeOfAKind\n");
}

void testEvalTwoPair()
{
    Card hand[5];
    HandScore s;

    hand[0] = makeCard(9, SPADES);  hand[1] = makeCard(9, CLUBS);
    hand[2] = makeCard(4, HEARTS);  hand[3] = makeCard(4, DIAMONDS);
    hand[4] = makeCard(11, SPADES);
    s = EvalFive(hand, TEXASHOLDEM);
    assert(s.v[0] == TWO_PAIR);
    assert(s.v[1] == 9);
    assert(s.v[2] == 4);
    printf("PASS: testEvalTwoPair\n");
}

void testEvalPair()
{
    Card hand[5];
    HandScore s;

    hand[0] = makeCard(6, SPADES); hand[1] = makeCard(6, CLUBS);
    hand[2] = makeCard(2, HEARTS); hand[3] = makeCard(9, DIAMONDS);
    hand[4] = makeCard(11, SPADES);
    s = EvalFive(hand, TEXASHOLDEM);
    assert(s.v[0] == PAIR);
    assert(s.v[1] == 6);
    printf("PASS: testEvalPair\n");
}

void testEvalHighCard()
{
    Card hand[5];
    HandScore s;

    hand[0] = makeCard(2, SPADES);  hand[1] = makeCard(5, CLUBS);   hand[2] = makeCard(7, HEARTS);
    hand[3] = makeCard(9, DIAMONDS); hand[4] = makeCard(11, SPADES);
    s = EvalFive(hand, TEXASHOLDEM);
    assert(s.v[0] == HIGH_CARD);
    assert(s.v[1] == 11);
    printf("PASS: testEvalHighCard\n");
}

// Anteater mode: Anteater flush beats regular flush
void testEvalAnteaterFlushBeatsFlush()
{
    Card anteaterHand[5];
    Card regularHand[5];
    HandScore sa;
    HandScore sr;

    anteaterHand[0] = makeCard(2, ANTEATER); anteaterHand[1] = makeCard(5, ANTEATER);
    anteaterHand[2] = makeCard(7, ANTEATER); anteaterHand[3] = makeCard(9, ANTEATER);
    anteaterHand[4] = makeCard(11, ANTEATER);
    regularHand[0] = makeCard(2, HEARTS); regularHand[1] = makeCard(5, HEARTS);
    regularHand[2] = makeCard(7, HEARTS); regularHand[3] = makeCard(9, HEARTS);
    regularHand[4] = makeCard(11, HEARTS);
    sa = EvalFive(anteaterHand, ANTEATER_MODE);
    sr = EvalFive(regularHand,  ANTEATER_MODE);
    assert(sa.v[0] == ANTEATER_FLUSH);
    assert(sr.v[0] == FLUSH);
    assert(sa > sr);
    printf("PASS: testEvalAnteaterFlushBeatsFlush\n");
}

void testEvalAnteaterRoyalFlush()
{
    Card hand[5];
    HandScore s;

    hand[0] = makeCard(1,  ANTEATER);
    hand[1] = makeCard(13, ANTEATER);
    hand[2] = makeCard(12, ANTEATER);
    hand[3] = makeCard(11, ANTEATER);
    hand[4] = makeCard(10, ANTEATER);
    s = EvalFive(hand, ANTEATER_MODE);
    assert(s.v[0] == ANTEATER_ROYAL_FLUSH);
    printf("PASS: testEvalAnteaterRoyalFlush\n");
}

// both jokers in the same hand = HAND_67, beats Anteater Royal Flush
void testEval67Hand()
{
    Card      hand[5];
    HandScore s67;
    HandScore sarf;

    // joker 1 (rank 14) + joker 2 (rank 15) + three random cards
    hand[0] = makeCard(14, ANTEATER);
    hand[1] = makeCard(15, ANTEATER);
    hand[2] = makeCard(3,  SPADES);
    hand[3] = makeCard(7,  HEARTS);
    hand[4] = makeCard(2,  CLUBS);
    s67 = EvalFive(hand, ANTEATER_MODE);
    assert(s67.v[0] == HAND_67);

    // Anteater Royal Flush for comparison
    hand[0] = makeCard(1,  ANTEATER);
    hand[1] = makeCard(13, ANTEATER);
    hand[2] = makeCard(12, ANTEATER);
    hand[3] = makeCard(11, ANTEATER);
    hand[4] = makeCard(10, ANTEATER);
    sarf = EvalFive(hand, ANTEATER_MODE);
    assert(sarf.v[0] == ANTEATER_ROYAL_FLUSH);
    assert(s67 > sarf);

    // does NOT trigger in Texas Hold'em even with joker ranks
    hand[0] = makeCard(14, ANTEATER);
    hand[1] = makeCard(15, ANTEATER);
    hand[2] = makeCard(3,  SPADES);
    hand[3] = makeCard(7,  HEARTS);
    hand[4] = makeCard(2,  CLUBS);
    HandScore sholdem = EvalFive(hand, TEXASHOLDEM);
    assert(sholdem.v[0] != HAND_67);

    printf("PASS: testEval67Hand  both jokers = HAND_67, beats Anteater Royal Flush, not valid in Hold'em\n");
}

// ── HandScore ordering tests ─────────────────────────────────────────────────

void testHandOrdering()
{
    Card rf[5];
    Card sf[5];
    Card foak[5];
    HandScore srf;
    HandScore ssf;
    HandScore sfoak;

    rf[0] = makeCard(1,  HEARTS);  rf[1] = makeCard(13, HEARTS); rf[2] = makeCard(12, HEARTS);
    rf[3] = makeCard(11, HEARTS);  rf[4] = makeCard(10, HEARTS);
    sf[0] = makeCard(9,  CLUBS);   sf[1] = makeCard(8,  CLUBS);  sf[2] = makeCard(7, CLUBS);
    sf[3] = makeCard(6,  CLUBS);   sf[4] = makeCard(5,  CLUBS);
    foak[0] = makeCard(7, SPADES); foak[1] = makeCard(7, CLUBS);  foak[2] = makeCard(7, HEARTS);
    foak[3] = makeCard(7, DIAMONDS); foak[4] = makeCard(3, SPADES);

    srf   = EvalFive(rf,   TEXASHOLDEM);
    ssf   = EvalFive(sf,   TEXASHOLDEM);
    sfoak = EvalFive(foak, TEXASHOLDEM);
    assert(srf  > ssf);
    assert(ssf  > sfoak);
    printf("PASS: testHandOrdering\n");
}

// tiebreaker: two players both have a pair, higher pair rank wins
void testPairTiebreaker()
{
    Card highPair[5];
    Card lowPair[5];
    HandScore sh;
    HandScore sl;

    highPair[0] = makeCard(13, SPADES); highPair[1] = makeCard(13, CLUBS);
    highPair[2] = makeCard(2,  HEARTS); highPair[3] = makeCard(3,  DIAMONDS);
    highPair[4] = makeCard(4,  SPADES);
    lowPair[0] = makeCard(2, SPADES); lowPair[1] = makeCard(2,  CLUBS);
    lowPair[2] = makeCard(9, HEARTS); lowPair[3] = makeCard(10, DIAMONDS);
    lowPair[4] = makeCard(11, SPADES);
    sh = EvalFive(highPair, TEXASHOLDEM);
    sl = EvalFive(lowPair,  TEXASHOLDEM);
    assert(sh > sl);
    printf("PASS: testPairTiebreaker\n");
}

// ── DeckManager::dealHoleCards tests ─────────────────────────────────────────

void testDealHoldem()
{
    GameState   gs;
    int         i;

    gs = makeState(3, TEXASHOLDEM);
    DeckManager deck(gs);
    deck.setupDeck(TEXASHOLDEM);
    deck.dealHoleCards();
    for (i = 0; i < 3; i++)
    {
        assert(gs.players[i].hand_size == 2);
    }
    assert(gs.deck_size == 52 - 6);
    printf("PASS: testDealHoldem\n");
}

void testDealOmaha()
{
    GameState   gs;
    int         i;

    gs = makeState(3, OMAHA);
    DeckManager deck(gs);
    deck.setupDeck(OMAHA);
    deck.dealHoleCards();
    for (i = 0; i < 3; i++)
    {
        assert(gs.players[i].hand_size == 4);
    }
    assert(gs.deck_size == 52 - 12);
    printf("PASS: testDealOmaha\n");
}

void testDealSevenStud()
{
    GameState   gs;
    int         i;

    gs = makeState(2, SEVENSTUD);
    DeckManager deck(gs);
    deck.setupDeck(SEVENSTUD);
    deck.dealHoleCards(); // deals 3 cards (initial street: 2 down + 1 up)
    for (i = 0; i < 2; i++)
    {
        assert(gs.players[i].hand_size == 3);
    }
    assert(gs.deck_size == 52 - 6);
    printf("PASS: testDealSevenStud\n");
}

void testDealSkipsFolded()
{
    GameState   gs;

    gs = makeState(3, TEXASHOLDEM);
    gs.players[1].folded = 1;
    DeckManager deck(gs);
    deck.setupDeck(TEXASHOLDEM);
    deck.dealHoleCards();
    assert(gs.players[0].hand_size == 2);
    assert(gs.players[1].hand_size == 0);
    assert(gs.players[2].hand_size == 2);
    printf("PASS: testDealSkipsFolded\n");
}

void testDealSkipsDisconnected()
{
    GameState   gs;

    gs = makeState(3, TEXASHOLDEM);
    gs.players[0].connected = 0;
    DeckManager deck(gs);
    deck.setupDeck(TEXASHOLDEM);
    deck.dealHoleCards();
    assert(gs.players[0].hand_size == 0);
    assert(gs.players[1].hand_size == 2);
    assert(gs.players[2].hand_size == 2);
    printf("PASS: testDealSkipsDisconnected\n");
}

// ── DetermineWinner tests ────────────────────────────────────────────────────

void testWinnerHigherPairWins()
{
    GameState gs;
    int winners[MAX_PLAYERS];
    int winnerCount;
    int winner;

    gs = makeState(2, TEXASHOLDEM);
    // board: 2-4-7-9-Q  (no straight, no flush — pairs dominate)
    gs.community[0] = makeCard(2,  SPADES);
    gs.community[1] = makeCard(4,  CLUBS);
    gs.community[2] = makeCard(7,  HEARTS);
    gs.community[3] = makeCard(9,  DIAMONDS);
    gs.community[4] = makeCard(12, SPADES);

    gs.players[0].hand[0] = makeCard(13, SPADES); // K-K vs board → K-K-Q-9-7
    gs.players[0].hand[1] = makeCard(13, CLUBS);
    gs.players[0].hand_size = 2;

    gs.players[1].hand[0] = makeCard(11, SPADES); // J-J vs board → J-J-Q-9-7
    gs.players[1].hand[1] = makeCard(11, CLUBS);
    gs.players[1].hand_size = 2;

    gs.pot = 50;
    winner = DetermineWinner(&gs, winners, &winnerCount);
    assert(winner == 0);
    assert(winnerCount == 1);
    assert(winners[0] == 0);
    assert(gs.players[0].points == 150);
    assert(gs.pot == 0);
    printf("PASS: testWinnerHigherPairWins\n");
}

void testWinnerFoldedPlayerExcluded()
{
    GameState gs;
    int winners[MAX_PLAYERS];
    int winnerCount;
    int winner;

    gs = makeState(3, TEXASHOLDEM);
    gs.community[0] = makeCard(2, SPADES);
    gs.community[1] = makeCard(3, CLUBS);
    gs.community[2] = makeCard(4, HEARTS);
    gs.community[3] = makeCard(5, DIAMONDS);
    gs.community[4] = makeCard(6, SPADES);

    gs.players[0].hand[0] = makeCard(1, SPADES);
    gs.players[0].hand[1] = makeCard(1, CLUBS);
    gs.players[0].hand_size = 2;
    gs.players[0].folded = 1;

    gs.players[1].hand[0] = makeCard(7, SPADES);
    gs.players[1].hand[1] = makeCard(8, CLUBS);
    gs.players[1].hand_size = 2;

    gs.players[2].hand[0] = makeCard(9,  SPADES);
    gs.players[2].hand[1] = makeCard(10, CLUBS);
    gs.players[2].hand_size = 2;

    gs.pot = 60;
    winner = DetermineWinner(&gs, winners, &winnerCount);
    assert(winner != 0);
    printf("PASS: testWinnerFoldedPlayerExcluded\n");
}

void testWinnerPotAwarded()
{
    GameState gs;
    int winners[MAX_PLAYERS];
    int winnerCount;

    gs = makeState(2, TEXASHOLDEM);
    gs.community[0] = makeCard(2, SPADES);
    gs.community[1] = makeCard(3, CLUBS);
    gs.community[2] = makeCard(4, HEARTS);
    gs.community[3] = makeCard(5, DIAMONDS);
    gs.community[4] = makeCard(6, SPADES);

    gs.players[0].hand[0] = makeCard(13, SPADES);
    gs.players[0].hand[1] = makeCard(13, CLUBS);
    gs.players[0].hand_size = 2;
    gs.players[0].points = 100;

    gs.players[1].hand[0] = makeCard(2, HEARTS);
    gs.players[1].hand[1] = makeCard(2, CLUBS);
    gs.players[1].hand_size = 2;
    gs.players[1].points = 100;

    gs.pot = 80;
    DetermineWinner(&gs, winners, &winnerCount);
    assert(gs.pot == 0);
    assert(gs.players[0].points + gs.players[1].points == 280);
    printf("PASS: testWinnerPotAwarded\n");
}

// ── Split pot tests ──────────────────────────────────────────────────────────

// Both players share the same best hand from the board (four Aces + K board,
// both hold irrelevant low cards) — identical HandScore → split.
void testSplitPotTwoWay()
{
    GameState gs;
    int winners[MAX_PLAYERS];
    int winnerCount;

    gs = makeState(2, TEXASHOLDEM);
    // board: A-A-A-A-K  (four of a kind Aces with King kicker)
    gs.community[0] = makeCard(1,  SPADES);
    gs.community[1] = makeCard(1,  HEARTS);
    gs.community[2] = makeCard(1,  DIAMONDS);
    gs.community[3] = makeCard(1,  CLUBS);
    gs.community[4] = makeCard(13, SPADES);

    // seat 0: 2♥ 3♣  — best 5 from 7 = A-A-A-A-K (board)
    gs.players[0].hand[0] = makeCard(2, HEARTS);
    gs.players[0].hand[1] = makeCard(3, CLUBS);
    gs.players[0].hand_size = 2;
    gs.players[0].points = 100;

    // seat 1: 4♦ 5♠  — best 5 from 7 = A-A-A-A-K (board)
    gs.players[1].hand[0] = makeCard(4, DIAMONDS);
    gs.players[1].hand[1] = makeCard(5, SPADES);
    gs.players[1].hand_size = 2;
    gs.players[1].points = 100;

    gs.pot = 100;
    DetermineWinner(&gs, winners, &winnerCount);

    assert(winnerCount == 2);
    assert(gs.pot == 0);
    assert(gs.players[0].points == 150);  // 100 + 50
    assert(gs.players[1].points == 150);
    printf("PASS: testSplitPotTwoWay  both 150 pts, pot=0, winnerCount=2\n");
}

// Three-way split: board gives all three players the same four-of-a-kind.
void testSplitPotThreeWay()
{
    GameState gs;
    int winners[MAX_PLAYERS];
    int winnerCount;

    gs = makeState(3, TEXASHOLDEM);
    gs.community[0] = makeCard(1,  SPADES);
    gs.community[1] = makeCard(1,  HEARTS);
    gs.community[2] = makeCard(1,  DIAMONDS);
    gs.community[3] = makeCard(1,  CLUBS);
    gs.community[4] = makeCard(13, SPADES);

    gs.players[0].hand[0] = makeCard(2, HEARTS);   gs.players[0].hand[1] = makeCard(3, CLUBS);
    gs.players[1].hand[0] = makeCard(4, DIAMONDS); gs.players[1].hand[1] = makeCard(5, SPADES);
    gs.players[2].hand[0] = makeCard(6, HEARTS);   gs.players[2].hand[1] = makeCard(7, CLUBS);
    gs.players[0].hand_size = gs.players[1].hand_size = gs.players[2].hand_size = 2;
    gs.players[0].points = gs.players[1].points = gs.players[2].points = 100;

    gs.pot = 99; // indivisible: 33 each, 0 remainder
    DetermineWinner(&gs, winners, &winnerCount);

    assert(winnerCount == 3);
    assert(gs.pot == 0);
    assert(gs.players[0].points == 133);
    assert(gs.players[1].points == 133);
    assert(gs.players[2].points == 133);
    printf("PASS: testSplitPotThreeWay  all 133 pts, pot=0, winnerCount=3\n");
}

// Odd remainder goes to first winner (seat 0) — pot=101, 3 players → 33 each + 2 remainder.
void testSplitPotOddRemainder()
{
    GameState gs;
    int winners[MAX_PLAYERS];
    int winnerCount;

    gs = makeState(3, TEXASHOLDEM);
    gs.community[0] = makeCard(1,  SPADES);
    gs.community[1] = makeCard(1,  HEARTS);
    gs.community[2] = makeCard(1,  DIAMONDS);
    gs.community[3] = makeCard(1,  CLUBS);
    gs.community[4] = makeCard(13, SPADES);

    gs.players[0].hand[0] = makeCard(2, HEARTS);   gs.players[0].hand[1] = makeCard(3, CLUBS);
    gs.players[1].hand[0] = makeCard(4, DIAMONDS); gs.players[1].hand[1] = makeCard(5, SPADES);
    gs.players[2].hand[0] = makeCard(6, HEARTS);   gs.players[2].hand[1] = makeCard(7, CLUBS);
    gs.players[0].hand_size = gs.players[1].hand_size = gs.players[2].hand_size = 2;
    gs.players[0].points = gs.players[1].points = gs.players[2].points = 100;

    gs.pot = 101; // 33 each + remainder 2 → seat 0 gets 35
    DetermineWinner(&gs, winners, &winnerCount);

    assert(winnerCount == 3);
    assert(gs.pot == 0);
    int total = gs.players[0].points + gs.players[1].points + gs.players[2].points;
    assert(total == 401);                   // 300 start + 101 pot
    assert(gs.players[1].points == 133);    // even share
    assert(gs.players[2].points == 133);
    assert(gs.players[0].points == 135);    // share + remainder
    printf("PASS: testSplitPotOddRemainder  seat0=135 seat1=133 seat2=133, total=%d\n", total);
}

// Uneven split: pot=100, 3 players → floor(100/3)=33 each, remainder 1 → seat 0 gets 34.
// Demonstrates integer floor division — no player gets a fraction; leftover goes to seat 0.
void testSplitPotFloorDivision()
{
    GameState gs;
    int winners[MAX_PLAYERS];
    int winnerCount;

    gs = makeState(3, TEXASHOLDEM);
    gs.community[0] = makeCard(1,  SPADES);
    gs.community[1] = makeCard(1,  HEARTS);
    gs.community[2] = makeCard(1,  DIAMONDS);
    gs.community[3] = makeCard(1,  CLUBS);
    gs.community[4] = makeCard(13, SPADES);

    gs.players[0].hand[0] = makeCard(2, HEARTS);   gs.players[0].hand[1] = makeCard(3, CLUBS);
    gs.players[1].hand[0] = makeCard(4, DIAMONDS); gs.players[1].hand[1] = makeCard(5, SPADES);
    gs.players[2].hand[0] = makeCard(6, HEARTS);   gs.players[2].hand[1] = makeCard(7, CLUBS);
    gs.players[0].hand_size = gs.players[1].hand_size = gs.players[2].hand_size = 2;
    gs.players[0].points = gs.players[1].points = gs.players[2].points = 0;

    gs.pot = 100; // 100 / 3 = 33 remainder 1  → seat0 gets 34, seat1 and seat2 get 33
    DetermineWinner(&gs, winners, &winnerCount);

    assert(winnerCount == 3);
    assert(gs.pot == 0);
    assert(gs.players[0].points == 34); // floor share + 1 remainder
    assert(gs.players[1].points == 33); // floor share only
    assert(gs.players[2].points == 33);
    assert(gs.players[0].points + gs.players[1].points + gs.players[2].points == 100);
    printf("PASS: testSplitPotFloorDivision  100/3 -> seat0=%d seat1=%d seat2=%d (no chip lost)\n",
           gs.players[0].points, gs.players[1].points, gs.players[2].points);
}

// 7-player split: all 7 players board the same four-of-a-kind.
// pot=100: 100/7=14 each, remainder 2 → seat 0 gets 16, seats 1-6 get 14.
void testSplitPotSevenWay()
{
    GameState gs;
    int winners[MAX_PLAYERS];
    int winnerCount;
    int i;

    gs = makeState(7, TEXASHOLDEM);
    gs.community[0] = makeCard(1,  SPADES);
    gs.community[1] = makeCard(1,  HEARTS);
    gs.community[2] = makeCard(1,  DIAMONDS);
    gs.community[3] = makeCard(1,  CLUBS);
    gs.community[4] = makeCard(13, SPADES);

    // all 7 players hold irrelevant low cards — board gives everyone A-A-A-A-K
    for (i = 0; i < 7; i++)
    {
        gs.players[i].hand[0] = makeCard(2 + i, HEARTS);
        gs.players[i].hand[1] = makeCard(3 + i, CLUBS);
        gs.players[i].hand_size = 2;
        gs.players[i].points   = 0;
    }

    gs.pot = 100; // 100/7 = 14 remainder 2 → seat0 gets 16, seats 1-6 get 14
    DetermineWinner(&gs, winners, &winnerCount);

    assert(winnerCount == 7);
    assert(gs.pot == 0);
    assert(gs.players[0].points == 16); // 14 + 2 remainder
    for (i = 1; i < 7; i++)
        assert(gs.players[i].points == 14);

    int total = 0;
    for (i = 0; i < 7; i++) total += gs.players[i].points;
    assert(total == 100); // no chip lost or created
    printf("PASS: testSplitPotSevenWay  100/7 -> seat0=%d seats1-6=%d each, total=%d\n",
           gs.players[0].points, gs.players[1].points, total);
}

// Board-plays pair split: both players hold different low cards but the board
// gives both the same best hand — Pair of 8s, K, Q, 10 kickers.
// Replicates the live game situation seen in the logs.
void testSplitPotBoardPlaysPair()
{
    GameState gs;
    int winners[MAX_PLAYERS];
    int winnerCount;

    gs = makeState(2, TEXASHOLDEM);
    // community: 10♥ 7♦ 8♣ Q♣ 8♦  (pair of 8s on board)
    gs.community[0] = makeCard(10, HEARTS);
    gs.community[1] = makeCard(7,  DIAMONDS);
    gs.community[2] = makeCard(8,  CLUBS);
    gs.community[3] = makeCard(12, CLUBS);
    gs.community[4] = makeCard(8,  DIAMONDS);

    // seat 0: 2♠ K♣  → best 5 = 8-8-K-Q-10 (pair of 8s)
    gs.players[0].hand[0] = makeCard(2,  SPADES);
    gs.players[0].hand[1] = makeCard(13, CLUBS);
    gs.players[0].hand_size = 2;
    gs.players[0].points = 100;

    // seat 1: 6♥ K♦  → best 5 = 8-8-K-Q-10 (pair of 8s, same kickers)
    gs.players[1].hand[0] = makeCard(6,  HEARTS);
    gs.players[1].hand[1] = makeCard(13, DIAMONDS);
    gs.players[1].hand_size = 2;
    gs.players[1].points = 100;

    gs.pot = 100;
    DetermineWinner(&gs, winners, &winnerCount);

    assert(winnerCount == 2);
    assert(gs.pot == 0);
    assert(gs.players[0].points == 150);
    assert(gs.players[1].points == 150);
    printf("PASS: testSplitPotBoardPlaysPair  8-8-K-Q-10 vs 8-8-K-Q-10 → split\n");
}

// Kicker breaks the tie: same board pair but different hole-card kickers.
// seat 0 has K kicker, seat 1 has J kicker → seat 0 wins outright, no split.
void testNonSplitDifferentKicker()
{
    GameState gs;
    int winners[MAX_PLAYERS];
    int winnerCount;

    gs = makeState(2, TEXASHOLDEM);
    // community: 10♥ 7♦ 8♣ Q♣ 8♦  (pair of 8s on board)
    gs.community[0] = makeCard(10, HEARTS);
    gs.community[1] = makeCard(7,  DIAMONDS);
    gs.community[2] = makeCard(8,  CLUBS);
    gs.community[3] = makeCard(12, CLUBS);
    gs.community[4] = makeCard(8,  DIAMONDS);

    // seat 0: 2♠ K♣  → best 5 = 8-8-K-Q-10
    gs.players[0].hand[0] = makeCard(2,  SPADES);
    gs.players[0].hand[1] = makeCard(13, CLUBS);
    gs.players[0].hand_size = 2;
    gs.players[0].points = 100;

    // seat 1: 6♥ J♦  → best 5 = 8-8-Q-J-10  (J kicker, lower than K)
    gs.players[1].hand[0] = makeCard(6,  HEARTS);
    gs.players[1].hand[1] = makeCard(11, DIAMONDS);
    gs.players[1].hand_size = 2;
    gs.players[1].points = 100;

    gs.pot = 100;
    DetermineWinner(&gs, winners, &winnerCount);

    assert(winnerCount == 1);
    assert(winners[0] == 0);   // seat 0 wins — K kicker beats J kicker
    assert(gs.players[0].points == 200);
    assert(gs.players[1].points == 100);
    assert(gs.pot == 0);
    printf("PASS: testNonSplitDifferentKicker  8-8-K-Q-10 beats 8-8-Q-J-10, no split\n");
}

// High-card split: board dominates, both players' hole cards are irrelevant.
// Community A-K-Q-J-9 rainbow — both players hold low cards below 9.
void testSplitPotHighCardBoard()
{
    GameState gs;
    int winners[MAX_PLAYERS];
    int winnerCount;

    gs = makeState(2, TEXASHOLDEM);
    // community: A♠ K♥ Q♦ J♣ 9♠ — high card A-K-Q-J-9 is the best possible hand
    gs.community[0] = makeCard(1,  SPADES);
    gs.community[1] = makeCard(13, HEARTS);
    gs.community[2] = makeCard(12, DIAMONDS);
    gs.community[3] = makeCard(11, CLUBS);
    gs.community[4] = makeCard(9,  SPADES);

    // seat 0: 2♠ 3♥ — both below 9, board plays entirely
    gs.players[0].hand[0] = makeCard(2, SPADES);
    gs.players[0].hand[1] = makeCard(3, HEARTS);
    gs.players[0].hand_size = 2;
    gs.players[0].points = 100;

    // seat 1: 4♦ 5♣ — also below 9, same board plays
    gs.players[1].hand[0] = makeCard(4, DIAMONDS);
    gs.players[1].hand[1] = makeCard(5, CLUBS);
    gs.players[1].hand_size = 2;
    gs.players[1].points = 100;

    gs.pot = 80;
    DetermineWinner(&gs, winners, &winnerCount);

    assert(winnerCount == 2);
    assert(gs.pot == 0);
    assert(gs.players[0].points == 140);
    assert(gs.players[1].points == 140);
    printf("PASS: testSplitPotHighCardBoard  A-K-Q-J-9 board plays for both → split\n");
}

// Folded player is never a split winner even if they would have tied.
void testSplitPotIgnoresFolded()
{
    GameState gs;
    int winners[MAX_PLAYERS];
    int winnerCount;
    int i;

    gs = makeState(3, TEXASHOLDEM);
    gs.community[0] = makeCard(1,  SPADES);
    gs.community[1] = makeCard(1,  HEARTS);
    gs.community[2] = makeCard(1,  DIAMONDS);
    gs.community[3] = makeCard(1,  CLUBS);
    gs.community[4] = makeCard(13, SPADES);

    // seat 0 folded — would otherwise tie
    gs.players[0].hand[0] = makeCard(2, HEARTS);   gs.players[0].hand[1] = makeCard(3, CLUBS);
    gs.players[0].hand_size = 2;
    gs.players[0].folded = 1;

    gs.players[1].hand[0] = makeCard(4, DIAMONDS); gs.players[1].hand[1] = makeCard(5, SPADES);
    gs.players[2].hand[0] = makeCard(6, HEARTS);   gs.players[2].hand[1] = makeCard(7, CLUBS);
    gs.players[1].hand_size = gs.players[2].hand_size = 2;
    gs.players[0].points = gs.players[1].points = gs.players[2].points = 100;

    gs.pot = 100;
    DetermineWinner(&gs, winners, &winnerCount);

    assert(winnerCount == 2);
    // verify seat 0 is not in winners[]
    for (i = 0; i < winnerCount; i++)
        assert(winners[i] != 0);
    assert(gs.players[1].points == 150);
    assert(gs.players[2].points == 150);
    assert(gs.players[0].points == 100); // folded, untouched
    printf("PASS: testSplitPotIgnoresFolded  seats 1&2 split, seat 0 (folded) unchanged\n");
}

// ── NextTurn tests ───────────────────────────────────────────────────────────

void testNextTurnBasic()
{
    GameState gs;

    gs = makeState(3, TEXASHOLDEM);
    gs.current_seat = 0;
    NextTurn(&gs);
    assert(gs.current_seat == 1);
    NextTurn(&gs);
    assert(gs.current_seat == 2);
    NextTurn(&gs);
    assert(gs.current_seat == 0);
    printf("PASS: testNextTurnBasic\n");
}

void testNextTurnSkipsFolded()
{
    GameState gs;

    gs = makeState(3, TEXASHOLDEM);
    gs.current_seat = 0;
    gs.players[1].folded = 1;
    NextTurn(&gs);
    assert(gs.current_seat == 2);
    printf("PASS: testNextTurnSkipsFolded\n");
}

void testNextTurnSkipsDisconnected()
{
    GameState gs;

    gs = makeState(3, TEXASHOLDEM);
    gs.current_seat = 0;
    gs.players[1].connected = 0;
    NextTurn(&gs);
    assert(gs.current_seat == 2);
    printf("PASS: testNextTurnSkipsDisconnected\n");
}

void testNextTurnWrapsWithGaps()
{
    GameState gs;

    gs = makeState(4, TEXASHOLDEM);
    gs.current_seat = 3;
    gs.players[0].folded = 1;
    NextTurn(&gs);
    assert(gs.current_seat == 1);
    printf("PASS: testNextTurnWrapsWithGaps\n");
}

// ── Omaha evaluation tests ───────────────────────────────────────────────────
// All Omaha tests verify the "exactly 2 hole + 3 community" rule is enforced.

// Best hand uses exactly 2 hole cards — not 1 or 3.
// Hole: A-A-2-3  Board: A-K-Q-J-10
// Using 3 hole cards (A-A-A) would be a three-of-a-kind.
// Legal best (2 hole + 3 comm): A-A + K-Q-J = two aces, top kicker → Pair AA KQJ
// But A + K-Q-J-10 gives royal straight with just 1 hole card — also illegal.
// Legal royal: hole A-x, comm K-Q-J-10 needs 2 hole cards touching the board.
// With hole A-A-2-3 and comm A-K-Q-J-10:
//   best legal = A(hole)+A(hole) + A(comm)+K(comm)+Q(comm) → Three Aces
static void testOmahaUsesExactlyTwoHoleCards()
{
    GameState gs = makeState(1, OMAHA);
    // board has an ace too — using only 1 hole card would give 4-of-a-kind (illegal in Omaha)
    gs.community[0] = makeCard(1,  SPADES);   // A
    gs.community[1] = makeCard(13, HEARTS);   // K
    gs.community[2] = makeCard(12, DIAMONDS); // Q
    gs.community[3] = makeCard(11, CLUBS);    // J
    gs.community[4] = makeCard(10, SPADES);   // 10

    gs.players[0].hand[0] = makeCard(1, CLUBS);    // A
    gs.players[0].hand[1] = makeCard(1, HEARTS);   // A
    gs.players[0].hand[2] = makeCard(2, SPADES);
    gs.players[0].hand[3] = makeCard(3, DIAMONDS);
    gs.players[0].hand_size = 4;
    gs.pot = 0;

    int winners[MAX_PLAYERS]; int wc;
    DetermineWinner(&gs, winners, &wc);
    assert(wc == 1 && winners[0] == 0);

    // Legal best: A(hole)+A(hole) + A(comm)+K(comm)+Q(comm) = three Aces
    // NOT four-of-a-kind (would need 3 hole cards), NOT royal straight (only 1 hole card)
    Card out[5];
    HandScore hs = BestFiveOmaha(gs.players[0].hand, 4, gs.community, out);
    assert(hs.v[0] == THREE_OF_A_KIND);
    printf("PASS: testOmahaUsesExactlyTwoHoleCards\n");
}

// Two players: player 0 has the flush using exactly 2 hole cards + 3 comm.
// Player 1 has a straight that would only work with 1 hole card — illegal in Omaha.
// Player 1's legal best is a pair, so player 0 wins.
static void testOmahaFlushBeatsIllegalStraight()
{
    GameState gs = makeState(2, OMAHA);
    // board: 9h 8h 7h 6c 2d
    gs.community[0] = makeCard(9, HEARTS);
    gs.community[1] = makeCard(8, HEARTS);
    gs.community[2] = makeCard(7, HEARTS);
    gs.community[3] = makeCard(6, CLUBS);
    gs.community[4] = makeCard(2, DIAMONDS);
    gs.pot = 100;

    // P0: Ah Kh 3s 4d — Ah+Kh(hole) + 9h+8h+7h(comm) = Ace-high flush in hearts
    gs.players[0].hand[0] = makeCard(1,  HEARTS);  // A
    gs.players[0].hand[1] = makeCard(13, HEARTS);  // K
    gs.players[0].hand[2] = makeCard(3,  SPADES);
    gs.players[0].hand[3] = makeCard(4,  DIAMONDS);
    gs.players[0].hand_size = 4;

    // P1: 10s 5c 3h 2h — 10+5(hole) + 9+8+7(comm) = straight 10-high (legal: 2 hole + 3 comm)
    // P0 flush beats P1 straight
    gs.players[1].hand[0] = makeCard(10, SPADES);
    gs.players[1].hand[1] = makeCard(5,  CLUBS);
    gs.players[1].hand[2] = makeCard(3,  HEARTS);
    gs.players[1].hand[3] = makeCard(2,  HEARTS);
    gs.players[1].hand_size = 4;

    int winners[MAX_PLAYERS]; int wc;
    DetermineWinner(&gs, winners, &wc);
    assert(wc == 1);
    assert(winners[0] == 0); // flush beats straight
    assert(gs.players[0].points == 200);
    printf("PASS: testOmahaFlushBeatsIllegalStraight\n");
}

// The 2+3 rule must mean a full house isn't possible when the board pairs
// and the player only has one matching hole card (would need 3 hole cards).
// Hole: K-K-2-3   Board: K-A-A-5-6
// Using 3 hole cards: K+K+K(comm) would be three Kings — illegal
// Legal best: K(h1)+K(h2) + K(comm)+A(comm)+A(comm) = full house KK-KAA... wait,
// K+K(hole) + K+A+A(comm) = full house Kings full of Aces. That's valid — uses 2 hole + 3 comm.
static void testOmahaFullHouseTwoHolePlusThreeComm()
{
    GameState gs = makeState(1, OMAHA);
    gs.community[0] = makeCard(13, SPADES);   // K
    gs.community[1] = makeCard(1,  CLUBS);    // A
    gs.community[2] = makeCard(1,  HEARTS);   // A
    gs.community[3] = makeCard(5,  DIAMONDS);
    gs.community[4] = makeCard(6,  SPADES);
    gs.pot = 0;

    gs.players[0].hand[0] = makeCard(13, HEARTS);    // K
    gs.players[0].hand[1] = makeCard(13, DIAMONDS);  // K
    gs.players[0].hand[2] = makeCard(2,  CLUBS);
    gs.players[0].hand[3] = makeCard(3,  SPADES);
    gs.players[0].hand_size = 4;

    Card out[5];
    HandScore hs = BestFiveOmaha(gs.players[0].hand, 4, gs.community, out);
    // K(hole)+K(hole) + K(comm)+A(comm)+A(comm) → FULL_HOUSE Kings full of Aces
    assert(hs.v[0] == FULL_HOUSE);
    assert(hs.v[1] == 13); // trip rank = Kings
    assert(hs.v[2] == 14); // pair rank  = Aces
    printf("PASS: testOmahaFullHouseTwoHolePlusThreeComm\n");
}

// DetermineWinner picks the correct Omaha winner between two players
// where the weaker Texas hand (if evaluated naively) would be reversed.
// P0 hole: 2c 3c 4c 5c  Board: Ac 6c 7d 8d 9d
//   Naive best (ignoring rule): 5 clubs → flush
//   Legal Omaha best: 2c+3c (hole) + Ac+6c+7d → not a flush (mixed suits on 3rd comm)
//   Actually 2c+3c + Ac+6c = 4 clubs but only 3 comm cards max, pick 3:
//   Best flush: 2c+3c(hole) + Ac+6c+?  — need 3 community clubs but board only has Ac,6c (2 clubs)
//   So no flush is possible with 2 hole cards + 3 comm for P0.
//   Best: 2+3+4+5+6 straight (2hole: 2c+3c, 3comm: 4... wait 4 is not on board)
//   Let me redesign: simpler scenario.
// P0 hole: Kc Qc 2s 3s   Board: Ac Jc 10c 4d 5d
//   Legal: Kc+Qc(hole) + Ac+Jc+10c(comm) = Ace-high flush in clubs ✓
// P1 hole: Ks Qs 2d 3d   Board same
//   Legal: Ks+Qs(hole) + Ac+Jc+10c(comm) = no flush (mixed suits), best = straight A-K-Q-J-10
// Flush beats straight → P0 wins
static void testOmahaWinnerFlushVsStraight()
{
    GameState gs = makeState(2, OMAHA);
    gs.community[0] = makeCard(1,  CLUBS);    // Ac
    gs.community[1] = makeCard(11, CLUBS);    // Jc
    gs.community[2] = makeCard(10, CLUBS);    // 10c
    gs.community[3] = makeCard(4,  DIAMONDS);
    gs.community[4] = makeCard(5,  DIAMONDS);
    gs.pot = 200;

    gs.players[0].hand[0] = makeCard(13, CLUBS);    // Kc
    gs.players[0].hand[1] = makeCard(12, CLUBS);    // Qc
    gs.players[0].hand[2] = makeCard(2,  SPADES);
    gs.players[0].hand[3] = makeCard(3,  SPADES);
    gs.players[0].hand_size = 4;

    gs.players[1].hand[0] = makeCard(13, SPADES);   // Ks
    gs.players[1].hand[1] = makeCard(12, SPADES);   // Qs
    gs.players[1].hand[2] = makeCard(2,  DIAMONDS);
    gs.players[1].hand[3] = makeCard(3,  DIAMONDS);
    gs.players[1].hand_size = 4;

    int winners[MAX_PLAYERS]; int wc;
    DetermineWinner(&gs, winners, &wc);
    assert(wc == 1);
    assert(winners[0] == 0); // P0 flush (clubs) beats P1 straight
    assert(gs.players[0].points == 300);
    printf("PASS: testOmahaWinnerFlushVsStraight\n");
}

// BestFiveOmaha outarray: confirm the 5 returned cards are valid (2 from hole, 3 from comm)
static void testOmahaBestFiveOutCards()
{
    // P hole: Ah As 2c 3c   Board: Ad Kd Qd Jd 10d
    // Best legal: Ah+As(hole) + Ad+Kd+Qd(comm) = three Aces
    Card hole[4] = {
        makeCard(1,  HEARTS),   // Ah
        makeCard(1,  SPADES),   // As
        makeCard(2,  CLUBS),
        makeCard(3,  CLUBS),
    };
    Card comm[5] = {
        makeCard(1,  DIAMONDS), // Ad
        makeCard(13, DIAMONDS), // Kd
        makeCard(12, DIAMONDS), // Qd
        makeCard(11, DIAMONDS), // Jd
        makeCard(10, DIAMONDS), // 10d
    };
    Card out[5];
    HandScore hs = BestFiveOmaha(hole, 4, comm, out);
    assert(hs.v[0] == THREE_OF_A_KIND);

    // verify out[]: exactly 2 cards must come from hole[], 3 from comm[]
    int fromHole = 0, fromComm = 0;
    for (int i = 0; i < 5; i++) {
        bool inHole = false, inComm = false;
        for (int h = 0; h < 4; h++)
            if (out[i].rank == hole[h].rank && out[i].suit == hole[h].suit) inHole = true;
        for (int c = 0; c < 5; c++)
            if (out[i].rank == comm[c].rank && out[i].suit == comm[c].suit) inComm = true;
        if (inHole) fromHole++;
        else if (inComm) fromComm++;
    }
    assert(fromHole == 2);
    assert(fromComm == 3);
    printf("PASS: testOmahaBestFiveOutCards\n");
}

// Omaha split pot: both players make THREE_OF_A_KIND 2-2-2 with Q-J kicker
// Board: 2h 2d 2c Kh 5d
// P0 hole: Js Qs Xs Xs  P1 hole: Jd Qd Yd Yd
// Best legal for both: J+Q(hole) + 2+2+2(comm) = 222QJ → identical hand → split
static void testOmahaSplitPot()
{
    GameState gs = makeState(2, OMAHA);
    gs.community[0] = makeCard(2,  HEARTS);
    gs.community[1] = makeCard(2,  DIAMONDS);
    gs.community[2] = makeCard(2,  CLUBS);
    gs.community[3] = makeCard(13, HEARTS);   // K — not used in best hand
    gs.community[4] = makeCard(5,  DIAMONDS); // 5 — not used in best hand
    gs.pot = 100;

    gs.players[0].hand[0] = makeCard(11, SPADES);   // J
    gs.players[0].hand[1] = makeCard(12, SPADES);   // Q
    gs.players[0].hand[2] = makeCard(3,  SPADES);
    gs.players[0].hand[3] = makeCard(4,  SPADES);
    gs.players[0].hand_size = 4;

    gs.players[1].hand[0] = makeCard(11, DIAMONDS); // J
    gs.players[1].hand[1] = makeCard(12, DIAMONDS); // Q
    gs.players[1].hand[2] = makeCard(6,  HEARTS);
    gs.players[1].hand[3] = makeCard(7,  HEARTS);
    gs.players[1].hand_size = 4;

    int winners[MAX_PLAYERS]; int wc;
    DetermineWinner(&gs, winners, &wc);
    assert(wc == 2);
    assert(gs.players[0].points == 150);
    assert(gs.players[1].points == 150);
    printf("PASS: testOmahaSplitPot\n");
}

// ── main ─────────────────────────────────────────────────────────────────────

int main()
{
    printf("=== EvalFive ===\n");
    testEvalRoyalFlush();
    testEvalStraightFlush();
    testEvalFourOfAKind();
    testEvalFullHouse();
    testEvalFlush();
    testEvalStraight();
    testEvalLowStraight();
    testEvalThreeOfAKind();
    testEvalTwoPair();
    testEvalPair();
    testEvalHighCard();
    testEvalAnteaterFlushBeatsFlush();
    testEvalAnteaterRoyalFlush();
    testEval67Hand();

    printf("\n=== HandScore ordering ===\n");
    testHandOrdering();
    testPairTiebreaker();

    printf("\n=== DealCards ===\n");
    testDealHoldem();
    testDealOmaha();
    testDealSevenStud();
    testDealSkipsFolded();
    testDealSkipsDisconnected();

    printf("\n=== DetermineWinner ===\n");
    testWinnerHigherPairWins();
    testWinnerFoldedPlayerExcluded();
    testWinnerPotAwarded();

    printf("\n=== Split Pot ===\n");
    testSplitPotTwoWay();
    testSplitPotThreeWay();
    testSplitPotOddRemainder();
    testSplitPotFloorDivision();
    testSplitPotSevenWay();
    testSplitPotBoardPlaysPair();
    testNonSplitDifferentKicker();
    testSplitPotHighCardBoard();
    testSplitPotIgnoresFolded();

    printf("\n=== Omaha evaluation ===\n");
    testOmahaUsesExactlyTwoHoleCards();
    testOmahaFlushBeatsIllegalStraight();
    testOmahaFullHouseTwoHolePlusThreeComm();
    testOmahaWinnerFlushVsStraight();
    testOmahaBestFiveOutCards();
    testOmahaSplitPot();

    printf("\n=== NextTurn ===\n");
    testNextTurnBasic();
    testNextTurnSkipsFolded();
    testNextTurnSkipsDisconnected();
    testNextTurnWrapsWithGaps();

    printf("\nAll tests passed.\n");
    return 0;
}
