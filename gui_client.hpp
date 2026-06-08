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
    GtkWidget *emailEntry = nullptr;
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
    GtkWidget *statusLabel = nullptr;
};

struct SetupUI {
    GtkWidget *window = nullptr;
    GtkWidget *pvpBtn = nullptr;
    GtkWidget *pvaiBtn = nullptr;
    GtkWidget *pvaiNote = nullptr;
    GtkWidget *botCountBox = nullptr;
    GtkWidget *botCountSpin = nullptr;
    GtkWidget *goBotBtn = nullptr;
    GameMode selectedMode = TEXASHOLDEM;
};

struct BotSeatsUI {
    GtkWidget *window = nullptr;
    GtkWidget *startBtn = nullptr;
    GtkWidget *seatChecks[4][6] = {};  // [botIdx 0-3][seatOffset 0-5 for seats 2-7]
    int numBots = 1;
    GameMode selectedMode = TEXASHOLDEM;
};

struct WaitingRoomUI {
    GtkWidget *window = nullptr; 
    GtkWidget *seatLabels[MAX_PLAYERS] = {}; 
    GtkWidget *timerLabel = nullptr; 
    GtkWidget *statusLabel = nullptr; 
    guint timersourceID = 0; 
    int secondsRemaining = 60; 
};

struct GameUI{
    GtkWidget *window = nullptr; 
    GtkWidget *drawingArea = nullptr; 
    GtkWidget *communityBox = nullptr; 
    GtkWidget *potLabel = nullptr; 
    GtkWidget *pointsLabel = nullptr;
    GtkWidget *phaseLabel = nullptr; 
    GtkWidget *lastActionOverlay = nullptr;
    GtkWidget *lastActionLabel = nullptr;
    GtkWidget *turnTimerLabel = nullptr; 
    GtkWidget *foldBtn = nullptr; 
    GtkWidget *callBtn = nullptr; 
    GtkWidget *checkBtn = nullptr; 
    GtkWidget *raiseBtn = nullptr; 
    GtkWidget *raiseAmountCombo = nullptr;
    GtkWidget *pendingRaiseLabel = nullptr;
    GtkWidget *sendRaiseBtn = nullptr;
    GtkWidget *allInBtn = nullptr;
    GtkWidget *clearRaiseBtn = nullptr;
    int pendingRaise = 0;
    GtkWidget *addPointsBtn = nullptr; 
    GtkWidget *winnerOverlay = nullptr;
    GtkWidget *winnerLabel = nullptr;
    GtkWidget *bustedOverlay = nullptr;
    GtkWidget *bustedLabel = nullptr;
    GtkWidget *seatBoxes[MAX_PLAYERS] = {};
    GtkWidget *seatNameLabels[MAX_PLAYERS] = {}; 
    GtkWidget *seatPtsLabels[MAX_PLAYERS] = {}; 
    GtkWidget *cardImages[MAX_PLAYERS][7] = {}; 
    GtkWidget *handLabel = nullptr;       // abbreviated hand for local player
    GtkWidget *communityLabel = nullptr;  // abbreviated board cards
    guint lastActionSourceID = 0;
    guint timersourceID = 0;
    int secondsRemaining = 0;
    int mySeat = 0;
    int addPointsCount = 0;
    int equityPct = -1;          // -1 = not available; 0-100 = win % from server
    std::string lastHandText;    // bare "Hand: 9C 6C" — used to refresh label when equity arrives

    std::function<void(const std::string&, int)> onAction; 
};

//function declarations
void guiClientInit(int argc, char **argv, Client *client, 
                   GSourceFunc tickFunc, gpointer tickData);
void guiRenderGame(GameUI *ui, const GameState *gs, int mySeat); 
void guiEnableButtons(GameUI *ui, int canCheck, int currentBet); 
void guiShowWin(GameUI *ui, const char *winnerName, int pointsWon, const char *handName = "");
void guiShowSplitWin(GameUI *ui, const char **names, int count, int share, const char *handName);
void guiShowGameWin(GameUI *ui, const char *winnerName);
void guiShowError(LoginUI *ui, const char *message); 
void guiModeSelect(GameModeUI *ui);
void guiSetModeLock(const char *modeStr);
void guiClearModeLock(void);
void guiSetPvaiEnabled(bool enabled);
void guiGameType (SetupUI *ui); 
void guiWaitRoom(WaitingRoomUI *ui);
void guiUpdateWaitRoom(const GameState *gs);
void guiUpdateWaitTimer(int secs);
void guiCancelWaitTimer();
void guiStartTimer(GameUI *ui, int seconds); 
void guiSwitchTo(const char *page);
void guiSetLastAction(GameUI *ui, const char *message);

//screen builders
LoginUI *guiBuildLogin(Client *client);
GameModeUI *guiBuildModeSelect();
SetupUI *guiBuildSetup(GameMode mode);
BotSeatsUI *guiBuildBotSeats(int numBots, GameMode mode);
WaitingRoomUI *guiBuildWaitRoom();
GameUI *guiBuildGame(Client *client);
GameUI* guiGetGameUI();


#endif
 
