#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lifepad/save.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

typedef struct {
    lp_settings_t settings;
    lp_game_t game;
    lp_stats_t stats;
    lp_history_t history;
    lp_match_t match;
    lp_format_t format;
    bool in_game;
} state_t;

static void sample(state_t *st)
{
    memset(st, 0, sizeof *st);
    lp_settings_defaults(&st->settings);
    lp_settings_set_name(&st->settings, 0, "ANA");
    lp_settings_set_seat_name(&st->settings, 2, 0);
    lp_settings_set_hold_step(&st->settings, 10);
    lp_settings_set_crown(&st->settings, LP_CROWN_CORNER);
    lp_format_new_game(&st->game, LP_FORMAT_COMMANDER, 4);
    lp_game_adjust(&st->game, 1, -13);
    lp_game_adjust_commander_damage(&st->game, 3, 0, 7, true);
    lp_stats_reset(&st->stats, &st->game);
    lp_stats_tick(&st->stats, &st->game, 61000);
    lp_stats_end_turn(&st->stats, &st->game);
    lp_history_clear(&st->history);
    lp_history_life(&st->history, &st->game, &st->stats, 2, -4, false);
    lp_history_poison(&st->history, &st->game, &st->stats, 2, 2, false);
    lp_game_end_turn(&st->game);
    lp_match_start(&st->match, false);
    st->format = LP_FORMAT_COMMANDER;
    st->in_game = true;
}

static void a_packed_game_unpacks_unchanged(void)
{
    state_t in;
    sample(&in);
    lp_save_t save;
    CHECK(lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game));

    state_t out;
    memset(&out, 0, sizeof out);
    CHECK(lp_save_unpack(&save, &out.settings, &out.game, &out.stats, &out.history, &out.match,
                         &out.format, &out.in_game));
    CHECK(out.in_game);
    CHECK(out.format == LP_FORMAT_COMMANDER);
    CHECK(lp_game_players(&out.game) == 4);
    CHECK(lp_game_life(&out.game, 1) == 27);
    CHECK(lp_game_life(&out.game, 3) == 33);
    CHECK(lp_game_commander_damage(&out.game, 3, 0) == 7);
    CHECK(lp_game_active(&out.game) == 1);
    CHECK(out.settings.hold_step == 10);
    CHECK(out.settings.crown == LP_CROWN_CORNER);
    CHECK(strcmp(lp_settings_seat_name(&out.settings, 2), "ANA") == 0);
    CHECK(out.stats.game_ms == 61000);
    CHECK(lp_stats_turns(&out.stats, &out.game, 0) == 1);
    CHECK(lp_history_count(&out.history) == 2);
    CHECK(lp_history_entry(&out.history, 1)->life == -4);
    CHECK(lp_history_undo(&out.history, &out.game, &out.stats));
    CHECK(lp_game_poison(&out.game, 2) == 0);
    CHECK(lp_game_life(&out.game, 2) == 36);
}

static void packing_is_repeatable(void)
{
    state_t in;
    sample(&in);
    lp_save_t a;
    lp_save_t b;
    memset(&b, 0xA5, sizeof b);
    CHECK(lp_save_pack(&a, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game));
    CHECK(lp_save_pack(&b, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game));
    CHECK(memcmp(&a, &b, sizeof a) == 0);
}

static void without_a_game_the_game_is_zeroed(void)
{
    state_t in;
    sample(&in);
    in.in_game = false;
    in.game.players = 77;
    lp_save_t save;
    CHECK(lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game));

    state_t out;
    memset(&out, 0xFF, sizeof out);
    CHECK(lp_save_unpack(&save, &out.settings, &out.game, &out.stats, &out.history, &out.match,
                         &out.format, &out.in_game));
    CHECK(!out.in_game);
    CHECK(lp_game_players(&out.game) == 0);
    CHECK(out.stats.game_ms == 0);
    CHECK(lp_history_count(&out.history) == 0);
    CHECK(out.settings.hold_step == 10);
}

static void expect_rejected(const lp_save_t *save)
{
    state_t out;
    memset(&out, 0x5A, sizeof out);
    state_t before = out;
    CHECK(!lp_save_unpack(save, &out.settings, &out.game, &out.stats, &out.history, &out.match,
                          &out.format, &out.in_game));
    CHECK(memcmp(&out, &before, sizeof out) == 0);
}

static void any_flipped_byte_is_rejected(void)
{
    state_t in;
    sample(&in);
    lp_save_t save;
    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game);
    for (size_t i = 0; i < sizeof save; i++) {
        lp_save_t bad = save;
        ((unsigned char *)&bad)[i] ^= 0x10;
        expect_rejected(&bad);
    }
}

static void reseal(lp_save_t *save)
{
    /* Re-packs the (possibly corrupted) contents so only the validation can reject them. */
    lp_save_t copy = *save;
    lp_save_pack(save, &copy.settings, &copy.game, &copy.stats, &copy.history, &copy.match, copy.format, copy.in_game);
}

static void invalid_contents_are_rejected_even_with_a_good_checksum(void)
{
    state_t in;
    sample(&in);
    lp_save_t save;

    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game);
    save.settings.brightness = 0;
    reseal(&save);
    expect_rejected(&save);

    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game);
    save.game.turn = 0;
    reseal(&save);
    expect_rejected(&save);

    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game);
    save.format = LP_FORMAT_COUNT;
    reseal(&save);
    expect_rejected(&save);
}

static void bad_bool_bytes_are_rejected(void)
{
    state_t in;
    sample(&in);
    lp_save_t save;
    const unsigned char two = 2;

    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game);
    memcpy(&save.in_game, &two, 1);
    save.checksum = lp_save_checksum(&save);
    expect_rejected(&save);

    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game);
    memcpy(&save.settings.rules[LP_RULE_POISON], &two, 1);
    save.checksum = lp_save_checksum(&save);
    expect_rejected(&save);

    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game);
    memcpy(&save.stats.ended, &two, 1);
    save.checksum = lp_save_checksum(&save);
    expect_rejected(&save);
}

static void a_game_that_does_not_fit_its_format_is_rejected(void)
{
    state_t in;
    sample(&in);
    lp_save_t save;

    /* Four players are not a Standard game. */
    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, LP_FORMAT_STANDARD, true);
    expect_rejected(&save);

    /* Commander starts at 40, not 20. */
    lp_game_t twenty;
    lp_game_init(&twenty, 4, 20);
    lp_save_pack(&save, &in.settings, &twenty, &in.stats, &in.history, &in.match, LP_FORMAT_COMMANDER, true);
    expect_rejected(&save);

    /* A single player is a valid game but no format allows it. */
    lp_game_t solo;
    lp_game_init(&solo, 1, 40);
    lp_save_pack(&save, &in.settings, &solo, &in.stats, &in.history, &in.match, LP_FORMAT_COMMANDER, true);
    expect_rejected(&save);

    lp_game_t standard;
    lp_format_new_game(&standard, LP_FORMAT_STANDARD, 2);
    lp_history_t empty; /* the sample's log names player 3, who is not in a 2-player game */
    lp_history_clear(&empty);
    lp_save_pack(&save, &in.settings, &standard, &in.stats, &empty, &in.match, LP_FORMAT_STANDARD, true);
    state_t out;
    CHECK(lp_save_unpack(&save, &out.settings, &out.game, &out.stats, &out.history, &out.match,
                         &out.format, &out.in_game));
}

static void invalid_stats_are_rejected(void)
{
    state_t in;
    sample(&in);
    in.stats.winner = 7;
    lp_save_t save;
    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game);
    expect_rejected(&save);
}

static void an_invalid_history_is_rejected(void)
{
    state_t in;
    sample(&in);
    in.history.changes[0].player = 9;
    lp_save_t save;
    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game);
    expect_rejected(&save);
}

static void a_finished_game_keeps_its_names(void)
{
    state_t in;
    sample(&in);
    CHECK(lp_stats_end(&in.stats, &in.game, &in.settings, 2));
    lp_save_t save;
    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game);

    state_t out;
    memset(&out, 0, sizeof out);
    CHECK(lp_save_unpack(&save, &out.settings, &out.game, &out.stats, &out.history, &out.match,
                         &out.format, &out.in_game));
    CHECK(out.stats.ended);
    CHECK(strcmp(lp_stats_name(&out.stats, 2), "ANA") == 0);
    CHECK(strcmp(lp_stats_name(&out.stats, 0), "") == 0);
}

static void a_bad_kept_name_is_rejected(void)
{
    state_t in;
    sample(&in);
    lp_stats_end(&in.stats, &in.game, &in.settings, 2);
    memcpy(in.stats.names[0], "bad", 4);
    lp_save_t save;
    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game);
    expect_rejected(&save);
}

static void wrong_version_is_rejected(void)
{
    state_t in;
    sample(&in);
    lp_save_t save;
    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game);
    save.version = LP_SAVE_VERSION + 1;
    /* A future layout with a matching checksum must still be refused. */
    save.checksum = lp_save_checksum(&save);
    expect_rejected(&save);
}

static void sound_is_saved(void)
{
    state_t in;
    sample(&in);
    in.settings.sound = LP_SOUND_ALL;
    lp_save_t save;
    CHECK(lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game));
    state_t out;
    memset(&out, 0, sizeof out);
    CHECK(lp_save_unpack(&save, &out.settings, &out.game, &out.stats, &out.history, &out.match, &out.format,
                         &out.in_game));
    CHECK(out.settings.sound == LP_SOUND_ALL);
}

/* A version 12 or 13 blob: the same layout, with whatever its padding held where `sound` (version 12 only) and
 * `battery_fitted` now are. */
static void old_version(lp_save_t *save, uint32_t version, unsigned char sound_byte, unsigned char battery_byte,
                        bool in_game)
{
    state_t in;
    sample(&in);
    in.in_game = in_game;
    CHECK(lp_save_pack(save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game));
    save->version = version;
    if (version == 12) {
        save->settings.sound = sound_byte;
    }
    memset(&save->settings.battery_fitted, battery_byte, 1);
    save->checksum = lp_save_checksum(save);
}

static void version_12(lp_save_t *save, unsigned char sound_byte, bool in_game)
{
    old_version(save, 12, sound_byte, sound_byte, in_game);
}

static void a_version_12_save_loads_with_sound_off(void)
{
    const unsigned char bytes[] = {0, 1, 0x5A};
    for (size_t i = 0; i < sizeof bytes; i++) {
        lp_save_t save;
        version_12(&save, bytes[i], true);
        state_t out;
        memset(&out, 0, sizeof out);
        CHECK(lp_save_unpack(&save, &out.settings, &out.game, &out.stats, &out.history, &out.match, &out.format,
                             &out.in_game));
        CHECK(out.settings.sound == LP_SOUND_OFF);
        CHECK(!out.settings.battery_fitted);
        CHECK(out.in_game);
        CHECK(out.settings.hold_step == 10);
        CHECK(strcmp(lp_settings_seat_name(&out.settings, 2), "ANA") == 0);
        CHECK(lp_game_life(&out.game, 1) == 27);
    }
}

static void a_version_12_save_without_a_game_keeps_its_settings(void)
{
    lp_save_t save;
    version_12(&save, 1, false);
    state_t out;
    memset(&out, 0x5A, sizeof out);
    CHECK(lp_save_unpack(&save, &out.settings, &out.game, &out.stats, &out.history, &out.match, &out.format,
                         &out.in_game));
    CHECK(!out.in_game);
    CHECK(out.settings.sound == LP_SOUND_OFF);
    CHECK(out.settings.crown == LP_CROWN_CORNER);
    CHECK(lp_history_count(&out.history) == 0);
}

static void a_version_12_save_is_still_checked(void)
{
    lp_save_t save;
    version_12(&save, 0, true);
    save.settings.brightness = 0;
    save.checksum = lp_save_checksum(&save);
    expect_rejected(&save);

    version_12(&save, 0, true);
    save.checksum ^= 1;
    expect_rejected(&save);
}

/* Only version 12 has its `sound` byte overwritten: in a current blob a bad byte is corruption. */
static void a_current_save_with_a_bad_sound_byte_is_rejected(void)
{
    state_t in;
    sample(&in);
    lp_save_t save;
    CHECK(lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game));
    save.settings.sound = 0x5A;
    save.checksum = lp_save_checksum(&save);
    expect_rejected(&save);
}

static void battery_fitted_is_saved(void)
{
    state_t in;
    sample(&in);
    in.settings.battery_fitted = true;
    lp_save_t save;
    CHECK(lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game));
    state_t out;
    memset(&out, 0, sizeof out);
    CHECK(lp_save_unpack(&save, &out.settings, &out.game, &out.stats, &out.history, &out.match, &out.format,
                         &out.in_game));
    CHECK(out.settings.battery_fitted);
}

/* Version 13 kept `sound` and had padding where `battery_fitted` is: whatever that byte held, it loads off. */
static void a_version_13_save_loads_with_the_battery_off(void)
{
    const unsigned char bytes[] = {0, 1, 0x5A};
    for (size_t i = 0; i < sizeof bytes; i++) {
        lp_save_t save;
        old_version(&save, 13, 0, bytes[i], true);
        save.settings.sound = LP_SOUND_ALL;
        save.checksum = lp_save_checksum(&save);
        state_t out;
        memset(&out, 0, sizeof out);
        CHECK(lp_save_unpack(&save, &out.settings, &out.game, &out.stats, &out.history, &out.match, &out.format,
                             &out.in_game));
        CHECK(!out.settings.battery_fitted);
        CHECK(out.settings.sound == LP_SOUND_ALL);
        CHECK(out.in_game);
        CHECK(lp_game_life(&out.game, 1) == 27);
    }
}

static void a_version_13_save_without_a_game_keeps_its_settings(void)
{
    lp_save_t save;
    old_version(&save, 13, 0, 1, false);
    save.settings.sound = LP_SOUND_ALERTS;
    save.checksum = lp_save_checksum(&save);
    state_t out;
    memset(&out, 0x5A, sizeof out);
    CHECK(lp_save_unpack(&save, &out.settings, &out.game, &out.stats, &out.history, &out.match, &out.format,
                         &out.in_game));
    CHECK(!out.in_game);
    CHECK(!out.settings.battery_fitted);
    CHECK(out.settings.sound == LP_SOUND_ALERTS);
    CHECK(out.settings.crown == LP_CROWN_CORNER);
    CHECK(lp_history_count(&out.history) == 0);
}

static void a_version_13_save_is_still_checked(void)
{
    lp_save_t save;
    old_version(&save, 13, 0, 0, true);
    save.settings.sound = 0x5A;
    save.checksum = lp_save_checksum(&save);
    expect_rejected(&save);
}

/* Only older versions have the byte overwritten: in a current blob a bad byte is corruption. */
static void a_current_save_with_a_bad_battery_byte_is_rejected(void)
{
    state_t in;
    sample(&in);
    lp_save_t save;
    CHECK(lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game));
    memset(&save.settings.battery_fitted, 0x5A, 1);
    save.checksum = lp_save_checksum(&save);
    expect_rejected(&save);
}

static void versions_before_12_are_rejected(void)
{
    lp_save_t save;
    version_12(&save, 0, true);
    save.version = 11;
    save.checksum = lp_save_checksum(&save);
    expect_rejected(&save);
}

static void null_arguments_are_rejected(void)
{
    state_t st;
    sample(&st);
    lp_save_t save;
    CHECK(!lp_save_pack(NULL, &st.settings, &st.game, &st.stats, &st.history, &st.match, st.format, true));
    CHECK(!lp_save_pack(&save, NULL, &st.game, &st.stats, &st.history, &st.match, st.format, true));
    CHECK(!lp_save_pack(&save, &st.settings, NULL, &st.stats, &st.history, &st.match, st.format, true));
    CHECK(!lp_save_pack(&save, &st.settings, &st.game, NULL, &st.history, &st.match, st.format, true));
    CHECK(!lp_save_pack(&save, &st.settings, &st.game, &st.stats, NULL, &st.match, st.format, true));
    CHECK(lp_save_pack(&save, &st.settings, &st.game, &st.stats, &st.history, &st.match, st.format, true));
    CHECK(!lp_save_unpack(NULL, &st.settings, &st.game, &st.stats, &st.history, &st.match, &st.format, &st.in_game));
    CHECK(!lp_save_unpack(&save, NULL, &st.game, &st.stats, &st.history, &st.match, &st.format, &st.in_game));
    CHECK(!lp_save_unpack(&save, &st.settings, NULL, &st.stats, &st.history, &st.match, &st.format, &st.in_game));
    CHECK(!lp_save_unpack(&save, &st.settings, &st.game, NULL, &st.history, &st.match, &st.format, &st.in_game));
    CHECK(!lp_save_unpack(&save, &st.settings, &st.game, &st.stats, NULL, &st.match, &st.format, &st.in_game));
    CHECK(!lp_save_unpack(&save, &st.settings, &st.game, &st.stats, &st.history, &st.match, NULL, &st.in_game));
    CHECK(!lp_save_unpack(&save, &st.settings, &st.game, &st.stats, &st.history, &st.match, &st.format, NULL));
    CHECK(!lp_save_pack(&save, &st.settings, &st.game, &st.stats, &st.history, NULL, st.format, true));
    CHECK(!lp_save_unpack(&save, &st.settings, &st.game, &st.stats, &st.history, NULL, &st.format, &st.in_game));
    CHECK(lp_save_checksum(NULL) == 0);
}

static void a_leave_is_saved_with_its_history(void)
{
    state_t in;
    sample(&in);
    lp_game_toggle_monarch(&in.game, 3);
    CHECK(lp_history_leave(&in.history, &in.game, &in.stats, 3, LP_LEAVE_CONCEDED));
    lp_stats_update_out(&in.stats, &in.game);
    lp_save_t save;
    CHECK(lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game));

    state_t out;
    memset(&out, 0, sizeof out);
    CHECK(lp_save_unpack(&save, &out.settings, &out.game, &out.stats, &out.history, &out.match,
                         &out.format, &out.in_game));
    CHECK(lp_game_left(&out.game, 3) == LP_LEAVE_CONCEDED);
    CHECK(lp_game_monarch(&out.game) == 1);
    CHECK(out.stats.out_reason[3] == LP_OUT_CONCEDED);
    CHECK(lp_history_entry(&out.history, 0)->kind == LP_CHANGE_LEAVE);
    CHECK(lp_history_undo(&out.history, &out.game, &out.stats));
    CHECK(lp_game_left(&out.game, 3) == LP_LEAVE_NONE);
    CHECK(lp_game_monarch(&out.game) == 3);

    save.game.left[1] = LP_LEAVE_COUNT;
    reseal(&save);
    expect_rejected(&save);
}

static void standard_match(state_t *st)
{
    sample(st);
    lp_format_new_game(&st->game, LP_FORMAT_STANDARD, 2);
    lp_stats_reset(&st->stats, &st->game);
    lp_history_clear(&st->history);
    lp_match_start(&st->match, true);
    lp_match_record_win(&st->match, 1);
    st->format = LP_FORMAT_STANDARD;
}

static void a_match_is_saved_with_the_game(void)
{
    state_t in;
    standard_match(&in);
    lp_save_t save;
    CHECK(lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game));

    state_t out;
    memset(&out, 0, sizeof out);
    CHECK(lp_save_unpack(&save, &out.settings, &out.game, &out.stats, &out.history, &out.match, &out.format,
                         &out.in_game));
    CHECK(lp_match_on(&out.match));
    CHECK(lp_match_wins(&out.match, 0) == 0);
    CHECK(lp_match_wins(&out.match, 1) == 1);

    /* Without a game in progress there is no match either. */
    in.in_game = false;
    CHECK(lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game));
    memset(&out, 0xFF, sizeof out);
    CHECK(lp_save_unpack(&save, &out.settings, &out.game, &out.stats, &out.history, &out.match, &out.format,
                         &out.in_game));
    CHECK(!lp_match_on(&out.match));
    CHECK(lp_match_wins(&out.match, 1) == 0);
}

static void a_bad_match_is_rejected(void)
{
    state_t in;
    standard_match(&in);
    lp_save_t save;

    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game);
    save.match.wins[0] = LP_MATCH_WINS + 1;
    reseal(&save);
    expect_rejected(&save);

    const unsigned char two = 2;
    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game);
    memcpy(&save.match.on, &two, 1);
    reseal(&save);
    expect_rejected(&save);

    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, in.in_game);
    save.match.wins[0] = LP_MATCH_WINS;
    save.match.wins[1] = LP_MATCH_WINS;
    reseal(&save);
    expect_rejected(&save);

    lp_match_t off;
    lp_match_start(&off, false);
    off.wins[1] = 1;
    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &off, in.format, in.in_game);
    expect_rejected(&save);

    /* Without a game in progress the match is not read: it comes back cleared. */
    lp_save_pack(&save, &in.settings, &in.game, &in.stats, &in.history, &in.match, in.format, false);
    memcpy(&save.match.on, &two, 1);
    save.match.wins[0] = 0xFF;
    reseal(&save);
    state_t out;
    memset(&out, 0x5A, sizeof out);
    CHECK(lp_save_unpack(&save, &out.settings, &out.game, &out.stats, &out.history, &out.match, &out.format,
                         &out.in_game));
    CHECK(!lp_match_on(&out.match));
    CHECK(lp_match_wins(&out.match, 0) == 0);

    /* A match belongs to Standard 1v1 only. */
    state_t commander;
    sample(&commander);
    lp_match_start(&commander.match, true);
    lp_save_pack(&save, &commander.settings, &commander.game, &commander.stats, &commander.history, &commander.match,
                 commander.format, commander.in_game);
    expect_rejected(&save);
}

int main(void)
{
    a_packed_game_unpacks_unchanged();
    packing_is_repeatable();
    without_a_game_the_game_is_zeroed();
    any_flipped_byte_is_rejected();
    invalid_contents_are_rejected_even_with_a_good_checksum();
    wrong_version_is_rejected();
    invalid_stats_are_rejected();
    an_invalid_history_is_rejected();
    a_finished_game_keeps_its_names();
    a_bad_kept_name_is_rejected();
    bad_bool_bytes_are_rejected();
    a_game_that_does_not_fit_its_format_is_rejected();
    null_arguments_are_rejected();
    a_leave_is_saved_with_its_history();
    a_match_is_saved_with_the_game();
    a_bad_match_is_rejected();
    sound_is_saved();
    a_version_12_save_loads_with_sound_off();
    a_version_12_save_without_a_game_keeps_its_settings();
    a_version_12_save_is_still_checked();
    a_current_save_with_a_bad_sound_byte_is_rejected();
    battery_fitted_is_saved();
    a_version_13_save_loads_with_the_battery_off();
    a_version_13_save_without_a_game_keeps_its_settings();
    a_version_13_save_is_still_checked();
    a_current_save_with_a_bad_battery_byte_is_rejected();
    versions_before_12_are_rejected();
    puts("save tests passed");
    return 0;
}
