<<<<<<< HEAD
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
=======
#ifndef POKER_TYPES_H
#define POKER_TYPES_H

#include <ctime>

#define MAX_PLAYERS 7

enum Suit {
    SPADES, CLUBS, HEARTS, DIAMONDS, ANTEATER
};

enum GameMode {
    TEXASHOLDEM, ANTEATER_MODE, OMAHA, SEVENSTUD
};

enum Phase {
    PREFLOP, FLOP, TURN, RIVER, SHOWDOWN
};

struct Card {
    int suit;   // Suit enum
    int rank;   // 1-13, 14 = Anteater Joker
};

struct Player {
>>>>>>> a68bcccdc807f8fafcf91515770f307307f205e3
    char name[32];
    char password[32];
    int seat;
    int points;
<<<<<<< HEAD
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
=======
    Card hand[7];       // hole cards - max 7 for Seven-Card Stud, 4 for Omaha, 2 for Hold'em
    int hand_size;      // number of cards currently in hand[]
    int socket_fd;      // OS file descriptor for this player's TCP connection
    int connected;      // 1 = active connection, 0 = disconnected
    int folded;         // 1 if player has folded this round
    int total_points;   // checks if user has exceeded 1,000 total points
    int add_points;     // checks if user will press addpoints button 3 times
};

struct GameState {
    Player players[MAX_PLAYERS];
    Card community[5];      // shared board cards revealed across flop/turn/river
    Card deck[67];          // 52 standard + 15 Anteater suit cards
>>>>>>> a68bcccdc807f8fafcf91515770f307307f205e3
    int deck_size;
    int pot;
    int current_seat;
    int dealer_seat;
    int small_blind_seat;
    int big_blind_seat;
    int num_players;
    GameMode game_mode;
    Phase phase;
<<<<<<< HEAD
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
=======
    time_t turn_start_time; // used to enforce 20-second turn limit
};

struct Session {
    GameState gs;       // gs.game_mode holds the active mode
    int session_id;
    GameMode game_mode; // redundant — prefer gs.game_mode, kept to avoid merge conflicts
    int seats_needed;
    int seats_filled;
    int active;         // 0 = waiting room, 1 = in progress
};

struct Message {
>>>>>>> a68bcccdc807f8fafcf91515770f307307f205e3
    char type[32];
    char payload[256];
};

<<<<<<< HEAD
#endif
=======
#endif // POKER_TYPES_H
>>>>>>> a68bcccdc807f8fafcf91515770f307307f205e3
