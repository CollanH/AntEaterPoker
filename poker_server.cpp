#include "network.hpp"
#include "game.h"
#include "gui_server.hpp"
#include <cstdlib>
#include <cstring>

static Server  server(MAX_PLAYERS);
static ServerUI *g_ui = nullptr;
static GameState g_gs;

int server_init(int port)
{
    memset(&g_gs, 0, sizeof(g_gs));
    g_gs.phase = PREFLOP;
    server.update_game_state(g_gs);

    return server.init(port) ? 0 : -1;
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
            g_gs.num_players = (int)server.client_count();
            g_gs.players[g_gs.num_players - 1].connected = 1;
            g_gs.players[g_gs.num_players - 1].seat      = g_gs.num_players - 1;
            server.update_game_state(g_gs);
            changed = true;
        }
        else if (events[i].type == "client_disconnected")
        {
            g_gs.num_players = (int)server.client_count();
            server.update_game_state(g_gs);
            changed = true;
        }
    }

    //send to clients
    if (changed)
    {
        server.broadcast_game_state(); 

        if (g_ui != nullptr)
            guiServerUpdate(g_ui, &g_gs);
    }

    if (changed && g_ui != nullptr)
    {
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
