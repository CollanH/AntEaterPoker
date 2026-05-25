#include "game.h"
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

void fillStandardDeck(GameState *gs)
{
    int idx;
    int suit;
    int rank;

    idx = 0;
    for (suit = SPADES; suit <= DIAMONDS; suit++)
    {
        for (rank = 1; rank <= 13; rank++)
        {
            gs->deck[idx++] = makeCard(rank, suit);
        }
    }
    gs->deck_size = idx;
}

// ── eval_five tests ───────────────────────────────────────────────────────────

void testEvalRoyalFlush()
{
    Card hand[5];
    HandScore s;

    hand[0] = makeCard(1,  HEARTS);
    hand[1] = makeCard(13, HEARTS);
    hand[2] = makeCard(12, HEARTS);
    hand[3] = makeCard(11, HEARTS);
    hand[4] = makeCard(10, HEARTS);
    s = eval_five(hand, TEXASHOLDEM);
    assert(s.v[0] == ROYAL_FLUSH);
    printf("PASS: testEvalRoyalFlush\n");
}

void testEvalStraightFlush()
{
    Card hand[5];
    HandScore s;

    hand[0] = makeCard(9, CLUBS); hand[1] = makeCard(8, CLUBS); hand[2] = makeCard(7, CLUBS);
    hand[3] = makeCard(6, CLUBS); hand[4] = makeCard(5, CLUBS);
    s = eval_five(hand, TEXASHOLDEM);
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
    s = eval_five(hand, TEXASHOLDEM);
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
    s = eval_five(hand, TEXASHOLDEM);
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
    s = eval_five(hand, TEXASHOLDEM);
    assert(s.v[0] == FLUSH);
    printf("PASS: testEvalFlush\n");
}

void testEvalStraight()
{
    Card hand[5];
    HandScore s;

    hand[0] = makeCard(5, SPADES);  hand[1] = makeCard(6, HEARTS); hand[2] = makeCard(7, CLUBS);
    hand[3] = makeCard(8, DIAMONDS); hand[4] = makeCard(9, SPADES);
    s = eval_five(hand, TEXASHOLDEM);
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
    s = eval_five(hand, TEXASHOLDEM);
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
    s = eval_five(hand, TEXASHOLDEM);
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
    s = eval_five(hand, TEXASHOLDEM);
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
    s = eval_five(hand, TEXASHOLDEM);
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
    s = eval_five(hand, TEXASHOLDEM);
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
    sa = eval_five(anteaterHand, ANTEATER_MODE);
    sr = eval_five(regularHand,  ANTEATER_MODE);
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
    s = eval_five(hand, ANTEATER_MODE);
    assert(s.v[0] == ANTEATER_ROYAL_FLUSH);
    printf("PASS: testEvalAnteaterRoyalFlush\n");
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

    srf   = eval_five(rf,   TEXASHOLDEM);
    ssf   = eval_five(sf,   TEXASHOLDEM);
    sfoak = eval_five(foak, TEXASHOLDEM);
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
    sh = eval_five(highPair, TEXASHOLDEM);
    sl = eval_five(lowPair,  TEXASHOLDEM);
    assert(sh > sl);
    printf("PASS: testPairTiebreaker\n");
}

// ── deal_cards tests ──────────────────────────────────────────────────────────

void testDealHoldem()
{
    GameState gs;
    int i;

    gs = makeState(3, TEXASHOLDEM);
    fillStandardDeck(&gs);
    deal_cards(&gs);
    for (i = 0; i < 3; i++)
    {
        assert(gs.players[i].hand_size == 2);
    }
    assert(gs.deck_size == 52 - 6);
    printf("PASS: testDealHoldem\n");
}

void testDealOmaha()
{
    GameState gs;
    int i;

    gs = makeState(3, OMAHA);
    fillStandardDeck(&gs);
    deal_cards(&gs);
    for (i = 0; i < 3; i++)
    {
        assert(gs.players[i].hand_size == 4);
    }
    assert(gs.deck_size == 52 - 12);
    printf("PASS: testDealOmaha\n");
}

void testDealSevenStud()
{
    GameState gs;
    int i;

    gs = makeState(2, SEVENSTUD);
    fillStandardDeck(&gs);
    deal_cards(&gs);
    for (i = 0; i < 2; i++)
    {
        assert(gs.players[i].hand_size == 7);
    }
    assert(gs.deck_size == 52 - 14);
    printf("PASS: testDealSevenStud\n");
}

void testDealSkipsFolded()
{
    GameState gs;

    gs = makeState(3, TEXASHOLDEM);
    fillStandardDeck(&gs);
    gs.players[1].folded = 1;
    deal_cards(&gs);
    assert(gs.players[0].hand_size == 2);
    assert(gs.players[1].hand_size == 0);
    assert(gs.players[2].hand_size == 2);
    printf("PASS: testDealSkipsFolded\n");
}

void testDealSkipsDisconnected()
{
    GameState gs;

    gs = makeState(3, TEXASHOLDEM);
    fillStandardDeck(&gs);
    gs.players[0].connected = 0;
    deal_cards(&gs);
    assert(gs.players[0].hand_size == 0);
    assert(gs.players[1].hand_size == 2);
    assert(gs.players[2].hand_size == 2);
    printf("PASS: testDealSkipsDisconnected\n");
}

// ── determine_winner tests ────────────────────────────────────────────────────

void testWinnerHigherPairWins()
{
    GameState gs;
    int winner;

    gs = makeState(2, TEXASHOLDEM);
    gs.community[0] = makeCard(2, SPADES);
    gs.community[1] = makeCard(3, CLUBS);
    gs.community[2] = makeCard(4, HEARTS);
    gs.community[3] = makeCard(5, DIAMONDS);
    gs.community[4] = makeCard(6, SPADES);

    gs.players[0].hand[0] = makeCard(13, SPADES);
    gs.players[0].hand[1] = makeCard(13, CLUBS);
    gs.players[0].hand_size = 2;

    gs.players[1].hand[0] = makeCard(11, SPADES);
    gs.players[1].hand[1] = makeCard(11, CLUBS);
    gs.players[1].hand_size = 2;

    gs.pot = 50;
    winner = determine_winner(&gs);
    assert(winner == 0);
    assert(gs.players[0].points == 150);
    assert(gs.pot == 0);
    printf("PASS: testWinnerHigherPairWins\n");
}

void testWinnerFoldedPlayerExcluded()
{
    GameState gs;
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
    winner = determine_winner(&gs);
    assert(winner != 0);
    printf("PASS: testWinnerFoldedPlayerExcluded\n");
}

void testWinnerPotAwarded()
{
    GameState gs;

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
    determine_winner(&gs);
    assert(gs.pot == 0);
    assert(gs.players[0].points + gs.players[1].points == 280);
    printf("PASS: testWinnerPotAwarded\n");
}

// ── next_turn tests ───────────────────────────────────────────────────────────

void testNextTurnBasic()
{
    GameState gs;

    gs = makeState(3, TEXASHOLDEM);
    gs.current_seat = 0;
    next_turn(&gs);
    assert(gs.current_seat == 1);
    next_turn(&gs);
    assert(gs.current_seat == 2);
    next_turn(&gs);
    assert(gs.current_seat == 0);
    printf("PASS: testNextTurnBasic\n");
}

void testNextTurnSkipsFolded()
{
    GameState gs;

    gs = makeState(3, TEXASHOLDEM);
    gs.current_seat = 0;
    gs.players[1].folded = 1;
    next_turn(&gs);
    assert(gs.current_seat == 2);
    printf("PASS: testNextTurnSkipsFolded\n");
}

void testNextTurnSkipsDisconnected()
{
    GameState gs;

    gs = makeState(3, TEXASHOLDEM);
    gs.current_seat = 0;
    gs.players[1].connected = 0;
    next_turn(&gs);
    assert(gs.current_seat == 2);
    printf("PASS: testNextTurnSkipsDisconnected\n");
}

void testNextTurnWrapsWithGaps()
{
    GameState gs;

    gs = makeState(4, TEXASHOLDEM);
    gs.current_seat = 3;
    gs.players[0].folded = 1;
    next_turn(&gs);
    assert(gs.current_seat == 1);
    printf("PASS: testNextTurnWrapsWithGaps\n");
}

// ── main ─────────────────────────────────────────────────────────────────────

int main()
{
    printf("=== eval_five ===\n");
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

    printf("\n=== HandScore ordering ===\n");
    testHandOrdering();
    testPairTiebreaker();

    printf("\n=== deal_cards ===\n");
    testDealHoldem();
    testDealOmaha();
    testDealSevenStud();
    testDealSkipsFolded();
    testDealSkipsDisconnected();

    printf("\n=== determine_winner ===\n");
    testWinnerHigherPairWins();
    testWinnerFoldedPlayerExcluded();
    testWinnerPotAwarded();

    printf("\n=== next_turn ===\n");
    testNextTurnBasic();
    testNextTurnSkipsFolded();
    testNextTurnSkipsDisconnected();
    testNextTurnWrapsWithGaps();

    printf("\nAll tests passed.\n");
    return 0;
}
