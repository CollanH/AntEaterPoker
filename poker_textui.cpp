#include "bot.h"
#include "game.h"
#include "deck.hpp"
#include <cstdio>
#include <cstring>
#include <cstdlib>

#define TOTAL_SEATS 4
#define SMALL_BLIND 5
#define BIG_BLIND   10
#define START_PTS   500
#define RAISE_COUNT 6

static const int  RAISE_OPTS[RAISE_COUNT] = {5, 10, 25, 50, 100, 500};
static const char *SUIT_CH[]  = {"S", "C", "H", "D", "A"};
static const char *RANK_CH[]  = {"?","A","2","3","4","5","6","7","8","9","10","J","Q","K","ANT"};
static const char *RANK_NAMES[] = {
    "High Card", "Pair", "Two Pair", "Three of a Kind", "Straight", "Flush",
    "Full House", "Four of a Kind", "Straight Flush", "Royal Flush",
    "Anteater Flush", "Anteater Straight Flush", "Anteater Royal Flush"
};
static const char *SEAT_NAME[] = {"You", "Anita", "Aldrich", "Antsy"};
static BotProfile  SEAT_BOT[]  = {BOT_ZOTTY, BOT_ANITA, BOT_ALDRICH, BOT_ANTSY};

//function declarations
static void  printCard(Card c);
static void  printHand(const Player *p);
static int   countActive(const GameState *gs);
static int   nextSeat(const GameState *gs, int from);
static void  awardFold(GameState *gs);
static int   bettingRound(GameState *gs, int startSeat, int *currentBet, int playerBet[], int commN);

static void printCard(Card c)
{
    printf("[%s%s]", RANK_CH[c.rank], SUIT_CH[c.suit]);
}

static void printHand(const Player *p)
{
    int i;
    for (i = 0; i < p->hand_size; i++)
    {
        printCard(p->hand[i]);
        if (i < p->hand_size - 1) printf(" ");
    }
}

static int countActive(const GameState *gs)
{
    int i;
    int n;
    n = 0;
    for (i = 0; i < TOTAL_SEATS; i++)
    {
        if (gs->players[i].connected && !gs->players[i].folded) n++;
    }
    return n;
}

//returns next connected non-folded seat after from
static int nextSeat(const GameState *gs, int from)
{
    int i;
    int seat;
    for (i = 1; i <= TOTAL_SEATS; i++)
    {
        seat = (from + i) % TOTAL_SEATS;
        if (gs->players[seat].connected && !gs->players[seat].folded)
            return seat;
    }
    return from;
}

static void awardFold(GameState *gs)
{
    int i;
    for (i = 0; i < TOTAL_SEATS; i++)
    {
        if (!gs->players[i].connected || gs->players[i].folded) continue;
        printf("  %s wins %d pts (everyone else folded).\n", SEAT_NAME[i], gs->pot);
        gs->players[i].points += gs->pot;
        gs->pot = 0;
        return;
    }
}

//runs one betting street — returns 1 if hand continues, 0 if everyone folded
static int bettingRound(GameState *gs, int startSeat, int *currentBet, int playerBet[], int commN)
{
    int       seat;
    int       i;
    int       done;
    int       acted[TOTAL_SEATS];
    int       callAmt;
    int       raiseAmt;
    int       pick;
    char      buf[64];
    BotAction ba;

    memset(acted, 0, sizeof(acted));
    seat = startSeat;

    while (1)
    {
        done = 1;
        for (i = 0; i < TOTAL_SEATS; i++)
        {
            if (!gs->players[i].connected || gs->players[i].folded) continue;
            if (!acted[i] || (playerBet[i] < *currentBet && gs->players[i].points > 0))
            {
                done = 0;
                break;
            }
        }
        if (done) break;

        if (!gs->players[seat].connected || gs->players[seat].folded)
        {
            seat = (seat + 1) % TOTAL_SEATS;
            continue;
        }

        if (acted[seat] && playerBet[seat] >= *currentBet)
        {
            seat = (seat + 1) % TOTAL_SEATS;
            continue;
        }

        callAmt = *currentBet - playerBet[seat];
        if (callAmt > gs->players[seat].points)
            callAmt = gs->players[seat].points;

        printf("\n");

        if (seat == 0)
        {
            printf("  Board: ");
            for (i = 0; i < commN; i++) printCard(gs->community[i]);
            if (commN == 0) printf("(none)");
            printf("\n");
            printf("  Your hand: ");
            printHand(&gs->players[0]);
            printf("\n");
            printf("  Pot: %d  |  Your pts: %d\n", gs->pot, gs->players[0].points);

            if (callAmt == 0)
                printf("  (c)heck  (r)aise  (f)old\n> ");
            else
                printf("  (c)all %d  (r)aise  (f)old\n> ", callAmt);

            fflush(stdout);
            if (!fgets(buf, sizeof(buf), stdin)) break;

            if (buf[0] == 'f')
            {
                gs->players[0].folded = 1;
                printf("  You fold.\n");
                acted[0] = 1;
            }
            else if (buf[0] == 'r')
            {
                printf("  Raise amount: ");
                for (i = 0; i < RAISE_COUNT; i++)
                {
                    if (RAISE_OPTS[i] <= gs->players[seat].points)
                        printf("(%d)%d ", i + 1, RAISE_OPTS[i]);
                }
                printf("\n> ");
                fflush(stdout);
                fgets(buf, sizeof(buf), stdin);

                pick = atoi(buf) - 1;
                if (pick < 0 || pick >= RAISE_COUNT) pick = 0;
                raiseAmt = RAISE_OPTS[pick];
                if (raiseAmt > gs->players[seat].points - callAmt)
                    raiseAmt = gs->players[seat].points - callAmt;
                if (raiseAmt < 0) raiseAmt = 0;

                gs->players[seat].points -= callAmt + raiseAmt;
                gs->pot                  += callAmt + raiseAmt;
                playerBet[seat]          += callAmt + raiseAmt;
                *currentBet               = playerBet[seat];

                for (i = 0; i < TOTAL_SEATS; i++) acted[i] = 0;
                acted[seat] = 1;
                printf("  You raise by %d (total this street: %d).\n",
                       raiseAmt, playerBet[seat]);
            }
            else
            {
                gs->players[seat].points -= callAmt;
                gs->pot                  += callAmt;
                playerBet[seat]          += callAmt;
                acted[seat]               = 1;
                if (callAmt == 0)
                    printf("  You check.\n");
                else
                    printf("  You call %d.\n", callAmt);
            }
        }
        else
        {
            ba = BotDecide(SEAT_BOT[seat], gs, seat, callAmt);

            if (ba.type == BOT_ACTION_FOLD && callAmt > 0)
            {
                gs->players[seat].folded = 1;
                printf("  %s folds.\n", SEAT_NAME[seat]);
                acted[seat] = 1;
            }
            else if (ba.type == BOT_ACTION_RAISE
                     && ba.amount > 0
                     && gs->players[seat].points > callAmt)
            {
                raiseAmt = ba.amount;
                if (raiseAmt > gs->players[seat].points - callAmt)
                    raiseAmt = gs->players[seat].points - callAmt;

                gs->players[seat].points -= callAmt + raiseAmt;
                gs->pot                  += callAmt + raiseAmt;
                playerBet[seat]          += callAmt + raiseAmt;
                *currentBet               = playerBet[seat];

                for (i = 0; i < TOTAL_SEATS; i++) acted[i] = 0;
                acted[seat] = 1;
                printf("  %s raises by %d (total this street: %d).\n",
                       SEAT_NAME[seat], raiseAmt, playerBet[seat]);
            }
            else
            {
                if (callAmt > gs->players[seat].points)
                    callAmt = gs->players[seat].points;
                gs->players[seat].points -= callAmt;
                gs->pot                  += callAmt;
                playerBet[seat]          += callAmt;
                acted[seat]               = 1;
                if (callAmt == 0)
                    printf("  %s checks.\n", SEAT_NAME[seat]);
                else
                    printf("  %s calls %d.\n", SEAT_NAME[seat], callAmt);
            }
        }

        if (countActive(gs) == 1)
        {
            awardFold(gs);
            return 0;
        }

        seat = (seat + 1) % TOTAL_SEATS;
    }
    return 1;
}

static const char *PROFILE_LABEL[] = {
    "Zotty   (The Chaos)",
    "Anita   (The Strategist)",
    "Aldrich (The Expert)",
    "Antsy   (The Gambler)"
};

static void selectBots(char seatNames[TOTAL_SEATS][32])
{
    int  seat;
    int  pick;
    char buf[64];

    printf("\n  Bot profiles:\n");
    printf("    (1) Zotty   — random chaos, bluffs constantly\n");
    printf("    (2) Anita   — strategist, uses pot odds\n");
    printf("    (3) Aldrich — expert, Monte Carlo simulation\n");
    printf("    (4) Antsy   — gambler, always all-in\n\n");

    for (seat = 1; seat < TOTAL_SEATS; seat++)
    {
        printf("  Seat %d profile (1-4, Enter=default %s): ",
               seat, PROFILE_LABEL[SEAT_BOT[seat]]);
        fflush(stdout);
        fgets(buf, sizeof(buf), stdin);
        pick = atoi(buf) - 1;
        if (pick >= 0 && pick <= 3)
        {
            SEAT_BOT[seat] = (BotProfile)pick;
            strncpy(seatNames[seat], PROFILE_LABEL[pick], 31);
        }
    }
}

int main()
{
    GameState    gs;
    DeckManager *deck;
    int          playerBet[TOTAL_SEATS];
    int          currentBet;
    int          dealerSeat;
    int          sbSeat;
    int          bbSeat;
    int          firstSeat;
    int          winner;
    int          potAmt;
    int          i;
    int          round;
    int          connected;
    int          humanIn;
    char         buf[64];
    char         seatNames[TOTAL_SEATS][32];
    Card         pool[7];
    HandScore    hs;

restart:
    memset(&gs, 0, sizeof(gs));
    gs.game_mode   = TEXASHOLDEM;
    gs.num_players = TOTAL_SEATS;

    //reset default bot assignments
    SEAT_BOT[0] = BOT_ZOTTY;
    SEAT_BOT[1] = BOT_ANITA;
    SEAT_BOT[2] = BOT_ALDRICH;
    SEAT_BOT[3] = BOT_ANTSY;

    for (i = 0; i < TOTAL_SEATS; i++)
        strncpy(seatNames[i], PROFILE_LABEL[SEAT_BOT[i]], 31);
    strncpy(seatNames[0], "You", 31);

    printf("+=================================+\n");
    printf("|   ANTEATER POKER -- TEXT UI     |\n");
    printf("|   Texas Hold'em vs Bots         |\n");
    printf("+=================================+\n");

    selectBots(seatNames);

    for (i = 0; i < TOTAL_SEATS; i++)
    {
        gs.players[i].connected = 1;
        gs.players[i].points    = START_PTS;
        gs.players[i].seat      = i;
        strncpy(gs.players[i].name, seatNames[i], 31);
    }

    dealerSeat = 0;
    round      = 1;

    printf("\n  Seat 0: You\n");
    for (i = 1; i < TOTAL_SEATS; i++)
        printf("  Seat %d: %s\n", i, seatNames[i]);
    printf("  Starting pts: %d | Blinds: %d/%d\n\n",
           START_PTS, SMALL_BLIND, BIG_BLIND);

    while (1)
    {
        connected = 0;
        humanIn   = 0;
        for (i = 0; i < TOTAL_SEATS; i++)
        {
            gs.players[i].connected = (gs.players[i].points > 0) ? 1 : 0;
            if (gs.players[i].connected)
            {
                connected++;
                if (i == 0) humanIn = 1;
            }
        }

        if (!humanIn)
        {
            printf("\nYou are out of points. Game over!\n");
            break;
        }
        if (connected < 2)
        {
            printf("\nOnly one player remains — You win the game!\n");
            break;
        }

        printf("\n---------------------------------\n");
        printf("  ROUND %d   Dealer: %s\n", round, SEAT_NAME[dealerSeat]);
        printf("---------------------------------\n");
        printf("  Points:");
        for (i = 0; i < TOTAL_SEATS; i++)
        {
            if (gs.players[i].connected)
                printf("  %s=%d", SEAT_NAME[i], gs.players[i].points);
            else
                printf("  %s=OUT", SEAT_NAME[i]);
        }
        printf("\n");

        for (i = 0; i < TOTAL_SEATS; i++)
        {
            gs.players[i].folded    = 0;
            gs.players[i].hand_size = 0;
            playerBet[i]            = 0;
        }
        memset(gs.community, 0, sizeof(gs.community));
        gs.pot = 0;

        sbSeat    = nextSeat(&gs, dealerSeat);
        bbSeat    = nextSeat(&gs, sbSeat);
        firstSeat = nextSeat(&gs, bbSeat);

        gs.players[sbSeat].points -= SMALL_BLIND;
        gs.pot                    += SMALL_BLIND;
        playerBet[sbSeat]          = SMALL_BLIND;

        gs.players[bbSeat].points -= BIG_BLIND;
        gs.pot                    += BIG_BLIND;
        playerBet[bbSeat]          = BIG_BLIND;

        currentBet      = BIG_BLIND;
        gs.current_seat = firstSeat;

        printf("  %s posts small blind (%d)\n", SEAT_NAME[sbSeat], SMALL_BLIND);
        printf("  %s posts big blind (%d)\n",   SEAT_NAME[bbSeat], BIG_BLIND);

        deck = new DeckManager(gs);
        deck->setupDeck(TEXASHOLDEM);
        deck->dealHoleCards();
        gs.phase = PREFLOP;

        do
        {
            printf("\n-- PRE-FLOP ---------------------\n");
            if (!bettingRound(&gs, firstSeat, &currentBet, playerBet, 0)) break;

            gs.phase = FLOP;
            deck->dealCommunityCards(3);
            gs.phase   = FLOP;
            currentBet = 0;
            memset(playerBet, 0, sizeof(playerBet));
            printf("\n-- FLOP -------------------------\n  Board: ");
            for (i = 0; i < 3; i++) printCard(gs.community[i]);
            printf("\n");
            if (!bettingRound(&gs, nextSeat(&gs, dealerSeat), &currentBet, playerBet, 3)) break;

            gs.phase = TURN;
            deck->dealCommunityCards(1);
            gs.phase   = TURN;
            currentBet = 0;
            memset(playerBet, 0, sizeof(playerBet));
            printf("\n-- TURN -------------------------\n  Board: ");
            for (i = 0; i < 4; i++) printCard(gs.community[i]);
            printf("\n");
            if (!bettingRound(&gs, nextSeat(&gs, dealerSeat), &currentBet, playerBet, 4)) break;

            gs.phase = RIVER;
            deck->dealCommunityCards(1);
            gs.phase   = RIVER;
            currentBet = 0;
            memset(playerBet, 0, sizeof(playerBet));
            printf("\n-- RIVER ------------------------\n  Board: ");
            for (i = 0; i < 5; i++) printCard(gs.community[i]);
            printf("\n");
            if (!bettingRound(&gs, nextSeat(&gs, dealerSeat), &currentBet, playerBet, 5)) break;

            gs.phase = SHOWDOWN;
            printf("\n-- SHOWDOWN ---------------------\n");
            printf("  Board: ");
            for (i = 0; i < 5; i++) printCard(gs.community[i]);
            printf("\n");

            for (i = 0; i < TOTAL_SEATS; i++)
            {
                if (!gs.players[i].connected || gs.players[i].folded) continue;
                printf("  %s: ", SEAT_NAME[i]);
                printHand(&gs.players[i]);

                memcpy(pool, gs.players[i].hand, gs.players[i].hand_size * sizeof(Card));
                memcpy(pool + gs.players[i].hand_size, gs.community, 5 * sizeof(Card));
                hs = best_hand(pool, gs.players[i].hand_size + 5, TEXASHOLDEM);
                printf("  -> %s\n",
                       (hs.v[0] >= 0 && hs.v[0] <= 12) ? RANK_NAMES[hs.v[0]] : "?");
            }

            potAmt = gs.pot;
            winner = determine_winner(&gs);
            if (winner >= 0)
                printf("\n  ** %s wins %d pts! **\n", SEAT_NAME[winner], potAmt);
            else
                printf("\n  Tie — pot split!\n");
            gs.pot = 0;

        } while (0);

        delete deck;

        dealerSeat = nextSeat(&gs, dealerSeat);
        round++;

        printf("\nEnter to continue, q to quit: ");
        fflush(stdout);
        if (!fgets(buf, sizeof(buf), stdin)) break;
        if (buf[0] == 'q' || buf[0] == 'Q') break;
    }

    printf("\n=================================\n");
    printf("  FINAL STANDINGS\n");
    printf("=================================\n");
    for (i = 0; i < TOTAL_SEATS; i++)
        printf("  %s: %d pts\n", seatNames[i], gs.players[i].points);

    printf("\nPlay again? (y/n): ");
    fflush(stdout);
    fgets(buf, sizeof(buf), stdin);
    if (buf[0] == 'y' || buf[0] == 'Y')
        goto restart;

    return 0;
}
