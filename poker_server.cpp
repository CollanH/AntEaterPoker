#include "network.hpp"
#include "game.h"
#include "deck.hpp"
#include "gui_server.hpp"
#include <cstdlib>
#include <cstring>
#include <string>

static Server    server(MAX_PLAYERS);
static ServerUI *g_ui           = nullptr;
static GameState g_gs;
static GameMode  g_pending_mode = TEXASHOLDEM;

int server_init(int port)
{
    memset(&g_gs, 0, sizeof(g_gs));
    g_gs.phase     = PREFLOP;
    g_gs.game_mode = TEXASHOLDEM;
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
            int seat = g_gs.num_players;
            g_gs.num_players = (int)server.client_count();
            if (seat < MAX_PLAYERS)
            {
                g_gs.players[seat].connected = 1;
                g_gs.players[seat].seat      = seat;
            }
            changed = true;
        }
        else if (events[i].type == "client_disconnected")
        {
            g_gs.num_players = (int)server.client_count();
            changed = true;
        }
        else if (events[i].type == "event")
        {
            const std::string &payload = events[i].payload;

            if (payload.rfind("join:", 0) == 0)
            {
                // join:username:email — assign name to first unnamed connected seat
                std::string rest  = payload.substr(5);
                size_t      colon = rest.find(':');
                std::string uname = (colon != std::string::npos)
                                    ? rest.substr(0, colon) : rest;
                for (int s = 0; s < MAX_PLAYERS; s++)
                {
                    if (g_gs.players[s].connected && g_gs.players[s].name[0] == '\0')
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
