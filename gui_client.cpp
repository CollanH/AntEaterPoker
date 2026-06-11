#include "gui_client.hpp"
#include <cstdio>
#include <cstring>
#include <string>
#include <sstream>
#include <unistd.h>

static std::string g_assetRoot;

//listing colors, buttons etc
static const char *STYLES = 
    "* { font-family: sans-serif; color: #000000; }"
    
    //bgs: screen, table, card back, card face
    "window { background-color: #9E9E9E; }"
    ".screen-bg { background-color: #9E9E9E; }"

    "#felt { background-color: #9E9E9E; }"

    ".card-back { background-color: #1c3a7a; border-radius: 8px;"
    " min-width: 52px; min-height: 72px; border: 2px solid #0D47A1; }"

    ".card-face { background-color: #FFFFFF; border-radius: 6px;" 
    " border: 1px solid #BDBDBD; min-width: 52px; min-height: 72px;"
    " padding: 4px; font-size: 13px; font-weight: bold; color: #000000; }"

    ".card-face.red { color: #CC0000;}"
    ".card-small { min-width: 36px; min-height: 50px; }"

    //buttons
    ".action-btn { font-size: 14px; font-weight: bold; padding: 8px 20px;"
    "border-radius: 6px; border: none; color: white; }"
    ".fold-btn { background-color: #aa0000; }"
    ".fold-btn:hover { background-color: #aa0000; }"
    ".call-btn { background-color: #1a5276; }"
    ".call-btn:hover   { background-color: #2471a3; }"
    ".check-btn  { background-color: #196f3d; }"
    ".check-btn:hover  { background-color: #239b56; }"
    ".raise-btn  { background-color: #7d6608; }"
    ".raise-btn:hover  { background-color: #a08010; }"
    ".send-raise-btn { background-color: #196f3d; color: #ffffff; }"
    ".send-raise-btn:hover { background-color: #239b56; }"
    ".all-in-btn { background-color: #8B0000; color: #ffffff; }"
    ".all-in-btn:hover { background-color: #b22222; }"
    ".clear-raise-btn { background-color: #555555; color: #ffffff; }"
    ".clear-raise-btn:hover { background-color: #777777; }"
    "#pending-raise-label { font-size: 13px; font-weight: bold; color: #f0c040;"
    "  padding: 0 6px; }"
    ".add-pts-btn { background-color: #4a235a; }"
    ".add-pts-btn:hover { background-color: #6c3483; }"
    ".action-btn:disabled { opacity: 0.35; }"

    //mode/setup buttons
    ".mode-btn { background-color: #76B900; color: #000000;"
    "  font-size: 14px; font-weight: normal; padding: 10px 24px;"
    "  border-radius: 4px; border: none; min-width: 180px; }"
    ".mode-btn:hover { background-color: #8BCB00; }"
    ".mode-btn:disabled { background-color: #3a3a3a; color: #666666;"
    "  opacity: 0.55; }"
    "#mode-lock-banner { background-color: #b8860b; color: #000000;"
    "  font-size: 13px; font-weight: bold; padding: 6px 16px;"
    "  border-radius: 4px; }"

    //labels: seat, pot, phase, turn timer, winner, waiting room status 
    ".seat-label { background-color: #76B900; color: #000000;"
    "  font-size: 11px; font-weight: bold; padding: 2px 6px;"
    "  border-radius: 3px; }"
    ".seat-box { background-color: rgba(255, 255, 255, 0.18);"
    "  border-radius: 8px; padding: 6px; }"
    ".seat-box.active-turn { background-color: #E8D17A;"
    "  border: 2px solid #8A6A00; }"
    ".seat-box.folded-seat { background-color: rgba(90, 90, 90, 0.35);"
    "  border: 2px solid rgba(60, 60, 60, 0.7); }"

    "#pot-label { font-size: 22px; font-weight: bold; color: #000000; }"
    "#points-label { font-size: 16px; font-weight: bold; color: #000000; }"

    "#phase-label { font-size: 12px; color: #424242; }"

    "#turn-timer { font-size: 16px; font-weight: bold; color: #000000; }"
     
    "#winner-overlay { background-color: #76B900; border-radius: 4px;"
    "  padding: 8px 24px; }"
    "#winner-label { font-size: 18px; font-weight: bold; color: #000000; }"
    ".status-overlay { background-color: #76B900; border-radius: 4px;"
    "  padding: 8px 24px; }"
    ".status-overlay-label { font-size: 18px; font-weight: bold; color: #000000; }"
    "#busted-overlay { background-color: rgba(20,20,20,0.82); border-radius: 12px;"
    "  padding: 24px 48px; }"
    "#busted-title { font-size: 24px; font-weight: bold; color: #FFD700; }"
    "#busted-sub { font-size: 14px; color: #E0E0E0; }"

    "#wait-status { background-color: #76B900; color: #000000;"
    "  font-size: 13px; font-weight: bold; padding: 6px 16px;"
    "  border-radius: 4px; }"
    "#wait-timer { font-size: 20px; font-weight: normal; color: #000000; }"
    "#wait-title { font-size: 26px; font-weight: normal; color: #000000; }"

    //login screen
    "#login-title { font-size: 24px; font-weight: normal; color: #3949AB; }"
    "#label-username { font-size: 14px; color: #3949AB; }"
    "#label-password { font-size: 14px; color: #3949AB; }"
    // scope entry styling to login form only so GtkSpinButton isn't affected
    "#login-form entry { background-color: transparent; color: #000000;"
    "  border: none; border-bottom: 2px solid #C8A000;"
    "  border-radius: 0px; padding: 4px 2px; font-size: 13px; }"
    "#login-form entry:focus { border-bottom-color: #3949AB; }"
    "#error-label { color: #B71C1C; font-size: 12px; }"

    //mode screen
    "#screen-title { font-size: 22px; font-weight: normal; color: #000000; }"

    //bot seat selection cards
    ".bot-card { background-color: #F5F2EA; border-radius: 14px;"
    "  border: 1px solid #CCBFA0; padding: 12px; min-width: 260px; }"
    ".bot-card-title { font-size: 13px; font-weight: bold; color: #000000; }"
    ".bot-card-desc { font-size: 11px; color: #555555; }"
    ".bot-card-diff { font-size: 11px; font-style: italic; color: #8B6914; margin-top: 4px; }"
    ".bot-card-body { background-color: #EDE9DF; border-radius: 8px;"
    "  border: 1px solid #CCBFA0; padding: 10px; margin-top: 6px; }"

    //seat name, pts, raise
    ".seat-name { font-size: 11px; color: #000000; font-weight: bold; }"
    ".seat-pts  { font-size: 10px; color: #000000; }"

    //hand / board abbreviation strip
    ".card-abbrev { font-size: 13px; font-weight: bold; color: #000000;"
    "  font-family: monospace; }"
    ".card-abbrev-dim { font-size: 12px; color: #555555; font-family: monospace; }"
    "combobox { background-color: #76B900; color: #000000;"
    "  border-radius: 4px; border: none; font-size: 13px; }";
    ;

static GtkWidget     *gWindow   = nullptr;
static GtkWidget     *gStack    = nullptr;
static LoginUI       *gLoginUI  = nullptr;
static GameModeUI    *gModeUI   = nullptr;
static SetupUI       *gSetupUI  = nullptr;
static BotSeatsUI    *gBotSeatsUI = nullptr;
static WaitingRoomUI *gWaitUI   = nullptr;
static GameUI        *gGameUI   = nullptr;
static Client        *gClient   = nullptr;

static std::string g_lockedMode; // empty = no lock; set to mode string when a waiting room is active
static GameState   g_lastGameState{};
static bool        g_hasLastState = false;

static const char *BOT_NAMES[4] = { "ZOTTY", "ANITA", "ALDRICH", "ANTSY" };
static const char *BOT_DISPLAY[4] = {
    "Zotty - The Chaos",
    "Anita - The Strategist",
    "Aldrich - The Expert",
    "Antsy - The Gambler"
};
static const char *BOT_DESC[4] = {
    "plays randomly, bluffs constantly,\nand folds unpredictably",
    "plays solid standard poker, folds weak\nhands, calls pairs, raises strong hands",
    "plays aggressively, calculates hand\nstrength carefully, and bluffs strategically",
    "goes all in every round regardless\nof hand strength"
};
static const char *BOT_DIFF[4] = {
    "Difficulty: Easy",
    "Difficulty: Medium",
    "Difficulty: Hard",
    "Difficulty: Nightmare"
};

//helpers
static bool clientIsConnected(const Client *client) {
    return client != nullptr && client->is_connected();
}

static void disconnectClientForExit() {
    if (!clientIsConnected(gClient)) {
        return;
    }

    gClient->send_line("EVENT leave");
    gClient->stop();
}

static void switchTo(const char *page) {
    if (gStack) gtk_stack_set_visible_child_name(GTK_STACK(gStack), page); 
}

static void onClientWindowDestroy(GtkWidget * /*widget*/, gpointer /*data*/) {
    disconnectClientForExit();
    gtk_main_quit();
}

static void loadStyles() {
    GtkCssProvider *p = gtk_css_provider_new();
    gtk_css_provider_load_from_data(p, STYLES, -1, nullptr);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(p),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(p);
}

//card rendering helpers --before image showing cards

static const char *rankToName (int rank) {
    static const char *nums[] = {"", "ace", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "jack", "queen", "king", "joker", "joker"};
    return (rank >= 1 && rank <= 15) ? nums[rank] : "";
}

static const char *suitToName(int suit) {
    static const char *nums[] = {"Spade", "Club", "Heart", "Diamond", "Anteater"};
    return (suit >= 0 && suit <= 4) ? nums[suit] : "";
}
static const char *rankStr (int rank) { //for text rendering
    static const char *rankNames[] = {
        "?","A","2","3","4","5","6","7","8","9","10","J","Q","K","🐜","🐜"
    };

    return (rank >= 1 && rank <= 15) ? rankNames[rank] : "?";
}

static const char *suitStr (int suit) {
    static const char *suits[] = {"♠","♣","♥","♦","🐜" };
    return (suit >= 0 && suit <= 4) ? suits[suit] : "?";
}


// card abbreviation helpers — used for the hand/board text strip
static std::string cardAbbrev(int rank, int suit)
{
    if (rank >= 14) return "JKR";  // joker — no suit shown
    static const char *rA[] = { "?","A","2","3","4","5","6","7","8","9","10","J","Q","K" };
    static const char *sA[] = { "S","C","H","D","A" };
    std::string s;
    s += (rank >= 1 && rank <= 13) ? rA[rank] : "?";
    s += (suit >= 0 && suit <= 4)  ? sA[suit] : "?";
    return s;
}

static std::string handAbbrev(const Card *cards, int n)
{
    std::string result;
    for (int i = 0; i < n; i++) {
        if (i > 0) result += " ";
        result += cardAbbrev(cards[i].rank, cards[i].suit);
    }
    return result;
}

//building card image — files live in per-suit subfolders; Anteater images use "A" suffix
static std::string cardImagePath(int rank, int suit) {
    static const char *folders[]  = { "Spades",  "Clubs",  "Hearts",  "Diamonds",  "Anteater" };
    static const char *suffixes[] = { "Spade",   "Club",   "Heart",   "Diamond",   "A"        };
    const char *folder = (suit >= 0 && suit <= 4) ? folders[suit]  : "Spades";
    const char *suffix = (suit >= 0 && suit <= 4) ? suffixes[suit] : "Spade";
    return g_assetRoot + "pokerCards/" + folder + "/" + rankToName(rank) + suffix + ".png";
}

//gtk widget
static GtkWidget *makeCard(int rank, int suit, bool faceDown, bool small = false) {
    //if true show back card
    GtkWidget *frame = gtk_frame_new(nullptr); 
    // use smaller size when small=true for SEVENSTUD
    gtk_widget_set_size_request(frame, small ? 36 : 72, small ? 50 : 100);
    GtkStyleContext *ctx = gtk_widget_get_style_context(frame);
    
    //add small class
    if(small){
        gtk_style_context_add_class(ctx, "card-small");
    }
    if (faceDown) {
        gtk_style_context_add_class(ctx, "card-back");
        return frame; 
    }

    //loading png image
    std::string path = cardImagePath(rank,suit); 
    if(g_file_test(path.c_str(), G_FILE_TEST_EXISTS)) {//if image exists -> image
        //scaling image to fit card size
        GdkPixbuf *pix = gdk_pixbuf_new_from_file_at_scale(
        path.c_str(), small ? 32 : 68, small ? 46 : 96, TRUE, nullptr);

        if(pix) {
            GtkWidget *img = gtk_image_new_from_pixbuf(pix); 
            g_object_unref(pix); 
            gtk_style_context_add_class(ctx, "card-face"); 
            gtk_container_add(GTK_CONTAINER(frame), img); 
            return frame; 
        }
    }
    //fall-back text rendering 
    gtk_style_context_add_class(ctx, "card-face"); 
    char text[32]; 
    std::snprintf(text, sizeof(text), "%s\n%s", rankStr(rank), suitStr(suit)); 
    GtkWidget *lbl = gtk_label_new(text); 
    if (suit == HEARTS || suit == DIAMONDS)
        gtk_style_context_add_class(
            gtk_widget_get_style_context(frame), "red");
    gtk_container_add(GTK_CONTAINER(frame), lbl);
    return frame;
}


////////////////login screen///////////////

// callback email to onLoginClicked
struct loginData { LoginUI *ui; Client *client; }; 

static void onLoginClicked (GtkWidget * /*btn*/, gpointer data) {
    auto *cb = static_cast<loginData *>(data); 
    LoginUI *ui = cb->ui; //login screen widgets
    Client *client = cb->client; 

    const char *user = gtk_entry_get_text(GTK_ENTRY(ui->usernameEntry));
    const char *email = gtk_entry_get_text(GTK_ENTRY(ui->emailEntry));
 
    if (std::strlen(user) == 0) {
        guiShowError(ui, "Please enter a username."); 
        return; 
    }

    //checking if email ends with @uci.edu
    std::string emailStr(email); 
    const std::string uci = "@uci.edu"; 
    if(emailStr.size() < uci.size() || emailStr.compare(emailStr.size() - uci.size(), uci.size(), uci) != 0) {
        guiShowError (ui, "Please enter a valid @uci.edu email."); 
        return; 
    }
 
    gtk_widget_show(ui->spinner);
    gtk_spinner_start(GTK_SPINNER(ui->spinner));

    //sending username and email to server instead of username and password 
    std::string cmd = std::string("EVENT join:") + user + ":" + email; 
    if (clientIsConnected(client)) {
        client->send_line(cmd);
        gtk_spinner_stop(GTK_SPINNER(ui->spinner));
        gtk_widget_hide(ui->spinner);
        guiModeSelect(gModeUI);
        return;
    }

    gtk_spinner_stop(GTK_SPINNER(ui->spinner));
    gtk_widget_hide(ui->spinner);
    
}


LoginUI *guiBuildLogin(Client *client) {
    auto *ui = new LoginUI{}; 

    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(outer, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(outer, GTK_ALIGN_CENTER);
 
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_name(box, "login-form");
    gtk_widget_set_size_request(box, 380, -1);
    gtk_box_pack_start(GTK_BOX(outer), box, FALSE, FALSE, 0);

    GtkWidget *title = gtk_label_new("ANTEATER POKER Login");
    gtk_widget_set_name(title, "login-title");
    gtk_box_pack_start(GTK_BOX(box), title, FALSE, FALSE, 0);
 
    GtkWidget *sub = gtk_label_new("UC Irvine — Collan's Angels");
    gtk_widget_set_name(sub, "login-title");
    gtk_box_pack_start(GTK_BOX(box), sub, FALSE, FALSE, 0);
 
    gtk_box_pack_start(GTK_BOX(box),
        gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 4);
 
    GtkWidget *lbl_user = gtk_label_new("Username");
    gtk_widget_set_name(lbl_user, "label-username");
    gtk_box_pack_start(GTK_BOX(box), lbl_user, FALSE, FALSE, 0);
    ui->usernameEntry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(ui->usernameEntry), "Enter username");
    gtk_box_pack_start(GTK_BOX(box), ui->usernameEntry, FALSE, FALSE, 0);
 
    GtkWidget *lbl_email = gtk_label_new("UCI Email");
    gtk_widget_set_name(lbl_email, "label-password");
    gtk_box_pack_start(GTK_BOX(box), lbl_email, FALSE, FALSE, 0);
    ui->emailEntry = gtk_entry_new();
    gtk_entry_set_visibility(GTK_ENTRY(ui->emailEntry), TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(ui->emailEntry), "user@uci.edu");
    gtk_box_pack_start(GTK_BOX(box), ui->emailEntry, FALSE, FALSE, 0);

    ui->errorLabel = gtk_label_new("");
    gtk_widget_set_name(ui->errorLabel, "error-label");
    gtk_box_pack_start(GTK_BOX(box), ui->errorLabel, FALSE, FALSE, 0);
 
    ui->loginButton = gtk_button_new_with_label("Login");
    gtk_widget_set_name(ui->loginButton, "login-btn");

    auto *cbdata = new loginData{ui,client};
    g_signal_connect(ui->loginButton, "clicked", G_CALLBACK(onLoginClicked), cbdata);
    gtk_box_pack_start(GTK_BOX(box), ui->loginButton, FALSE, FALSE, 6);

    ui->spinner = gtk_spinner_new();
    gtk_box_pack_start(GTK_BOX(box), ui->spinner, FALSE, FALSE, 0);

    gtk_widget_show_all(outer);
    gtk_widget_hide(ui->spinner);

    gtk_stack_add_named(GTK_STACK(gStack), outer, "Login");
    ui->window = outer;
    return ui;

}

void guiShowError(LoginUI *ui, const char *message) {
    gtk_label_set_text(GTK_LABEL(ui->errorLabel), message);
    gtk_entry_set_text(GTK_ENTRY(ui->emailEntry), "");
}

///////////game mode select screen////////////
static void onModeSelected(GtkWidget * /*btn*/, gpointer data) {
    auto mode = static_cast<GameMode>(reinterpret_cast<gintptr>(data));

    static const char *modeNames[] = {
        "TEXASHOLDEM", "ANTEATER_MODE", "OMAHA", "SEVENSTUD" };

    if (clientIsConnected(gClient))
        gClient->send_line(std::string("EVENT mode:") + modeNames[mode]);

    // if a waiting room is already active for this mode, skip setup and join it directly
    if (!g_lockedMode.empty() && g_lockedMode == modeNames[mode]) {
        if (clientIsConnected(gClient))
            gClient->send_line("EVENT pvp");
        gWaitUI = guiBuildWaitRoom();
        guiWaitRoom(gWaitUI);
        return;
    }

    gSetupUI = guiBuildSetup(mode);
    if (g_hasLastState)
        guiSetPvaiEnabled(g_lastGameState.num_players <= 1);
    guiGameType(gSetupUI);
}

GameModeUI *guiBuildModeSelect() {
    auto *ui = new GameModeUI{}; 

    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(outer, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(outer, GTK_ALIGN_CENTER);
 
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_name(box, "screen-bg");
    gtk_widget_set_size_request(box, 420, -1);
    gtk_box_pack_start(GTK_BOX(outer), box, FALSE, FALSE, 0);
 
    GtkWidget *title = gtk_label_new("Select Game Mode");
    gtk_widget_set_name(title, "screen-title");
    gtk_box_pack_start(GTK_BOX(box), title, FALSE, FALSE, 0);

    ui->statusLabel = gtk_label_new("");
    gtk_widget_set_name(ui->statusLabel, "mode-lock-banner");
    gtk_widget_set_no_show_all(ui->statusLabel, TRUE);
    gtk_box_pack_start(GTK_BOX(box), ui->statusLabel, FALSE, FALSE, 0);

    struct { const char *label; GameMode mode; GtkWidget **btn; } modes[] = {
        { " Texas Hold'em",   TEXASHOLDEM,   &ui->texasholdemBtn },
        { " Anteater Poker",  ANTEATER_MODE, &ui->anteaterBtn   },
        { " Omaha",           OMAHA,         &ui->omahaBtn      },
        { " Seven-Card Stud", SEVENSTUD,     &ui->sevenstudBtn  },
    };

    for (auto &m : modes) {
        *m.btn = gtk_button_new_with_label(m.label);
        gtk_style_context_add_class(
            gtk_widget_get_style_context(*m.btn), "mode-btn");
        g_signal_connect(*m.btn, "clicked",
            G_CALLBACK(onModeSelected),
            reinterpret_cast<gpointer>(static_cast<gintptr>(m.mode)));
        gtk_box_pack_start(GTK_BOX(box), *m.btn, FALSE, FALSE, 0);
    }
 
    gtk_widget_show_all(outer);
    gtk_stack_add_named(GTK_STACK(gStack), outer, "mode_select");
    ui->window = outer;
    return ui;
}

void guiModeSelect(GameModeUI */*ui*/) {
    switchTo("mode_select");
}

void guiSetModeLock(const char *modeStr)
{
    g_lockedMode = modeStr;
    if (!gModeUI) return;

    std::string m(modeStr);
    const char *display = modeStr;
    if      (m == "TEXASHOLDEM")   display = "Texas Hold'em";
    else if (m == "ANTEATER_MODE") display = "Anteater Poker";
    else if (m == "OMAHA")         display = "Omaha";
    else if (m == "SEVENSTUD")     display = "Seven-Card Stud";

    char banner[128];
    snprintf(banner, sizeof(banner), "%s Waiting Room Active", display);
    gtk_label_set_text(GTK_LABEL(gModeUI->statusLabel), banner);
    gtk_widget_show(gModeUI->statusLabel);

    // keep the active mode clickable (joins waiting room); disable all others
    gtk_widget_set_sensitive(gModeUI->texasholdemBtn, m == "TEXASHOLDEM"   ? TRUE : FALSE);
    gtk_widget_set_sensitive(gModeUI->anteaterBtn,    m == "ANTEATER_MODE" ? TRUE : FALSE);
    gtk_widget_set_sensitive(gModeUI->omahaBtn,       m == "OMAHA"         ? TRUE : FALSE);
    gtk_widget_set_sensitive(gModeUI->sevenstudBtn,   m == "SEVENSTUD"     ? TRUE : FALSE);
}

void guiClearModeLock(void)
{
    g_lockedMode.clear();
    if (!gModeUI) return;
    gtk_label_set_text(GTK_LABEL(gModeUI->statusLabel), "");
    gtk_widget_hide(gModeUI->statusLabel);

    gtk_widget_set_sensitive(gModeUI->texasholdemBtn, TRUE);
    gtk_widget_set_sensitive(gModeUI->anteaterBtn,    TRUE);
    gtk_widget_set_sensitive(gModeUI->omahaBtn,       TRUE);
    gtk_widget_set_sensitive(gModeUI->sevenstudBtn,   TRUE);
}

void guiSetPvaiEnabled(bool enabled)
{
    if (!gSetupUI || !gSetupUI->pvaiBtn) return;
    gtk_widget_set_sensitive(gSetupUI->pvaiBtn, enabled ? TRUE : FALSE);
    if (gSetupUI->pvaiNote) {
        if (enabled) gtk_widget_hide(gSetupUI->pvaiNote);
        else         gtk_widget_show(gSetupUI->pvaiNote);
    }
}

///////////////////pvp and pvAI screen ////////////////
static void onpvpClicked(GtkWidget * /*btn*/, gpointer /*data*/) {
    if (clientIsConnected(gClient))
        gClient->send_line("EVENT pvp");
    gWaitUI = guiBuildWaitRoom();
    guiWaitRoom(gWaitUI);
}

static void onpvaiClicked(GtkWidget * /*btn*/, gpointer data) {
    auto *ui = static_cast<SetupUI *>(data);
    gtk_widget_show(ui->botCountBox);
}

static void onGoBotCount(GtkWidget * /*btn*/, gpointer data) {
    auto *ui = static_cast<SetupUI *>(data);
    int numBots = (int)gtk_spin_button_get_value(GTK_SPIN_BUTTON(ui->botCountSpin));

    // destroy old bot_seats page if it exists so we can rebuild with new count
    GtkWidget *old = gtk_stack_get_child_by_name(GTK_STACK(gStack), "bot_seats");
    if (old) gtk_widget_destroy(old);
    if (gBotSeatsUI) { delete gBotSeatsUI; gBotSeatsUI = nullptr; }

    gBotSeatsUI = guiBuildBotSeats(numBots, ui->selectedMode);
    switchTo("bot_seats");
}

SetupUI *guiBuildSetup(GameMode mode) {
    auto *ui = new SetupUI{};
    ui->selectedMode = mode;

    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(outer, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(outer, GTK_ALIGN_CENTER);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_name(box, "screen-bg");
    gtk_widget_set_size_request(box, 420, -1);
    gtk_box_pack_start(GTK_BOX(outer), box, FALSE, FALSE, 0);

    GtkWidget *title = gtk_label_new("Choose Player Mode");
    gtk_widget_set_name(title, "screen-title");
    gtk_box_pack_start(GTK_BOX(box), title, FALSE, FALSE, 0);

    ui->pvpBtn  = gtk_button_new_with_label("Player vs Player");
    ui->pvaiBtn = gtk_button_new_with_label("Player vs AI");
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->pvpBtn),  "mode-btn");
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->pvaiBtn), "mode-btn");
    g_signal_connect(ui->pvpBtn,  "clicked", G_CALLBACK(onpvpClicked),  nullptr);
    g_signal_connect(ui->pvaiBtn, "clicked", G_CALLBACK(onpvaiClicked), ui);
    gtk_box_pack_start(GTK_BOX(box), ui->pvpBtn,  FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ui->pvaiBtn, FALSE, FALSE, 0);

    ui->pvaiNote = gtk_label_new("PvAI unavailable: another player is connected.");
    gtk_widget_set_name(ui->pvaiNote, "label-username");
    gtk_widget_set_halign(ui->pvaiNote, GTK_ALIGN_CENTER);
    gtk_widget_hide(ui->pvaiNote);
    gtk_box_pack_start(GTK_BOX(box), ui->pvaiNote, FALSE, FALSE, 0);

    // bot count sub-panel — hidden until "Player vs AI" is clicked
    ui->botCountBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_halign(ui->botCountBox, GTK_ALIGN_CENTER);

    GtkWidget *countLbl = gtk_label_new("Select Number of Bots:");
    gtk_widget_set_name(countLbl, "screen-title");
    gtk_box_pack_start(GTK_BOX(ui->botCountBox), countLbl, FALSE, FALSE, 0);

    GtkAdjustment *adj = gtk_adjustment_new(1, 1, 6, 1, 1, 0);
    ui->botCountSpin = gtk_spin_button_new(adj, 1, 0);
    gtk_widget_set_size_request(ui->botCountSpin, 60, -1);
    gtk_box_pack_start(GTK_BOX(ui->botCountBox), ui->botCountSpin, FALSE, FALSE, 0);

    ui->goBotBtn = gtk_button_new_with_label("Go");
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->goBotBtn), "mode-btn");
    g_signal_connect(ui->goBotBtn, "clicked", G_CALLBACK(onGoBotCount), ui);
    gtk_box_pack_start(GTK_BOX(ui->botCountBox), ui->goBotBtn, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(box), ui->botCountBox, FALSE, FALSE, 0);

    gtk_widget_show_all(outer);
    gtk_widget_hide(ui->botCountBox);

    // destroy any pre-existing "setup" page so the mode selection is always fresh
    GtkWidget *oldSetup = gtk_stack_get_child_by_name(GTK_STACK(gStack), "setup");
    if (oldSetup) gtk_widget_destroy(oldSetup);

    gtk_stack_add_named(GTK_STACK(gStack), outer, "setup");
    ui->window = outer;
    return ui;
}

void guiGameType(SetupUI */*ui*/) {
    switchTo("setup");
}

///////////////////bot seat selection screen ////////////////

struct SeatCheckCbData { BotSeatsUI *ui; int botIdx; int seatIdx; };

static void validateStartBtn(BotSeatsUI *ui) { //if every bot has a selkected seat 
    for (int s = 0; s < ui->numBots; s++) {
        bool found = false;
        for (int b = 0; b < 4; b++) {
            if (ui->seatChecks[b][s] &&
                gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ui->seatChecks[b][s])))
            {
                found = true;
                break;
            }
        }
        if (!found) {
            gtk_widget_set_sensitive(ui->startBtn, FALSE);
            return;
        }
    }
    gtk_widget_set_sensitive(ui->startBtn, TRUE);
}

static void onSeatCheckToggled(GtkWidget *btn, gpointer data) {
    auto *cb = static_cast<SeatCheckCbData *>(data);
    BotSeatsUI *ui = cb->ui;
    if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(btn))) {
        // enforce mutual exclusion: uncheck same seat in all other bots
        for (int b = 0; b < 4; b++) {
            if (b != cb->botIdx && ui->seatChecks[b][cb->seatIdx]) {
                gtk_toggle_button_set_active(
                    GTK_TOGGLE_BUTTON(ui->seatChecks[b][cb->seatIdx]), FALSE);
            }
        }
    }
    validateStartBtn(ui);
}

static void onStartGameClicked(GtkWidget * /*btn*/, gpointer data) {
    auto *ui = static_cast<BotSeatsUI *>(data); //getting bot seats screen

    if (clientIsConnected(gClient)) {
    
        // even if an earlier EVENT mode: was dropped while g_gameActive was still true
        static const char *modeNames[] = { "TEXASHOLDEM", "ANTEATER_MODE", "OMAHA", "SEVENSTUD" };

        // resend mode right before pvai so the server always uses the correct deck,
        gClient->send_line(std::string("EVENT mode:") + modeNames[ui->selectedMode]);

        // build "EVENT pvai:BOT1,BOT2,..." in seat order (seat 2, 3, ...)
        std::string cmd = "EVENT pvai:";
        for (int s = 0; s < ui->numBots; s++) {
            for (int b = 0; b < 4; b++) {
                if (ui->seatChecks[b][s] &&
                    gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ui->seatChecks[b][s])))
                {
                    if (s > 0) cmd += ",";
                    cmd += BOT_NAMES[b];
                    break;
                }
            }
        }
        gClient->send_line(cmd);
    }

    if (!gGameUI) gGameUI = guiBuildGame(gClient);
    switchTo("game");
}

BotSeatsUI *guiBuildBotSeats(int numBots, GameMode mode) {
    auto *ui = new BotSeatsUI{};
    ui->numBots = numBots;
    ui->selectedMode = mode;

    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_halign(outer, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(outer, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_top(outer, 24);
    gtk_widget_set_margin_bottom(outer, 24);
    gtk_widget_set_margin_start(outer, 24);
    gtk_widget_set_margin_end(outer, 24);

    GtkWidget *titleLbl = gtk_label_new("Select Bot Seats");
    gtk_widget_set_name(titleLbl, "screen-title");
    gtk_box_pack_start(GTK_BOX(outer), titleLbl, FALSE, FALSE, 0);

    // row of 4 bot profile cards
    GtkWidget *cardRow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_widget_set_halign(cardRow, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(outer), cardRow, FALSE, FALSE, 0);

    for (int b = 0; b < 4; b++) {
        GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
        gtk_style_context_add_class(gtk_widget_get_style_context(card), "bot-card");

        // header: name + description
        GtkWidget *nameLbl = gtk_label_new(BOT_DISPLAY[b]);
        gtk_style_context_add_class(gtk_widget_get_style_context(nameLbl), "bot-card-title");
        gtk_label_set_justify(GTK_LABEL(nameLbl), GTK_JUSTIFY_CENTER);
        gtk_box_pack_start(GTK_BOX(card), nameLbl, FALSE, FALSE, 0);

        GtkWidget *descLbl = gtk_label_new(BOT_DESC[b]);
        gtk_style_context_add_class(gtk_widget_get_style_context(descLbl), "bot-card-desc");
        gtk_label_set_justify(GTK_LABEL(descLbl), GTK_JUSTIFY_CENTER);
        gtk_label_set_line_wrap(GTK_LABEL(descLbl), TRUE);
        gtk_box_pack_start(GTK_BOX(card), descLbl, FALSE, FALSE, 0);

        GtkWidget *diffLbl = gtk_label_new(BOT_DIFF[b]);
        gtk_style_context_add_class(gtk_widget_get_style_context(diffLbl), "bot-card-diff");
        gtk_label_set_justify(GTK_LABEL(diffLbl), GTK_JUSTIFY_CENTER);
        gtk_box_pack_start(GTK_BOX(card), diffLbl, FALSE, FALSE, 0);

        // body: seat checkboxes for seats 2..(numBots+1)
        GtkWidget *body = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
        gtk_style_context_add_class(gtk_widget_get_style_context(body), "bot-card-body");

        for (int s = 0; s < numBots; s++) {
            char seatLabel[16];
            std::snprintf(seatLabel, sizeof(seatLabel), "Seat %d", s + 2);
            GtkWidget *check = gtk_check_button_new_with_label(seatLabel);
            ui->seatChecks[b][s] = check;
            auto *cbdata = new SeatCheckCbData{ui, b, s};
            g_signal_connect(check, "toggled", G_CALLBACK(onSeatCheckToggled), cbdata);
            gtk_box_pack_start(GTK_BOX(body), check, FALSE, FALSE, 0);
        }

        gtk_box_pack_start(GTK_BOX(card), body, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(cardRow), card, FALSE, FALSE, 0);
    }

    // Start Game button — disabled until all seats assigned
    ui->startBtn = gtk_button_new_with_label("Start Game");
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->startBtn), "mode-btn");
    gtk_widget_set_sensitive(ui->startBtn, FALSE);
    g_signal_connect(ui->startBtn, "clicked", G_CALLBACK(onStartGameClicked), ui);
    gtk_box_pack_start(GTK_BOX(outer), ui->startBtn, FALSE, FALSE, 8);

    gtk_widget_show_all(outer);
    gtk_stack_add_named(GTK_STACK(gStack), outer, "bot_seats");
    ui->window = outer;
    return ui;
}

///////////////waiting room screen ////////////////////

WaitingRoomUI *guiBuildWaitRoom() {
    auto *ui = new WaitingRoomUI{}; 
    ui->secondsRemaining = 60; 
    GtkWidget * outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0); 
    gtk_widget_set_halign(outer, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(outer, GTK_ALIGN_CENTER);
 
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_set_name(box, "screen-bg");
    gtk_widget_set_size_request(box, 460, -1);
    gtk_box_pack_start(GTK_BOX(outer), box, FALSE, FALSE, 0);

    GtkWidget *title = gtk_label_new("Waiting Room");
    gtk_widget_set_name(title, "screen-title");
    gtk_box_pack_start(GTK_BOX(box), title, FALSE, FALSE, 0);
 
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
    gtk_box_pack_start(GTK_BOX(box), grid, FALSE, FALSE, 0);

    for (int i = 0; i < MAX_PLAYERS; ++i) {
        char text[32]; 
        std::snprintf(text, sizeof(text), "Seat %d - Empty", i + 1); 
        ui->seatLabels[i] = gtk_label_new(text);
        gtk_style_context_add_class(gtk_widget_get_style_context(ui->seatLabels[i]), "seat-label"); 
        gtk_widget_set_size_request(ui->seatLabels[i], 180, 40); 
        gtk_grid_attach(GTK_GRID(grid), ui->seatLabels[i], i %2, i/2, 1, 1); 
    }

    ui->timerLabel = gtk_label_new("1:00"); 
    gtk_widget_set_name(ui->timerLabel, "wait-timer"); 
    gtk_box_pack_start(GTK_BOX(box), ui->timerLabel, FALSE, FALSE, 8); 

    ui->statusLabel = gtk_label_new("Waiting for players to join..."); 
    gtk_widget_set_name(ui->statusLabel, "wait-status"); 
    gtk_box_pack_start(GTK_BOX(box), ui->statusLabel, FALSE, FALSE, 0);

    gtk_widget_show_all(outer); 
    gtk_stack_add_named(GTK_STACK(gStack), outer, "wait-room"); 
    ui->window = outer; 
    return ui; 
}    

void guiWaitRoom(WaitingRoomUI *ui) {
    switchTo("wait-room");
    // timer is server-controlled via WAIT: messages — no local countdown
}

void guiUpdateWaitTimer(int secs) {
    if (!gWaitUI) return;
    char buf[16];
    snprintf(buf, sizeof(buf), "%d:%02d", secs / 60, secs % 60);
    gtk_label_set_text(GTK_LABEL(gWaitUI->timerLabel), buf);
}

void guiCancelWaitTimer() {
    if (gWaitUI && gWaitUI->timersourceID != 0) {
        g_source_remove(gWaitUI->timersourceID);
        gWaitUI->timersourceID = 0;
    }
}

// updates waiting room seat labels when a STATE arrives mid-wait
void guiUpdateWaitRoom(const GameState *gs) {
    int  i;
    char buf[64];

    if (!gWaitUI || !gs) return;

    for (i = 0; i < MAX_PLAYERS; i++) {
        if (gs->players[i].connected && gs->players[i].name[0] != '\0') {
            std::snprintf(buf, sizeof(buf), "%s  (%d pts)",
                          gs->players[i].name, gs->players[i].points);
            gtk_label_set_text(GTK_LABEL(gWaitUI->seatLabels[i]), buf);
        } else {
            gtk_label_set_text(GTK_LABEL(gWaitUI->seatLabels[i]), "— waiting —");
        }
    }

    std::snprintf(buf, sizeof(buf), "%d / %d players joined", gs->num_players, MAX_PLAYERS);
    gtk_label_set_text(GTK_LABEL(gWaitUI->statusLabel), buf);
}


////////////////////main game table/////////////////////

static gboolean onFeltDraw(GtkWidget *w, cairo_t *cr, gpointer /*data*/) {
    int width  = gtk_widget_get_allocated_width(w);
    int height = gtk_widget_get_allocated_height(w);
    double cx = width / 2.0, cy = height / 2.0;
    double rx = cx - 4, ry = cy - 4;
 
    cairo_save(cr);
    cairo_translate(cr, cx, cy);
    cairo_scale(cr, 1.0, ry / rx);

    //ring border
    cairo_set_source_rgb(cr, 0.54, 0.42, 0.08);
    cairo_arc(cr, 0, 0, rx, 0, 2 * G_PI);
    cairo_fill(cr);

    //green 
    cairo_set_source_rgb(cr, 0.08, 0.36, 0.23);
    cairo_arc(cr, 0, 0, rx - 8, 0, 2 * G_PI);
    cairo_fill(cr);

    cairo_set_source_rgba(cr, 0, 0, 0, 0.2);
    cairo_set_line_width(cr, 2);
    cairo_arc(cr, 0, 0, rx - 22, 0, 2 * G_PI);
    cairo_stroke(cr);

    cairo_restore(cr);
    return FALSE;
}

//action button 
struct ActionCbData {GameUI *ui; std::string action;}; 

static void disableActionBtn(GameUI *ui) {
    gtk_widget_set_sensitive(ui->foldBtn,       FALSE);
    gtk_widget_set_sensitive(ui->callBtn,       FALSE);
    gtk_widget_set_sensitive(ui->checkBtn,      FALSE);
    gtk_widget_set_sensitive(ui->raiseBtn,      FALSE);
    gtk_widget_set_sensitive(ui->sendRaiseBtn,  FALSE);
    gtk_widget_set_sensitive(ui->allInBtn,      FALSE);
    gtk_widget_set_sensitive(ui->clearRaiseBtn, FALSE);
}

static void sendAction(GameUI *ui, const std::string &action, int amount = 0) {
    guiStartTimer(ui,0); 
    disableActionBtn(ui); 

    std::string line = "EVENT action:" + action; 
    if(amount> 0) {
        line+= ":" + std::to_string(amount); 
    }

    if (clientIsConnected(gClient)) {
        gClient->send_line(line); 
    }

    if (ui->onAction) 
        ui->onAction(action,amount); 
}

static void onFoldClicked(GtkWidget * /*btn*/, gpointer data) {
    sendAction(static_cast<GameUI *>(data), "fold"); 
}

static void onCallClicked(GtkWidget * /*btn*/, gpointer data) {
    sendAction(static_cast<GameUI *>(data), "call"); 
}

static void onCheckClicked(GtkWidget * /*btn*/, gpointer data) {
    sendAction(static_cast<GameUI *>(data), "check"); 
}

// adds the selected combo amount to the pending raise total, capped at player's chip count
static void onRaiseClicked(GtkWidget * /*btn*/, gpointer data) {
    auto *ui = static_cast<GameUI *>(data);
    if (!g_hasLastState) return;
    int myPoints = g_lastGameState.players[ui->mySeat].points;
    if (myPoints <= 0 || ui->pendingRaise >= myPoints) return;
    static const int raiseAmounts[] = {5, 10, 25, 50, 100, 500};
    int idx = gtk_combo_box_get_active(GTK_COMBO_BOX(ui->raiseAmountCombo));
    int amount = (idx >= 0 && idx < 6) ? raiseAmounts[idx] : 5;
    ui->pendingRaise += amount;
    if (ui->pendingRaise > myPoints) ui->pendingRaise = myPoints;
    char lbl[32];
    std::snprintf(lbl, sizeof(lbl), "Total: %d pts", ui->pendingRaise);
    gtk_label_set_text(GTK_LABEL(ui->pendingRaiseLabel), lbl);
}

static void onSendRaiseClicked(GtkWidget * /*btn*/, gpointer data) {
    auto *ui = static_cast<GameUI *>(data);
    if (ui->pendingRaise <= 0) return;
    int amt = ui->pendingRaise;
    ui->pendingRaise = 0;
    gtk_label_set_text(GTK_LABEL(ui->pendingRaiseLabel), "Total: 0 pts");
    sendAction(ui, "raise", amt);
}

static void onAllInClicked(GtkWidget * /*btn*/, gpointer data) {
    auto *ui = static_cast<GameUI *>(data);
    if (!g_hasLastState) return;
    int pts = g_lastGameState.players[ui->mySeat].points;
    if (pts <= 0) return;
    ui->pendingRaise = 0;
    gtk_label_set_text(GTK_LABEL(ui->pendingRaiseLabel), "Total: 0 pts");
    sendAction(ui, "raise", pts);
}

static void onClearRaiseClicked(GtkWidget * /*btn*/, gpointer data) {
    auto *ui = static_cast<GameUI *>(data);
    ui->pendingRaise = 0;
    gtk_label_set_text(GTK_LABEL(ui->pendingRaiseLabel), "Total: 0 pts");
}

static void onAddPointsClicked(GtkWidget *btn, gpointer data) {
    auto *ui = static_cast<GameUI *>(data); 
    ++ui->addPointsCount; 

    if (ui->addPointsCount >= 3)
        gtk_widget_set_sensitive(btn, FALSE); 

    if (clientIsConnected(gClient)) {
        gClient->send_line("EVENT add_points"); 
    }
}

GameUI *guiBuildGame(Client *client) {
    (void)client; 
    auto *ui = new GameUI{}; 


    //verticla box
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8); 
    gtk_widget_set_margin_top(root,12); 
    gtk_widget_set_margin_bottom(root,12); 
    gtk_widget_set_margin_start(root,16); 
    gtk_widget_set_margin_end(root,16); 

    //top 
    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16); 
    gtk_box_pack_start(GTK_BOX(root), top, FALSE, FALSE, 0); 

    ui->phaseLabel = gtk_label_new("Phase: PRE_FLOP"); 
    gtk_widget_set_name(ui->phaseLabel, "phase-label"); 
    gtk_box_pack_start(GTK_BOX(top), ui->phaseLabel, FALSE, FALSE, 0); 

    ui->potLabel = gtk_label_new("Pot: 0 Points"); 
    gtk_widget_set_name(ui->potLabel, "pot-label"); 
    gtk_box_pack_start(GTK_BOX(top), ui->potLabel, TRUE, FALSE, 0); 

    ui->pointsLabel = gtk_label_new("Your Points: --");
    gtk_widget_set_name(ui->pointsLabel, "points-label");
    gtk_box_pack_end(GTK_BOX(top), ui->pointsLabel, FALSE, FALSE, 0);

    ui->turnTimerLabel = gtk_label_new("turn-timer"); 
    gtk_widget_set_name(ui->turnTimerLabel, "turn-timer"); 
    gtk_box_pack_end(GTK_BOX(top), ui->turnTimerLabel, FALSE, FALSE, 0); 

    //overlay
    GtkWidget *overlay = gtk_overlay_new(); 
    ui->drawingArea = gtk_drawing_area_new(); 
    gtk_widget_set_name(ui->drawingArea, "felt"); 
    gtk_widget_set_size_request(ui->drawingArea, 740,340); 
    g_signal_connect(ui->drawingArea, "draw", G_CALLBACK(onFeltDraw), nullptr); 
    gtk_container_add(GTK_CONTAINER(overlay), ui->drawingArea); 
    gtk_box_pack_start(GTK_BOX(root), overlay, TRUE, TRUE, 0); 

    //community cards 
    ui->communityBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6); 
    gtk_widget_set_halign(ui->communityBox, GTK_ALIGN_CENTER); 
    gtk_widget_set_valign(ui->communityBox, GTK_ALIGN_CENTER); 
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), ui->communityBox); 
    gtk_overlay_set_overlay_pass_through(GTK_OVERLAY(overlay), ui->communityBox, TRUE); 

    for(int i = 0; i<5; ++i){

        GtkWidget *commCard = makeCard(0,0,true); 
        gtk_box_pack_start(GTK_BOX(ui->communityBox), commCard, FALSE, FALSE, 0); 
    }
    //seat boxes
    struct SeatPos { double ml; double mt; GtkAlign ha; GtkAlign va; };
    static const SeatPos pos[MAX_PLAYERS] = {
        { 0.08, 0.04, GTK_ALIGN_START,  GTK_ALIGN_START  },
        { 0.40, 0.04, GTK_ALIGN_CENTER, GTK_ALIGN_START  },
        { 0.74, 0.04, GTK_ALIGN_END,    GTK_ALIGN_START  },
        { 0.03, 0.48, GTK_ALIGN_START,  GTK_ALIGN_CENTER },
        { 0.84, 0.48, GTK_ALIGN_END,    GTK_ALIGN_CENTER },
        { 0.16, 0.80, GTK_ALIGN_START,  GTK_ALIGN_END    },
        { 0.58, 0.80, GTK_ALIGN_END,    GTK_ALIGN_END    },
    };

    for(int i = 0; i<MAX_PLAYERS; ++i) {
        ui->seatBoxes[i] = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2); 
        gtk_style_context_add_class(gtk_widget_get_style_context(ui->seatBoxes[i]), "seat-box");
        gtk_widget_set_halign(ui->seatBoxes[i], pos[i].ha); 
        gtk_widget_set_valign(ui->seatBoxes[i], pos[i].va); 
        gtk_widget_set_margin_start(ui->seatBoxes[i], static_cast<int>(pos[i].ml * 340)); 
        gtk_widget_set_margin_top (ui->seatBoxes[i], static_cast<int>(pos[i].mt * 340)); 

        char nameTxt[32], ptsTxt[16]; 
        std::snprintf(nameTxt, sizeof(nameTxt), "Seat %d", i + 1); 
        std::snprintf(ptsTxt, sizeof(ptsTxt), "- pts"); 

        ui->seatNameLabels[i] = gtk_label_new(nameTxt); 
        gtk_style_context_add_class(gtk_widget_get_style_context(ui->seatNameLabels[i]), "seat-name");
        ui->seatPtsLabels[i] = gtk_label_new(ptsTxt); 
        gtk_style_context_add_class(gtk_widget_get_style_context(ui->seatPtsLabels[i]), "seat-pts"); 
        gtk_box_pack_start(GTK_BOX(ui->seatBoxes[i]), ui->seatNameLabels[i], FALSE, FALSE, 0); 

        GtkWidget *cardRow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2); 
        for(int j = 0; j < 7; ++j) {
            GtkWidget *card = makeCard(0,0,true); 
            ui->cardImages[i][j] = card;
            gtk_box_pack_start(GTK_BOX(cardRow), card, FALSE, FALSE, 0); 
            //hide slots 2-6 by default, only SEVENSTUD will show them
            if(j >=2) gtk_widget_hide(card);
        }

        gtk_box_pack_start(GTK_BOX(ui->seatBoxes[i]), cardRow, FALSE, FALSE, 2); 

        gtk_overlay_add_overlay(GTK_OVERLAY(overlay), ui->seatBoxes[i]); 
        gtk_overlay_set_overlay_pass_through(GTK_OVERLAY(overlay), ui->seatBoxes[i], TRUE); 


    }

    //winner pops until showdown 
    ui->winnerOverlay = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10); 
    gtk_widget_set_name(ui->winnerOverlay, "winner-overlay"); 
    gtk_widget_set_halign(ui->winnerOverlay, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(ui->winnerOverlay, GTK_ALIGN_CENTER); 
    ui->winnerLabel = gtk_label_new("Winner!"); 
    gtk_widget_set_name(ui->winnerLabel, "winner-label"); 
    gtk_box_pack_start(GTK_BOX(ui->winnerOverlay), ui->winnerLabel, FALSE, FALSE, 0); 
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), ui->winnerOverlay); 

    // busted overlay — shown over the table when the local player has 0 points
    ui->bustedOverlay = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_name(ui->bustedOverlay, "busted-overlay");
    gtk_widget_set_halign(ui->bustedOverlay, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(ui->bustedOverlay, GTK_ALIGN_CENTER);
    ui->bustedLabel = gtk_label_new("You're Out of Points!");
    gtk_widget_set_name(ui->bustedLabel, "busted-title");
    GtkWidget *bustedSub = gtk_label_new("Add +500 Points with the button below to re-enter next round.");
    gtk_widget_set_name(bustedSub, "busted-sub");
    gtk_box_pack_start(GTK_BOX(ui->bustedOverlay), ui->bustedLabel, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(ui->bustedOverlay), bustedSub, FALSE, FALSE, 0);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), ui->bustedOverlay);
    gtk_overlay_set_overlay_pass_through(GTK_OVERLAY(overlay), ui->bustedOverlay, FALSE);

    ui->lastActionOverlay = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_style_context_add_class(
        gtk_widget_get_style_context(ui->lastActionOverlay), "status-overlay");
    gtk_widget_set_halign(ui->lastActionOverlay, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(ui->lastActionOverlay, GTK_ALIGN_CENTER);
    ui->lastActionLabel = gtk_label_new("");
    gtk_style_context_add_class(
        gtk_widget_get_style_context(ui->lastActionLabel), "status-overlay-label");
    gtk_box_pack_start(GTK_BOX(ui->lastActionOverlay), ui->lastActionLabel, FALSE, FALSE, 0);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), ui->lastActionOverlay);

    // hand / board abbreviation strip between felt and buttons
    GtkWidget *infoBar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_widget_set_halign(infoBar, GTK_ALIGN_CENTER);

    ui->communityLabel = gtk_label_new("");
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->communityLabel), "card-abbrev-dim");
    gtk_box_pack_start(GTK_BOX(infoBar), ui->communityLabel, FALSE, FALSE, 0);

    ui->handLabel = gtk_label_new("");
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->handLabel), "card-abbrev");
    gtk_box_pack_start(GTK_BOX(infoBar), ui->handLabel, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(root), infoBar, FALSE, FALSE, 0);

    //action button bar
    GtkWidget *btnBar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_halign(btnBar, GTK_ALIGN_CENTER); 
    gtk_box_pack_start(GTK_BOX(root), btnBar, FALSE, FALSE, 4); 

    struct {GtkWidget **w; const char *label; const char *cls1; const char *cls2; GCallback cb; } btns[] = {
        {&ui->foldBtn, "Fold", "action-btn", "fold-btn", G_CALLBACK(onFoldClicked) }, 
        {&ui->callBtn, "Call", "action-btn", "call-btn", G_CALLBACK(onCallClicked) }, 
        {&ui->checkBtn, "Check", "action-btn", "check-btn", G_CALLBACK(onCheckClicked) }, 
        {&ui->raiseBtn, "+Add", "raise-btn", "raise-btn", G_CALLBACK(onRaiseClicked) },

    };

    for(auto &b : btns) {
        *b.w = gtk_button_new_with_label(b.label); 
        gtk_style_context_add_class(gtk_widget_get_style_context(*b.w), b.cls1);
        gtk_style_context_add_class(gtk_widget_get_style_context(*b.w), b.cls2);
        g_signal_connect(*b.w, "clicked", b.cb, ui);
        gtk_widget_set_sensitive(*b.w, FALSE); // disabled until action request 
        gtk_box_pack_start(GTK_BOX(btnBar), *b.w, FALSE, FALSE, 0);
    }

    //raise amount combo
    ui->raiseAmountCombo = gtk_combo_box_text_new();
    for (const char *a : {"5", "10", "25", "50", "100", "500"})
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(ui->raiseAmountCombo), a);
    gtk_combo_box_set_active(GTK_COMBO_BOX(ui->raiseAmountCombo), 0);
    gtk_box_pack_start(GTK_BOX(btnBar), ui->raiseAmountCombo, FALSE, FALSE, 0);

    // running raise total label
    ui->pendingRaiseLabel = gtk_label_new("Total: 0 pts");
    gtk_widget_set_name(ui->pendingRaiseLabel, "pending-raise-label");
    gtk_box_pack_start(GTK_BOX(btnBar), ui->pendingRaiseLabel, FALSE, FALSE, 0);

    // send raise button
    ui->sendRaiseBtn = gtk_button_new_with_label("Send Raise");
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->sendRaiseBtn), "action-btn");
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->sendRaiseBtn), "send-raise-btn");
    gtk_widget_set_sensitive(ui->sendRaiseBtn, FALSE);
    g_signal_connect(ui->sendRaiseBtn, "clicked", G_CALLBACK(onSendRaiseClicked), ui);
    gtk_box_pack_start(GTK_BOX(btnBar), ui->sendRaiseBtn, FALSE, FALSE, 0);

    // all-in button
    ui->allInBtn = gtk_button_new_with_label("All In");
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->allInBtn), "action-btn");
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->allInBtn), "all-in-btn");
    gtk_widget_set_sensitive(ui->allInBtn, FALSE);
    g_signal_connect(ui->allInBtn, "clicked", G_CALLBACK(onAllInClicked), ui);
    gtk_box_pack_start(GTK_BOX(btnBar), ui->allInBtn, FALSE, FALSE, 0);

    // clear raise button
    ui->clearRaiseBtn = gtk_button_new_with_label("Clear");
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->clearRaiseBtn), "action-btn");
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->clearRaiseBtn), "clear-raise-btn");
    gtk_widget_set_sensitive(ui->clearRaiseBtn, FALSE);
    g_signal_connect(ui->clearRaiseBtn, "clicked", G_CALLBACK(onClearRaiseClicked), ui);
    gtk_box_pack_start(GTK_BOX(btnBar), ui->clearRaiseBtn, FALSE, FALSE, 0);

    //10 points button
    ui->addPointsBtn = gtk_button_new_with_label("+500 Points"); 
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->addPointsBtn), "action-btn"); 
    g_signal_connect(ui->addPointsBtn, "clicked", G_CALLBACK(onAddPointsClicked), ui); 
    gtk_box_pack_end(GTK_BOX(btnBar), ui->addPointsBtn, FALSE, FALSE, 0); 

    gtk_widget_show_all(root);
    gtk_widget_hide(ui->winnerOverlay);
    gtk_widget_hide(ui->bustedOverlay);
    gtk_widget_hide(ui->lastActionOverlay);

    //rehide extra card slots after show_all reveals them
    for(int i = 0; i < MAX_PLAYERS; i++){
        for(int j = 2; j < 7; j++){
            if(ui->cardImages[i][j])
                gtk_widget_hide(ui->cardImages[i][j]);
        }
    }

    gtk_stack_add_named(GTK_STACK(gStack), root, "game");
    ui->window = root;
    gGameUI = ui;
    return ui;
}

/////////////render game /////////////////
void guiRenderGame (GameUI *ui, const GameState *gs, int mySeat) {
    //make sure game ui and gamestate exist
    if (!ui || !gs)
        return;
    g_lastGameState = *gs;
    g_hasLastState  = true;
    ui->mySeat = mySeat;

    //phase label
    static const char *phaseNames[] = {
        "PREFLOP", "FLOP", "TURN", "RIVER", "SHOWDOWN"

    }; 

    char buf[64]; 
    std::snprintf(buf,sizeof(buf), "Phase %s", phaseNames[static_cast<int>(gs->phase)]); 
    gtk_label_set_text(GTK_LABEL(ui->phaseLabel), buf); 

    //pot label
    std::snprintf(buf,sizeof(buf), "Pot: %d Points", gs->pot); 
    gtk_label_set_text(GTK_LABEL(ui->potLabel), buf); 

    if (mySeat >= 0 && mySeat < MAX_PLAYERS && gs->players[mySeat].connected) {
        std::snprintf(buf, sizeof(buf), "Your Points: %d", gs->players[mySeat].points);
    } else {
        std::snprintf(buf, sizeof(buf), "Your Points: --");
    }
    gtk_label_set_text(GTK_LABEL(ui->pointsLabel), buf);


    // hide/show seat boxes — driven by connected player, not num_players index
    for (int i = 0; i < MAX_PLAYERS; i++) {
        gtk_style_context_remove_class(
            gtk_widget_get_style_context(ui->seatBoxes[i]), "active-turn");
        if (gs->players[i].connected)
            gtk_widget_show(ui->seatBoxes[i]);
        else
            gtk_widget_hide(ui->seatBoxes[i]);
    }

    //perseat update: turn, who folded, who has blinds etc
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        const Player &p = gs->players[i];
        GtkStyleContext *seatCtx = gtk_widget_get_style_context(ui->seatBoxes[i]);
        const bool isCurrentTurn = (gs->phase != SHOWDOWN) && (gs->current_seat == i);
        const bool isDealer = (gs->dealer_seat == i);
        const bool isFolded = (p.folded != 0);
        if (!p.connected) continue;

        gtk_style_context_remove_class(seatCtx, "folded-seat");
        if (isCurrentTurn) {
            gtk_style_context_add_class(seatCtx, "active-turn");
        }
        if (isFolded) {
            gtk_style_context_add_class(seatCtx, "folded-seat");
        }

        const bool isSB  = (gs->small_blind_seat == i);
        const bool isBB  = (gs->big_blind_seat == i);
        const bool isOut = (p.points == 0);

        std::string seatName;
        if (isCurrentTurn) seatName += "▶ ";
        seatName += p.name;
        if (isDealer) seatName += " [D]";
        if (isSB)     seatName += " [SB]";
        if (isBB)     seatName += " [BB]";
        if (isFolded && isOut) seatName += " [OUT]";
        else if (isFolded)     seatName += " [FOLDED]";
        gtk_label_set_text(GTK_LABEL(ui->seatNameLabels[i]), seatName.c_str());

        std::snprintf(buf, sizeof(buf), "%d pts", p.points);
        gtk_label_set_text(GTK_LABEL(ui->seatPtsLabels[i]), buf);

        bool showFaceUp  = (i == mySeat) || (gs->phase == SHOWDOWN);
        int maxCards = (gs->game_mode == SEVENSTUD) ? 7 : (gs->game_mode == OMAHA) ? 4 : 2;
        //show/hide extra card slots based on game mode
        int maxSlots = maxCards;
        for(int j = 0; j < 7; j++){
            if(ui->cardImages[i][j]){
                if(j < maxSlots)
                    gtk_widget_show(ui->cardImages[i][j]);
                else 
                    gtk_widget_hide(ui->cardImages[i][j]); 
            }
        }
        int cardsToShow = (p.hand_size < maxCards) ? p.hand_size : maxCards;

        // hide card row entirely when player has no cards (OUT or pre-deal)
        if (ui->cardImages[i][0]) {
            GtkWidget *cardRow = gtk_widget_get_parent(ui->cardImages[i][0]);
            if (cardRow) {
                if (cardsToShow == 0)
                    gtk_widget_hide(cardRow);
                else
                    gtk_widget_show(cardRow);
            }
        }

        bool smallCard = (gs->game_mode == SEVENSTUD);

        for (int j = 0; j < cardsToShow; ++j) {
            if (!ui->cardImages[i][j]) continue;
            GtkWidget *cardRow = gtk_widget_get_parent(ui->cardImages[i][j]);
            if (!cardRow) continue;
            gtk_container_remove(GTK_CONTAINER(cardRow), GTK_WIDGET(ui->cardImages[i][j]));

            //determine face-up/down per card for SEVENSTUD
            bool cardFaceDown;
            if(gs->game_mode == SEVENSTUD && i != mySeat && gs->phase != SHOWDOWN){
                //opponents: cards 0, 1 face down, 2-5 face up,6 face down
                cardFaceDown = (j == 0 || j == 1 || j == 6);     
            }
            else {
                /* local player always sees all their cards face up at
                showdown everyone sees all cards
                */
               cardFaceDown =!(showFaceUp);
            }
            
            //replacing new card images 
            GtkWidget *newCard = makeCard(p.hand[j].rank, p.hand[j].suit, cardFaceDown, smallCard);
            ui->cardImages[i][j] = newCard;
            gtk_box_pack_start(GTK_BOX(cardRow), GTK_WIDGET(newCard), gboolean(FALSE), gboolean(FALSE), guint(0));
            gtk_widget_show_all(GTK_WIDGET(newCard));
        }

        // rehide slots beyond maxSlots after show_all may have revealed them
        for (int j = maxSlots; j < 7; j++) {
            if (ui->cardImages[i][j])
                gtk_widget_hide(ui->cardImages[i][j]);
        }
        // add card count badge for SEVENSTUD
        if(gs->game_mode == SEVENSTUD && p.hand_size > 0){
            char countText[16];
            std::snprintf(countText, sizeof(countText), "%d cards", p.hand_size);
            gtk_label_set_text(GTK_LABEL(ui->seatPtsLabels[i]), (std::string(buf) + "  |  " + countText).c_str());
        }
        // also hide undealt slots within the valid range
        for (int j = cardsToShow; j < maxSlots; j++) {
            if (ui->cardImages[i][j])
                gtk_widget_hide(ui->cardImages[i][j]);
        }
    }

    // show busted overlay only when local player is sitting OUT (folded with 0 pts),
    // not when they are still active in the hand after going all-in
    if (ui->bustedOverlay) {
        bool gameInProgress = false;
        for (int k = 0; k < MAX_PLAYERS; k++) {
            if (gs->players[k].hand_size > 0) { gameInProgress = true; break; }
        }
        bool localBusted = (mySeat >= 0 && mySeat < MAX_PLAYERS &&
                            gs->players[mySeat].connected &&
                            gs->players[mySeat].points == 0 &&
                            gs->players[mySeat].folded != 0 &&
                            gameInProgress);
        if (localBusted)
            gtk_widget_show(ui->bustedOverlay);
        else
            gtk_widget_hide(ui->bustedOverlay);
    }
    // hide community box entirely for SEVENSTUD
    if (gs->game_mode == SEVENSTUD)
        gtk_widget_hide(ui->communityBox);
    else
        gtk_widget_show(ui->communityBox);

    // community cards
    int numCommunity = 0;
    if (gs->game_mode != SEVENSTUD) {
        if      (gs->phase == FLOP)                          numCommunity = 3;
        else if (gs->phase == TURN)                          numCommunity = 4;
        else if (gs->phase == RIVER || gs->phase == SHOWDOWN) numCommunity = 5;
    }

    // update abbreviation labels
    if (ui->handLabel) {
        const Player &me = gs->players[mySeat];
        if (mySeat >= 0 && mySeat < MAX_PLAYERS && me.connected && me.hand_size > 0) {
            ui->lastHandText = "Hand: " + handAbbrev(me.hand, me.hand_size);
            std::string labelText = ui->lastHandText;
            if (ui->equityPct >= 0)
                labelText += "  |  Win: " + std::to_string(ui->equityPct) + "%";
            gtk_label_set_text(GTK_LABEL(ui->handLabel), labelText.c_str());
            gtk_widget_show(ui->handLabel);
        } else {
            ui->lastHandText.clear();
            gtk_widget_hide(ui->handLabel);
        }
    }
    if (ui->communityLabel) {
        if (numCommunity > 0) {
            gtk_label_set_text(GTK_LABEL(ui->communityLabel),
                               ("Board: " + handAbbrev(gs->community, numCommunity) + "  |  ").c_str());
            gtk_widget_show(ui->communityLabel);
        } else {
            gtk_widget_hide(ui->communityLabel);
        }
    }

    //returning all 5 widgets 
    GList *children = gtk_container_get_children(GTK_CONTAINER(ui->communityBox)); 
    GList *iter = children; 
    for (int i = 0; iter && i < 5; ++i, iter = iter->next) {

        //swapping old card for fresh one 
        GtkWidget *old = GTK_WIDGET(iter->data); 
        GtkWidget *parent = gtk_widget_get_parent(GTK_WIDGET(old)); 
        GtkWidget *fresh = (i<numCommunity) ? makeCard(gs->community[i].rank, gs->community[i].suit, false) : makeCard(0,0,true); 
        gtk_container_remove(GTK_CONTAINER(parent), GTK_WIDGET(old)); 
        gtk_box_pack_start(GTK_BOX(parent), GTK_WIDGET(fresh), (gboolean)FALSE, (gboolean)FALSE, (guint)0);
        gtk_widget_show_all(GTK_WIDGET(fresh));
    }

    g_list_free(children); 

    gtk_widget_queue_draw(ui->drawingArea); 
    
}

///////gui enable buttons//////////////
void guiEnableButtons(GameUI *ui, int canCheck, int currentBet) {
    if (!ui) return;
    // reset pending raise at the start of each turn
    ui->pendingRaise = 0;
    if (ui->pendingRaiseLabel)
        gtk_label_set_text(GTK_LABEL(ui->pendingRaiseLabel), "Total: 0 pts");

    char label[32];
    std::snprintf(label, sizeof(label), "Call (%d)", currentBet);
    gtk_button_set_label(GTK_BUTTON(ui->callBtn), label);

    gtk_widget_set_sensitive(ui->foldBtn,       TRUE);
    gtk_widget_set_sensitive(ui->callBtn,       currentBet > 0 ? TRUE : FALSE);
    gtk_widget_set_sensitive(ui->checkBtn,      canCheck    ? TRUE : FALSE);
    gtk_widget_set_sensitive(ui->raiseBtn,      TRUE);
    gtk_widget_set_sensitive(ui->sendRaiseBtn,  TRUE);
    gtk_widget_set_sensitive(ui->allInBtn,      TRUE);
    gtk_widget_set_sensitive(ui->clearRaiseBtn, TRUE);
}

/////////////////guishow win//////////////
void guiShowWin(GameUI *ui, const char *winnerName, int pointsWon, const char *handName) {
    if (!ui) return;
    char buf[512];
    if (handName && handName[0]) {
        // replace '|' with '\n' — server uses | as line-safe separator
        std::string hn(handName);
        for (char &c : hn) if (c == '|') c = '\n';
        std::snprintf(buf, sizeof(buf), "%s wins! (+%d pts)\n%s", winnerName, pointsWon, hn.c_str());
    } else {
        std::snprintf(buf, sizeof(buf), "%s wins round! (+%d pts)", winnerName, pointsWon);
    }
    gtk_label_set_text(GTK_LABEL(ui->winnerLabel), buf);
    if (ui->lastActionSourceID != 0) {
        g_source_remove(ui->lastActionSourceID);
        ui->lastActionSourceID = 0;
    }
    if (ui->lastActionOverlay)
        gtk_widget_hide(ui->lastActionOverlay);
    gtk_widget_show(ui->winnerOverlay);
    disableActionBtn(ui);
}

void guiShowSplitWin(GameUI *ui, const char **names, int count, int share, const char *handName)
{
    if (!ui) return;
    char buf[256];
    char nameList[192];
    int  pos;
    int  i;

    pos = 0;
    for (i = 0; i < count && pos < (int)sizeof(nameList) - 2; i++)
    {
        if (i > 0) pos += snprintf(nameList + pos, sizeof(nameList) - pos, " & ");
        pos += snprintf(nameList + pos, sizeof(nameList) - pos, "%s", names[i]);
    }

    if (handName && handName[0]) {
        std::string hn(handName);
        for (char &c : hn) if (c == '|') c = '\n';
        snprintf(buf, sizeof(buf), "Split Pot!\n%s\n+%d pts each\n%s", nameList, share, hn.c_str());
    } else {
        snprintf(buf, sizeof(buf), "Split Pot!\n%s\n+%d pts each", nameList, share);
    }

    gtk_label_set_text(GTK_LABEL(ui->winnerLabel), buf);
    if (ui->lastActionSourceID != 0)
    {
        g_source_remove(ui->lastActionSourceID);
        ui->lastActionSourceID = 0;
    }
    if (ui->lastActionOverlay)
        gtk_widget_hide(ui->lastActionOverlay);
    gtk_widget_show(ui->winnerOverlay);
    disableActionBtn(ui);
}

void guiShowGameWin(GameUI *ui, const char *winnerName) {
    if (!ui) return;

    std::string text = std::string(winnerName) + " wins the game!\n\nFinal Standings:\n";

    if (g_hasLastState) {
        // collect connected players and sort by points descending
        struct Entry { const char *name; int points; };
        Entry entries[MAX_PLAYERS];
        int count = 0;
        for (int i = 0; i < MAX_PLAYERS; i++) {
            const Player &p = g_lastGameState.players[i];
            if (p.connected && p.name[0] != '\0')
                entries[count++] = { p.name, p.points };
        }
        // simple insertion sort by points descending 
        for (int i = 1; i < count; i++) {
            Entry key = entries[i];
            int j = i - 1;
            while (j >= 0 && entries[j].points < key.points) {
                entries[j + 1] = entries[j];
                j--;
            }
            entries[j + 1] = key;
        }
        static const char *ordinals[] = { "1st", "2nd", "3rd", "4th", "5th", "6th", "7th" };
        char line[64];
        for (int i = 0; i < count && i < 7; i++) {
            std::snprintf(line, sizeof(line), "%s  %-14s  %d pts\n",
                          ordinals[i], entries[i].name, entries[i].points);
            text += line;
        }
    }

    gtk_label_set_text(GTK_LABEL(ui->winnerLabel), text.c_str());
    if (ui->lastActionSourceID != 0) {
        g_source_remove(ui->lastActionSourceID);
        ui->lastActionSourceID = 0;
    }
    if (ui->lastActionOverlay)
        gtk_widget_hide(ui->lastActionOverlay);
    gtk_widget_show(ui->winnerOverlay);
    disableActionBtn(ui);
}

void guiSetLastAction(GameUI *ui, const char *message)
{
    if (!ui || !ui->lastActionLabel || !message) return;
    gtk_label_set_text(GTK_LABEL(ui->lastActionLabel), message);
    if (!ui->lastActionOverlay) return;

    if (ui->lastActionSourceID != 0) {
        g_source_remove(ui->lastActionSourceID);
        ui->lastActionSourceID = 0;
    }

    if (message[0] == '\0') {
        gtk_widget_hide(ui->lastActionOverlay);
        return;
    }

    //startubg auto hide timer 
    gtk_widget_show(ui->lastActionOverlay);
    ui->lastActionSourceID = g_timeout_add(1000,
                                            [](gpointer data) -> gboolean {
                                               auto *toastUi = static_cast<GameUI *>(data);
                                               if (!toastUi) return G_SOURCE_REMOVE;
                                               toastUi->lastActionSourceID = 0;
                                               if (toastUi->lastActionOverlay)
                                                   gtk_widget_hide(toastUi->lastActionOverlay);
                                               return G_SOURCE_REMOVE;
                                           },
                                           ui);
}


////////////////start timer////////////////
static gboolean onTurnTick(gpointer data) {
    auto *ui = static_cast<GameUI *>(data); 
    if(ui->secondsRemaining <=0) {
        gtk_label_set_text(GTK_LABEL(ui->turnTimerLabel), "Time's up"); 
    ui->timersourceID = 0; 
    sendAction(ui, "Fold"); //auto folding 
    return G_SOURCE_REMOVE; 
    }

    char buf[16]; 
    std::snprintf(buf,sizeof(buf), "%ds", ui->secondsRemaining); 
    gtk_label_set_text(GTK_LABEL(ui->turnTimerLabel), buf); 
    --ui->secondsRemaining; 
    return G_SOURCE_CONTINUE; 
}

void guiStartTimer(GameUI *ui, int seconds) {
    if(!ui) return; 

    //cancelling any existing timer
    if(ui->timersourceID != 0) {
        g_source_remove(ui->timersourceID); 
        ui->timersourceID = 0; 
    }

    if (seconds <= 0) {
        gtk_label_set_text(GTK_LABEL(ui->turnTimerLabel), "-"); 
        return; 
    }

    //sets starting count 
    ui->secondsRemaining = seconds; 
    char buf[16]; 
    std::snprintf(buf, sizeof(buf), "%ds", seconds); 
    gtk_label_set_text(GTK_LABEL(ui->turnTimerLabel), buf); 
    //storing id so can cancel later
    ui->timersourceID = g_timeout_add(1000, onTurnTick, ui); 
}


/////////////////////////guiclient in it ///////////////////////

void guiClientInit(int argc, char **argv, Client *client,
                   GSourceFunc tickFunc, gpointer tickData) {
    char cwdBuf[4096];
    if (g_assetRoot.empty() && getcwd(cwdBuf, sizeof(cwdBuf)))
        g_assetRoot = std::string(cwdBuf) + "/";

    //saving network client so all buttons can access
    gClient = client;
    gtk_init(&argc, &argv); 
    loadStyles(); 

    gWindow = gtk_window_new(GTK_WINDOW_TOPLEVEL); 
    gtk_window_set_title(GTK_WINDOW(gWindow), "Anteater Poker "); 
    gtk_window_set_default_size(GTK_WINDOW(gWindow), 820, 620);
    g_signal_connect(gWindow, "destroy", G_CALLBACK(onClientWindowDestroy), nullptr); 

    //screen switcher 
    gStack = gtk_stack_new(); 
    gtk_stack_set_transition_type(GTK_STACK(gStack), GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT); 
    gtk_stack_set_transition_duration(GTK_STACK(gStack), 260); 
    gtk_container_add(GTK_CONTAINER(gWindow), gStack); 

    //building all screens and adding to stack 
    gLoginUI = guiBuildLogin(client); 
    gModeUI = guiBuildModeSelect(); 

    gtk_widget_show_all(gWindow); 
    switchTo("Login"); 

    if (tickFunc)
        g_timeout_add(20, tickFunc, tickData);

    gtk_main(); 

    
}

GameUI* guiGetGameUI()
{
    return gGameUI;
}

void guiSwitchTo(const char *page)
{
    switchTo(page);
}

