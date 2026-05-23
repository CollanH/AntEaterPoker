#ifndef POKER_TYPES_H
#define POKER_TYPES_H

#include <time.h>

#define MAX_PLAYERS 7

typedef enum {
    SPADES, CLUBS, HEARTS, DIAMONDS, ANTEATER
} Suit;

typedef enum {
    TEXASHOLDEM, ANTEATER_MODE, OMAHA, SEVENSTUD
} GameMode;

typedef enum {
    PREFLOP, FLOP, TURN, RIVER, SHOWDOWN
} Phase;

typedef struct {
    int suit;   /* Suit enum */
    int rank;   /* 1-13, 14 = Anteater Joker */
} Card;

typedef struct {
    char name[32];
    char password[32];
    int seat;
    int points;
    Card hand[7];       /* hole cards — max 7 for Seven-Card Stud, 4 for Omaha, 2 for Hold'em */
    int hand_size;      /* number of cards currently in hand[] */
    int socket_fd;      /* OS file descriptor for this player's TCP connection — used to send/receive messages */
    int connected;      /* 1 = active connection, 0 = disconnected — check before writing to socket_fd */
    int folded;         /* 1 if player has folded this round, skip them in next_turn() and determine_winner() */
} Player;

typedef struct {
    Player players[MAX_PLAYERS];
    Card community[5];      /* shared board cards revealed across flop/turn/river */
    Card deck[67];          /* 52 standard + 15 Anteater suit cards */
    int deck_size;          /* cards remaining in deck, decremented as cards are dealt */
    int pot;                /* total points bet this round */
    int current_seat;       /* seat index of the player whose turn it is */
    int dealer_seat;        /* rotates each round to determine blind positions */
    int small_blind_seat;
    int big_blind_seat;
    int num_players;        /* total players in this session (2-7) */
    GameMode game_mode;
    Phase phase;
    time_t turn_start_time; /* timestamp when current turn began, used to enforce 20-second limit */
} GameState;

typedef struct {
    GameState gs;
    int session_id;
    GameMode game_mode;
    int seats_needed;
    int seats_filled;
    int active;         /* 0 = waiting room, 1 = in progress */
} Session;

typedef struct {
    char type[32];
    char payload[256];
} Message;

struct Hand {

};

#endif /* POKER_TYPES_H */
