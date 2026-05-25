#include "gui_client.hpp"
#include <gtk/gtk.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <sstream>

static const char *STYLES =
    "* { font-family: sans-serif; color: #000000; }"

    "window { background-color: #9E9E9E; }"
    ".screen-bg { background-color: #9E9E9E; }"

    "#felt { background-color: #9E9E9E; }"

    ".card-back { background-color: #1c3a7a; border-radius: 8px;"
    " min-width: 52px; min-height: 72px; border: 2px solid #0D47A1; }"

    ".card-face { background-color: #FFFFFF; border-radius: 6px;"
    " border: 1px solid #BDBDBD; min-width: 52px; min-height: 72px;"
    " padding: 4px; font-size: 13px; font-weight: bold; color: #000000; }"

    ".login-box { background-color: #FFFFFF; border-radius: 10px;"
    " padding: 24px; }"

    ".btn-primary { background-color: #1c3a7a; color: #FFFFFF;"
    " border-radius: 6px; padding: 8px 20px; font-weight: bold; }"

    "label { color: #000000; }";

void guiClientInit(int argc, char **argv)
{
    GtkWidget *window;
    GtkWidget *vbox;
    GtkWidget *title;
    GtkWidget *subtitle;
    GtkWidget *entry;
    GtkWidget *button;
    GtkCssProvider *provider;

    gtk_init(&argc, &argv);

    provider = gtk_css_provider_new();
    gtk_css_provider_load_from_data(provider, STYLES, -1, NULL);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

    window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), "Anteater Poker");
    gtk_window_set_default_size(GTK_WINDOW(window), 1024, 768);
    gtk_window_set_position(GTK_WINDOW(window), GTK_WIN_POS_CENTER);
    g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 20);
    gtk_widget_set_halign(vbox, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(vbox, GTK_ALIGN_CENTER);
    gtk_container_add(GTK_CONTAINER(window), vbox);

    title = gtk_label_new("Anteater Poker");
    gtk_box_pack_start(GTK_BOX(vbox), title, FALSE, FALSE, 0);

    subtitle = gtk_label_new("Enter server address to connect");
    gtk_box_pack_start(GTK_BOX(vbox), subtitle, FALSE, FALSE, 0);

    entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "hostname or IP");
    gtk_box_pack_start(GTK_BOX(vbox), entry, FALSE, FALSE, 0);

    button = gtk_button_new_with_label("Connect");
    gtk_box_pack_start(GTK_BOX(vbox), button, FALSE, FALSE, 0);

    gtk_widget_show_all(window);
    gtk_main();
}

void guiRenderGame(GameUI *ui, const GameState *gs, int mySeat) {}
void guiEnableButtons(GameUI *ui, int canCheck, int currentBet) {}
void guiShowWin(GameUI *ui, const char *winnerName, int ptsWon) {}
void guiShowError(LoginUI *ui, const char *message) {}
void guiModeSelect(ModeSelectUI *ui) {}
void guiGameType(TypeUI *ui) {}
void guiWaitRoom(WaitRoomUI *ui) {}
void guiStartTimer(GameUI *ui, int seconds) {}
