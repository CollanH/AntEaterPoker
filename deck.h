#ifndef DECK_H //header guard
#define DECK_H

#include "poker_types.h"
#include <stdlib.h> //for rand() and srand()
#include <time.h> // for time(NULL) used in seeding

/*-----------Function Declarations---------------*/
void initDeck(GameState *gs, GameMode mode); //Build array deck
void shuffleDeck(GameState *gs); // randomizes deck using shuffling algorithm
void dealHoleCards(GameState *gs); // gives each player their starting cards
void dealCommunityCards(GameState *gs, int numCards); // deals flop/turn/river
void setupDeck(GameState *gs, GameMode mode); //master wrapper function
#endif