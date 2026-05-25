#include "gui_server.hpp"
#include "poker_types.h"
#include <cstring>

int main(int argc, char **argv) {
    ServerUI ui;

    // manually zeroing out every field to avoid garbage values
    GameState state;
    memset(&state, 0, sizeof(state));

    // setting up test game state
    state.phase = PREFLOP;
    state.num_players = 3;
    state.pot = 150;
    state.current_seat = 0;
    state.game_mode = TEXASHOLDEM;
    state.dealer_seat = 0;
    state.small_blind_seat = 1;
    state.big_blind_seat = 2;
    state.deck_size = 52;

    // test player 1
    memset(&state.players[0], 0, sizeof(Player));
    strncpy(state.players[0].name, "Oreo", 32);
    state.players[0].connected = 1;
    state.players[0].points = 500;
    state.players[0].folded = 0;
    state.players[0].seat = 0;

    // test player 2
    memset(&state.players[1], 0, sizeof(Player));
    strncpy(state.players[1].name, "Barbie", 32);
    state.players[1].connected = 1;
    state.players[1].points = 300;
    state.players[1].folded = 1;
    state.players[1].seat = 1;

    // test player 3
    memset(&state.players[2], 0, sizeof(Player));
    strncpy(state.players[2].name, "Shawnja", 32);
    state.players[2].connected = 1;
    state.players[2].points = 700;
    state.players[2].folded = 0;
    state.players[2].seat = 2;

    // initializing gui and updating with test state
    guiServerInit(argc, argv, &ui);
    guiServerUpdate(&ui, &state);

    // running gtk main loop
    gtk_main();
    return 0;
}