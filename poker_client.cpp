#include "poker_client.hpp"
#include "gui_client.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/select.h> 

PokerClientController* gController = nullptr;


//parsing json gamestate to send to gui
void PokerClientController::parseGameState(const std::string& msg, GameState& gs)
{
    memset(&gs, 0, sizeof(gs));

    // strip "STATE " prefix
    const std::string json = (msg.rfind("STATE ", 0) == 0)
                             ? msg.substr(6) : msg;

    auto readInt = [&](const std::string& key) -> int {
        const std::string s = "\"" + key + "\":";
        size_t p = json.find(s);
        if (p == std::string::npos) return 0;
        p += s.size();
        try { return std::stoi(json.substr(p)); } catch (...) { return 0; }
    };

    auto readStr = [&](const std::string& key) -> std::string {
        const std::string s = "\"" + key + "\":\"";
        size_t p = json.find(s);
        if (p == std::string::npos) return "";
        p += s.size();
        size_t e = json.find('"', p);
        return (e == std::string::npos) ? "" : json.substr(p, e - p);
    };

    auto parseSuit = [](const std::string& s) -> int {
        if (s == "SPADES")   return SPADES;
        if (s == "CLUBS")    return CLUBS;
        if (s == "HEARTS")   return HEARTS;
        if (s == "DIAMONDS") return DIAMONDS;
        if (s == "ANTEATER") return ANTEATER;
        return SPADES;
    };

    gs.pot              = readInt("pot");
    gs.num_players      = readInt("numPlayers");
    gs.current_seat     = readInt("currentSeat");
    gs.dealer_seat      = readInt("dealerSeat");
    gs.small_blind_seat = readInt("smallBlindSeat");
    gs.big_blind_seat   = readInt("bigBlindSeat");

    std::string phase = readStr("phase");
    if      (phase == "PREFLOP")  gs.phase = PREFLOP;
    else if (phase == "FLOP")     gs.phase = FLOP;
    else if (phase == "TURN")     gs.phase = TURN;
    else if (phase == "RIVER")    gs.phase = RIVER;
    else if (phase == "SHOWDOWN") gs.phase = SHOWDOWN;

    // community cards
    size_t commPos = json.find("\"community\":[");
    if (commPos != std::string::npos) {
        commPos += 13;
        for (int i = 0; i < 5; i++) {
            size_t objStart = json.find('{', commPos);
            size_t objEnd   = json.find('}', objStart);
            if (objStart == std::string::npos || objEnd == std::string::npos) break;
            std::string obj = json.substr(objStart, objEnd - objStart + 1);

            auto pInt = [&](const std::string& k) -> int {
                const std::string s = "\"" + k + "\":";
                size_t p = obj.find(s);
                if (p == std::string::npos) return 0;
                try { return std::stoi(obj.substr(p + s.size())); } catch (...) { return 0; }
            };
            auto pStr = [&](const std::string& k) -> std::string {
                const std::string s = "\"" + k + "\":\"";
                size_t p = obj.find(s);
                if (p == std::string::npos) return "";
                p += s.size();
                size_t e = obj.find('"', p);
                return (e == std::string::npos) ? "" : obj.substr(p, e - p);
            };

            gs.community[i].rank = pInt("rank");
            gs.community[i].suit = parseSuit(pStr("suit"));
            commPos = objEnd + 1;
        }
    }

    // players array
    size_t playersPos = json.find("\"players\":[");
    if (playersPos != std::string::npos) {
        playersPos += 11;
        for (int i = 0; i < gs.num_players && i < MAX_PLAYERS; i++) {
            size_t objStart = json.find('{', playersPos);
            size_t objEnd   = json.find('}', objStart);
            if (objStart == std::string::npos) break;

            std::string obj = json.substr(objStart, objEnd - objStart + 1);

            auto pInt = [&](const std::string& k) -> int {
                const std::string s = "\"" + k + "\":";
                size_t p = obj.find(s);
                if (p == std::string::npos) return 0;
                try { return std::stoi(obj.substr(p + s.size())); }
                catch (...) { return 0; }
            };
            auto pStr = [&](const std::string& k) -> std::string {
                const std::string s = "\"" + k + "\":\"";
                size_t p = obj.find(s);
                if (p == std::string::npos) return "";
                p += s.size();
                size_t e = obj.find('"', p);
                return (e == std::string::npos) ? "" : obj.substr(p, e - p);
            };

            int seat = pInt("seat");
            if (seat >= 0 && seat < MAX_PLAYERS) {
                Player& pl = gs.players[seat];
                std::string name = pStr("name");
                strncpy(pl.name, name.c_str(), sizeof(pl.name) - 1);
                pl.seat      = seat;
                pl.points    = pInt("points");
                pl.connected = pInt("connected");
                pl.folded    = pInt("folded");
                pl.hand_size = pInt("handSize");
                for (int j = 0; j < pl.hand_size && j < 7; j++) {
                    pl.hand[j].rank = pInt("h" + std::to_string(j) + "r");
                    pl.hand[j].suit = parseSuit(pStr("h" + std::to_string(j) + "s"));
                }
            }
            playersPos = objEnd + 1;
        }
    }
}

// 20-second server clock polling tick
gboolean PokerClientController::networkTickStatic(gpointer data)
{
    return static_cast<PokerClientController*>(data)->networkTick();
}

//uses select to check if server sent msg
gboolean PokerClientController::networkTick()
{
    if (cl.sockfd < 0)
        return G_SOURCE_CONTINUE;

    // check if data is available without blocking
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(cl.sockfd, &fds);
    struct timeval tv = {0, 0};  // zero timeout — return immediately

    if (select(cl.sockfd + 1, &fds, nullptr, nullptr, &tv) <= 0)
        return G_SOURCE_CONTINUE;  // no data ready, don't block

    // data IS ready, recv_line won't block
    std::string msg;
    if (cl.recv_line(msg))
        handleServerMessage(msg);

    return G_SOURCE_CONTINUE;
}

// server message handler 
void PokerClientController::handleServerMessage(const std::string& msg)
{
    printf("[SERVER] %s\n", msg.c_str());

    if (msg == "WELCOME") {
        return;
    }
    else if (msg == "ACK") {
        return;
    }
    else if (msg.rfind("SEAT ", 0) == 0) {
        try { mySeat = std::stoi(msg.substr(5)); } catch (...) { mySeat = 0; }
    }
    else if (msg.rfind("WIN:", 0) == 0) {
        // WIN:<name>:<points>
        std::string rest  = msg.substr(4);
        size_t      colon = rest.find(':');
        std::string name  = (colon != std::string::npos) ? rest.substr(0, colon) : rest;
        int         pts   = 0;
        if (colon != std::string::npos)
            try { pts = std::stoi(rest.substr(colon + 1)); } catch (...) {}
        GameUI *ui = guiGetGameUI();
        if (ui) guiShowWin(ui, name.c_str(), pts);
    }
    else if (msg == "GO") {
        GameUI *ui = guiGetGameUI();
        if (!ui) ui = guiBuildGame(&cl);
        if (ui) {
            gtk_widget_hide(ui->winnerOverlay);
            guiEnableButtons(ui, 0, 0);  // disable all action buttons until TURN arrives
        }
        guiSwitchTo("game");
    }
    else if (msg.rfind("TURN:", 0) == 0) {
        int callAmt = 0;
        try { callAmt = std::stoi(msg.substr(5)); } catch (...) { callAmt = 0; }
        GameUI *ui = guiGetGameUI();
        if (ui) {
            guiSwitchTo("game");
            guiEnableButtons(ui, callAmt == 0 ? 1 : 0, callAmt);
        }
    }
    else if (msg.rfind("STATE ", 0) == 0) {
        GameState gs{};
        parseGameState(msg, gs);

        // update waiting room seat labels if we haven't started the game yet
        guiUpdateWaitRoom(&gs);

        // always use the GUI-global game UI — never build a second one
        GameUI *ui = guiGetGameUI();
        if (!ui)
            ui = guiBuildGame(&cl);

        if (mySeat < 0) mySeat = 0;
        guiRenderGame(ui, &gs, mySeat);
    }
}

//send action to server
void PokerClientController::sendAction(const std::string& action, int amount)
{
    std::string msg = "EVENT action:" + action;
    if (amount > 0)
        msg += ":" + std::to_string(amount);
    cl.send_line(msg);
}

// init,connect, build GUI, then loop
bool PokerClientController::init(const char* host, int port, int argc, char** argv)
{
    if (!cl.init(port, host))
        return false;

    guiClientInit(argc, argv, &cl, (GSourceFunc)networkTickStatic, this);
    return true;
}

void PokerClientController::shutdown()
{
    running = false;
    cl.stop();
}

// main for controller/gui
int main(int argc, char** argv)
{
    const char* host = (argc > 1) ? argv[1] : "127.0.0.1";
    int port         = (argc > 2) ? std::atoi(argv[2]) : 10170;

    PokerClientController controller;
    gController = &controller;

    if (!controller.init(host, port, argc, argv))
        return 1;

    controller.shutdown();
    return 0;
}