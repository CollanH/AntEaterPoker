#ifndef BOT_H
#define BOT_H

#include "poker_types.hpp"
#include "game.h"

typedef enum {
    BOT_ZOTTY,    //The Chaos: completely random, folds and bluffs unpredictably
    BOT_ANITA,    //The Strategist: evaluates hand strength, folds weak, raises strong
    BOT_ALDRICH,  //The Expert: strategic bluffing on weak hands, heavy raises on strong
    BOT_ANTSY     //The Gambler: always raises all-in regardless of hand strength
} BotProfile;

typedef enum {
    BOT_ACTION_FOLD,
    BOT_ACTION_CHECK,
    BOT_ACTION_CALL,
    BOT_ACTION_RAISE
} BotActionType;

typedef struct
{
    BotActionType type;
    int           amount;
} BotAction;

//called by the server game loop when current_seat belongs to a bot
//callAmount: points needed to stay in the hand (0 = free check)
BotAction BotDecide(BotProfile profile, const GameState *gs, int seat, int callAmount);

//Monte Carlo win-rate estimate for seat over nTrials random run-outs (0.0–1.0)
double monteCarloWinRate(const GameState *gs, int seat, int nTrials);

#endif // BOT_H
