#pragma once
#include "poker_types.hpp"
#include <gtk/gtk.h>

struct GameUI
{
    GtkWidget *window;
};

struct LoginUI
{
    GtkWidget *window;
    GtkWidget *entry;
};

struct WaitRoomUI
{
    GtkWidget *window;
};

struct ModeSelectUI
{
    GtkWidget *window;
};

struct TypeUI
{
    GtkWidget *window;
};

void guiClientInit(int argc, char **argv);
void guiRenderGame(GameUI *ui, const GameState *gs, int mySeat);
void guiEnableButtons(GameUI *ui, int canCheck, int currentBet);
void guiShowWin(GameUI *ui, const char *winnerName, int ptsWon);
void guiShowError(LoginUI *ui, const char *message);
void guiModeSelect(ModeSelectUI *ui);
void guiGameType(TypeUI *ui);
void guiWaitRoom(WaitRoomUI *ui);
void guiStartTimer(GameUI *ui, int seconds);
