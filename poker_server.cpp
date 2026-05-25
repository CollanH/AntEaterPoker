#include "network.hpp"
#include "game.h"
#include "gui_server.hpp"
#include <cstdlib>
#include <cstring>

static Server server(MAX_PLAYERS);

int server_init(int port)
{
    GameState gs;

    memset(&gs, 0, sizeof(gs));
    gs.phase = PREFLOP;
    server.update_game_state(gs);

    return server.init(port) ? 0 : -1;
}

//main loop: poll network, drain events, broadcast updated state
void server_run(GameState *gs)
{
    std::vector<ServerEvent> events;
    int i;

    while (true)
    {
        server.poll_once(100);
        events = server.drain_events();

        for (i = 0; i < (int)events.size(); i++)
        {
            if (events[i].type == "client_connected")
            {
                gs->num_players = (int)server.client_count();
                server.update_game_state(*gs);
            }
            else if (events[i].type == "client_disconnected")
            {
                gs->num_players = (int)server.client_count();
                server.update_game_state(*gs);
            }
            else if (events[i].type == "event")
            {
                // ACTION events from clients arrive as "fold", "check", "bet:N"
                // game logic hooks go here in beta
            }
        }
    }
}

void server_shutdown(GameState *gs)
{
    server.stop();
}

int main(int argc, char **argv)
{
    GameState gs;
    ServerUI ui;
    int port;

    port = (argc > 1) ? atoi(argv[1]) : 10170;

    memset(&gs, 0, sizeof(gs));
    memset(&ui, 0, sizeof(ui));

    if (server_init(port) != 0)
    {
        fprintf(stderr, "server_init failed on port %d\n", port);
        return 1;
    }

    fprintf(stderr, "Anteater Poker server listening on port %d\n", port);
    guiServerInit(argc, argv, &ui);
    guiServerUpdate(&ui, &gs);
    gtk_main();
    server_shutdown(&gs);
    return 0;
}
