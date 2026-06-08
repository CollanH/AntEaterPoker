#include "gui_server.hpp"
#include <cstdio>
#include <cstring>
#include <string>

// color palette: burgundy, nude, rose smoke, off black
static const char *SERVER_STYLES =
    "* { font-family: sans-serif; }"
    "window { background-color: #E8D9C1; }"
    ".title { font-size: 22px; font-weight: bold; color: #4B1D3F; }"
    ".seat-box { background-color: #D8A7B1; border-radius: 10px;"
    " padding: 10px; margin: 6px; }"
    ".seat-empty { color: #4B1D3F; font-style: italic; font-size: 13px; }"
    ".seat-active { color: #1B1B11; font-weight: bold; font-size: 14px; }"
    ".seat-folded { color: #4B1D3F; font-style: italic; font-size: 13px; }"
    ".seat-header { color: #1B1B11; font-weight: bold; font-size: 14px; }"
    ".points-label { color: #1B1B11; font-size: 13px; }"
    ".info-box { background-color: #4B1D3F; border-radius: 8px;"
    " padding: 10px; margin: 4px; }"
    ".status-label { color: #E8D9C1; font-size: 13px; font-weight: bold; }"
    ".pot-label { color: #4B1D3F; font-size: 15px; font-weight: bold; }"
    ".phase-label { color: #1B1B11; font-size: 13px; font-weight: bold; }"
    ".btn-start { background-color: #4B1D3F; color: #E8D9C1;"
    " font-weight: bold; font-size: 15px; padding: 12px 28px;"
    " border-radius: 8px; border: 2px solid #D8A7B1; }"
    ".btn-end { background-color: #8B0000; color: #E8D9C1;"
    " font-weight: bold; font-size: 15px; padding: 12px 28px;"
    " border-radius: 8px; border: 2px solid #D8A7B1; }"
    ".btn-shutdown { background-color: #1B1B11; color: #E8D9C1;"
    " font-weight: bold; font-size: 15px; padding: 12px 28px;"
    " border-radius: 8px; border: 2px solid #D8A7B1; }"
    ".btn-kick { background-color: #4B1D3F; color: #E8D9C1;"
    " font-size: 12px; padding: 4px 12px; border-radius: 6px; }";

// converting phase enum to readable string
static const char *phaseToString(Phase p) {
    switch (p) {
        case PREFLOP:  return "Pre-Flop";
        case FLOP:     return "Flop";
        case TURN:     return "Turn";
        case RIVER:    return "River";
        case SHOWDOWN: return "Showdown";
        default:       return "Unknown";
    }
}

// converting game mode enum to readable string
static const char *modeToString(GameMode m) {
    switch (m) {
        case TEXASHOLDEM:   return "Texas Hold'em";
        case ANTEATER_MODE: return "Anteater Mode";
        case OMAHA:         return "Omaha";
        case SEVENSTUD:     return "Seven-Card Stud";
        default:            return "Unknown";
    }
}

extern void ServerStartGame();
extern void ServerEndGame();
extern void ServerBeginEndGame();
extern void ServerShutdown();
extern void ServerToggleEquity();
extern bool ServerEquityEnabled();

// callback for start game button click
static void onStartClicked(GtkWidget *widget, gpointer data) {
    ServerUI *ui = (ServerUI *)data;
    gtk_label_set_text(GTK_LABEL(ui->statusLabel), "status: dealing cards...");
    gtk_widget_set_sensitive(ui->startBtn, FALSE);
    gtk_widget_set_sensitive(ui->endBtn, TRUE);
    ServerStartGame();
}

// callback for end game button click
static void onEndGameClicked(GtkWidget *widget, gpointer data) {
    ServerUI *ui = (ServerUI *)data;
    gtk_label_set_text(GTK_LABEL(ui->statusLabel), "status: showing final scores...");
    gtk_widget_set_sensitive(ui->startBtn, FALSE);
    gtk_widget_set_sensitive(ui->endBtn, FALSE);
    ServerBeginEndGame();
}

// callback for shutdown button click — notifies all clients before quitting
static void onShutdownClicked(GtkWidget *widget, gpointer data) {
    ServerShutdown();
}

// callback for server window close (X button) — broadcast SHUTDOWN before quitting
static void onWindowDestroy(GtkWidget * /*widget*/, gpointer /*data*/)
{
    ServerShutdown();
}

// callback for win equity toggle button
static void onEquityClicked(GtkWidget *widget, gpointer data)
{
    ServerToggleEquity();
    gtk_button_set_label(GTK_BUTTON(widget),
                         ServerEquityEnabled() ? "Win Equity: ON" : "Win Equity: OFF");
}

// callback for kick button click
static void onKickClicked(GtkWidget *widget, gpointer data) {
    ServerUI *ui = (ServerUI *)g_object_get_data(G_OBJECT(widget), "ui");
    int seat = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(widget), "seat"));
    guiServerKick(ui, seat);
}

// initializing gtk and building the server control room window
void guiServerInit(int argc, char **argv, ServerUI *ui) {
    gtk_init(&argc, &argv);

    // applying css styles
    GtkCssProvider *provider = gtk_css_provider_new();
    gtk_css_provider_load_from_data(provider, SERVER_STYLES, -1, NULL);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION
    );

    // creating main window
    ui->window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(ui->window), "Anteater Poker — Server Control Room");
    gtk_window_set_default_size(GTK_WINDOW(ui->window), 950, 680);
    gtk_container_set_border_width(GTK_CONTAINER(ui->window), 20);
    g_signal_connect(ui->window, "destroy", G_CALLBACK(onWindowDestroy), NULL);

    // root vertical box holds everything
    GtkWidget *rootBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_add(GTK_CONTAINER(ui->window), rootBox);

    // title label at the top
    GtkWidget *title = gtk_label_new("ANTEATER POKER — SERVER CONTROL ROOM");
    gtk_style_context_add_class(gtk_widget_get_style_context(title), "title");
    gtk_box_pack_start(GTK_BOX(rootBox), title, FALSE, FALSE, 8);

    // info row showing status, pot, and phase
    GtkWidget *infoBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_pack_start(GTK_BOX(rootBox), infoBox, FALSE, FALSE, 4);

    // status label inside dark wrapper box
    ui->statusLabel = gtk_label_new("status: waiting for players...");
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->statusLabel), "status-label");
    GtkWidget *statusWrapper = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(statusWrapper), "info-box");
    gtk_box_pack_start(GTK_BOX(statusWrapper), ui->statusLabel, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(infoBox), statusWrapper, TRUE, TRUE, 0);

    // pot label
    ui->potLabel = gtk_label_new("pot: 0 pts");
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->potLabel), "pot-label");
    gtk_box_pack_start(GTK_BOX(infoBox), ui->potLabel, FALSE, FALSE, 0);

    // phase label
    ui->phaseLabel = gtk_label_new("phase: pre-flop");
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->phaseLabel), "phase-label");
    gtk_box_pack_start(GTK_BOX(infoBox), ui->phaseLabel, FALSE, FALSE, 0);

    // seats grid — 7 seats in a 4 column layout
    GtkWidget *seatsGrid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(seatsGrid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(seatsGrid), 8);
    gtk_box_pack_start(GTK_BOX(rootBox), seatsGrid, TRUE, TRUE, 8);

    for (int i = 0; i < MAX_PLAYERS; i++) {
        // each seat is a vertical box
        GtkWidget *seatBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
        gtk_style_context_add_class(gtk_widget_get_style_context(seatBox), "seat-box");

        // seat number header
        char seatHeader[32];
        snprintf(seatHeader, sizeof(seatHeader), "seat %d", i + 1);
        GtkWidget *seatHeaderLabel = gtk_label_new(seatHeader);
        gtk_style_context_add_class(gtk_widget_get_style_context(seatHeaderLabel), "seat-header");
        gtk_box_pack_start(GTK_BOX(seatBox), seatHeaderLabel, FALSE, FALSE, 0);

        // player name label
        ui->seatLabels[i] = gtk_label_new("— empty —");
        gtk_style_context_add_class(
            gtk_widget_get_style_context(ui->seatLabels[i]), "seat-empty");
        gtk_label_set_ellipsize(GTK_LABEL(ui->seatLabels[i]), PANGO_ELLIPSIZE_END);
        gtk_label_set_max_width_chars(GTK_LABEL(ui->seatLabels[i]), 16);
        gtk_box_pack_start(GTK_BOX(seatBox), ui->seatLabels[i], FALSE, FALSE, 0);

        // player points label
        ui->pointLabels[i] = gtk_label_new("points: —");
        gtk_style_context_add_class(
            gtk_widget_get_style_context(ui->pointLabels[i]), "points-label");
        gtk_box_pack_start(GTK_BOX(seatBox), ui->pointLabels[i], FALSE, FALSE, 0);

        // kick button for this seat
        ui->kickBtns[i] = gtk_button_new_with_label("kick");
        gtk_style_context_add_class(
            gtk_widget_get_style_context(ui->kickBtns[i]), "btn-kick");
        gtk_widget_set_sensitive(ui->kickBtns[i], FALSE);
        g_object_set_data(G_OBJECT(ui->kickBtns[i]), "ui", ui);
        g_object_set_data(G_OBJECT(ui->kickBtns[i]), "seat", GINT_TO_POINTER(i));
        g_signal_connect(ui->kickBtns[i], "clicked", G_CALLBACK(onKickClicked), NULL);
        gtk_box_pack_start(GTK_BOX(seatBox), ui->kickBtns[i], FALSE, FALSE, 0);

        // placing seat in grid — 4 columns
        gtk_grid_attach(GTK_GRID(seatsGrid), seatBox, i % 4, i / 4, 1, 1);
    }

    // bottom button row
    GtkWidget *btnBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_pack_end(GTK_BOX(rootBox), btnBox, FALSE, FALSE, 8);

    // start game button
    ui->startBtn = gtk_button_new_with_label("start game");
    gtk_style_context_add_class(
        gtk_widget_get_style_context(ui->startBtn), "btn-start");
    g_signal_connect(ui->startBtn, "clicked", G_CALLBACK(onStartClicked), ui);
    gtk_box_pack_start(GTK_BOX(btnBox), ui->startBtn, FALSE, FALSE, 0);

    // end game button
    ui->endBtn = gtk_button_new_with_label("end game");
    gtk_style_context_add_class(
        gtk_widget_get_style_context(ui->endBtn), "btn-end");
    g_signal_connect(ui->endBtn, "clicked", G_CALLBACK(onEndGameClicked), ui);
    gtk_widget_set_sensitive(ui->endBtn, FALSE);
    gtk_box_pack_start(GTK_BOX(btnBox), ui->endBtn, FALSE, FALSE, 0);

    // shut down server button
    ui->shutdownBtn = gtk_button_new_with_label("shut down server");
    gtk_style_context_add_class(
        gtk_widget_get_style_context(ui->shutdownBtn), "btn-shutdown");
    g_signal_connect(ui->shutdownBtn, "clicked", G_CALLBACK(onShutdownClicked), NULL);
    gtk_box_pack_end(GTK_BOX(btnBox), ui->shutdownBtn, FALSE, FALSE, 0);

    // win equity toggle button
    ui->equityBtn = gtk_button_new_with_label("Win Equity: OFF");
    gtk_style_context_add_class(
        gtk_widget_get_style_context(ui->equityBtn), "btn-start");
    g_signal_connect(ui->equityBtn, "clicked", G_CALLBACK(onEquityClicked), NULL);
    gtk_box_pack_start(GTK_BOX(btnBox), ui->equityBtn, FALSE, FALSE, 0);

    // showing all widgets
    gtk_widget_show_all(ui->window);
}

// updating all seat labels, points, phase, and pot from latest game state
void guiServerUpdate(ServerUI *ui, const GameState *gs) {
    if (!ui || !gs) return;

    // looping through all seats and updating labels
    for (int i = 0; i < MAX_PLAYERS; i++) {
        const Player *p = &gs->players[i];

        if (p->connected) {
            // showing player name with blind/dealer role badge
            bool gameInProgress = false;
            for (int s = 0; s < MAX_PLAYERS; s++) {
                if (gs->players[s].hand_size > 0) { gameInProgress = true; break; }
            }
            char nameWithRole[80];
            if (p->points == 0 && p->folded && gameInProgress) {
                snprintf(nameWithRole, sizeof(nameWithRole), "%s  [OUT]", p->name);
            } else if (gameInProgress) {
                if      (i == gs->dealer_seat && i == gs->small_blind_seat)
                    snprintf(nameWithRole, sizeof(nameWithRole), "%s  [D/SB]", p->name);
                else if (i == gs->dealer_seat)
                    snprintf(nameWithRole, sizeof(nameWithRole), "%s  [D]", p->name);
                else if (i == gs->small_blind_seat)
                    snprintf(nameWithRole, sizeof(nameWithRole), "%s  [SB]", p->name);
                else if (i == gs->big_blind_seat)
                    snprintf(nameWithRole, sizeof(nameWithRole), "%s  [BB]", p->name);
                else
                    snprintf(nameWithRole, sizeof(nameWithRole), "%s", p->name);
            } else {
                snprintf(nameWithRole, sizeof(nameWithRole), "%s", p->name);
            }
            gtk_label_set_text(GTK_LABEL(ui->seatLabels[i]), nameWithRole);

            // updating seat color based on folded status
            GtkStyleContext *ctx = gtk_widget_get_style_context(ui->seatLabels[i]);
            gtk_style_context_remove_class(ctx, "seat-empty");
            gtk_style_context_remove_class(ctx, "seat-active");
            gtk_style_context_remove_class(ctx, "seat-folded");
            if (p->folded) {
                gtk_style_context_add_class(ctx, "seat-folded");
            } else {
                gtk_style_context_add_class(ctx, "seat-active");
            }

            // updating points display
            char pts[64];
            snprintf(pts, sizeof(pts), "points: %d", p->points);
            gtk_label_set_text(GTK_LABEL(ui->pointLabels[i]), pts);

            // enabling kick button for connected players
            gtk_widget_set_sensitive(ui->kickBtns[i], TRUE);

        } else {
            // resetting empty seat
            gtk_label_set_text(GTK_LABEL(ui->seatLabels[i]), "— empty —");
            gtk_label_set_text(GTK_LABEL(ui->pointLabels[i]), "points: —");
            gtk_widget_set_sensitive(ui->kickBtns[i], FALSE);

            GtkStyleContext *ctx = gtk_widget_get_style_context(ui->seatLabels[i]);
            gtk_style_context_remove_class(ctx, "seat-active");
            gtk_style_context_remove_class(ctx, "seat-folded");
            gtk_style_context_add_class(ctx, "seat-empty");
        }
    }

    // updating pot label
    char pot[64];
    snprintf(pot, sizeof(pot), "pot: %d pts", gs->pot);
    gtk_label_set_text(GTK_LABEL(ui->potLabel), pot);

    // updating phase and mode label
    char phase[128];
    snprintf(phase, sizeof(phase), "phase: %s — mode: %s",
             phaseToString(gs->phase), modeToString(gs->game_mode));
    gtk_label_set_text(GTK_LABEL(ui->phaseLabel), phase);

    // updating status label — only showing game status and mode
    char status[128];
    snprintf(status, sizeof(status), "status: %s | mode: %s",
             gs->phase == PREFLOP ? "waiting" : "in progress",
             modeToString(gs->game_mode));
    gtk_label_set_text(GTK_LABEL(ui->statusLabel), status);
}

// kicking player at given seat, closing their connection, and clearing their label
void guiServerKick(ServerUI *ui, int seat) {
    if (seat < 0 || seat >= MAX_PLAYERS) return;

    // close the socket and remove them from game state
    ServerKickPlayer(seat);

    // clearing seat visually
    gtk_label_set_text(GTK_LABEL(ui->seatLabels[seat]), "— kicked —");
    gtk_label_set_text(GTK_LABEL(ui->pointLabels[seat]), "points: —");
    gtk_widget_set_sensitive(ui->kickBtns[seat], FALSE);

    // updating seat style to empty
    GtkStyleContext *ctx = gtk_widget_get_style_context(ui->seatLabels[seat]);
    gtk_style_context_remove_class(ctx, "seat-active");
    gtk_style_context_remove_class(ctx, "seat-folded");
    gtk_style_context_add_class(ctx, "seat-empty");

    // showing kick message in status
    char msg[64];
    snprintf(msg, sizeof(msg), "status: player at seat %d was kicked.", seat + 1);
    gtk_label_set_text(GTK_LABEL(ui->statusLabel), msg);
}

