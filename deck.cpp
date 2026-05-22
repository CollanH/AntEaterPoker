#include "deck.hpp"
#include "poker_types.hpp"
#include <cassert>
#include <cstdio>

DeckManager::DeckManager(GameState &gs): gs(gs){};
/*Build the deck from scratch by filling the gs.deck[] array*/
void DeckManager::initDeck(GameMode mode){
    int index = 0; // index variable for adding cards into deck array
    
    /*If statement to check if it is Anteater mode for suit range*/

    /*nested loop: outer iterates suits and inner iterates ranks*/
    for(int s = 0; s < 4; s++){
        for(int r = 1; r <= 13; r++){
            gs.deck[index].suit = s; // gives card's position and specific field inside
            gs.deck[index].rank = r;
            index++; 
        }
    }

    if(mode == ANTEATER_MODE){
            for(int r = 1; r <= 15; r++){
                gs.deck[index].suit = ANTEATER;
                gs.deck[index].rank = r;
                index++;
            }
    }
    gs.deck_size = index;
}

/*
void DeckManager::shuffleDeck(){
    
}
void DeckManager::dealHoleCards(){

}
void DeckManager::dealCommunityCards(int numCards){

}
void DeckManager::setupDeck(GameMode mode){

}
*/

#ifdef MAIN /*test that the right cards are being placed in the deck*/

int main(void){
    GameState gs = {};
    DeckManager deck(gs);

    /*Tests TEXASHOLDEM Mode and the correct deck size which is 52*/
    deck.initDeck(TEXASHOLDEM);
    printf("DEBUG: deck_size = %d\n", gs.deck_size);
    assert(gs.deck_size == 52);
    printf("TEST 1 PASSED: TEXASHOLDEM deck size is 52. \n");


    //loops to check that there are valid suits and ranks
    for (int i = 0; i < gs.deck_size; i++){
        assert(gs.deck[i].suit >= SPADES && gs.deck[i].suit <= DIAMONDS);
    }
    printf("TEST 2 PASSED: All suits are valid. \n");

    for(int i = 0; i < gs.deck_size; i++){
        assert(gs.deck[i].rank >= 1 && gs.deck[i].rank <= 13);
    }
    printf("TEST 3 PASSED: All rank are valid. \n");

    //loop to check there is a duplicate
    for(int i = 0; i < gs.deck_size; i++){
        for(int j = i + 1; j < gs.deck_size; j++){
            assert(!(gs.deck[i].rank == gs.deck[j].rank && gs.deck[i].suit == gs.deck[j].suit));
        }
    }
    printf("TEST 4 PASSEED: There are no duplicates in the deck \n");

    /*tests ANTEATER MODE and the correct deck size which should be 67*/
    deck.initDeck(ANTEATER_MODE);
    printf("DEBUG: deck size = %d\n",gs.deck_size);
    assert(gs.deck_size == 67);
    printf("TEST 5 PASSED: ANTEATER deck size is 67.\n");

    for(int i = 0; i < gs.deck_size; i++){
        assert(gs.deck[i].suit >= SPADES && gs.deck[i].suit <= ANTEATER);
    }
    printf("TEST 6 PASSED: All suits are valid. (Anteater)\n");
    
    for(int i = 0; i < gs.deck_size; i++){
        assert(gs.deck[i].rank >= 1 && gs.deck[i].rank <= 15);
    }
    printf("TEST 7 PASSED: All ranks are valid. (Anteater)\n");

    /*Tests that each time a deck from a certain mode is called, it always resets to 52 and not 104*/
    deck.initDeck(TEXASHOLDEM);
    deck.initDeck(TEXASHOLDEM);
    assert(gs.deck_size == 52);
    printf("TEST 8 PASSED: Deck size remains to 52.\n");
    printf("test_initDeck: ALL PASSED \n");

    return 0;
}
#endif