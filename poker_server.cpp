#include "network.hpp"
#include "game.h"
#include "deck.hpp"
#include "bot.h"
#include "gui_server.hpp"
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <string>

static Server     server(MAX_PLAYERS);
static ServerUI  *g_ui            = nullptr;
static GameState  g_gs;
static GameMode   g_pending_mode  = TEXASHOLDEM;
static int        g_real_count    = 0;
static bool       g_is_bot[MAX_PLAYERS];
static BotProfile g_bot_profile[MAX_PLAYERS];
static int        g_seat_fd[MAX_PLAYERS];   // seat → client fd for real players

/* -------- Game Loop State -------- */
static bool g_game_active          = false;
static int  g_current_bet          = 0;      // chips needed to call
static int  g_player_bets[MAX_PLAYERS];      // chips each player put in this round
static bool g_acted[MAX_PLAYERS];            // has player acted this betting round?
static int  g_bot_delay            = 0;      // poll ticks before next bot action (~100ms each)
static int  g_newround_delay       = 0;      // ticks after showdown before next round auto-starts
static const int kTurnTimeLimitSeconds = 20;
static int  g_pvp_wait_secs        = 0;      // server-side PvP waiting room countdown (seconds)
static int  g_pvp_wait_ticks       = 0;      // 100ms ticks within current second (10 per second)

/* -------- Forward Declarations -------- */
static void serverNotifyTurn(void);
static void serverAdvanceTurn(void);
static void serverBroadcastLastAction(const char *message);
static bool serverStopIfOnlyBotsRemain(void);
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
        if (g_gs.players[i].connected && !g_gs.players[i].folded)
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
        if (g_gs.players[s].connected && !g_gs.players[s].folded)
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
        if (!g_gs.players[i].connected || g_gs.players[i].folded)
            continue;
        if (!g_acted[i])
            return false;
        if (g_player_bets[i] < g_current_bet && g_gs.players[i].points > 0)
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
        if (!g_gs.players[i].connected)
            continue;
        if (g_is_bot[i])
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

static void serverStartTurnTimer(void)
{
    g_gs.turn_start_time = time(nullptr);
}

static bool serverEnforceTurnTimeout(void)
{
    std::string actionSummary;
    const time_t now = time(nullptr);

    if (!g_game_active)
        return false;
    if (g_gs.phase == SHOWDOWN)
        return false;
    if (g_gs.current_seat < 0 || g_gs.current_seat >= MAX_PLAYERS)
        return false;
    if (g_is_bot[g_gs.current_seat])
        return false;
    if (!g_gs.players[g_gs.current_seat].connected || g_gs.players[g_gs.current_seat].folded)
        return false;
    if (g_gs.turn_start_time == 0)
        return false;
    if (now - g_gs.turn_start_time < kTurnTimeLimitSeconds)
        return false;

    actionSummary = serverApplyAction(g_gs.current_seat, "fold", 0);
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
        if (!g_is_bot[i] && g_seat_fd[i] == client_fd)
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
        if (g_gs.players[i].connected)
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
        if (g_gs.players[i].connected && !g_is_bot[i])
            humans++;
    }

    g_real_count   = humans;
    g_gs.num_players = serverSeatSpan();
}

static int serverFindJoinSeat(void)
{
    int i;

    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (!g_gs.players[i].connected)
            return i;
    }

    if (!g_game_active)
        return -1;

    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_is_bot[i] && g_gs.players[i].connected && g_gs.players[i].folded)
            return i;
    }

    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_is_bot[i] && g_gs.players[i].connected && i != g_gs.current_seat)
            return i;
    }

    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_is_bot[i] && g_gs.players[i].connected)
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
    if (!g_gs.players[seat].connected)         return "";
    if (g_gs.players[seat].folded)             return "";

    call_amt = g_current_bet - g_player_bets[seat];
    if (call_amt < 0) call_amt = 0;

    if (g_gs.players[seat].name[0] != '\0')
        snprintf(actor, sizeof(actor), "%s", g_gs.players[seat].name);
    else
        snprintf(actor, sizeof(actor), "Seat %d", seat + 1);

    if (strcmp(atype, "fold") == 0)
    {
        g_gs.players[seat].folded = 1;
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
        payment = (call_amt > g_gs.players[seat].points)
                  ? g_gs.players[seat].points : call_amt;
        g_gs.players[seat].points -= payment;
        g_player_bets[seat]       += payment;
        g_gs.pot                  += payment;
        g_acted[seat]              = true;
        snprintf(summary, sizeof(summary), "%s called %d", actor, payment);
    }
    else if (strcmp(atype, "raise") == 0)
    {
        // pay the call portion first
        payment = (call_amt > g_gs.players[seat].points)
                  ? g_gs.players[seat].points : call_amt;
        g_gs.players[seat].points -= payment;
        g_player_bets[seat]       += payment;
        g_gs.pot                  += payment;

        // then add the raise on top
        raise_amt = (amount > g_gs.players[seat].points)
                    ? g_gs.players[seat].points : amount;
        g_gs.players[seat].points -= raise_amt;
        g_player_bets[seat]       += raise_amt;
        g_gs.pot                  += raise_amt;
        g_current_bet              = g_player_bets[seat];

        // everyone else must act again
        for (i = 0; i < MAX_PLAYERS; i++)
        {
            if (i != seat && g_gs.players[i].connected && !g_gs.players[i].folded)
                g_acted[i] = false;
        }
        g_acted[seat] = true;
        snprintf(summary, sizeof(summary), "%s raised %d", actor, raise_amt);
    }
    else
    {
        snprintf(summary, sizeof(summary), "%s acted", actor);
    }

    fprintf(stderr, "[ACTION] seat %d: %s %d  pot=%d\n",
            seat, atype, amount, g_gs.pot);
    return summary;
}

// resets bets, advances phase, deals community cards, triggers showdown if needed
static void serverNextPhase(void)
{
    int winner;

    memset(g_player_bets, 0, sizeof(g_player_bets));
    memset(g_acted,       0, sizeof(g_acted));
    g_current_bet = 0;

    if (serverActiveCount() <= 1)
    {
        g_gs.phase = SHOWDOWN;
    }
    else
    {
        switch (g_gs.phase)
        {
            case PREFLOP:
            {
                DeckManager deck(g_gs);
                g_gs.phase = FLOP;
                deck.dealCommunityCards(3);
                g_gs.phase = FLOP;
                break;
            }
            case FLOP:
            {
                DeckManager deck(g_gs);
                g_gs.phase = TURN;
                deck.dealCommunityCards(1);
                g_gs.phase = TURN;
                break;
            }
            case TURN:
            {
                DeckManager deck(g_gs);
                g_gs.phase = RIVER;
                deck.dealCommunityCards(1);
                g_gs.phase = RIVER;
                break;
            }
            case RIVER:
                g_gs.phase = SHOWDOWN;
                break;
            default:
                g_gs.phase = SHOWDOWN;
                break;
        }
    }

    if (g_gs.phase == SHOWDOWN)
    {
        int               pot_before;
        std::vector<int>  fds;
        char              win_msg[128];
        int               f;

        pot_before    = g_gs.pot;
        winner        = DetermineWinner(&g_gs);
        g_game_active = false;

        fprintf(stderr, "[SHOWDOWN] winner: seat %d  pot was %d\n", winner, pot_before);

        server.update_game_state(g_gs);
        server.broadcast_game_state();

        // tell every client who won
        snprintf(win_msg, sizeof(win_msg), "WIN:%s:%d",
                 g_gs.players[winner].name, pot_before);
        fds = server.client_fds();
        for (f = 0; f < (int)fds.size(); f++)
            server.send_line_to(fds[f], win_msg);

        if (g_ui) guiServerUpdate(g_ui, &g_gs);

        g_newround_delay = 50;  // 5 seconds at 100ms ticks
        return;
    }

    // action starts from first active player after dealer post-flop
    g_gs.current_seat = serverNextActiveSeat(g_gs.dealer_seat);
    serverStartTurnTimer();

    server.update_game_state(g_gs);
    server.broadcast_game_state();
    if (g_ui) guiServerUpdate(g_ui, &g_gs);

    // if first to act is human, notify them — bots are handled by poll_tick
    serverNotifyTurn();
}

// notifies the current human player it is their turn
static void serverNotifyTurn(void)
{
    int  seat;
    int  call_amt;
    char msg[64];

    seat = g_gs.current_seat;
    if (g_is_bot[seat]) return;
    if (g_seat_fd[seat] < 0) return;

    call_amt = g_current_bet - g_player_bets[seat];
    if (call_amt < 0) call_amt = 0;

    serverStartTurnTimer();
    snprintf(msg, sizeof(msg), "TURN:%d", call_amt);
    server.send_line_to(g_seat_fd[seat], msg);
}

// moves to next player; if round is over advances the phase
static void serverAdvanceTurn(void)
{
    if (!g_game_active) return;

    if (serverActiveCount() <= 1 || serverAllActed())
    {
        serverNextPhase();
        return;
    }

    g_gs.current_seat = serverNextActiveSeat(g_gs.current_seat);

    server.update_game_state(g_gs);
    server.broadcast_game_state();
    if (g_ui) guiServerUpdate(g_ui, &g_gs);

    serverNotifyTurn();
}

// starts a fresh hand with existing players — no bot re-filling, rotates dealer
static void server_new_round(void)
{
    int i;
    int sb;
    int bb;

    if (g_gs.num_players < 2)
    {
        fprintf(stderr, "[ROUND] not enough players (%d) — waiting for more\n",
                g_gs.num_players);
        return;
    }

    // reset per-player round state first (clears folded so serverNextActiveSeat works)
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        g_gs.players[i].folded    = 0;
        g_gs.players[i].hand_size = 0;
        // bots auto-restake if busted
        if (g_gs.players[i].connected && g_gs.players[i].points == 0 && g_is_bot[i])
            g_gs.players[i].points = 500;
    }

    // rotate dealer to next active seat (works with non-contiguous seat indices)
    g_gs.dealer_seat = serverNextActiveSeat(g_gs.dealer_seat);

    // clear community cards and pot
    memset(g_gs.community, 0, sizeof(g_gs.community));
    g_gs.pot = 0;

    // deal fresh hand
    {
        DeckManager deck(g_gs);
        deck.initDeck(g_gs.game_mode);
        deck.shuffleDeck();
        deck.dealHoleCards();
    }

    // set blind/action seats by walking active seats from dealer
    g_gs.phase            = PREFLOP;
    g_gs.small_blind_seat = serverNextActiveSeat(g_gs.dealer_seat);
    g_gs.big_blind_seat   = serverNextActiveSeat(g_gs.small_blind_seat);
    g_gs.current_seat     = serverNextActiveSeat(g_gs.big_blind_seat);

    // reset betting state
    memset(g_player_bets, 0, sizeof(g_player_bets));
    memset(g_acted,       0, sizeof(g_acted));
    g_current_bet  = 0;
    g_bot_delay    = 0;

    // post blinds
    sb = g_gs.small_blind_seat;
    bb = g_gs.big_blind_seat;

    if (g_gs.players[sb].points >= 5)
    {
        g_gs.players[sb].points -= 5;
        g_player_bets[sb]        = 5;
        g_gs.pot                += 5;
    }
    if (g_gs.players[bb].points >= 10)
    {
        g_gs.players[bb].points -= 10;
        g_player_bets[bb]        = 10;
        g_gs.pot                += 10;
    }
    g_current_bet  = 10;
    g_acted[sb]    = true;
    g_acted[bb]    = true;
    g_game_active  = true;

    server.update_game_state(g_gs);
    server.broadcast_game_state();

    // force clients to game screen and notify first player
    {
        std::vector<int> fds = server.client_fds();
        int              f;
        for (f = 0; f < (int)fds.size(); f++)
            server.send_line_to(fds[f], "GO");
    }

    if (g_ui) guiServerUpdate(g_ui, &g_gs);
    serverNotifyTurn();

    fprintf(stderr, "[ROUND] new round — dealer=%d sb=%d bb=%d\n",
            g_gs.dealer_seat, sb, bb);
}

/* -------- End Game -------- */

void server_end_game(void)
{
    int s;
    std::vector<int> fds;

    if (!g_game_active) return;

    g_game_active    = false;
    g_current_bet    = 0;
    g_newround_delay = 0;
    g_bot_delay      = 0;
    g_pvp_wait_secs  = 0;
    g_pvp_wait_ticks = 0;

    // notify all clients the game is over
    fds = server.client_fds();
    for (int i = 0; i < (int)fds.size(); i++)
        server.send_line_to(fds[i], "END");

    // clear all player hands and reset game state, keep connections
    for (s = 0; s < MAX_PLAYERS; s++)
    {
        g_gs.players[s].hand_size = 0;
        g_gs.players[s].folded    = 0;
        g_player_bets[s]          = 0;
        g_acted[s]                = false;
        if (g_is_bot[s])
        {
            g_gs.players[s].connected = 0;
            g_is_bot[s]               = false;
            g_gs.num_players--;
        }
    }

    g_gs.pot          = 0;
    g_gs.phase        = PREFLOP;
    g_gs.current_seat = 0;
    memset(g_gs.community, 0, sizeof(g_gs.community));

    server.update_game_state(g_gs);
    server.broadcast_game_state();

    fprintf(stderr, "[GAME] ended by server\n");
}

/* -------- Kick Player -------- */

void ServerKickPlayer(int seat)
{
    int fd;
    int s;

    if (seat < 0 || seat >= MAX_PLAYERS) return;
    if (!g_gs.players[seat].connected)   return;

    fd = g_seat_fd[seat];

    // tell client it has been kicked so it can exit cleanly
    if (fd >= 0)
    {
        server.send_line_to(fd, "KICKED");
        server.disconnect_client(fd);
        g_seat_fd[seat] = -1;
    }

    // clear the seat
    g_gs.players[seat].connected = 0;
    g_gs.players[seat].folded    = 1;
    g_is_bot[seat]               = false;
    g_real_count                 = 0;
    for (s = 0; s < MAX_PLAYERS; s++)
        if (g_gs.players[s].connected && !g_is_bot[s]) g_real_count++;

    // recount num_players
    g_gs.num_players = 0;
    for (s = 0; s < MAX_PLAYERS; s++)
        if (g_gs.players[s].connected) g_gs.num_players++;

    server.update_game_state(g_gs);
    server.broadcast_game_state();

    fprintf(stderr, "[KICK] seat %d removed\n", seat);

    // if mid-game and it was their turn, advance
    if (g_game_active && g_gs.current_seat == seat)
        serverAdvanceTurn();
}

/* -------- Server Init -------- */

int server_init(int port)
{
    memset(&g_gs,          0, sizeof(g_gs));
    memset(g_is_bot,       0, sizeof(g_is_bot));
    memset(g_bot_profile,  0, sizeof(g_bot_profile));
    memset(g_seat_fd,     -1, sizeof(g_seat_fd));
    memset(g_player_bets,  0, sizeof(g_player_bets));
    memset(g_acted,        0, sizeof(g_acted));
    g_gs.phase     = PREFLOP;
    g_gs.game_mode = TEXASHOLDEM;
    g_real_count   = 0;
    g_game_active  = false;
    g_current_bet  = 0;
    g_bot_delay    = 0;
    server.update_game_state(g_gs);
    return server.init(port) ? 0 : -1;
}

/* -------- Start Game -------- */

// called by Start Game button or auto-triggered by pvai/pvp_start events
void server_start_game(void)
{
    int                 i;
    int                 sb;
    int                 bb;
    int                 added;
    std::vector<int>    fds;

    g_gs.game_mode = g_pending_mode;

    // only fill with bots if there aren't enough players to start a game
    if (g_gs.num_players < 2)
    {
        added = 0;
        for (i = 0; i < MAX_PLAYERS && added < 3; i++)
        {
            if (!g_gs.players[i].connected)
            {
                g_is_bot[i]                  = true;
                g_bot_profile[i]             = BOT_ALDRICH;
                g_gs.players[i].connected    = 1;
                g_gs.players[i].seat         = i;
                g_gs.players[i].points       = 500;
                snprintf(g_gs.players[i].name,
                         sizeof(g_gs.players[i].name),
                         "Bot %d", i + 1);
                g_gs.num_players++;
                added++;
            }
        }
    }

    // give every connected player 500 starting points if they have none
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_gs.players[i].connected && g_gs.players[i].points == 0)
            g_gs.players[i].points = 500;
    }

    // deal cards
    {
        DeckManager deck(g_gs);
        deck.initDeck(g_gs.game_mode);
        deck.shuffleDeck();
        deck.dealHoleCards();
    }

    // reset folded flags before using serverNextActiveSeat
    for (i = 0; i < MAX_PLAYERS; i++)
        g_gs.players[i].folded = 0;

    // set seats — walk active seats so non-contiguous indices work correctly
    g_gs.phase            = PREFLOP;
    g_gs.dealer_seat      = 0;
    g_gs.small_blind_seat = serverNextActiveSeat(g_gs.dealer_seat);
    g_gs.big_blind_seat   = serverNextActiveSeat(g_gs.small_blind_seat);
    g_gs.current_seat     = serverNextActiveSeat(g_gs.big_blind_seat);

    // reset game loop state
    memset(g_player_bets, 0, sizeof(g_player_bets));
    memset(g_acted,       0, sizeof(g_acted));
    g_current_bet = 0;
    g_bot_delay   = 0;

    // post blinds
    sb = g_gs.small_blind_seat;
    bb = g_gs.big_blind_seat;

    if (g_gs.players[sb].points >= 5)
    {
        g_gs.players[sb].points -= 5;
        g_player_bets[sb]        = 5;
        g_gs.pot                += 5;
    }
    if (g_gs.players[bb].points >= 10)
    {
        g_gs.players[bb].points -= 10;
        g_player_bets[bb]        = 10;
        g_gs.pot                += 10;
    }
    g_current_bet = 10;

    // blinds count as having acted — but small blind must still call if raised
    g_acted[sb] = true;
    g_acted[bb] = true;

    g_game_active    = true;
    g_pvp_wait_secs  = 0;
    g_pvp_wait_ticks = 0;
    serverStartTurnTimer();

    server.update_game_state(g_gs);
    server.broadcast_game_state();

    // force all clients to the game screen immediately
    fds = server.client_fds();
    for (i = 0; i < (int)fds.size(); i++)
        server.send_line_to(fds[i], "GO");

    if (g_ui != nullptr)
        guiServerUpdate(g_ui, &g_gs);

    serverNotifyTurn();

    fprintf(stderr, "[GAME] started — mode=%d players=%d pot=%d\n",
            g_gs.game_mode, g_gs.num_players, g_gs.pot);
}

/* -------- Poll Tick (GTK timer, 100ms) -------- */

static gboolean poll_tick(gpointer data)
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
    int                       added;
    size_t                    colon;
    bool                      changed;
    BotAction                 ba;
    BotProfile                profile;

    (void)data;
    changed = false;

    // new-round countdown after showdown
    if (g_newround_delay > 0)
    {
        g_newround_delay--;
        if (g_newround_delay == 0)
            server_new_round();
    }

    // server-side PvP waiting room countdown — one shared clock for all clients
    if (!g_game_active && g_pvp_wait_secs > 0)
    {
        if (--g_pvp_wait_ticks <= 0)
        {
            g_pvp_wait_ticks = 10;
            g_pvp_wait_secs--;
            // broadcast current seconds to all clients so they display the same clock
            char wbuf[32];
            snprintf(wbuf, sizeof(wbuf), "WAIT:%d", g_pvp_wait_secs);
            std::vector<int> wfds = server.client_fds();
            for (int wf = 0; wf < (int)wfds.size(); wf++)
                server.send_line_to(wfds[wf], wbuf);
            if (g_pvp_wait_secs == 0)
            {
                // timer expired — fill bots if needed then start
                if (g_gs.num_players < 2)
                {
                    int wadd = 0;
                    for (int ws = 0; ws < MAX_PLAYERS && wadd < 3; ws++)
                    {
                        if (!g_gs.players[ws].connected)
                        {
                            g_is_bot[ws]               = true;
                            g_bot_profile[ws]          = BOT_ALDRICH;
                            g_gs.players[ws].connected = 1;
                            g_gs.players[ws].seat      = ws;
                            g_gs.players[ws].points    = 500;
                            snprintf(g_gs.players[ws].name,
                                     sizeof(g_gs.players[ws].name),
                                     "Bot %d", ws + 1);
                            g_gs.num_players++;
                            wadd++;
                        }
                    }
                }
                server_start_game();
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
                if (!g_gs.players[s].connected)
                {
                    seat = s;
                    break;
                }
            }
            if (seat >= 0)
            {
                g_is_bot[seat]               = false;
                g_seat_fd[seat]              = events[i].client_fd;
                g_gs.players[seat].connected = 1;
                g_gs.players[seat].seat      = seat;
                g_gs.players[seat].folded    = 0;
                g_gs.players[seat].hand_size = 0;
                memset(g_gs.players[seat].name, 0, sizeof(g_gs.players[seat].name));
            }
            // recount from scratch
            g_real_count = 0;
            for (s = 0; s < MAX_PLAYERS; s++)
                if (g_gs.players[s].connected && !g_is_bot[s]) g_real_count++;
            g_gs.num_players = 0;
            for (s = 0; s < MAX_PLAYERS; s++)
                if (g_gs.players[s].connected) g_gs.num_players++;
            changed = true;
        }
        else if (events[i].type == "client_disconnected")
        {
            // auto-fold the disconnected human player if mid-game
            s = serverFindHumanSeatByFd(events[i].client_fd);
            if (s >= 0)
            {
                if (g_game_active)
                    g_gs.players[s].folded = 1;
                g_gs.players[s].connected = 0;
                g_gs.players[s].name[0]   = '\0';
                g_gs.players[s].hand_size = 0;
                g_gs.players[s].points    = 0;
                g_seat_fd[s]              = -1;
                serverRefreshPlayerCounts();
                changed = true;
            }

            if (g_game_active && serverActiveCount() <= 1)
                serverNextPhase();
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
                std::string uname = (colon != std::string::npos)
                                    ? rest.substr(0, colon) : rest;
                s = serverFindHumanSeatByFd(events[i].client_fd);
                if (s < 0)
                    s = serverFindJoinSeat();

                if (s >= 0)
                {
                    const bool replacedBot = g_is_bot[s] && g_gs.players[s].connected;

                    g_is_bot[s]               = false;
                    g_seat_fd[s]              = events[i].client_fd;
                    g_gs.players[s].connected = 1;
                    g_gs.players[s].seat      = s;
                    g_gs.players[s].folded    = g_game_active ? 1 : 0;
                    g_gs.players[s].hand_size = 0;

                    if (!replacedBot && g_gs.players[s].points <= 0)
                        g_gs.players[s].points = 500;

                    strncpy(g_gs.players[s].name, uname.c_str(),
                            sizeof(g_gs.players[s].name) - 1);
                    g_gs.players[s].name[sizeof(g_gs.players[s].name) - 1] = '\0';

                    serverRefreshPlayerCounts();
                    server.send_line_to(events[i].client_fd,
                                        "SEAT " + std::to_string(s));
                    if (g_game_active)
                    {
                        server.send_line_to(events[i].client_fd,
                                            "GO");
                        if (g_gs.current_seat == s)
                            serverAdvanceTurn();
                    }
                }
                changed = true;
            }
            else if (payload.rfind("mode:", 0) == 0)
            {
                if (g_game_active)
                    continue;
                std::string modeName = payload.substr(5);
                if      (modeName == "TEXASHOLDEM")   g_pending_mode = TEXASHOLDEM;
                else if (modeName == "ANTEATER_MODE") g_pending_mode = ANTEATER_MODE;
                else if (modeName == "OMAHA")         g_pending_mode = OMAHA;
                else if (modeName == "SEVENSTUD")     g_pending_mode = SEVENSTUD;
            }
            else if (payload == "pvp")
            {
                if (g_game_active)
                    continue;
                // start the server-side shared countdown on first client entering wait room
                if (g_pvp_wait_secs == 0)
                {
                    g_pvp_wait_secs  = 60;
                    g_pvp_wait_ticks = 10;
                }
                changed = true;
            }
            else if (payload == "pvp_start")
            {
                // client-side timer fallback — ignore, server timer controls the start
            }
            else if (payload.rfind("pvai:", 0) == 0)
            {
                if (g_game_active)
                    continue;
                std::string diff = payload.substr(5);
                if      (diff == "easy")   profile = BOT_ZOTTY;
                else if (diff == "medium") profile = BOT_ANITA;
                else                       profile = BOT_ALDRICH;

                added = 0;
                for (s = 0; s < MAX_PLAYERS && added < 3; s++)
                {
                    if (!g_gs.players[s].connected)
                    {
                        g_is_bot[s]                  = true;
                        g_bot_profile[s]             = profile;
                        g_gs.players[s].connected    = 1;
                        g_gs.players[s].seat         = s;
                        g_gs.players[s].points       = 500;
                        snprintf(g_gs.players[s].name,
                                 sizeof(g_gs.players[s].name),
                                 "Bot %d", s + 1);
                        g_gs.num_players++;
                        added++;
                    }
                }
                server_start_game();
                changed = false;
            }
            else if (payload == "add_points")
            {
                s = serverFindHumanSeatByFd(events[i].client_fd);
                if (s >= 0 && g_gs.players[s].connected)
                {
                    g_gs.players[s].points += 500;
                    changed = true;
                }
            }
            else if (payload == "leave")
            {
                s = serverFindHumanSeatByFd(events[i].client_fd);
                if (s >= 0)
                {
                    if (g_game_active)
                        g_gs.players[s].folded = 1;
                    g_gs.players[s].connected = 0;
                    g_gs.players[s].name[0]   = '\0';
                    g_gs.players[s].hand_size = 0;
                    g_gs.players[s].points    = 0;
                    g_seat_fd[s]              = -1;
                    serverRefreshPlayerCounts();
                    changed = true;
                }

                if (g_game_active && serverActiveCount() <= 1)
                    serverNextPhase();
                if (serverStopIfOnlyBotsRemain())
                    return G_SOURCE_REMOVE;
            }
            else if (payload.rfind("action:", 0) == 0)
            {
                // only process if it is a human player's turn
                if (g_game_active && !g_is_bot[g_gs.current_seat])
                {
                    // verify this fd owns the current seat
                    if (g_seat_fd[g_gs.current_seat] == events[i].client_fd)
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
                        }
                        actionSummary = serverApplyAction(g_gs.current_seat, atype.c_str(), amount);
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
    if (g_game_active && g_is_bot[g_gs.current_seat])
    {
        if (g_bot_delay > 0)
        {
            g_bot_delay--;
        }
        else
        {
            seat = g_gs.current_seat;
            int call_amt = g_current_bet - g_player_bets[seat];
            if (call_amt < 0) call_amt = 0;

            ba = BotDecide(g_bot_profile[seat], &g_gs, seat, call_amt);

            switch (ba.type)
            {
                case BOT_ACTION_FOLD:  atype = "fold";  amount = 0;        break;
                case BOT_ACTION_CHECK: atype = "check"; amount = 0;        break;
                case BOT_ACTION_CALL:  atype = "call";  amount = 0;        break;
                case BOT_ACTION_RAISE: atype = "raise"; amount = ba.amount; break;
                default:               atype = "check"; amount = 0;        break;
            }

            actionSummary = serverApplyAction(seat, atype.c_str(), amount);
            if (!actionSummary.empty())
                serverBroadcastLastAction(actionSummary.c_str());
            g_bot_delay = 8; // ~800ms between bot actions
            serverAdvanceTurn();
            changed = false;
        }
    }

    if (changed)
    {
        server.update_game_state(g_gs);
        server.broadcast_game_state();
        if (g_ui != nullptr)
            guiServerUpdate(g_ui, &g_gs);
    }

    return G_SOURCE_CONTINUE;
}

/* -------- Shutdown / Main -------- */

void server_shutdown(GameState *gs)
{
    (void)gs;
    server.stop();
}

int main(int argc, char **argv)
{
    int port;

    port = (argc > 1) ? atoi(argv[1]) : 10170;

    if (server_init(port) != 0)
    {
        fprintf(stderr, "server_init failed on port %d\n", port);
        return 1;
    }

    fprintf(stderr, "Anteater Poker server listening on port %d\n", port);

    g_ui = new ServerUI();
    memset(g_ui, 0, sizeof(ServerUI));

    guiServerInit(argc, argv, g_ui);
    guiServerUpdate(g_ui, &g_gs);

    g_timeout_add(100, poll_tick, nullptr);

    gtk_main();

    server_shutdown(&g_gs);
    delete g_ui;
    return 0;
}
