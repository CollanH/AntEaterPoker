#include "deck.hpp"
#include "poker_types.hpp"
#include <cassert> //for testing
#include <cstdio> //for testing
#include <cstdlib> //for shuffleDeck function
#include <ctime> // for shuffleDeck function

/*Helper Functions Declarations*/
void swap (Card *a, Card *b);

DeckManager::DeckManager(GameState &gs): gs(gs){
    srand(time(NULL));
};
/*Build the deck from scratch by filling the gs.deck[] array*/
void DeckManager::initDeck(GameMode mode){
    int index = 0; // index variable for adding cards into deck array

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

/*Randomizes deck using shuffling algorithm- Fisher Yates Algorithm*/
void DeckManager::shuffleDeck(){
    for(int i = (gs.deck_size - 1); i >0; --i){
        int j = (rand() % i) + 1;
        swap(&gs.deck[i], &gs.deck[j]);
    }
}
/*
void DeckManager::dealHoleCards(){

}
void DeckManager::dealCommunityCards(int numCards){

}
void DeckManager::setupDeck(GameMode mode){

}
*/

/*------Helper Functions-----------*/
void swap (Card *a, Card *b){
    Card temp = *a;
    *a = *b;
    *b = temp;
}

#ifdef MAIN
int main(void){
    GameState gs = {};
    DeckManager deck(gs);
    /*----------------Deck Initializer Test---------------*/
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

    /*--------------SHUFFLING TEST------------------*/
    deck.initDeck(OMAHA);
    //save a copy of the deck before shuffling
    Card before[67];
    for(int i = 0; i < gs.deck_size; i++){
        before[i] = gs.deck[i];
    }
    //Call Shuffle function
    deck.shuffleDeck();
    //Check that deck size remained the same after shuffle
    assert(gs.deck_size == 52);
    printf("TEST 9 PASSED: Deck remained unchanged after shuffle.\n");

    //Test to see that the card type remained the same and was not corrupted
    int found[52] = {};
    for(int i = 0; i < gs.deck_size; i++){ // loop for the shuffled deck
        for(int j = 0; j < gs.deck_size; j++){ //loop for the pre-shuffled deck
            if(gs.deck[i].suit == before[j].suit && gs.deck[i].rank == before[j].rank){
                found[j]++;
                break;
            }
        }
    }
    printf("TEST 10: Deck still contains the same set of cards after shuffling.\n");
    //every original card was found once
    for(int i = 0; i < gs.deck_size; i++){
        if(!(found[i] != 1)){
            //printf("DEBUG: before[&d] suit = %d, rank = %d, found %d times.\n");
        }
        assert(found[i] == 1);
    }
    printf("TEST 12 PASSED: Every original card was found once.\n");
    
    //No duplicates test
    for(int i = 0; i < gs.deck_size; i++){
        for(int j = i + 1; j < gs.deck_size; j++){
            assert(!(gs.deck[i].suit == gs.deck[j].suit && gs.deck[i].rank == gs.deck[j].rank));
        }
    }
    printf("TEST 13 PASSED: No duplicate cards after shuffling.\n");

    //Test that the deck order is different from the pre-shuffle order
    int same = 0;
    for(int i = 0; i < gs.deck_size; i++){
        if(gs.deck[i].suit == before[i].suit && gs.deck[i].rank == before[i].rank){
            same++;
        }
    }
    assert(gs.deck_size != same);
    printf("TEST 14 PASSED: Deck order is different from pre-shuffled deck.\n");
    printf("test_shuffleDeck: ALL PASSED. \n");

    return 0;
}

#endif