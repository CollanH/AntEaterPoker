#include "network.hpp"
#include "game.h"
#include "deck.hpp"
#include "bot.h"
#include "gui_server.hpp"
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <string>
#include <sstream>

static Server     server(MAX_PLAYERS);
static ServerUI  *g_ui            = nullptr;
static GameState  g_gameState;
static GameMode   g_pendingMode  = TEXASHOLDEM;
static int        g_realCount    = 0;
static bool       g_isBot[MAX_PLAYERS];
static BotProfile g_botProfile[MAX_PLAYERS];
static int        g_seatFd[MAX_PLAYERS];   // seat → client fd for real players

/* -------- Game Loop State -------- */
static bool g_gameActive          = false;
static int  g_currentBet          = 0;      // chips needed to call
static int  g_lastRaise           = 0;      // size of the last raise increment — minimum re-raise
static int  g_playerBets[MAX_PLAYERS];      // chips each player put in this round
static bool g_acted[MAX_PLAYERS];            // has player acted this betting round?
static int  g_botDelay            = 0;      // poll ticks before next bot action (~100ms each)
static int  g_newRoundDelay       = 0;      // ticks after showdown before next round auto-starts
static bool g_equityEnabled       = false;  // when true, broadcast win equity after each state
static const int kTurnTimeLimitSeconds = 20;
static int  g_pvpWaitSecs        = 0;      // server-side PvP waiting room countdown (seconds)
static int  g_pvpWaitTicks       = 0;      // 100ms ticks within current second (10 per second)
static int  g_gameOverDelay      = 0;      // ticks until END is broadcast after last-player-wins

// strips protocol delimiter/control characters from untrusted client text
// (e.g. usernames) so they can't desync the ':'/'|' delimited wire format
static std::string serverSanitizeName(const std::string &raw)
{
    std::string out;
    for (char c : raw)
    {
        if (c == ':' || c == '|' || static_cast<unsigned char>(c) < 0x20)
            continue;
        out += c;
    }
    return out;
}

/* -------- Card Formatting -------- */

static std::string cardStr(Card c)
{
    char buf[8];
    const char *rank;
    char rankBuf[4];
    switch (c.rank) {
        case 1:  rank = "A";  break;
        case 11: rank = "J";  break;
        case 12: rank = "Q";  break;
        case 13: rank = "K";  break;
        case 14: rank = "★1"; break;
        case 15: rank = "★2"; break;
        default: snprintf(rankBuf, sizeof(rankBuf), "%d", c.rank); rank = rankBuf; break;
    }
    const char *suit;
    switch (c.suit) {
        case SPADES:   suit = "S"; break;
        case HEARTS:   suit = "H"; break;
        case DIAMONDS: suit = "D"; break;
        case CLUBS:    suit = "C"; break;
        case ANTEATER: suit = "★"; break;
        default:       suit = "?"; break;
    }
    snprintf(buf, sizeof(buf), "%s%s", rank, suit);
    return buf;
}

static std::string fiveCardsStr(Card cards[5])
{
    std::string s;
    for (int i = 0; i < 5; i++) {
        if (i > 0) s += " ";
        s += cardStr(cards[i]);
    }
    return s;
}

static const char *pendingModeStr(void)
{
    switch (g_pendingMode)
    {
        case TEXASHOLDEM:   return "TEXASHOLDEM";
        case ANTEATER_MODE: return "ANTEATER_MODE";
        case OMAHA:         return "OMAHA";
        case SEVENSTUD:     return "SEVENSTUD";
        default:            return "TEXASHOLDEM";
    }
}

/* -------- Forward Declarations -------- */
static void broadcastEquityIfEnabled(void);
static void serverNotifyTurn(void);
static void serverAdvanceTurn(void);
static void serverBroadcastLastAction(const char *message);
static bool serverStopIfOnlyBotsRemain(void);
static bool serverCheckGameOver(void);
static void serverStartTurnTimer(void);
static bool serverEnforceTurnTimeout(void);
static std::string serverApplyAction(int seat, const char *atype, int amount);
static int serverFindHumanSeatByFd(int client_fd);
static int serverSeatSpan(void);
static void serverRefreshPlayerCounts(void);
static int serverFindJoinSeat(void);

/* -------- Game Loop Helpers -------- */

// returns number of non-folded connected players
static int serverActiveCount(void)
{
    int count;
    int i;

    count = 0;
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_gameState.players[i].connected && !g_gameState.players[i].folded)
            count++;
    }
    return count;
}

// returns next non-folded connected seat after 'from', wrapping around
static int serverNextActiveSeat(int from)
{
    int s;
    int cnt;

    s   = (from + 1) % MAX_PLAYERS;
    cnt = 0;

    while (cnt < MAX_PLAYERS)
    {
        if (g_gameState.players[s].connected && !g_gameState.players[s].folded)
            return s;
        s = (s + 1) % MAX_PLAYERS;
        cnt++;
    }
    return from; // fallback
}

// true when every active player has acted and matched the current bet (or is all-in)
static bool serverAllActed(void)
{
    int i;

    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (!g_gameState.players[i].connected || g_gameState.players[i].folded)
            continue;
        if (!g_acted[i])
            return false;
        if (g_playerBets[i] < g_currentBet && g_gameState.players[i].points > 0)
            return false;
    }
    return true;
}

static void serverBroadcastLastAction(const char *message)
{
    std::vector<int> fds = server.client_fds();
    int i;

    for (i = 0; i < (int)fds.size(); i++)
        server.send_line_to(fds[i], std::string("LAST:") + message);
}

static bool serverStopIfOnlyBotsRemain(void)
{
    int connectedHumans = 0;
    int connectedBots = 0;
    int i;

    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (!g_gameState.players[i].connected)
            continue;
        if (g_isBot[i])
            connectedBots++;
        else
            connectedHumans++;
    }

    if (connectedHumans == 0 && connectedBots > 0)
    {
        fprintf(stderr, "[SERVER] only bots remain; shutting down server\n");
        gtk_main_quit();
        return true;
    }

    return false;
}

// returns true and kicks off 10-second game-over delay when ≤1 connected player has chips
static bool serverCheckGameOver(void)
{
    int              playersWithChips;
    int              lastSeat;
    int              i;
    std::vector<int> fds;
    char             winMsg[128];
    int              f;

    playersWithChips = 0;
    lastSeat         = -1;

    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_gameState.players[i].connected && g_gameState.players[i].points > 0)
        {
            playersWithChips++;
            lastSeat = i;
        }
    }

    if (playersWithChips > 1)
        return false;

    if (playersWithChips == 1)
    {
        server.update_game_state(g_gameState);
        server.broadcast_game_state_personalized(g_seatFd, MAX_PLAYERS);
        broadcastEquityIfEnabled();
        snprintf(winMsg, sizeof(winMsg), "GAMEWIN:%s:%d",
                 g_gameState.players[lastSeat].name,
                 g_gameState.players[lastSeat].points);
        fds = server.client_fds();
        for (f = 0; f < (int)fds.size(); f++)
            server.send_line_to(fds[f], winMsg);
        fprintf(stderr, "[GAME OVER] last player standing: seat %d\n", lastSeat);
    }
    else
    {
        fprintf(stderr, "[GAME OVER] all players busted\n");
    }

    g_gameActive    = false;
    g_gameOverDelay = 100;  // 10 seconds at 100ms ticks before END is sent
    return true;
}

static void serverStartTurnTimer(void)
{
    g_gameState.turn_start_time = time(nullptr);
}

static bool serverEnforceTurnTimeout(void)
{
    std::string actionSummary;
    const time_t now = time(nullptr);

    if (!g_gameActive)
        return false;
    if (g_gameState.phase == SHOWDOWN)
        return false;
    if (g_gameState.current_seat < 0 || g_gameState.current_seat >= MAX_PLAYERS)
        return false;
    if (g_isBot[g_gameState.current_seat])
        return false;
    if (!g_gameState.players[g_gameState.current_seat].connected || g_gameState.players[g_gameState.current_seat].folded)
        return false;
    if (g_gameState.turn_start_time == 0)
        return false;
    if (now - g_gameState.turn_start_time < kTurnTimeLimitSeconds)
        return false;

    actionSummary = serverApplyAction(g_gameState.current_seat, "fold", 0);
    if (!actionSummary.empty())
        serverBroadcastLastAction(actionSummary.c_str());
    serverAdvanceTurn();
    return true;
}

static int serverFindHumanSeatByFd(int client_fd)
{
    int i;

    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (!g_isBot[i] && g_seatFd[i] == client_fd)
            return i;
    }
    return -1;
}

static int serverSeatSpan(void)
{
    int highest;
    int i;

    highest = -1;
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_gameState.players[i].connected)
            highest = i;
    }
    return highest + 1;
}

static void serverRefreshPlayerCounts(void)
{
    int humans;
    int i;

    humans = 0;
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_gameState.players[i].connected && !g_isBot[i])
            humans++;
    }

    g_realCount   = humans;
    g_gameState.num_players = serverSeatSpan();
}

static int serverFindJoinSeat(void)
{
    int i;

    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (!g_gameState.players[i].connected)
            return i;
    }

    if (!g_gameActive)
        return -1;

    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_isBot[i] && g_gameState.players[i].connected && g_gameState.players[i].folded)
            return i;
    }

    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_isBot[i] && g_gameState.players[i].connected && i != g_gameState.current_seat)
            return i;
    }

    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_isBot[i] && g_gameState.players[i].connected)
            return i;
    }

    return -1;
}

// applies a fold/check/call/raise for the given seat and updates pot + bets
static std::string serverApplyAction(int seat, const char *atype, int amount)
{
    int call_amt;
    int payment;
    int raise_amt;
    int i;
    char actor[64];
    char summary[128];

    if (seat < 0 || seat >= MAX_PLAYERS)       return "";
    if (!g_gameState.players[seat].connected)         return "";
    if (g_gameState.players[seat].folded)             return "";

    call_amt = g_currentBet - g_playerBets[seat];
    if (call_amt < 0) call_amt = 0;

    if (g_gameState.players[seat].name[0] != '\0')
        snprintf(actor, sizeof(actor), "%s", g_gameState.players[seat].name);
    else
        snprintf(actor, sizeof(actor), "Seat %d", seat + 1);

    if (strcmp(atype, "fold") == 0)
    {
        g_gameState.players[seat].folded = 1;
        g_acted[seat]             = true;
        snprintf(summary, sizeof(summary), "%s folded", actor);
    }
    else if (strcmp(atype, "check") == 0)
    {
        g_acted[seat] = true;
        snprintf(summary, sizeof(summary), "%s checked", actor);
    }
    else if (strcmp(atype, "call") == 0)
    {
        payment = (call_amt > g_gameState.players[seat].points)
                  ? g_gameState.players[seat].points : call_amt;
        g_gameState.players[seat].points -= payment;
        g_playerBets[seat]       += payment;
        g_gameState.pot                  += payment;
        g_acted[seat]              = true;
        snprintf(summary, sizeof(summary), "%s called %d", actor, payment);
    }
    else if (strcmp(atype, "raise") == 0)
    {
        if (amount < 0) amount = 0;

        // pay the call portion first
        payment = (call_amt > g_gameState.players[seat].points)
                  ? g_gameState.players[seat].points : call_amt;
        g_gameState.players[seat].points -= payment;
        g_playerBets[seat]               += payment;
        g_gameState.pot                  += payment;

        // raise on top — capped at remaining chips after paying the call
        raise_amt = (amount > g_gameState.players[seat].points)
                    ? g_gameState.players[seat].points : amount;

        if (raise_amt == 0)
        {
            // all chips went to the call; treat as a plain call-in
            g_acted[seat] = true;
            snprintf(summary, sizeof(summary), "%s called %d", actor, payment);
        }
        else
        {
            // enforce minimum re-raise: must be at least as large as the last raise
            if (g_lastRaise > 0 && raise_amt < g_lastRaise)
                raise_amt = g_lastRaise;
            // re-cap after adjustment in case it now exceeds remaining chips
            if (raise_amt > g_gameState.players[seat].points)
                raise_amt = g_gameState.players[seat].points;

            g_gameState.players[seat].points -= raise_amt;
            g_playerBets[seat]               += raise_amt;
            g_gameState.pot                  += raise_amt;
            g_currentBet                      = g_playerBets[seat];
            g_lastRaise                       = raise_amt;

            // everyone else must act again
            for (i = 0; i < MAX_PLAYERS; i++)
            {
                if (i != seat && g_gameState.players[i].connected && !g_gameState.players[i].folded)
                    g_acted[i] = false;
            }
            g_acted[seat] = true;
            snprintf(summary, sizeof(summary), "%s raised %d", actor, raise_amt);
        }
    }
    else
    {
        snprintf(summary, sizeof(summary), "%s acted", actor);
    }

    fprintf(stderr, "[ACTION] seat %d: %s %d  pot=%d\n",
            seat, atype, amount, g_gameState.pot);
    return summary;
}

// resets bets, advances phase, deals community cards, triggers showdown if needed
static void serverNextPhase(void)
{
    memset(g_playerBets, 0, sizeof(g_playerBets));
    memset(g_acted,       0, sizeof(g_acted));
    g_currentBet = 0;
    g_lastRaise  = 0;

    if (serverActiveCount() <= 1)
    {
        g_gameState.phase = SHOWDOWN;
    }
    else if (g_gameState.game_mode == SEVENSTUD)
    {
        // 7-Card Stud: deal 1 card per street before advancing phase.
        // Initial deal (dealHoleCards) gives 3 cards; each of the 4 street
        // transitions adds 1, giving 3+4 = 7 by the time we reach SHOWDOWN.
        if (g_gameState.phase != SHOWDOWN)
        {
            for (int p = 0; p < MAX_PLAYERS; p++)
            {
                if (!g_gameState.players[p].connected || g_gameState.players[p].folded)
                    continue;
                if (g_gameState.players[p].hand_size >= 7 || g_gameState.deck_size <= 0)
                    continue;
                g_gameState.players[p].hand[g_gameState.players[p].hand_size] =
                    g_gameState.deck[g_gameState.deck_size - 1];
                g_gameState.players[p].hand_size++;
                g_gameState.deck_size--;
            }
        }
        switch (g_gameState.phase)
        {
            case PREFLOP: g_gameState.phase = FLOP;     break;
            case FLOP:    g_gameState.phase = TURN;     break;
            case TURN:    g_gameState.phase = RIVER;    break;
            default:      g_gameState.phase = SHOWDOWN; break;
        }
    }
    else
    {
        switch (g_gameState.phase)
        {
            case PREFLOP:
            {
                DeckManager deck(g_gameState);
                g_gameState.phase = FLOP;
                deck.dealCommunityCards(3);
                g_gameState.phase = FLOP;
                break;
            }
            case FLOP:
            {
                DeckManager deck(g_gameState);
                g_gameState.phase = TURN;
                deck.dealCommunityCards(1);
                g_gameState.phase = TURN;
                break;
            }
            case TURN:
            {
                DeckManager deck(g_gameState);
                g_gameState.phase = RIVER;
                deck.dealCommunityCards(1);
                g_gameState.phase = RIVER;
                break;
            }
            case RIVER:
                g_gameState.phase = SHOWDOWN;
                break;
            default:
                g_gameState.phase = SHOWDOWN;
                break;
        }
    }

    if (g_gameState.phase == SHOWDOWN)
    {
        int               pot_before;
        std::vector<int>  fds;
        char              win_msg[128];
        int               winners[MAX_PLAYERS];
        int               winnerCount;
        int               w;
        int               f;

        pot_before   = g_gameState.pot;
        DetermineWinner(&g_gameState, winners, &winnerCount);
        g_gameActive = false;

        fprintf(stderr, "[SHOWDOWN] winners: %d  pot was %d\n", winnerCount, pot_before);

        server.update_game_state(g_gameState);
        server.broadcast_game_state_personalized(g_seatFd, MAX_PLAYERS);
        broadcastEquityIfEnabled();

        fds = server.client_fds();

        // compute hand name and best 5 cards for each winner
        {
            Card        bestCards[5] = {};
            HandScore   winScore     = {};
            std::string rankName;
            std::string handLabel;
            int         share;

            // get hand rank name from first winner
            {
                Player &wp = g_gameState.players[winners[0]];
                if (g_gameState.game_mode == SEVENSTUD)
                {
                    winScore = BestFiveCards(wp.hand, wp.hand_size,
                                             g_gameState.game_mode, bestCards);
                }
                else if (g_gameState.game_mode == OMAHA)
                {
                    winScore = BestFiveOmaha(wp.hand, wp.hand_size,
                                             g_gameState.community, bestCards);
                }
                else
                {
                    Card pool[7];
                    int  pSz = 0;
                    for (int i = 0; i < wp.hand_size; i++) pool[pSz++] = wp.hand[i];
                    for (int i = 0; i < 5; i++)            pool[pSz++] = g_gameState.community[i];
                    winScore = BestFiveCards(pool, pSz, g_gameState.game_mode, bestCards);
                }
                rankName = HandRankName((HandRank)winScore.v[0]);
            }

            share = pot_before / winnerCount;

            if (winnerCount == 1)
            {
                // single winner: "Pair|8S 8D KC QC 10H"  (| → \n on client)
                handLabel = rankName + "|" + fiveCardsStr(bestCards);
                snprintf(win_msg, sizeof(win_msg), "WIN:%s:%d:%s",
                         g_gameState.players[winners[0]].name,
                         pot_before, handLabel.c_str());
                for (f = 0; f < (int)fds.size(); f++)
                    server.send_line_to(fds[f], win_msg);
            }
            else
            {
                // split: "Pair|Player1: 8S 8D KC QC 10H|Player2: 8S 8D KD QC 10H"
                // (| → \n on client, safe to embed in a single protocol line)
                handLabel = rankName;
                for (w = 0; w < winnerCount; w++)
                {
                    Card wCards[5] = {};
                    Player &wp = g_gameState.players[winners[w]];
                    if (g_gameState.game_mode == SEVENSTUD)
                    {
                        BestFiveCards(wp.hand, wp.hand_size,
                                      g_gameState.game_mode, wCards);
                    }
                    else if (g_gameState.game_mode == OMAHA)
                    {
                        BestFiveOmaha(wp.hand, wp.hand_size,
                                      g_gameState.community, wCards);
                    }
                    else
                    {
                        Card pool[7];
                        int  pSz = 0;
                        for (int i = 0; i < wp.hand_size; i++) pool[pSz++] = wp.hand[i];
                        for (int i = 0; i < 5; i++)            pool[pSz++] = g_gameState.community[i];
                        BestFiveCards(pool, pSz, g_gameState.game_mode, wCards);
                    }
                    handLabel += "|";
                    handLabel += std::string(wp.name) + ": " + fiveCardsStr(wCards);
                }

                char split_msg[512];
                int  pos = snprintf(split_msg, sizeof(split_msg), "SPLIT:%d:%s",
                                    share, handLabel.c_str());
                for (w = 0; w < winnerCount && pos < (int)sizeof(split_msg) - 1; w++)
                    pos += snprintf(split_msg + pos, sizeof(split_msg) - pos,
                                   ":%s", g_gameState.players[winners[w]].name);
                for (f = 0; f < (int)fds.size(); f++)
                    server.send_line_to(fds[f], split_msg);
            }
        }

        if (g_ui) guiServerUpdate(g_ui, &g_gameState);

        g_newRoundDelay = 50;  // 5 seconds at 100ms ticks
        return;
    }

    // action starts from first active player after dealer post-flop
    g_gameState.current_seat = serverNextActiveSeat(g_gameState.dealer_seat);
    serverStartTurnTimer();

    server.update_game_state(g_gameState);
    server.broadcast_game_state_personalized(g_seatFd, MAX_PLAYERS);
        broadcastEquityIfEnabled();
    if (g_ui) guiServerUpdate(g_ui, &g_gameState);

    // if first to act is human, notify them — bots are handled by pollTick
    serverNotifyTurn();
}

// notifies the current human player it is their turn
static void serverNotifyTurn(void)
{
    int  seat;
    int  call_amt;
    char msg[64];

    seat = g_gameState.current_seat;
    if (g_isBot[seat]) return;
    if (g_seatFd[seat] < 0) return;

    call_amt = g_currentBet - g_playerBets[seat];
    if (call_amt < 0) call_amt = 0;
    // cap to player's actual chips — button shows what they'll actually pay
    if (call_amt > g_gameState.players[seat].points)
        call_amt = g_gameState.players[seat].points;

    serverStartTurnTimer();
    snprintf(msg, sizeof(msg), "TURN:%d", call_amt);
    server.send_line_to(g_seatFd[seat], msg);
}

// moves to next player; if round is over advances the phase
static void serverAdvanceTurn(void)
{
    if (!g_gameActive) return;

    if (serverActiveCount() <= 1 || serverAllActed())
    {
        serverNextPhase();
        return;
    }

    g_gameState.current_seat = serverNextActiveSeat(g_gameState.current_seat);

    server.update_game_state(g_gameState);
    server.broadcast_game_state_personalized(g_seatFd, MAX_PLAYERS);
        broadcastEquityIfEnabled();
    if (g_ui) guiServerUpdate(g_ui, &g_gameState);

    serverNotifyTurn();
}

// starts a fresh hand with existing players — no bot re-filling, rotates dealer
static void serverNewRound(void)
{
    int i;
    int sb;
    int bb;

    // reset per-player round state — keep unnamed connected players folded (sitting out)
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        g_gameState.players[i].hand_size = 0;
        if (g_gameState.players[i].connected && !g_isBot[i] &&
            g_gameState.players[i].name[0] == '\0')
            g_gameState.players[i].folded = 1;
        else
            g_gameState.players[i].folded = 0;
    }

    // remove 0-point bots (they can't add coins); fold 0-point humans so they sit out
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_gameState.players[i].connected && 
            g_gameState.players[i].points == 0)
        {
            if (g_isBot[i])
            {
                g_gameState.players[i].connected = 0;
                g_gameState.players[i].points    = 0;
                memset(g_gameState.players[i].name, 0,
                       sizeof(g_gameState.players[i].name));
                g_isBot[i]      = false;
                g_botProfile[i] = BOT_ZOTTY;
            }
            else
            {
                g_gameState.players[i].folded = 1;
            }
        }
    }
    serverRefreshPlayerCounts();

    // end the game if fewer than 2 players still have chips
    if (serverCheckGameOver())
        return;

    if (g_gameState.num_players < 2)
    {
        fprintf(stderr, "[ROUND] not enough players (%d) — waiting for more\n",
                g_gameState.num_players);
        return;
    }

    // rotate dealer to next active seat (works with non-contiguous seat indices)
    g_gameState.dealer_seat = serverNextActiveSeat(g_gameState.dealer_seat);

    // clear community cards and pot
    memset(g_gameState.community, 0, sizeof(g_gameState.community));
    g_gameState.pot = 0;

    // deal fresh hand
    {
        DeckManager deck(g_gameState);
        deck.initDeck(g_gameState.game_mode);
        deck.shuffleDeck();
        deck.dealHoleCards();
    }

    // set blind/action seats by walking active seats from dealer
    g_gameState.phase            = PREFLOP;
    g_gameState.small_blind_seat = serverNextActiveSeat(g_gameState.dealer_seat);
    g_gameState.big_blind_seat   = serverNextActiveSeat(g_gameState.small_blind_seat);
    g_gameState.current_seat     = serverNextActiveSeat(g_gameState.big_blind_seat);

    // reset betting state
    memset(g_playerBets, 0, sizeof(g_playerBets));
    memset(g_acted,       0, sizeof(g_acted));
    g_currentBet = 0;
    g_lastRaise  = 0;
    g_botDelay   = 0;

    // post blinds
    sb = g_gameState.small_blind_seat;
    bb = g_gameState.big_blind_seat;

    if (g_gameState.players[sb].points >= 5)
    {
        g_gameState.players[sb].points -= 5;
        g_playerBets[sb]        = 5;
        g_gameState.pot                += 5;
    }
    if (g_gameState.players[bb].points >= 10)
    {
        g_gameState.players[bb].points -= 10;
        g_playerBets[bb]        = 10;
        g_gameState.pot                += 10;
    }
    g_currentBet  = 10;
    g_acted[sb]   = true;   // SB still must call (playerBets[sb]=5 < currentBet=10)
    g_acted[bb]   = false;  // BB gets the live option when action returns to them
    g_gameActive  = true;

    server.update_game_state(g_gameState);
    server.broadcast_game_state_personalized(g_seatFd, MAX_PLAYERS);
        broadcastEquityIfEnabled();

    // send GO only to named (logged-in) players — unnamed seats stay in lobby
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (!g_isBot[i] && g_gameState.players[i].connected &&
            g_gameState.players[i].name[0] != '\0' && g_seatFd[i] >= 0)
            server.send_line_to(g_seatFd[i], "GO");
    }

    if (g_ui) guiServerUpdate(g_ui, &g_gameState);
    serverNotifyTurn();

    fprintf(stderr, "[ROUND] new round — dealer=%d sb=%d bb=%d\n",
            g_gameState.dealer_seat, sb, bb);
}

/* -------- End Game -------- */

// Called by the server "end game" button — shows scoreboard then lets the
// tick countdown call ServerEndGame() after a short delay.
void ServerBeginEndGame(void)
{
    int              bestSeat   = -1;
    int              bestPoints = -1;
    std::vector<int> fds;
    char             winMsg[128];

    // find chip leader among connected players
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_gameState.players[i].connected &&
            g_gameState.players[i].points > bestPoints)
        {
            bestPoints = g_gameState.players[i].points;
            bestSeat   = i;
        }
    }

    if (bestSeat >= 0)
    {
        snprintf(winMsg, sizeof(winMsg), "GAMEWIN:%s:%d",
                 g_gameState.players[bestSeat].name, bestPoints);
        fds = server.client_fds();
        for (int f = 0; f < (int)fds.size(); f++)
            server.send_line_to(fds[f], winMsg);
    }

    g_gameActive    = false;
    g_gameOverDelay = 50;   // 5 seconds at 100ms ticks, then ServerEndGame fires
}

void ServerEndGame(void)
{
    int s;
    std::vector<int> fds;

    g_gameActive    = false;
    g_currentBet    = 0;
    g_newRoundDelay = 0;
    g_botDelay      = 0;
    g_pvpWaitSecs  = 0;
    g_pvpWaitTicks = 0;
    g_gameOverDelay = 0;

    if (g_ui) {
        gtk_widget_set_sensitive(g_ui->startBtn, TRUE);
        gtk_widget_set_sensitive(g_ui->endBtn,   FALSE);
    }

    // clear all player hands; fully evict bots before broadcasting so clients
    // see empty bot seats while the scoreboard is still showing
    for (s = 0; s < MAX_PLAYERS; s++)
    {
        g_gameState.players[s].hand_size = 0;
        g_gameState.players[s].folded    = 0;
        g_playerBets[s]                  = 0;
        g_acted[s]                       = false;
        if (g_isBot[s])
        {
            g_gameState.players[s].connected = 0;
            g_gameState.players[s].points   = 0;
            g_gameState.players[s].seat     = s;
            memset(g_gameState.players[s].name, 0, sizeof(g_gameState.players[s].name));
            g_isBot[s]           = false;
            g_botProfile[s]      = BOT_ZOTTY;
            g_gameState.num_players--;
        }
    }

    g_gameState.pot          = 0;
    g_gameState.phase        = PREFLOP;
    g_gameState.current_seat = 0;
    memset(g_gameState.community, 0, sizeof(g_gameState.community));

    server.update_game_state(g_gameState);
    server.broadcast_game_state_personalized(g_seatFd, MAX_PLAYERS);

    // refresh server control room so bot seats clear immediately
    if (g_ui) guiServerUpdate(g_ui, &g_gameState);

    // notify clients AFTER the clean state is sent so they leave with empty bot seats
    fds = server.client_fds();
    for (int i = 0; i < (int)fds.size(); i++) {
        server.send_line_to(fds[i], "END");
        server.send_line_to(fds[i], "MODEUNLOCK");
    }

    fprintf(stderr, "[GAME] ended by server\n");
}

/* -------- Kick Player -------- */

void ServerKickPlayer(int seat)
{
    int fd;
    int s;

    if (seat < 0 || seat >= MAX_PLAYERS) return;
    if (!g_gameState.players[seat].connected)   return;

    fd = g_seatFd[seat];

    // tell client it has been kicked so it can exit cleanly
    if (fd >= 0)
    {
        server.send_line_to(fd, "KICKED");
        server.disconnect_client(fd);
        g_seatFd[seat] = -1;
    }

    // clear the seat
    g_gameState.players[seat].connected = 0;
    g_gameState.players[seat].folded    = 1;
    g_isBot[seat]               = false;
    g_realCount                 = 0;
    for (s = 0; s < MAX_PLAYERS; s++)
        if (g_gameState.players[s].connected && !g_isBot[s]) g_realCount++;

    // recount num_players
    g_gameState.num_players = 0;
    for (s = 0; s < MAX_PLAYERS; s++)
        if (g_gameState.players[s].connected) g_gameState.num_players++;

    server.update_game_state(g_gameState);
    server.broadcast_game_state_personalized(g_seatFd, MAX_PLAYERS);
        broadcastEquityIfEnabled();

    fprintf(stderr, "[KICK] seat %d removed\n", seat);

    // if mid-game and it was their turn, advance
    if (g_gameActive && g_gameState.current_seat == seat)
        serverAdvanceTurn();
}

/* -------- Server Init -------- */

int serverInit(int port)
{
    memset(&g_gameState,          0, sizeof(g_gameState));
    memset(g_isBot,       0, sizeof(g_isBot));
    memset(g_botProfile,  0, sizeof(g_botProfile));
    memset(g_seatFd,     -1, sizeof(g_seatFd));
    memset(g_playerBets,  0, sizeof(g_playerBets));
    memset(g_acted,        0, sizeof(g_acted));
    g_currentBet = 0;
    g_lastRaise  = 0;
    g_gameState.phase     = PREFLOP;
    g_gameState.game_mode = TEXASHOLDEM;
    g_realCount   = 0;
    g_gameActive  = false;
    g_currentBet  = 0;
    g_botDelay    = 0;
    server.update_game_state(g_gameState);
    return server.init(port) ? 0 : -1;
}

/* -------- Win Equity Toggle -------- */

void ServerToggleEquity(void)
{
    g_equityEnabled = !g_equityEnabled;
    fprintf(stderr, "[EQUITY] win equity display: %s\n", g_equityEnabled ? "ON" : "OFF");
    if (g_equityEnabled && g_gameActive)
    {
        // push current equity to all clients immediately when turning on
        broadcastEquityIfEnabled();
    }
    else if (!g_equityEnabled)
    {
        // send all -1s so clients clear their equity labels immediately
        std::vector<int> fds = server.client_fds();
        std::string clear_msg = "EQUITY:-1:-1:-1:-1:-1:-1:-1";
        for (int f = 0; f < (int)fds.size(); f++)
            server.send_line_to(fds[f], clear_msg);
    }
}

bool ServerEquityEnabled(void)
{
    return g_equityEnabled;
}

// Computes Monte Carlo win rate for each active seat and broadcasts:
//   EQUITY:<pct0>:<pct1>:...:<pct6>   (-1 = not in hand)
static void broadcastEquityIfEnabled(void)
{
    if (!g_equityEnabled) return;

    char        msg[128];
    int         pos = 0;
    int         i;
    std::vector<int> fds = server.client_fds();

    // count active human seats to split the trial budget evenly
    int activeHumans = 0;
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        const Player &p = g_gameState.players[i];
        if (p.connected && !p.folded && p.hand_size > 0 && !g_isBot[i])
            activeHumans++;
    }
    // fixed budget of ~500 total trials; minimum 100 per player so it stays useful
    int trialsEach = (activeHumans > 0) ? std::max(100, 500 / activeHumans) : 500;

    pos += snprintf(msg + pos, sizeof(msg) - pos, "EQUITY");
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        const Player &p = g_gameState.players[i];
        if (!p.connected || p.folded || p.hand_size == 0 || g_isBot[i])
        {
            pos += snprintf(msg + pos, sizeof(msg) - pos, ":-1");
        }
        else
        {
            double rate = monteCarloWinRate(&g_gameState, i, trialsEach);
            int    pct  = (int)(rate * 100.0 + 0.5);
            pos += snprintf(msg + pos, sizeof(msg) - pos, ":%d", pct);
        }
    }

    for (int f = 0; f < (int)fds.size(); f++)
        server.send_line_to(fds[f], msg);
}

/* -------- Start Game -------- */

// called by Start Game button or auto-triggered by pvai/pvp_start events
void ServerStartGame(void)
{
    int                 i;
    int                 sb;
    int                 bb;
    int                 namedHumans;
    int                 activePlayers;
    int                 added;
    std::vector<int>    fds;

    g_gameState.game_mode = g_pendingMode;

    // count humans who have actually entered a username via join:
    namedHumans = 0;
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_gameState.players[i].connected && !g_isBot[i] &&
            g_gameState.players[i].name[0] != '\0')
            namedHumans++;
    }

    // refuse to start with no logged-in players
    if (namedHumans == 0)
    {
        if (g_ui)
        {
            gtk_label_set_text(GTK_LABEL(g_ui->statusLabel),
                               "status: waiting for players to log in...");
            gtk_widget_set_sensitive(g_ui->startBtn, TRUE);
        }
        fprintf(stderr, "[GAME] start blocked — no named players\n");
        return;
    }

    // mark unnamed-but-connected seats as folded so they are skipped for
    // dealing and turns; they remain connected and can late-join next hand
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_gameState.players[i].connected && !g_isBot[i] &&
            g_gameState.players[i].name[0] == '\0')
        {
            g_gameState.players[i].folded = 1;
        }
    }

    // count active participants (named humans + any existing bots)
    activePlayers = 0;
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_gameState.players[i].connected && !g_gameState.players[i].folded)
            activePlayers++;
    }

    // fill empty seats with bots only when exactly 1 human is playing AND
    // no bots were already explicitly seated (pvai: handler seats them first)
    int existingBots = 0;
    for (i = 0; i < MAX_PLAYERS; i++)
        if (g_isBot[i]) existingBots++;

    added = 0;
    if (namedHumans == 1 && existingBots == 0)
    {
        for (i = 0; i < MAX_PLAYERS && added < 3; i++)
        {
            if (!g_gameState.players[i].connected)
            {
                g_isBot[i]                          = true;
                g_botProfile[i]                     = BOT_ALDRICH;
                g_gameState.players[i].connected    = 1;
                g_gameState.players[i].seat         = i;
                g_gameState.players[i].points       = 500;
                g_gameState.players[i].folded       = 0;
                snprintf(g_gameState.players[i].name,
                         sizeof(g_gameState.players[i].name),
                         "Bot %d", i + 1);
                g_gameState.num_players++;
                activePlayers++;
                added++;
            }
        }
    }

    // give every active (non-folded) player 500 starting points if they have none
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_gameState.players[i].connected && !g_gameState.players[i].folded &&
            g_gameState.players[i].points == 0)
            g_gameState.players[i].points = 500;
    }

    // deal cards
    {
        DeckManager deck(g_gameState);
        deck.initDeck(g_gameState.game_mode);
        deck.shuffleDeck();
        deck.dealHoleCards();
    }

    // reset folded flags — but keep unnamed connected players folded (they are sitting out)
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_gameState.players[i].connected && !g_isBot[i] &&
            g_gameState.players[i].name[0] == '\0')
            g_gameState.players[i].folded = 1; // stays out until they log in
        else
            g_gameState.players[i].folded = 0;
    }

    // find first active seat for dealer (skip unnamed/sitting-out seats)
    g_gameState.phase            = PREFLOP;
    g_gameState.dealer_seat      = -1;
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_gameState.players[i].connected && !g_gameState.players[i].folded)
        {
            g_gameState.dealer_seat = i;
            break;
        }
    }
    if (g_gameState.dealer_seat < 0) g_gameState.dealer_seat = 0;
    g_gameState.small_blind_seat = serverNextActiveSeat(g_gameState.dealer_seat);
    g_gameState.big_blind_seat   = serverNextActiveSeat(g_gameState.small_blind_seat);
    g_gameState.current_seat     = serverNextActiveSeat(g_gameState.big_blind_seat);

    // reset game loop state
    memset(g_playerBets, 0, sizeof(g_playerBets));
    memset(g_acted,       0, sizeof(g_acted));
    g_currentBet = 0;
    g_lastRaise  = 0;
    g_botDelay   = 0;

    // post blinds
    sb = g_gameState.small_blind_seat;
    bb = g_gameState.big_blind_seat;

    if (g_gameState.players[sb].points >= 5)
    {
        g_gameState.players[sb].points -= 5;
        g_playerBets[sb]        = 5;
        g_gameState.pot                += 5;
    }
    if (g_gameState.players[bb].points >= 10)
    {
        g_gameState.players[bb].points -= 10;
        g_playerBets[bb]        = 10;
        g_gameState.pot                += 10;
    }
    g_currentBet = 10;

    // SB has acted but playerBets[sb]=5 < currentBet=10, so serverAllActed still forces SB to call.
    // BB gets the live option: action returns to BB after UTG/others act so BB can check or raise.
    g_acted[sb] = true;
    g_acted[bb] = false;

    g_gameActive    = true;
    g_pvpWaitSecs  = 0;
    g_pvpWaitTicks = 0;
    serverStartTurnTimer();

    if (g_ui) {
        gtk_widget_set_sensitive(g_ui->startBtn, FALSE);
        gtk_widget_set_sensitive(g_ui->endBtn,   TRUE);
    }

    server.update_game_state(g_gameState);
    server.broadcast_game_state_personalized(g_seatFd, MAX_PLAYERS);
        broadcastEquityIfEnabled();

    // send GO only to named (logged-in) players — unnamed seats stay in lobby
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (!g_isBot[i] && g_gameState.players[i].connected &&
            g_gameState.players[i].name[0] != '\0' && g_seatFd[i] >= 0)
            server.send_line_to(g_seatFd[i], "GO");
    }

    if (g_ui != nullptr)
        guiServerUpdate(g_ui, &g_gameState);

    serverNotifyTurn();

    fprintf(stderr, "[GAME] started — mode=%d players=%d pot=%d\n",
            g_gameState.game_mode, g_gameState.num_players, g_gameState.pot);
}

/* -------- Poll Tick (GTK timer, 100ms) -------- */

static gboolean pollTick(gpointer data)
{
    std::vector<ServerEvent> events;
    std::string               payload;
    std::string               rest;
    std::string               atype;
    std::string               actionSummary;
    int                       i;
    int                       s;
    int                       amount;
    int                       seat;
    size_t                    colon;
    bool                      changed;
    BotAction                 ba;

    (void)data;
    changed = false;

    // game-over countdown — last player standing, send END after 10 seconds
    if (g_gameOverDelay > 0)
    {
        if (--g_gameOverDelay == 0)
            ServerEndGame();
        return G_SOURCE_CONTINUE;
    }

    // new-round countdown after showdown
    if (g_newRoundDelay > 0)
    {
        g_newRoundDelay--;
        if (g_newRoundDelay == 0)
            serverNewRound();
    }

    // server-side PvP waiting room countdown — one shared clock for all clients
    if (!g_gameActive && g_pvpWaitSecs > 0)
    {
        if (--g_pvpWaitTicks <= 0)
        {
            g_pvpWaitTicks = 10;
            g_pvpWaitSecs--;
            // broadcast current seconds to all clients so they display the same clock
            char wbuf[32];
            snprintf(wbuf, sizeof(wbuf), "WAIT:%d", g_pvpWaitSecs);
            std::vector<int> wfds = server.client_fds();
            for (int wf = 0; wf < (int)wfds.size(); wf++)
                server.send_line_to(wfds[wf], wbuf);
            if (g_pvpWaitSecs == 0)
            {
                // timer expired — fill bots if needed then start
                if (g_gameState.num_players < 2)
                {
                    int wadd = 0;
                    for (int ws = 0; ws < MAX_PLAYERS && wadd < 3; ws++)
                    {
                        if (!g_gameState.players[ws].connected)
                        {
                            g_isBot[ws]               = true;
                            g_botProfile[ws]          = BOT_ALDRICH;
                            g_gameState.players[ws].connected = 1;
                            g_gameState.players[ws].seat      = ws;
                            g_gameState.players[ws].points    = 500;
                            snprintf(g_gameState.players[ws].name,
                                     sizeof(g_gameState.players[ws].name),
                                     "Bot %d", ws + 1);
                            g_gameState.num_players++;
                            wadd++;
                        }
                    }
                }
                ServerStartGame();
            }
        }
    }

    if (serverEnforceTurnTimeout())
    {
        changed = false;
    }

    server.poll_once(0);
    events = server.drain_events();

    for (i = 0; i < (int)events.size(); i++)
    {
        if (events[i].type == "client_connected")
        {
            // find first empty (not connected) slot regardless of count
            seat = -1;
            for (s = 0; s < MAX_PLAYERS; s++)
            {
                if (!g_gameState.players[s].connected)
                {
                    seat = s;
                    break;
                }
            }
            if (seat >= 0)
            {
                g_isBot[seat]               = false;
                g_seatFd[seat]              = events[i].client_fd;
                g_gameState.players[seat].connected = 1;
                g_gameState.players[seat].seat      = seat;
                g_gameState.players[seat].folded    = g_gameActive ? 1 : 0;
                g_gameState.players[seat].hand_size = 0;
                memset(g_gameState.players[seat].name, 0, sizeof(g_gameState.players[seat].name));
            }
            // recount from scratch
            g_realCount = 0;
            for (s = 0; s < MAX_PLAYERS; s++)
                if (g_gameState.players[s].connected && !g_isBot[s]) g_realCount++;
            g_gameState.num_players = 0;
            for (s = 0; s < MAX_PLAYERS; s++)
                if (g_gameState.players[s].connected) g_gameState.num_players++;
            changed = true;
        }
        else if (events[i].type == "client_disconnected")
        {
            // auto-fold the disconnected human player if mid-game
            s = serverFindHumanSeatByFd(events[i].client_fd);
            bool wasCurrentSeat = (s >= 0 && g_gameActive &&
                                   g_gameState.current_seat == s);
            if (s >= 0)
            {
                if (g_gameActive)
                    g_gameState.players[s].folded = 1;
                g_gameState.players[s].connected = 0;
                g_gameState.players[s].name[0]   = '\0';
                g_gameState.players[s].hand_size = 0;
                g_gameState.players[s].points    = 0;
                g_seatFd[s]              = -1;
                serverRefreshPlayerCounts();
                changed = true;
            }

            if (g_gameActive && serverActiveCount() <= 1)
                serverNextPhase();
            else if (wasCurrentSeat)
                serverAdvanceTurn();  // don't leave the game stuck on a disconnected seat
            if (serverStopIfOnlyBotsRemain())
                return G_SOURCE_REMOVE;
        }
        else if (events[i].type == "event")
        {
            payload = events[i].payload;

            if (payload.rfind("join:", 0) == 0)
            {
                rest  = payload.substr(5);
                colon = rest.find(':');
                std::string uname = serverSanitizeName((colon != std::string::npos)
                                    ? rest.substr(0, colon) : rest);
                s = serverFindHumanSeatByFd(events[i].client_fd);
                if (s < 0)
                    s = serverFindJoinSeat();

                if (s >= 0)
                {
                    const bool replacedBot = g_isBot[s] && g_gameState.players[s].connected;

                    g_isBot[s]               = false;
                    g_seatFd[s]              = events[i].client_fd;
                    g_gameState.players[s].connected = 1;
                    g_gameState.players[s].seat      = s;
                    g_gameState.players[s].folded    = g_gameActive ? 1 : 0;
                    g_gameState.players[s].hand_size = 0;

                    if (!replacedBot && g_gameState.players[s].points <= 0)
                        g_gameState.players[s].points = 500;

                    strncpy(g_gameState.players[s].name, uname.c_str(),
                            sizeof(g_gameState.players[s].name) - 1);
                    g_gameState.players[s].name[sizeof(g_gameState.players[s].name) - 1] = '\0';

                    serverRefreshPlayerCounts();
                    server.send_line_to(events[i].client_fd,
                                        "SEAT " + std::to_string(s));
                    if (g_gameActive)
                    {
                        server.send_line_to(events[i].client_fd,
                                            "GO");
                        if (g_gameState.current_seat == s)
                            serverAdvanceTurn();
                    }
                }
                changed = true;
            }
            else if (payload.rfind("mode:", 0) == 0)
            {
                std::string modeName = payload.substr(5);
                if      (modeName == "TEXASHOLDEM")   g_pendingMode = TEXASHOLDEM;
                else if (modeName == "ANTEATER_MODE") g_pendingMode = ANTEATER_MODE;
                else if (modeName == "OMAHA")         g_pendingMode = OMAHA;
                else if (modeName == "SEVENSTUD")     g_pendingMode = SEVENSTUD;
            }
            else if (payload == "pvp")
            {
                if (g_gameActive)
                    continue;
                // start the server-side shared countdown on first client entering wait room
                if (g_pvpWaitSecs == 0)
                {
                    g_pvpWaitSecs  = 60;
                    g_pvpWaitTicks = 10;
                    // tell all clients which mode is now locked in
                    std::string lockMsg = std::string("MODELOCK:") + pendingModeStr();
                    std::vector<int> fds = server.client_fds();
                    for (int f = 0; f < (int)fds.size(); f++)
                        server.send_line_to(fds[f], lockMsg);
                }
                changed = true;
            }
            else if (payload == "pvp_start")
            {
                // client-side timer fallback — ignore, server timer controls the start
            }
            else if (payload.rfind("pvai:", 0) == 0)
            {
                if (g_gameActive)
                    continue;

                // block pvai if more than 1 human is already in the server
                {
                    int namedHumans = 0;
                    for (int h = 0; h < MAX_PLAYERS; h++)
                        if (g_gameState.players[h].connected && !g_isBot[h] &&
                            g_gameState.players[h].name[0] != '\0')
                            namedHumans++;
                    if (namedHumans > 1)
                    {
                        server.send_line_to(events[i].client_fd, "PVAI_BLOCKED");
                        continue;
                    }
                }
                std::string botList = payload.substr(5);
                // parse comma-separated bot names: ZOTTY,ANITA,ALDRICH,...
                // each entry fills seats 1, 2, 3, ... in order (seat 0 = human)
                {
                    std::istringstream ss(botList);
                    std::string token;
                    int seatIdx = 1;
                    while (std::getline(ss, token, ',') && seatIdx < MAX_PLAYERS)
                    {
                        BotProfile  bp;
                        const char *botName;
                        if      (token == "ZOTTY")   { bp = BOT_ZOTTY;   botName = "Zotty";   }
                        else if (token == "ANITA")   { bp = BOT_ANITA;   botName = "Anita";   }
                        else if (token == "ALDRICH") { bp = BOT_ALDRICH; botName = "Aldrich"; }
                        else if (token == "ANTSY")   { bp = BOT_ANTSY;   botName = "Antsy";   }
                        else { seatIdx++; continue; }

                        g_isBot[seatIdx]                        = true;
                        g_botProfile[seatIdx]                   = bp;
                        g_gameState.players[seatIdx].connected  = 1;
                        g_gameState.players[seatIdx].seat       = seatIdx;
                        g_gameState.players[seatIdx].points     = 500;
                        snprintf(g_gameState.players[seatIdx].name,
                                 sizeof(g_gameState.players[seatIdx].name),
                                 "%s", botName);
                        g_gameState.num_players++;
                        seatIdx++;
                    }
                }
                // tell all clients which mode is now locked in before game starts
                {
                    std::string lockMsg = std::string("MODELOCK:") + pendingModeStr();
                    std::vector<int> fds = server.client_fds();
                    for (int f = 0; f < (int)fds.size(); f++)
                        server.send_line_to(fds[f], lockMsg);
                }
                ServerStartGame();
                changed = false;
            }
            else if (payload == "add_points")
            {
                s = serverFindHumanSeatByFd(events[i].client_fd);
                if (s >= 0 && g_gameState.players[s].connected)
                {
                    g_gameState.players[s].points += 500;
                    changed = true;
                }
            }
            else if (payload == "leave")
            {
                s = serverFindHumanSeatByFd(events[i].client_fd);
                bool wasLeavingSeat = (s >= 0 && g_gameActive &&
                                       g_gameState.current_seat == s);
                if (s >= 0)
                {
                    if (g_gameActive)
                        g_gameState.players[s].folded = 1;
                    g_gameState.players[s].connected = 0;
                    g_gameState.players[s].name[0]   = '\0';
                    g_gameState.players[s].hand_size = 0;
                    g_gameState.players[s].points    = 0;
                    g_seatFd[s]              = -1;
                    serverRefreshPlayerCounts();
                    changed = true;
                }

                if (g_gameActive && serverActiveCount() <= 1)
                    serverNextPhase();
                else if (wasLeavingSeat)
                    serverAdvanceTurn();
                if (serverStopIfOnlyBotsRemain())
                    return G_SOURCE_REMOVE;
            }
            else if (payload.rfind("action:", 0) == 0)
            {
                // only process if it is a human player's turn
                if (g_gameActive && !g_isBot[g_gameState.current_seat])
                {
                    // verify this fd owns the current seat
                    if (g_seatFd[g_gameState.current_seat] == events[i].client_fd)
                    {
                        rest   = payload.substr(7);
                        colon  = rest.find(':');
                        atype  = (colon != std::string::npos)
                                 ? rest.substr(0, colon) : rest;
                        amount = 0;
                        if (colon != std::string::npos)
                        {
                            try { amount = std::stoi(rest.substr(colon + 1)); }
                            catch (...) { amount = 0; }
                            if (amount < 0) amount = 0;
                        }
                        actionSummary = serverApplyAction(g_gameState.current_seat, atype.c_str(), amount);
                        if (!actionSummary.empty())
                            serverBroadcastLastAction(actionSummary.c_str());
                        serverAdvanceTurn();
                        changed = false;
                    }
                }
            }
        }
    }

    // bot auto-play: if it is a bot's turn, wait a beat then act
    if (g_gameActive && g_isBot[g_gameState.current_seat])
    {
        if (g_botDelay > 0)
        {
            g_botDelay--;
        }
        else
        {
            seat = g_gameState.current_seat;

            // 0-point bot can't contribute — fold to prevent a free-call loop
            if (g_gameState.players[seat].points == 0)
            {
                atype = "fold";
                amount = 0;
            }
            else
            {
                int call_amt = g_currentBet - g_playerBets[seat];
                if (call_amt < 0) call_amt = 0;

                ba = BotDecide(g_botProfile[seat], &g_gameState, seat, call_amt);

                switch (ba.type)
                {
                    case BOT_ACTION_FOLD:  atype = "fold";  amount = 0;        break;
                    case BOT_ACTION_CHECK: atype = "check"; amount = 0;        break;
                    case BOT_ACTION_CALL:  atype = "call";  amount = 0;        break;
                    case BOT_ACTION_RAISE: atype = "raise"; amount = ba.amount; break;
                    default:               atype = "check"; amount = 0;        break;
                }
            }

            actionSummary = serverApplyAction(seat, atype.c_str(), amount);
            if (!actionSummary.empty())
                serverBroadcastLastAction(actionSummary.c_str());
            g_botDelay = 12; // ~1.2s between bot actions
            serverAdvanceTurn();
            changed = false;
        }
    }

    if (changed)
    {
        server.update_game_state(g_gameState);
        server.broadcast_game_state_personalized(g_seatFd, MAX_PLAYERS);
        broadcastEquityIfEnabled();
        if (g_ui != nullptr)
            guiServerUpdate(g_ui, &g_gameState);
    }

    return G_SOURCE_CONTINUE;
}

/* -------- Shutdown / Main -------- */

// broadcasts SHUTDOWN to all clients so their GUIs close, then exits GTK
void ServerShutdown(void)
{
    std::vector<int> fds = server.client_fds();
    for (int i = 0; i < (int)fds.size(); i++)
        server.send_line_to(fds[i], "SHUTDOWN");
    gtk_main_quit();
}

void serverShutdown(GameState *gs)
{
    (void)gs;
    server.stop();
}

int main(int argc, char **argv)
{
    int port;

    port = (argc > 1) ? atoi(argv[1]) : 10170;

    if (serverInit(port) != 0)
    {
        fprintf(stderr, "serverInit failed on port %d\n", port);
        return 1;
    }

    fprintf(stderr, "Anteater Poker server listening on port %d\n", port);

    g_ui = new ServerUI();
    memset(g_ui, 0, sizeof(ServerUI));

    guiServerInit(argc, argv, g_ui);
    guiServerUpdate(g_ui, &g_gameState);

    g_timeout_add(100, pollTick, nullptr);

    gtk_main();

    serverShutdown(&g_gameState);
    delete g_ui;
    return 0;
}
