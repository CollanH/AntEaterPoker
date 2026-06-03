#include "deck.hpp"
#include "poker_types.hpp"
#include <cassert> //for testing
#include <cstdio> //for testing
#include <cstdlib> //for shuffleDeck function
#include <ctime> // for shuffleDeck function
#include <chrono> // for shuffleDeck function (to resolve seeding issue)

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
    auto seed = std::chrono::high_resolution_clock::now().time_since_epoch().count();
    srand((unsigned int)seed);
    for(int i = (gs.deck_size - 1); i >0; --i){
        int j = (int)(rand() / (RAND_MAX / (i + 1) + 1));
        swap(&gs.deck[i], &gs.deck[j]);
    }
}

/*Gives each player their starting cards*/
void DeckManager::dealHoleCards(){
    //reset all players hands -- set hand_size to zero
    for(int i = 0; i < gs.num_players; i++){
        gs.players[i].hand_size = 0;
    }
    //Determine numCards depending on gamemode
    int numCards;
    switch(gs.game_mode){
        case TEXASHOLDEM:
            numCards = 2;
            break;
        case ANTEATER_MODE:
            numCards = 2;
            break;
        case OMAHA:
            numCards = 4;
            break;
        case SEVENSTUD:
            numCards = 3;
            break;
        default:
            numCards = 2;
            break;
    }
    //Deal Cards to each active player
    for(int c = 0; c < numCards; c++){
        for(int p = 0; p < gs.num_players; p++){
            //skip player that folded or has disconnected
            if(gs.players[p].folded == 1 || gs.players[p].connected == 0){
                continue;
            }
            //assign top card of deck to player's hand
            gs.players[p].hand[c] = gs.deck[gs.deck_size - 1];
            //increment player's hand size
            gs.players[p].hand_size++;
            //decrement deck size
            gs.deck_size--;
        }
    }
}
//deals flop/turn/river
void DeckManager::dealCommunityCards(int numCards){
if(gs.game_mode == SEVENSTUD){
    return;
}
if(gs.phase == PREFLOP || gs.phase == SHOWDOWN){
    return;
}
int index;
switch(gs.phase){
    case FLOP:
        index = 0;
        break;
    case TURN:
        index = 3;
        break;
    case RIVER:
        index = 4;
        break;
    default:
        return;
}

//guard against overflow
if(gs.deck_size == 0) return;
if(index + numCards > 5) return;

for(int c = 0; c < numCards; c++){
    gs.community[index + c] = gs.deck[gs.deck_size - 1];
    gs.deck_size--;
}
// advance phase
    switch(gs.phase){
        case FLOP:
            gs.phase = TURN;
            break;
        case TURN:
            gs.phase = RIVER;
            break;
        case RIVER:
            gs.phase = SHOWDOWN;
            break;
        default:
            break;
    }
}

//master wrapper function
void DeckManager::setupDeck(GameMode mode){
    gs.game_mode = mode;
    initDeck(mode);
    shuffleDeck();
    gs.phase = PREFLOP;
}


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
    Card shuffle1[52], shuffle2[52];

    deck.initDeck(TEXASHOLDEM);
    deck.shuffleDeck();
    for(int i = 0; i < gs.deck_size; i++) shuffle1[i] = gs.deck[i];

    deck.initDeck(TEXASHOLDEM);
    deck.shuffleDeck();
    for(int i = 0; i < gs.deck_size; i++) shuffle2[i] = gs.deck[i];

    int same = 0;
    for(int i = 0; i < 52; i++){
        if(shuffle1[i].suit == shuffle2[i].suit &&
           shuffle1[i].rank == shuffle2[i].rank){
            same++;
        }
    }
    printf("DEBUG: %d/52 cards in same position across two back-to-back shuffles\n", same);
    assert(same < 10);
    printf("TEST 1 PASSED: Back-to-back shuffles produce different results.\n");

    // -----------------------------------------------
    // TEST 2: Pocket kings don't appear in first 2 cards more than expected
    // -----------------------------------------------
    int king_of_spades_first = 0;
    int trials = 100;

    for(int t = 0; t < trials; t++){
        deck.initDeck(TEXASHOLDEM);
        deck.shuffleDeck();
        // check if king of spades (suit=0, rank=13) is in top 2 cards
        if((gs.deck[gs.deck_size - 1].rank == 13 && gs.deck[gs.deck_size - 1].suit == SPADES) ||
           (gs.deck[gs.deck_size - 2].rank == 13 && gs.deck[gs.deck_size - 2].suit == SPADES)){
            king_of_spades_first++;
        }
    }
    // in 100 trials, king of spades should appear in top 2 cards roughly 2/52 * 100 = ~4 times
    // allow generous upper bound of 15 to account for randomness
    printf("DEBUG: King of spades in top 2 cards %d/100 times\n", king_of_spades_first);
    assert(king_of_spades_first < 15);
    printf("TEST 2 PASSED: No single card dominates top of deck.\n");

    printf("\ntest_chrono_seed: ALL PASSED\n");
    
    // deck.initDeck(OMAHA);
    // //save a copy of the deck before shuffling
    // Card before[67];
    // for(int i = 0; i < gs.deck_size; i++){
    //     before[i] = gs.deck[i];
    // }
    // //Call Shuffle function
    // deck.shuffleDeck();
    // //Check that deck size remained the same after shuffle
    // assert(gs.deck_size == 52);
    // printf("TEST 9 PASSED: Deck remained unchanged after shuffle.\n");

    // //Test to see that the card type remained the same and was not corrupted
    // int found[52] = {};
    // for(int i = 0; i < gs.deck_size; i++){ // loop for the shuffled deck
    //     for(int j = 0; j < gs.deck_size; j++){ //loop for the pre-shuffled deck
    //         if(gs.deck[i].suit == before[j].suit && gs.deck[i].rank == before[j].rank){
    //             found[j]++;
    //             break;
    //         }
    //     }
    // }
    // printf("TEST 10: Deck still contains the same set of cards after shuffling.\n");
    // //every original card was found once
    // for(int i = 0; i < gs.deck_size; i++){
    //     if(!(found[i] != 1)){
    //         //printf("DEBUG: before[&d] suit = %d, rank = %d, found %d times.\n");
    //     }
    //     assert(found[i] == 1);
    // }
    // printf("TEST 12 PASSED: Every original card was found once.\n");
    
    // //No duplicates test
    // for(int i = 0; i < gs.deck_size; i++){
    //     for(int j = i + 1; j < gs.deck_size; j++){
    //         assert(!(gs.deck[i].suit == gs.deck[j].suit && gs.deck[i].rank == gs.deck[j].rank));
    //     }
    // }
    // printf("TEST 13 PASSED: No duplicate cards after shuffling.\n");

    // //Test that the deck order is different from the pre-shuffle order
    // int same = 0;
    // for(int i = 0; i < gs.deck_size; i++){
    //     if(gs.deck[i].suit == before[i].suit && gs.deck[i].rank == before[i].rank){
    //         same++;
    //     }
    // }
    // assert(gs.deck_size != same);
    // printf("TEST 14 PASSED: Deck order is different from pre-shuffled deck.\n");
    // printf("test_shuffleDeck: ALL PASSED. \n");

    /*----------Hole Cards Testing -------------------*/
    // setup helper: 4 active players in TEXASHOLDEM
    gs.num_players = 4;
    gs.game_mode = TEXASHOLDEM;
    for(int p = 0; p < gs.num_players; p++){
        gs.players[p].connected = 1;
        gs.players[p].folded = 0;
    }

    // -----------------------------------------------
    // TEST 15: Each player receives 2 hole cards (TEXASHOLDEM)
    // -----------------------------------------------
    deck.initDeck(TEXASHOLDEM);
    deck.shuffleDeck();
    deck.dealHoleCards();
    for(int p = 0; p < gs.num_players; p++){
        assert(gs.players[p].hand_size == 2);
    }
    printf("TEST 15 PASSED: Each player received 2 hole cards.\n");

    // -----------------------------------------------
    // TEST 16: Deck size decreased correctly
    // -----------------------------------------------
    deck.initDeck(TEXASHOLDEM);
    deck.shuffleDeck();
    int before_size = gs.deck_size;
    deck.dealHoleCards();
    assert(gs.deck_size == before_size - (2 * gs.num_players));
    printf("TEST 16 PASSED: Deck size decreased correctly.\n");

    // -----------------------------------------------
    // TEST 17: No card dealt to two different players
    // -----------------------------------------------
    deck.initDeck(TEXASHOLDEM);
    deck.shuffleDeck();
    deck.dealHoleCards();
    for(int i = 0; i < gs.num_players; i++){
        for(int ci = 0; ci < gs.players[i].hand_size; ci++){
            for(int j = 0; j < gs.num_players; j++){
                if(i == j) continue;
                for(int cj = 0; cj < gs.players[j].hand_size; cj++){
                    assert(!(gs.players[i].hand[ci].suit == gs.players[j].hand[cj].suit &&
                             gs.players[i].hand[ci].rank == gs.players[j].hand[cj].rank));
                }
            }
        }
    }
    printf("TEST 17 PASSED: No card dealt to two different players.\n");

    // -----------------------------------------------
    // TEST 18: Dealt cards are no longer in the deck
    // -----------------------------------------------
    deck.initDeck(TEXASHOLDEM);
    deck.shuffleDeck();
    deck.dealHoleCards();
    for(int p = 0; p < gs.num_players; p++){
        for(int c = 0; c < gs.players[p].hand_size; c++){
            for(int d = 0; d < gs.deck_size; d++){
                assert(!(gs.players[p].hand[c].suit == gs.deck[d].suit &&
                         gs.players[p].hand[c].rank == gs.deck[d].rank));
            }
        }
    }
    printf("TEST 18 PASSED: Dealt cards are no longer in the deck.\n");

    // -----------------------------------------------
    // TEST 19: Folded players receive no cards
    // -----------------------------------------------
    deck.initDeck(TEXASHOLDEM);
    deck.shuffleDeck();
    gs.players[0].folded = 1;
    deck.dealHoleCards();
    assert(gs.players[0].hand_size == 0);
    gs.players[0].folded = 0; // reset for next test
    printf("TEST 19 PASSED: Folded player received no cards.\n");

    // -----------------------------------------------
    // TEST 20: Disconnected players receive no cards
    // -----------------------------------------------
    deck.initDeck(TEXASHOLDEM);
    deck.shuffleDeck();
    gs.players[0].connected = 0;
    deck.dealHoleCards();
    assert(gs.players[0].hand_size == 0);
    gs.players[0].connected = 1; // reset for next test
    printf("TEST 20 PASSED: Disconnected player received no cards.\n");

    // -----------------------------------------------
    // TEST 21: Dealing twice resets hands correctly
    // -----------------------------------------------
    deck.initDeck(TEXASHOLDEM);
    deck.shuffleDeck();
    deck.dealHoleCards();
    deck.initDeck(TEXASHOLDEM);
    deck.shuffleDeck();
    deck.dealHoleCards();
    for(int p = 0; p < gs.num_players; p++){
        assert(gs.players[p].hand_size == 2); // not 4
    }
    printf("TEST 21 PASSED: Dealing twice resets hands correctly.\n");

    // -----------------------------------------------
    // TEST 22: Correct cards dealt per game mode
    // -----------------------------------------------
    int expected[] = {2, 2, 4, 3}; // TEXASHOLDEM, ANTEATER_MODE, OMAHA, SEVENSTUD
    GameMode modes[] = {TEXASHOLDEM, ANTEATER_MODE, OMAHA, SEVENSTUD};

    for(int m = 0; m < 4; m++){
        gs.game_mode = modes[m];
        deck.initDeck(modes[m]);
        deck.shuffleDeck();
        deck.dealHoleCards();
        for(int p = 0; p < gs.num_players; p++){
            assert(gs.players[p].hand_size == expected[m]);
        }
        printf("TEST 22.%d PASSED: Correct cards dealt for mode %d.\n", m+1, modes[m]);
    }

    printf("test_dealHoleCards: ALL PASSED\n");

    /*------------Community Cards Testing-------------*/

    // setup: 4 active players in TEXASHOLDEM
    gs.num_players = 4;
    gs.game_mode = TEXASHOLDEM;
    for(int p = 0; p < gs.num_players; p++){
        gs.players[p].connected = 1;
        gs.players[p].folded = 0;
    }

    // -----------------------------------------------
    // TEST 23: FLOP deals exactly 3 community cards
    // -----------------------------------------------
    deck.initDeck(TEXASHOLDEM);
    deck.shuffleDeck();
    deck.dealHoleCards();
    gs.phase = FLOP;
    deck.dealCommunityCards(3);
    int count = 0;
    for(int i = 0; i < 5; i++){
        if(gs.community[i].rank != 0) count++;
    }
    assert(count == 3);
    printf("TEST 23 PASSED: FLOP dealt 3 community cards.\n");

    // -----------------------------------------------
    // TEST 24: TURN deals exactly 1 community card
    // -----------------------------------------------
    deck.dealCommunityCards(1);
    count = 0;
    for(int i = 0; i < 5; i++){
        if(gs.community[i].rank != 0) count++;
    }
    assert(count == 4);
    printf("TEST 24 PASSED: TURN dealt 1 community card.\n");

    // -----------------------------------------------
    // TEST 25: RIVER deals exactly 1 community card
    // -----------------------------------------------
    deck.dealCommunityCards(1);
    count = 0;
    for(int i = 0; i < 5; i++){
        if(gs.community[i].rank != 0) count++;
    }
    assert(count == 5);
    printf("TEST 25 PASSED: RIVER dealt 1 community card.\n");

    // -----------------------------------------------
    // TEST 26: Phase advances correctly FLOP->TURN->RIVER->SHOWDOWN
    // -----------------------------------------------
    deck.initDeck(TEXASHOLDEM);
    deck.shuffleDeck();
    deck.dealHoleCards();
    gs.phase = FLOP;
    deck.dealCommunityCards(3);
    assert(gs.phase == TURN);
    deck.dealCommunityCards(1);
    assert(gs.phase == RIVER);
    deck.dealCommunityCards(1);
    assert(gs.phase == SHOWDOWN);
    printf("TEST 26 PASSED: Phase advances correctly.\n");

    // -----------------------------------------------
    // TEST 27: Community cards not in deck after dealing
    // -----------------------------------------------
    deck.initDeck(TEXASHOLDEM);
    deck.shuffleDeck();
    deck.dealHoleCards();
    gs.phase = FLOP;
    deck.dealCommunityCards(3);
    for(int i = 0; i < 3; i++){
        for(int d = 0; d < gs.deck_size; d++){
            assert(!(gs.community[i].suit == gs.deck[d].suit &&
                     gs.community[i].rank == gs.deck[d].rank));
        }
    }
    printf("TEST 28 PASSED: Community cards removed from deck.\n");

    // -----------------------------------------------
    // TEST 29: Community cards not in any player hand
    // -----------------------------------------------
    for(int i = 0; i < 3; i++){
        for(int p = 0; p < gs.num_players; p++){
            for(int c = 0; c < gs.players[p].hand_size; c++){
                assert(!(gs.community[i].suit == gs.players[p].hand[c].suit &&
                         gs.community[i].rank == gs.players[p].hand[c].rank));
            }
        }
    }
    printf("TEST 29 PASSED: Community cards not in any player hand.\n");

    // -----------------------------------------------
    // TEST 30: Deck size decreased correctly after full board
    // -----------------------------------------------
    deck.initDeck(TEXASHOLDEM);
    deck.shuffleDeck();
    deck.dealHoleCards();
    int after_hole = gs.deck_size;
    gs.phase = FLOP;
    deck.dealCommunityCards(3);
    deck.dealCommunityCards(1);
    deck.dealCommunityCards(1);
    assert(gs.deck_size == after_hole - 5);
    printf("TEST 30 PASSED: Deck size decreased correctly after full board.\n");

    // -----------------------------------------------
    // TEST 31: PREFLOP phase returns early, no cards dealt
    // -----------------------------------------------
    deck.initDeck(TEXASHOLDEM);
    deck.shuffleDeck();
    gs.phase = PREFLOP;
    int size_before = gs.deck_size;
    deck.dealCommunityCards(3);
    assert(gs.deck_size == size_before);
    printf("TEST 31 PASSED: PREFLOP phase dealt no community cards.\n");

    // -----------------------------------------------
    // TEST 32: SHOWDOWN phase returns early, no cards dealt
    // -----------------------------------------------
    deck.initDeck(TEXASHOLDEM);
    deck.shuffleDeck();
    gs.phase = SHOWDOWN;
    size_before = gs.deck_size;
    deck.dealCommunityCards(3);
    assert(gs.deck_size == size_before);
    printf("TEST 32 PASSED: SHOWDOWN phase dealt no community cards.\n");

    // -----------------------------------------------
    // TEST 33: SEVENSTUD returns early, no community cards dealt
    // -----------------------------------------------
    deck.initDeck(SEVENSTUD);
    deck.shuffleDeck();
    gs.game_mode = SEVENSTUD;
    gs.phase = FLOP;
    size_before = gs.deck_size;
    deck.dealCommunityCards(3);
    assert(gs.deck_size == size_before);
    gs.game_mode = TEXASHOLDEM; // reset
    printf("TEST 33 PASSED: SEVENSTUD dealt no community cards.\n");

    printf("test_dealCommunityCards: ALL PASSED\n");

    /*-----------setup deck test---------------*/

    // setup: 4 active players
    gs.num_players = 4;
    for(int p = 0; p < gs.num_players; p++){
        gs.players[p].connected = 1;
        gs.players[p].folded = 0;
    }

    // -----------------------------------------------
    // TEST 34: game_mode is set correctly
    // -----------------------------------------------
    deck.setupDeck(TEXASHOLDEM);
    assert(gs.game_mode == TEXASHOLDEM);
    printf("TEST 34 PASSED: game_mode set correctly.\n");

    // -----------------------------------------------
    // TEST 35: deck size is correct after setupDeck
    // -----------------------------------------------
    deck.setupDeck(TEXASHOLDEM);
    assert(gs.deck_size == 52);
    printf("TEST 35 PASSED: deck size is 52 for TEXASHOLDEM.\n");

    // -----------------------------------------------
    // TEST 36: deck is shuffled (not in sorted order)
    // -----------------------------------------------
    // init without shuffle to get sorted order
    GameState sorted_gs = {};
    DeckManager sorted_deck(sorted_gs);
    sorted_deck.initDeck(TEXASHOLDEM);

    deck.setupDeck(TEXASHOLDEM);
    for(int i = 0; i < gs.deck_size; i++){
        if(gs.deck[i].suit == sorted_gs.deck[i].suit &&
           gs.deck[i].rank == sorted_gs.deck[i].rank){
            same++;
        }
    }
    assert(same != gs.deck_size);
    printf("TEST 36 PASSED: deck is shuffled.\n");

    // -----------------------------------------------
    // TEST 37: phase is set to PREFLOP
    // -----------------------------------------------
    deck.setupDeck(TEXASHOLDEM);
    assert(gs.phase == PREFLOP);
    printf("TEST 37 PASSED: phase set to PREFLOP.\n");

    // -----------------------------------------------
    // TEST 38: ANTEATER_MODE deck size is 67
    // -----------------------------------------------
    deck.setupDeck(ANTEATER_MODE);
    assert(gs.deck_size == 67);
    assert(gs.game_mode == ANTEATER_MODE);
    printf("TEST 38 PASSED: ANTEATER_MODE deck size is 67.\n");

    // -----------------------------------------------
    // TEST 39: calling setupDeck twice resets cleanly
    // -----------------------------------------------
    deck.setupDeck(TEXASHOLDEM);
    deck.setupDeck(TEXASHOLDEM);
    assert(gs.deck_size == 52);
    assert(gs.phase == PREFLOP);
    printf("TEST 39 PASSED: setupDeck resets cleanly on second call.\n");

    // -----------------------------------------------
    // TEST 40: full round works after setupDeck
    // -----------------------------------------------
    deck.setupDeck(TEXASHOLDEM);
    deck.dealHoleCards();
    gs.phase = FLOP;
    deck.dealCommunityCards(3);
    deck.dealCommunityCards(1);
    deck.dealCommunityCards(1);
    assert(gs.deck_size == 52 - (gs.num_players * 2) - 5);
    assert(gs.phase == SHOWDOWN);
    printf("TEST 40 PASSED: full round completed successfully.\n");

    printf("test_setupDeck: ALL PASSED\n");
    return 0;
}

#endif