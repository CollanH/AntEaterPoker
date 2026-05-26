#include "gui_client.hpp"
#include <cstdio>
#include <cstring>
#include <string>
#include <sstream>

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
    " padding: 4px; font-size: 13px; font-weight: bold; color #000000; }"

    ".card-face.red { color: #CC0000;}"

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
    ".add-pts-btn { background-color: #4a235a; }"
    ".add-pts-btn:hover { background-color: #6c3483; }"
    ".action-btn:disabled { opacity: 0.35; }"

    //mode/setup buttons
    ".mode-btn { background-color: #76B900; color: #000000;"
    "  font-size: 14px; font-weight: normal; padding: 10px 24px;"
    "  border-radius: 4px; border: none; min-width: 180px; }"
    ".mode-btn:hover { background-color: #8BCB00; }"

    //labels: seat, pot, phase, turn timer, winner, waiting room status 
    ".seat-label { background-color: #76B900; color: #000000;"
    "  font-size: 11px; font-weight: bold; padding: 2px 6px;"
    "  border-radius: 3px; }"

    "#pot-label { font-size: 22px; font-weight: bold; color: #000000; }"

    "#phase-label { font-size: 12px; color: #424242; }"

    "#turn-timer { font-size: 16px; font-weight: bold; color: #000000; }"
    
    "#winner-overlay { background-color: #76B900; border-radius: 4px;"
    "  padding: 8px 24px; }"
    "#winner-label { font-size: 18px; font-weight: bold; color: #000000; }"

    "#wait-status { background-color: #76B900; color: #000000;"
    "  font-size: 13px; font-weight: bold; padding: 6px 16px;"
    "  border-radius: 4px; }"
    "#wait-timer { font-size: 20px; font-weight: normal; color: #000000; }"
    "#wait-title { font-size: 26px; font-weight: normal; color: #000000; }"

    //login screen 
    "#login-title { font-size: 24px; font-weight: normal; color: #3949AB; }"
    "#label-username { font-size: 14px; color: #3949AB; }"
    "#label-password { font-size: 14px; color: #3949AB; }"
    "entry { background-color: transparent; color: #000000;"
    "  border: none; border-bottom: 2px solid #C8A000;"
    "  border-radius: 0px; padding: 4px 2px; font-size: 13px; }"
    "entry:focus { border-bottom-color: #3949AB; }"
    "#error-label { color: #B71C1C; font-size: 12px; }"

    //mode screen 
    "#screen-title { font-size: 22px; font-weight: normal; color: #000000; }"

    //seat name, pts, raise
    ".seat-name { font-size: 11px; color: #000000; font-weight: bold; }"
    ".seat-pts  { font-size: 10px; color: #000000; }"
    "combobox { background-color: #76B900; color: #000000;"
    "  border-radius: 4px; border: none; font-size: 13px; }";
    ;

static GtkWidget     *gWindow = nullptr;
static GtkWidget     *gStack       = nullptr;  //screen switch
static LoginUI       *gLoginUI    = nullptr;
static GameModeUI    *gModeUI    = nullptr;
static SetupUI       *gSetupUI    = nullptr;
static WaitingRoomUI *gWaitUI     = nullptr;
static GameUI        *gGameUI     = nullptr;
static Client        *gClient      = nullptr;  // shared network client

//helpers
static void switchTo(const char *page) {
    if (gStack) gtk_stack_set_visible_child_name(GTK_STACK(gStack), page); 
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

//card rendering helpers
static const char *rankStr (int rank) {
    static const char *rankNames[] = {
        "?","A","2","3","4","5","6","7","8","9","10","J","Q","K","🐜"
    }; 

    return (rank >= 1 && rank <= 14) ? rankNames[rank] : "?"; 
}

static const char *suitStr (int suit) {
    static const char *suits[] = {"♠","♣","♥","♦","🐜" };
    return (suit >= 0 && suit <= 4) ? suits[suit] : "?";
}

//gtk widget
static GtkWidget *makeCard(int rank, int suit, bool faceDown) {
    GtkWidget *frame = gtk_frame_new(nullptr); 
    gtk_widget_set_size_request(frame, 52, 72);
    GtkStyleContext *ctx = gtk_widget_get_style_context(frame);
    
    if (faceDown) {
        gtk_style_context_add_class(ctx, "card-back");
        return frame; 
    }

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

// callback pass to onLoginClicked
struct loginData { LoginUI *ui; Client *client; }; 

static void onLoginClicked (GtkWidget * /*btn*/, gpointer data) {
    auto *cb = static_cast<loginData *>(data); 
    LoginUI *ui = cb->ui; 
    Client *client = cb->client; 

    const char *user = gtk_entry_get_text(GTK_ENTRY(ui->usernameEntry));
    const char *pass = gtk_entry_get_text(GTK_ENTRY(ui->passwordEntry));
 
    if (std::strlen(user) == 0 || std::strlen(pass) == 0) {
        guiShowError(ui, "Username and password are required.");
        return;
    }
 
    gtk_widget_show(ui->spinner);
    gtk_spinner_start(GTK_SPINNER(ui->spinner));

    //join command to server 
    std::string cmd = std::string("EVENT join:") + user + ":" + pass;
    if (client && client->sockfd >= 0) {
        client->send_line(cmd);
        //waiting for server response 
        std::string response;
        if (client->recv_line(response) && response == "ACK") {
            gtk_spinner_stop(GTK_SPINNER(ui->spinner));
            gtk_widget_hide(ui->spinner);
            guiModeSelect(gModeUI);
            return;
        }
        guiShowError(ui, "Login failed. Check credentials or server connection.");
    } else {
        //no live server — advance for local testing
        gtk_spinner_stop(GTK_SPINNER(ui->spinner));
        gtk_widget_hide(ui->spinner);
        guiModeSelect(gModeUI);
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
    gtk_widget_set_name(box, "screen-bg");
    gtk_widget_set_size_request(box, 380, -1);
    gtk_box_pack_start(GTK_BOX(outer), box, FALSE, FALSE, 0);
    
    GtkWidget *title = gtk_label_new("ANTEATER POKER");
    gtk_widget_set_name(title, "screen-title");
    gtk_box_pack_start(GTK_BOX(box), title, FALSE, FALSE, 0);
 
    GtkWidget *sub = gtk_label_new("UC Irvine — Collan's Angels");
    gtk_widget_set_name(sub, "screen-title");
    gtk_box_pack_start(GTK_BOX(box), sub, FALSE, FALSE, 0);
 
    gtk_box_pack_start(GTK_BOX(box),
        gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 4);
 
    GtkWidget *lbl_user = gtk_label_new("Username");
    gtk_widget_set_name(lbl_user, "label-username");
    gtk_box_pack_start(GTK_BOX(box), lbl_user, FALSE, FALSE, 0);
    ui->usernameEntry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(ui->usernameEntry), "Enter username");
    gtk_box_pack_start(GTK_BOX(box), ui->usernameEntry, FALSE, FALSE, 0);
 
    GtkWidget *lbl_pass = gtk_label_new("Password");
    gtk_widget_set_name(lbl_pass, "label-password");
    gtk_box_pack_start(GTK_BOX(box), lbl_pass, FALSE, FALSE, 0);
    ui->passwordEntry = gtk_entry_new();
    gtk_entry_set_visibility(GTK_ENTRY(ui->passwordEntry), FALSE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(ui->passwordEntry), "Enter password");
    gtk_box_pack_start(GTK_BOX(box), ui->passwordEntry, FALSE, FALSE, 0);

    ui->errorLabel = gtk_label_new("");
    gtk_widget_set_name(ui->errorLabel, "error-label");
    gtk_box_pack_start(GTK_BOX(box), ui->errorLabel, FALSE, FALSE, 0);
 
    ui->loginButton = gtk_button_new_with_label("Login");
    gtk_widget_set_name(ui->loginButton, "login-btn");
 
}

void guiShowError(LoginUI *ui, const char *message) {
    gtk_label_set_text(GTK_LABEL(ui->errorLabel), message);
    gtk_entry_set_text(GTK_ENTRY(ui->passwordEntry), "");
}

///////////game mode select screen////////////
static void onModeSelected(GtkWidget * /*btn*/, gpointer data) {
    auto mode = static_cast<GameMode>(reinterpret_cast<gintptr>(data)); 

    //notifying server of event 
    if(gClient && gClient->sockfd >= 0) {
        static const char *modeNames[] = {
            "TEXASHOLDEM", "ANTEATER_MODE", "OMAHA", "SEVENSTUD" }; 
    
        gClient->send_line(std::string("EVENT mode:") + modeNames[mode]); 
        std::string ack; 
        gClient->recv_line(ack); //acknowledged
    
        }

    gSetupUI = guiBuildSetup(mode); 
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

///////////////////pvp and pvAI screen ////////////////
static void onpvpClicked(GtkWidget * /*btn*/, gpointer /*data*/) {
    if (gClient && gClient->sockfd >= 0) {
        gClient->send_line("EVENT pvp"); 
        std::string ack; gClient->recv_line(ack); 

    }

    gWaitUI = guiBuildWaitRoom(); 
    guiWaitRoom(gWaitUI); 
}

static void onpvaiClicked(GtkWidget * /*btn*/, gpointer data) {
    auto *ui = static_cast<SetupUI *>(data); 
    gtk_widget_show(ui->difficultyBox); 
}

static void onDifficultyClicked(GtkWidget *btn, gpointer /*data*/) {
    const char *label = gtk_button_get_label(GTK_BUTTON(btn)); 
    std::string diff = "easy"; 
    if (std::strstr(label, "Medium")) diff = "medium";
    else if (std::strstr(label, "Hard")) diff = "hard";
    
    if (gClient && gClient->sockfd >= 0) {
        gClient->send_line("EVENT pvai:" + diff); 
        std:: string ack; gClient->recv_line(ack); 
    }

    //going to game screen for p v ai 
    if (!gGameUI) gGameUI = guiBuildGame(gClient); 
    switchTo("game"); 
}

SetupUI *guiBuildSetup(GameMode mode) {
    auto *ui = new SetupUI{}; 
    ui->selectedMode = mode; 

     GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(outer, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(outer, GTK_ALIGN_CENTER);
 
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_name(box, "screen-bg");
    gtk_widget_set_size_request(box, 380, -1);
    gtk_box_pack_start(GTK_BOX(outer), box, FALSE, FALSE, 0);
 
    GtkWidget *title = gtk_label_new("Choose Player Mode");
    gtk_widget_set_name(title, "screen-title");
    gtk_box_pack_start(GTK_BOX(box), title, FALSE, FALSE, 0);
    
    ui->pvpBtn = gtk_button_new_with_label("Player vs Player"); 
    ui->pvaiBtn = gtk_button_new_with_label("Player vs AI"); 
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->pvpBtn),  "mode-btn");
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->pvaiBtn), "mode-btn");
    g_signal_connect(ui->pvpBtn,  "clicked", G_CALLBACK(onpvpClicked),  nullptr);
    g_signal_connect(ui->pvaiBtn, "clicked", G_CALLBACK(onpvaiClicked), ui);
    gtk_box_pack_start(GTK_BOX(box), ui->pvpBtn,  FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ui->pvaiBtn, FALSE, FALSE, 0);

    //subpanel on when pvai is clicked
    ui->difficultyBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10); 
    gtk_box_pack_start(GTK_BOX(ui->difficultyBox), gtk_label_new("Select Difficulty:"), FALSE, FALSE, 0); 

    struct {const char *label; GtkWidget **btn; } diffs[] = {
        {"Easy", &ui->easyBtn }, {"Medium", &ui->mediumBtn }, {"Hard", &ui->hardBtn},
    };

    for (auto &d : diffs) {
        *d.btn = gtk_button_new_with_label(d.label);
        gtk_style_context_add_class(
            gtk_widget_get_style_context(*d.btn), "mode-btn");
        g_signal_connect(*d.btn, "clicked",
                         G_CALLBACK(onDifficultyClicked), nullptr);
        gtk_box_pack_start(GTK_BOX(ui->difficultyBox), *d.btn, FALSE, FALSE, 0);
    }

    gtk_box_pack_start(GTK_BOX(box), ui->difficultyBox, FALSE, FALSE, 0); 

    gtk_widget_show_all(outer);
    gtk_widget_hide(ui->difficultyBox);
 
    gtk_stack_add_named(GTK_STACK(gStack), outer, "setup");
    ui->window = outer;
    return ui;
}

void guiGameType(SetupUI */*ui*/){
    switchTo ("setup"); 
}

///////////////waiting room screen ////////////////////

