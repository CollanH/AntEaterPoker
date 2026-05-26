#ifndef GUI_CLIENT_HPP
#define GUI_CLIENT_HPP

#include <gtk/gtk.h>
#include <string>
#include <functional>
#include "poker_types.hpp"
#include "network.hpp"
 
struct LoginUI {
    GtkWidget *window = nullptr;
    GtkWidget *usernameEntry = nullptr;
    GtkWidget *passwordEntry = nullptr;
    GtkWidget *loginButton = nullptr;
    GtkWidget *errorLabel = nullptr;
    GtkWidget *spinner = nullptr;
};

struct GameModeUI {
    GtkWidget *window = nullptr; 
    GtkWidget *texasholdemBtn = nullptr;  
    GtkWidget *anteaterBtn = nullptr; 
    GtkWidget *omahaBtn = nullptr; 
    GtkWidget *sevenstudBtn = nullptr; 

};

struct SetupUI {
    GtkWidget *window = nullptr; 
    GtkWidget *pvpBtn = nullptr; 
    GtkWidget *pvaiBtn = nullptr; 
    GtkWidget *easyBtn = nullptr; 
    GtkWidget *mediumBtn = nullptr; 
    GtkWidget *hardBtn = nullptr; 
    GtkWidget *difficultyBox = nullptr; 
    GameMode selectedMode = TEXASHOLDEM; 
};

struct WaitingRoomUI {

};

struct GameUI{

};

//function declarations
void guiClientInit(int argc, char **argv, Client *client); 
void guiRenderGame(GameUI *ui, const GameState *gs, int mySeat); 
void guiEnableButtons(GameUI *ui, int canCheck, int currentBet); 
void guiShowWin(GameUI *ui, const char *winnerName, int pointsWon); 
void guiShowError(LoginUI *ui, const char *message); 
void guiModeSelect(GameModeUI *ui); 
void guiGameType (SetupUI *ui); 
void guiWaitRoom(WaitingRoomUI *ui); 
void guiStartTimer(GameUI *ui, int seconds); 

//screen builders
LoginUI *guiBuildLogin(Client *client);
GameModeUI *guiBuildModeSelect(); 
SetupUI *guiBuildSetup(GameMode mode); 
WaitingRoomUI *guiBuildWaitRoom(); 
GameUI *guiBuildGame(Client *client); 
#endif
 