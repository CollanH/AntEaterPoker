#ifndef GUI_SERVER_HPP
#define GUI_SERVER_HPP

#include <gtk/gtk.h>
#include "poker_types.hpp"

// holds all the widgets for the server control room
struct ServerUI {
    GtkWidget *window;
    GtkWidget *seatLabels[MAX_PLAYERS];
    GtkWidget *pointLabels[MAX_PLAYERS];
    GtkWidget *statusLabel;
    GtkWidget *potLabel;
    GtkWidget *phaseLabel;
    GtkWidget *startBtn;
    GtkWidget *shutdownBtn;
    GtkWidget *kickBtns[MAX_PLAYERS];
    GameState state;
};

// initializes GTK3 and builds the server control room window
void guiServerInit(int argc, char **argv, ServerUI *ui);

// updates all seat labels, points, phase, and pot from latest GameState
void guiServerUpdate(ServerUI *ui, const GameState *gs);

// kicks player at given seat and clears their label
void guiServerKick(ServerUI *ui, int seat);

#endif // GUI_SERVER_HPP
