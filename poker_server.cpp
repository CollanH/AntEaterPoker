#include "network.hpp"
#include "game.h"
#include "deck.hpp"
#include "bot.h"
#include "gui_server.hpp"
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <string>

static Server    server(MAX_PLAYERS);
static ServerUI *g_ui           = nullptr;
static GameState g_gs;
static GameMode  g_pending_mode = TEXASHOLDEM;
static int       g_real_count   = 0;  // number of real TCP-connected players
static bool      g_is_bot[MAX_PLAYERS];
static BotProfile g_bot_profile[MAX_PLAYERS];

int server_init(int port)
{
    memset(&g_gs,         0, sizeof(g_gs));
    memset(g_is_bot,      0, sizeof(g_is_bot));
    memset(g_bot_profile, 0, sizeof(g_bot_profile));
    g_gs.phase     = PREFLOP;
    g_gs.game_mode = TEXASHOLDEM;
    g_real_count   = 0;
    server.update_game_state(g_gs);
    return server.init(port) ? 0 : -1;
}

// deals cards, broadcasts full game state — called by Start Game button
void server_start_game()
{
    int i;

    g_gs.game_mode = g_pending_mode;

    // give every connected player 500 starting points if they have none
    for (i = 0; i < MAX_PLAYERS; i++)
    {
        if (g_gs.players[i].connected && g_gs.players[i].points == 0)
            g_gs.players[i].points = 500;
    }

    DeckManager deck(g_gs);
    deck.initDeck(g_gs.game_mode);
    deck.shuffleDeck();
    deck.dealHoleCards();

    g_gs.phase            = PREFLOP;
    g_gs.dealer_seat      = 0;
    g_gs.small_blind_seat = (g_gs.num_players > 1) ? 1 : 0;
    g_gs.big_blind_seat   = (g_gs.num_players > 2) ? 2 : 0;
    g_gs.current_seat     = (g_gs.num_players > 3) ? 3 : 0;

    server.update_game_state(g_gs);
    server.broadcast_game_state();

    if (g_ui != nullptr)
        guiServerUpdate(g_ui, &g_gs);
}

// Called by GTK every 100 ms — polls network and redraws server window
static gboolean poll_tick(gpointer data)
{
    std::vector<ServerEvent> events;
    int i;
    bool changed;

    (void)data;
    changed = false;

    server.poll_once(0);
    events = server.drain_events();

    for (i = 0; i < (int)events.size(); i++)
    {
        if (events[i].type == "client_connected")
        {
            // assign the new real player to the next available non-bot seat
            int seat = g_real_count;
            if (seat < MAX_PLAYERS)
            {
                g_real_count++;
                g_is_bot[seat]               = false;
                g_gs.players[seat].connected = 1;
                g_gs.players[seat].seat      = seat;
            }
            g_gs.num_players = g_real_count;
            changed = true;
        }
        else if (events[i].type == "client_disconnected")
        {
            // mark the last real player as disconnected; shrink real count
            if (g_real_count > 0)
                g_real_count--;
            g_gs.num_players = g_real_count;
            changed = true;
        }
        else if (events[i].type == "event")
        {
            const std::string &payload = events[i].payload;

            if (payload.rfind("join:", 0) == 0)
            {
                // join:username:email — assign name to first unnamed real seat
                std::string rest  = payload.substr(5);
                size_t      colon = rest.find(':');
                std::string uname = (colon != std::string::npos)
                                    ? rest.substr(0, colon) : rest;
                for (int s = 0; s < MAX_PLAYERS; s++)
                {
                    if (g_gs.players[s].connected && !g_is_bot[s]
                        && g_gs.players[s].name[0] == '\0')
                    {
                        strncpy(g_gs.players[s].name, uname.c_str(),
                                sizeof(g_gs.players[s].name) - 1);
                        break;
                    }
                }
                changed = true;
            }
            else if (payload.rfind("mode:", 0) == 0)
            {
                std::string modeName = payload.substr(5);
                if      (modeName == "TEXASHOLDEM")   g_pending_mode = TEXASHOLDEM;
                else if (modeName == "ANTEATER_MODE") g_pending_mode = ANTEATER_MODE;
                else if (modeName == "OMAHA")         g_pending_mode = OMAHA;
                else if (modeName == "SEVENSTUD")     g_pending_mode = SEVENSTUD;
            }
            else if (payload == "pvp_start")
            {
                // waiting room timer expired — fill any empty seats with Anita bots
                int added = 0;
                for (int s = 0; s < MAX_PLAYERS && added < 3; s++)
                {
                    if (!g_gs.players[s].connected)
                    {
                        g_is_bot[s]                  = true;
                        g_bot_profile[s]             = BOT_ANITA;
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
            else if (payload.rfind("pvai:", 0) == 0)
            {
                // map difficulty to bot profile
                std::string diff = payload.substr(5);
                BotProfile profile;
                if      (diff == "easy")   profile = BOT_ZOTTY;
                else if (diff == "medium") profile = BOT_ANITA;
                else                       profile = BOT_ALDRICH;

                // fill up to 3 empty seats with bots
                int added = 0;
                for (int s = 0; s < MAX_PLAYERS && added < 3; s++)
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
                changed = false;  // server_start_game already broadcasts
            }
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
