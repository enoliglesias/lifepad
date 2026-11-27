#include "lifepad/format.h"

#include <stddef.h>

typedef struct {
    int starting_life;
    uint8_t min_players;
    uint8_t max_players;
} format_rules_t;

static const format_rules_t k_rules[LP_FORMAT_COUNT] = {
    [LP_FORMAT_STANDARD] = {.starting_life = 20, .min_players = 2, .max_players = 2},
    [LP_FORMAT_COMMANDER] = {.starting_life = 40, .min_players = 2, .max_players = 4},
};

/* The enum's underlying type is implementation-defined, so an unsigned compare also catches negatives. */
static const format_rules_t *rules_of(lp_format_t format)
{
    if ((unsigned)format >= (unsigned)LP_FORMAT_COUNT) {
        return NULL;
    }
    return &k_rules[format];
}

int lp_format_starting_life(lp_format_t format)
{
    const format_rules_t *rules = rules_of(format);
    return rules != NULL ? rules->starting_life : 0;
}

uint8_t lp_format_min_players(lp_format_t format)
{
    const format_rules_t *rules = rules_of(format);
    return rules != NULL ? rules->min_players : 0;
}

uint8_t lp_format_max_players(lp_format_t format)
{
    const format_rules_t *rules = rules_of(format);
    return rules != NULL ? rules->max_players : 0;
}

bool lp_format_new_game(lp_game_t *game, lp_format_t format, uint8_t players)
{
    const format_rules_t *rules = rules_of(format);
    if (rules == NULL || players < rules->min_players || players > rules->max_players) {
        return false;
    }
    return lp_game_init(game, players, rules->starting_life);
}
