#ifndef POKER_TYPES_HPP
#define POKER_TYPES_HPP

#include <time.h>
#define MAX_PLAYERS 7

enum Suit{
    SPADES, CLUBS, HEARTS, DIAMONDS, ANTEATER
};

enum GameMode{
    TEXASHOLDEM, ANTEATER_MODE, OMAHA, SEVENSTUD
};

enum Phase{
    PREFLOP, FLOP, TURN, RIVER, SHOWDOWN
};

struct Card{
    int suit, rank;
};

struct Player{
    char name[32];
    char password[32];
    int seat;
    int points;
    Card hand[7];
    int hand_size;
    int socket_fd;
    int connected;
    int folded;
};

struct GameState{
    Player players[MAX_PLAYERS];
    Card community[5];
    Card deck[67];
    int deck_size;
    int pot;
    int current_seat;
    int dealer_seat;
    int small_blind_seat;
    int big_blind_seat;
    int num_players;
    GameMode game_mode;
    Phase phase;
    time_t turn_start_time;
};

struct Session{
    GameState gs;
    int session_id;
    GameMode game_mode;
    int seats_needed;
    int seats_filled;
    int active;
};

struct Message{
    char type[32];
    char payload[256];
};

#endif