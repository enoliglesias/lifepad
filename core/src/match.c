#include "lifepad/match.h"

#include <stddef.h>
#include <string.h>

static bool is_player(uint8_t player)
{
    return player < LP_MATCH_PLAYERS;
}

static bool is_on(const lp_match_t *match)
{
    return match != NULL && match->on;
}

void lp_match_start(lp_match_t *match, bool on)
{
    if (match == NULL) {
        return;
    }
    memset(match, 0, sizeof *match);
    match->on = on;
}

bool lp_match_on(const lp_match_t *match)
{
    return is_on(match);
}

uint8_t lp_match_wins(const lp_match_t *match, uint8_t player)
{
    return is_on(match) && is_player(player) ? match->wins[player] : 0;
}

uint8_t lp_match_winner(const lp_match_t *match)
{
    if (!is_on(match)) {
        return LP_NO_PLAYER;
    }
    for (uint8_t player = 0; player < LP_MATCH_PLAYERS; player++) {
        if (match->wins[player] >= LP_MATCH_WINS) {
            return player;
        }
    }
    return LP_NO_PLAYER;
}

bool lp_match_record_win(lp_match_t *match, uint8_t winner)
{
    if (!is_on(match) || !is_player(winner) || lp_match_winner(match) != LP_NO_PLAYER) {
        return false;
    }
    match->wins[winner]++;
    return true;
}

bool lp_match_set_wins(lp_match_t *match, uint8_t player, uint8_t wins)
{
    if (!is_on(match) || !is_player(player) || wins >= LP_MATCH_WINS) {
        return false;
    }
    match->wins[player] = wins;
    return true;
}

bool lp_match_move_win(lp_match_t *match, uint8_t from, uint8_t to)
{
    if (!is_on(match) || !is_player(from) || !is_player(to) || from == to || match->wins[from] == 0 ||
        match->wins[to] >= LP_MATCH_WINS) {
        return false;
    }
    match->wins[from]--;
    match->wins[to]++;
    return true;
}

uint8_t lp_match_played(const lp_match_t *match)
{
    if (!is_on(match)) {
        return 0;
    }
    uint8_t played = 0;
    for (uint8_t player = 0; player < LP_MATCH_PLAYERS; player++) {
        played = (uint8_t)(played + match->wins[player]);
    }
    return played;
}

uint8_t lp_match_game(const lp_match_t *match)
{
    if (!is_on(match)) {
        return 0;
    }
    const uint8_t next = (uint8_t)(lp_match_played(match) + 1);
    return next < LP_MATCH_GAMES ? next : LP_MATCH_GAMES;
}

uint8_t lp_match_opponent(uint8_t player)
{
    return is_player(player) ? (uint8_t)(LP_MATCH_PLAYERS - 1 - player) : LP_NO_PLAYER;
}

bool lp_match_is_valid(const lp_match_t *match)
{
    if (match == NULL) {
        return false;
    }
    /* Read the flag as a byte: a corrupted bool would be undefined behavior to use directly. */
    unsigned char on;
    memcpy(&on, &match->on, 1);
    if (on > 1) {
        return false;
    }
    uint8_t winners = 0;
    for (uint8_t player = 0; player < LP_MATCH_PLAYERS; player++) {
        const uint8_t wins = match->wins[player];
        if (wins > LP_MATCH_WINS || (on == 0 && wins != 0)) {
            return false;
        }
        winners = (uint8_t)(winners + (wins == LP_MATCH_WINS));
    }
    return winners <= 1;
}
