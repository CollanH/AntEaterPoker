#ifndef DECK_HPP    //header guard
#define DECK_HPP

#include "poker_types.hpp"
#include <stdlib.h> //for rand() and srand()
#include <time.h> // for time(NULL) used in seeding

/*--------Class Declaration-----------*/
class DeckManager{
public:
DeckManager(GameState &gs);
void initDeck(GameMode mode); //Build array deck
void shuffleDeck(); // randomizes deck using shuffling algorithm
void dealHoleCards(); // gives each player their starting cards
void dealCommunityCards(int numCards); // deals flop/turn/river
void setupDeck(GameMode mode); //master wrapper function

private:
GameState &gs;
};
#endif