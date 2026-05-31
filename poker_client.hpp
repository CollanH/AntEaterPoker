#ifndef POKER_CLIENT_HPP
#define POKER_CLIENT_HPP

#include "network.hpp"
#include "gui_client.hpp"
#include <string>
#include <atomic>

class PokerClientController;
extern PokerClientController* gController;

class PokerClientController {
public:
    Client cl;

    GameUI* gameUI = nullptr;
    int mySeat = -1;

    std::atomic<bool> running{true};

    // lifecycle
    bool init(const char* host, int port, int argc, char** argv);
    void shutdown();

    // networking tick (GTK timer)
    gboolean networkTick();

    // sending actions
    void sendAction(const std::string& action, int amount = 0);

private:
    static gboolean networkTickStatic(gpointer data);
    void handleServerMessage(const std::string& msg);
    void parseGameState(const std::string& msg, GameState& gs);
};

#endif