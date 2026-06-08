#include "poker_client.hpp"
#include "gui_client.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>

PokerClientController* gController = nullptr;


// parsing json gamestate to send to gui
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

    //---------ADDED BY YANI-----------------------
    //reads game mode after parsing phase bc w/o it, gs->game_mode is always 0
    std::string gameMode = readStr("gameMode");
    if(gameMode == "TEXASHOLDEM") gs.game_mode = TEXASHOLDEM;
    else if(gameMode == "ANTEATER_MODE") gs.game_mode = ANTEATER_MODE;
    else if(gameMode == "OMAHA") gs.game_mode = OMAHA;
    else if(gameMode == "SEVENSTUD") gs.game_mode = SEVENSTUD;

     //---------ADDED BY YANI---------------------
    //this determines how many community cards to parse based on the phase
    int communityCount = 0;
    if(gs.phase == FLOP) communityCount = 3;
    else if(gs.phase == TURN) communityCount = 4;
    else if(gs.phase == RIVER) communityCount = 5;
    else if(gs.phase == SHOWDOWN) communityCount = 5;
    //Preflop stays at 0, so community remains empty

    // community cards
    size_t commPos = json.find("\"community\":[");
    if (commPos != std::string::npos) {
        commPos += 13;
        //removed the 5 so it is the designated communityCount value found above to loop over
        for (int i = 0; i < communityCount; i++) {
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

// Use the network module's non-blocking line poller instead of touching the
// socket directly from the GTK loop.
gboolean PokerClientController::networkTick()
{
    if (!cl.is_connected())
        return G_SOURCE_CONTINUE;

    std::string msg;
    if (cl.poll_line(msg, 0))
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
        try { mySeat = std::stoi(msg.substr(5)); } catch (...) { mySeat = -1; }
    }
    else if (msg == "KICKED") {
        printf("[CLIENT] kicked by server — exiting\n");
        cl.stop();
        gtk_main_quit();
        return;
    }
    else if (msg == "SHUTDOWN") {
        printf("[CLIENT] server shut down — exiting\n");
        cl.stop();
        gtk_main_quit();
        return;
    }
    else if (msg == "END") {
        printf("[CLIENT] game ended by server\n");
        GameUI *ui = guiGetGameUI();
        if (ui) guiEnableButtons(ui, 0, 0);
        guiSwitchTo("mode_select");
    }
    else if (msg.rfind("MODELOCK:", 0) == 0) {
        guiSetModeLock(msg.substr(9).c_str());
        return;
    }
    else if (msg == "PVAI_BLOCKED") {
        GtkWidget *dlg = gtk_message_dialog_new(
            nullptr, GTK_DIALOG_MODAL,
            GTK_MESSAGE_ERROR, GTK_BUTTONS_OK,
            "Cannot start PvAI — multiple players are connected to the server.\n"
            "PvAI is only available when you are the only player.");
        gtk_dialog_run(GTK_DIALOG(dlg));
        gtk_widget_destroy(dlg);
        guiSwitchTo("mode_select");
        return;
    }
    else if (msg == "MODEUNLOCK") {
        guiClearModeLock();
        return;
    }
    else if (msg.rfind("WIN:", 0) == 0) {
        // WIN:<name>:<points>:<handname>
        std::string rest   = msg.substr(4);
        size_t      c1     = rest.find(':');
        std::string name   = (c1 != std::string::npos) ? rest.substr(0, c1) : rest;
        int         pts    = 0;
        std::string hand;
        if (c1 != std::string::npos) {
            std::string after = rest.substr(c1 + 1);
            size_t c2 = after.find(':');
            try { pts = std::stoi(after.substr(0, c2)); } catch (...) {}
            if (c2 != std::string::npos) hand = after.substr(c2 + 1);
        }
        GameUI *ui = guiGetGameUI();
        if (ui) guiShowWin(ui, name.c_str(), pts, hand.c_str());
    }
    else if (msg.rfind("SPLIT:", 0) == 0) {
        // SPLIT:<share>:<handname>:<name1>:<name2>:...
        std::string        rest  = msg.substr(6);
        int                share = 0;
        std::string        hand;
        std::vector<std::string> nameStrs;
        std::vector<const char*> namePtrs;
        size_t c1 = rest.find(':');
        try { share = std::stoi(rest.substr(0, c1)); } catch (...) {}
        if (c1 != std::string::npos) {
            rest     = rest.substr(c1 + 1);
            size_t c2 = rest.find(':');
            hand      = (c2 != std::string::npos) ? rest.substr(0, c2) : rest;
            if (c2 != std::string::npos) {
                rest = rest.substr(c2 + 1);
                while (!rest.empty()) {
                    size_t sep = rest.find(':');
                    nameStrs.push_back(rest.substr(0, sep));
                    rest = (sep != std::string::npos) ? rest.substr(sep + 1) : "";
                }
            }
        }
        for (const auto &n : nameStrs) namePtrs.push_back(n.c_str());
        GameUI *ui = guiGetGameUI();
        if (ui && !namePtrs.empty())
            guiShowSplitWin(ui, namePtrs.data(), (int)namePtrs.size(), share, hand.c_str());
    }
    else if (msg.rfind("EQUITY:", 0) == 0) {
        // EQUITY:<pct0>:<pct1>:...:<pct6>  (-1 = not in hand)
        GameUI *ui = guiGetGameUI();
        if (ui && mySeat >= 0 && mySeat < MAX_PLAYERS) {
            std::string rest = msg.substr(7);
            int seat = 0;
            while (!rest.empty() && seat < MAX_PLAYERS) {
                size_t sep = rest.find(':');
                int val = 0;
                try { val = std::stoi(rest.substr(0, sep)); } catch (...) {}
                if (seat == mySeat) { ui->equityPct = val; }
                rest = (sep != std::string::npos) ? rest.substr(sep + 1) : "";
                seat++;
            }
            // immediately refresh the hand label — don't wait for the next STATE
            if (ui->handLabel && !ui->lastHandText.empty()) {
                std::string labelText = ui->lastHandText;
                if (ui->equityPct >= 0)
                    labelText += "  |  Win: " + std::to_string(ui->equityPct) + "%";
                gtk_label_set_text(GTK_LABEL(ui->handLabel), labelText.c_str());
                gtk_widget_show(ui->handLabel);
            }
        }
        return;
    }
    else if (msg.rfind("GAMEWIN:", 0) == 0) {
        // GAMEWIN:<name>:<points> — last player standing wins the whole game
        std::string rest  = msg.substr(8);
        size_t      colon = rest.find(':');
        std::string name  = (colon != std::string::npos) ? rest.substr(0, colon) : rest;
        GameUI *ui = guiGetGameUI();
        if (ui) guiShowGameWin(ui, name.c_str());
    }
    else if (msg.rfind("WAIT:", 0) == 0) {
        int secs = 0;
        try { secs = std::stoi(msg.substr(5)); } catch (...) {}
        guiUpdateWaitTimer(secs);
        return;
    }
    else if (msg == "GO") {
        guiCancelWaitTimer();
        GameUI *ui = guiGetGameUI();
        if (!ui) ui = guiBuildGame(&cl);
        if (ui) {
            gtk_widget_hide(ui->winnerOverlay);
            guiSetLastAction(ui, "");
            guiStartTimer(ui, 0);
            guiEnableButtons(ui, 0, 0);
        }
        guiSwitchTo("game");
    }
    else if (msg.rfind("LAST:", 0) == 0) {
        GameUI *ui = guiGetGameUI();
        if (ui) {
            guiSetLastAction(ui, msg.substr(5).c_str());
        }
    }
    else if (msg.rfind("TURN:", 0) == 0) {
        int callAmt = 0;
        try { callAmt = std::stoi(msg.substr(5)); } catch (...) { callAmt = 0; }
        GameUI *ui = guiGetGameUI();
        if (ui) {
            guiSwitchTo("game");
            guiStartTimer(ui, 20);
            guiEnableButtons(ui, callAmt == 0 ? 1 : 0, callAmt);
        }
    }
    else if (msg.rfind("STATE ", 0) == 0) {
        GameState gs{};
        parseGameState(msg, gs);

        // grey out PvAI when 2+ humans are seated; re-enable when back to 1
        // num_players is a seat span, not a count — count connected seats directly
        int connectedCount = 0;
        for (int i = 0; i < MAX_PLAYERS; i++)
            if (gs.players[i].connected) connectedCount++;
        guiSetPvaiEnabled(connectedCount <= 1);

        // update waiting room seat labels if we haven't started the game yet
        guiUpdateWaitRoom(&gs);

        // always use the GUI-global game UI - never build a second one
        GameUI *ui = guiGetGameUI();
        if (!ui)
            ui = guiBuildGame(&cl);

        if (ui && gs.phase == SHOWDOWN)
            guiStartTimer(ui, 0);
        guiRenderGame(ui, &gs, mySeat);
    }
}


// init, connect, build GUI, then loop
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
    if (cl.is_connected()) {
        cl.send_line("EVENT leave");
    }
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
