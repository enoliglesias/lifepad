#include "lifepad/records.h"

#include <stddef.h>
#include <string.h>

#define FNV_OFFSET 2166136261u
#define FNV_PRIME 16777619u
#define SECONDS_PER_DAY 86400u
/* 1970-01-01 was a Thursday: weekday 3 with Monday as 0. */
#define EPOCH_WEEKDAY 3u

/* The blob is raw struct bytes: any layout change must bump LP_RECORDS_VERSION, and these asserts make such a
 * change fail to build until the expected size is updated along with the version. */
_Static_assert(sizeof(lp_records_save_t) == 3056,
               "lp_records_save_t layout changed: bump LP_RECORDS_VERSION and update this size");
_Static_assert(offsetof(lp_records_save_t, checksum) + sizeof(uint32_t) == sizeof(lp_records_save_t),
               "the checksum must be the last bytes of lp_records_save_t");
_Static_assert(LP_RECORDS_NAMES >= LP_MAX_PLAYERS, "every player of a game needs an entry");
_Static_assert(LP_RECORDS_NAMES < LP_RECORDS_NONE, "entry indexes must not reach LP_RECORDS_NONE");

static uint32_t fnv1a(const void *data, size_t size)
{
    const unsigned char *bytes = data;
    uint32_t hash = FNV_OFFSET;
    for (size_t i = 0; i < size; i++) {
        hash = (hash ^ bytes[i]) * FNV_PRIME;
    }
    return hash;
}

static void inc16(uint16_t *value)
{
    if (*value < UINT16_MAX) {
        (*value)++;
    }
}

static void add32(uint32_t *value, uint32_t amount)
{
    *value = amount > UINT32_MAX - *value ? UINT32_MAX : *value + amount;
}

static bool is_single(lp_record_kind_t kind)
{
    return kind != LP_RECORD_MATCH;
}

void lp_records_clear(lp_records_t *records)
{
    if (records != NULL) {
        memset(records, 0, sizeof *records);
    }
}

uint32_t lp_records_game_key(const lp_stats_t *stats)
{
    if (stats == NULL) {
        return 0;
    }
    lp_stats_t blanked = *stats;
    blanked.winner = 0;
    /* Up to the end of the names: the struct's trailing padding is not kept by copies. */
    return fnv1a(&blanked, offsetof(lp_stats_t, names) + sizeof blanked.names);
}

bool lp_records_game(lp_record_game_t *out, const lp_stats_t *stats, const lp_game_t *game, lp_format_t format,
                     const lp_match_t *match, uint32_t time)
{
    if (out == NULL || stats == NULL || game == NULL || match == NULL) {
        return false;
    }
    const uint8_t players = lp_game_players(game);
    if (!stats->ended || stats->winner >= players || players > LP_MAX_PLAYERS) {
        return false;
    }
    const bool in_match = lp_match_on(match);
    const uint8_t match_winner = lp_match_winner(match);
    if (in_match && match_winner == LP_NO_PLAYER) {
        return false;
    }
    for (uint8_t p = 0; p < players; p++) {
        if (!lp_settings_is_stored_name(lp_stats_name(stats, p))) {
            return false;
        }
    }
    lp_record_game_t g;
    memset(&g, 0, sizeof g);
    g.kind = in_match ? LP_RECORD_MATCH : format == LP_FORMAT_STANDARD ? LP_RECORD_STANDARD : LP_RECORD_COMMANDER;
    g.players = players;
    g.winner = in_match ? match_winner : stats->winner;
    g.first = in_match ? LP_NO_PLAYER : game->first;
    g.game_ms = in_match ? 0 : stats->game_ms;
    g.time = time;
    g.key = lp_records_game_key(stats);
    for (uint8_t p = 0; p < players; p++) {
        /* Checked above: a stored name fits LP_NAME_SIZE with its NUL. */
        memcpy(g.names[p], lp_stats_name(stats, p), strlen(lp_stats_name(stats, p)) + 1);
        if (!in_match) {
            g.out[p] = stats->out_reason[p] < LP_OUT_COUNT ? stats->out_reason[p] : LP_OUT_NONE;
            g.turn_ms[p] = lp_stats_turn_ms(stats, game, p);
            g.turns[p] = lp_stats_turns(stats, game, p);
        }
    }
    *out = g;
    return true;
}

uint8_t lp_records_find(const lp_records_t *records, const char *name)
{
    if (records == NULL || name == NULL || name[0] == '\0') {
        return LP_RECORDS_NONE;
    }
    for (uint8_t i = 0; i < LP_RECORDS_NAMES; i++) {
        if (strncmp(records->entries[i].name, name, LP_NAME_SIZE) == 0) {
            return i;
        }
    }
    return LP_RECORDS_NONE;
}

static bool game_is_valid(const lp_record_game_t *game)
{
    if ((unsigned)game->kind >= LP_RECORD_KIND_COUNT || game->players == 0 || game->players > LP_MAX_PLAYERS ||
        game->winner >= game->players) {
        return false;
    }
    for (uint8_t p = 0; p < game->players; p++) {
        if (game->out[p] >= LP_OUT_COUNT || !lp_settings_is_stored_name(game->names[p])) {
            return false;
        }
    }
    return true;
}

/* Frees `entry` for a new name, and the games lost to the old one with it. */
static void reuse_entry(lp_records_t *records, uint8_t entry, const char *name)
{
    memset(&records->entries[entry], 0, sizeof records->entries[entry]);
    memcpy(records->entries[entry].name, name, strlen(name) + 1);
    for (uint8_t i = 0; i < LP_RECORDS_NAMES; i++) {
        records->entries[i].beaten_by[entry] = 0;
    }
}

static bool is_saved(const lp_settings_t *settings, const char *name)
{
    for (uint8_t slot = 0; settings != NULL && slot < LP_NAME_SLOTS; slot++) {
        if (strncmp(lp_settings_name(settings, slot), name, LP_NAME_SIZE) == 0) {
            return true;
        }
    }
    return false;
}

/* An entry for a name not in the records: a free one, or the one counted longest ago among those not in use,
 * names no longer saved first, since their cards are hidden anyway. */
static uint8_t pick_entry(const lp_records_t *records, const bool in_use[LP_RECORDS_NAMES], const lp_settings_t *settings)
{
    uint8_t best = LP_RECORDS_NONE;
    bool best_saved = true;
    for (uint8_t i = 0; i < LP_RECORDS_NAMES; i++) {
        if (in_use[i]) {
            continue;
        }
        const lp_record_t *rec = &records->entries[i];
        if (rec->name[0] == '\0') {
            return i;
        }
        const bool saved = is_saved(settings, rec->name);
        if (best == LP_RECORDS_NONE || (best_saved && !saved) ||
            (saved == best_saved && rec->last_game < records->entries[best].last_game)) {
            best = i;
            best_saved = saved;
        }
    }
    return best;
}

/* The entry of each seat with a name (LP_RECORDS_NONE for "Player N"), seats with the same name sharing one. */
static void assign_entries(lp_records_t *records, const lp_record_game_t *game, const lp_settings_t *settings,
                           uint8_t seat_entry[LP_MAX_PLAYERS])
{
    bool in_use[LP_RECORDS_NAMES] = {false};
    for (uint8_t p = 0; p < game->players; p++) {
        seat_entry[p] = lp_records_find(records, game->names[p]);
        if (seat_entry[p] != LP_RECORDS_NONE) {
            in_use[seat_entry[p]] = true;
        }
    }
    for (uint8_t p = 0; p < game->players; p++) {
        if (seat_entry[p] != LP_RECORDS_NONE || game->names[p][0] == '\0') {
            continue;
        }
        /* An earlier seat with the same name already made its entry. */
        seat_entry[p] = lp_records_find(records, game->names[p]);
        if (seat_entry[p] == LP_RECORDS_NONE) {
            seat_entry[p] = pick_entry(records, in_use, settings);
            reuse_entry(records, seat_entry[p], game->names[p]);
            in_use[seat_entry[p]] = true;
        }
    }
}

static bool named_seat(const lp_record_game_t *game)
{
    for (uint8_t p = 0; p < game->players; p++) {
        if (game->names[p][0] != '\0') {
            return true;
        }
    }
    return false;
}

static void count_player(lp_records_t *records, const lp_record_game_t *game, uint8_t seat, uint8_t entry,
                         uint8_t winner_entry)
{
    lp_record_t *rec = &records->entries[entry];
    const bool won = entry == winner_entry;
    inc16(&rec->played[game->kind]);
    rec->last_game = records->games;
    if (won) {
        inc16(&rec->won[game->kind]);
        rec->streak = rec->streak > 0 ? (int16_t)(rec->streak < INT16_MAX ? rec->streak + 1 : INT16_MAX) : 1;
    } else {
        rec->streak = rec->streak < 0 ? (int16_t)(rec->streak > INT16_MIN ? rec->streak - 1 : INT16_MIN) : -1;
        if (winner_entry != LP_RECORDS_NONE) {
            inc16(&rec->beaten_by[winner_entry]);
        }
    }
    if (!is_single(game->kind)) {
        return;
    }
    if (!won) {
        inc16(&rec->out[game->out[seat]]);
    }
    add32(&rec->turn_ms, game->turn_ms[seat]);
    add32(&rec->turns, game->turns[seat]);
    if (game->game_ms > rec->longest_game_ms) {
        rec->longest_game_ms = game->game_ms;
    }
}

bool lp_records_counts(const lp_record_game_t *game)
{
    return game != NULL && game_is_valid(game) && named_seat(game);
}

bool lp_records_add(lp_records_t *records, const lp_record_game_t *game, const lp_settings_t *settings)
{
    if (records == NULL || !lp_records_counts(game)) {
        return false;
    }
    uint8_t seat_entry[LP_MAX_PLAYERS];
    assign_entries(records, game, settings, seat_entry);
    add32(&records->games, 1);
    const uint8_t winner_entry = seat_entry[game->winner];
    bool counted[LP_RECORDS_NAMES] = {false};
    for (uint8_t p = 0; p < game->players; p++) {
        const uint8_t e = seat_entry[p];
        if (e != LP_RECORDS_NONE && !counted[e]) {
            counted[e] = true;
            count_player(records, game, p, e, winner_entry);
        }
    }

    inc16(&records->kind_games[game->kind]);
    if (is_single(game->kind)) {
        add32(&records->game_ms, game->game_ms);
        if (game->game_ms > records->longest_game_ms) {
            records->longest_game_ms = game->game_ms;
        }
        if (game->first == game->winner) {
            inc16(&records->first_won);
        }
    }
    records->last_time = game->time;
    records->last_key = game->key;
    records->last_kind = (uint8_t)game->kind;
    memcpy(records->last_winner, game->names[game->winner], sizeof records->last_winner);
    return true;
}

uint32_t lp_record_played(const lp_record_t *record)
{
    uint32_t sum = 0;
    for (int k = 0; record != NULL && k < LP_RECORD_KIND_COUNT; k++) {
        sum += record->played[k];
    }
    return sum;
}

uint32_t lp_record_won(const lp_record_t *record)
{
    uint32_t sum = 0;
    for (int k = 0; record != NULL && k < LP_RECORD_KIND_COUNT; k++) {
        sum += record->won[k];
    }
    return sum;
}

uint32_t lp_record_average_turn_ms(const lp_record_t *record)
{
    return record == NULL || record->turns == 0 ? 0 : record->turn_ms / record->turns;
}

uint8_t lp_records_nemesis(const lp_records_t *records, uint8_t entry, uint16_t *count)
{
    uint8_t best = LP_RECORDS_NONE;
    uint16_t most = 0;
    if (records != NULL && entry < LP_RECORDS_NAMES) {
        for (uint8_t i = 0; i < LP_RECORDS_NAMES; i++) {
            const uint16_t lost = records->entries[entry].beaten_by[i];
            if (lost > most && records->entries[i].name[0] != '\0') {
                most = lost;
                best = i;
            }
        }
    }
    if (count != NULL) {
        *count = most;
    }
    return best;
}

/* Whether entry `a` ranks above entry `b`: more wins, then the higher win rate. Equal ranks keep slot order. */
static bool ranks_above(const lp_records_t *records, uint8_t a, uint8_t b)
{
    const uint64_t won_a = lp_record_won(&records->entries[a]);
    const uint64_t won_b = lp_record_won(&records->entries[b]);
    if (won_a != won_b) {
        return won_a > won_b;
    }
    return won_a * lp_record_played(&records->entries[b]) > won_b * lp_record_played(&records->entries[a]);
}

uint8_t lp_records_rank(const lp_records_t *records, const lp_settings_t *settings, uint8_t order[LP_NAME_SLOTS])
{
    if (records == NULL || settings == NULL || order == NULL) {
        return 0;
    }
    uint8_t count = 0;
    for (uint8_t slot = 0; slot < LP_NAME_SLOTS; slot++) {
        const uint8_t e = lp_records_find(records, lp_settings_name(settings, slot));
        if (e == LP_RECORDS_NONE || lp_record_played(&records->entries[e]) == 0 || memchr(order, e, count) != NULL) {
            continue;
        }
        /* Insertion sort, stable, so equal ranks stay in slot order. */
        uint8_t at = count;
        while (at > 0 && ranks_above(records, e, order[at - 1])) {
            order[at] = order[at - 1];
            at--;
        }
        order[at] = e;
        count++;
    }
    return count;
}

bool lp_records_date(uint32_t seconds, lp_date_t *date)
{
    if (seconds == 0 || date == NULL) {
        return false;
    }
    /* Howard Hinnant's civil_from_days, for days since 1970-01-01 (never negative here). */
    const uint32_t days = seconds / SECONDS_PER_DAY;
    const uint32_t z = days + 719468u;
    const uint32_t era = z / 146097u;
    const uint32_t doe = z - era * 146097u;
    const uint32_t yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
    const uint32_t doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
    const uint32_t mp = (5u * doy + 2u) / 153u;
    const uint32_t day = doy - (153u * mp + 2u) / 5u + 1u;
    const uint32_t month = mp < 10u ? mp + 3u : mp - 9u;
    *date = (lp_date_t){
        .year = (uint16_t)(yoe + era * 400u + (month <= 2u)),
        .month = (uint8_t)month,
        .day = (uint8_t)day,
        .weekday = (uint8_t)((days + EPOCH_WEEKDAY) % 7u),
    };
    return true;
}

static bool entry_is_valid(const lp_records_t *records, uint8_t i)
{
    static const lp_record_t k_free = {.streak = 0};
    const lp_record_t *rec = &records->entries[i];
    if (!lp_settings_is_stored_name(rec->name)) {
        return false;
    }
    if (rec->name[0] == '\0') {
        return memcmp(rec, &k_free, sizeof *rec) == 0;
    }
    for (uint8_t j = 0; j < i; j++) {
        if (strncmp(records->entries[j].name, rec->name, LP_NAME_SIZE) == 0) {
            return false;
        }
    }
    for (int k = 0; k < LP_RECORD_KIND_COUNT; k++) {
        if (rec->won[k] > rec->played[k]) {
            return false;
        }
    }
    return true;
}

bool lp_records_is_valid(const lp_records_t *records)
{
    if (records == NULL || records->last_kind >= LP_RECORD_KIND_COUNT ||
        !lp_settings_is_stored_name(records->last_winner)) {
        return false;
    }
    for (uint8_t i = 0; i < LP_RECORDS_NAMES; i++) {
        if (!entry_is_valid(records, i)) {
            return false;
        }
    }
    return true;
}

void lp_records_book_clear(lp_records_book_t *book)
{
    if (book != NULL) {
        memset(book, 0, sizeof *book);
    }
}

bool lp_records_book_count(lp_records_book_t *book, const lp_record_game_t *game, const lp_settings_t *settings)
{
    if (book == NULL || !lp_records_counts(game)) {
        return false;
    }
    book->before_last = book->records;
    lp_records_add(&book->records, game, settings);
    book->can_undo = true;
    return true;
}

bool lp_records_book_delete_last(lp_records_book_t *book)
{
    if (book == NULL || !book->can_undo) {
        return false;
    }
    book->records = book->before_last;
    lp_records_clear(&book->before_last);
    book->can_undo = false;
    return true;
}

bool lp_records_book_fix_winner(lp_records_book_t *book, uint32_t key, const lp_record_game_t *game,
                                bool newly_counts, const lp_settings_t *settings)
{
    if (book == NULL) {
        return false;
    }
    if (book->can_undo && book->records.last_key == key) {
        const uint32_t ended_at = book->records.last_time;
        book->records = book->before_last;
        if (lp_records_counts(game)) {
            lp_record_game_t recount = *game;
            recount.time = ended_at;
            lp_records_add(&book->records, &recount, settings);
        } else {
            lp_records_clear(&book->before_last);
            book->can_undo = false;
        }
        return true;
    }
    return newly_counts && lp_records_book_count(book, game, settings);
}

bool lp_records_book_is_valid(const lp_records_book_t *book)
{
    if (book == NULL) {
        return false;
    }
    /* Read as a byte: a stored bool other than 0 or 1 is not a valid bool. */
    uint8_t undo_byte;
    memcpy(&undo_byte, &book->can_undo, sizeof undo_byte);
    return undo_byte <= 1 && lp_records_is_valid(&book->records) &&
           (undo_byte == 0 || lp_records_is_valid(&book->before_last));
}

uint32_t lp_records_checksum(const lp_records_save_t *save)
{
    return save == NULL ? 0 : fnv1a(save, offsetof(lp_records_save_t, checksum));
}

bool lp_records_pack(lp_records_save_t *save, const lp_records_book_t *book)
{
    if (save == NULL || book == NULL) {
        return false;
    }
    memset(save, 0, sizeof *save);
    save->magic = LP_RECORDS_MAGIC;
    save->version = LP_RECORDS_VERSION;
    save->book = *book;
    save->checksum = lp_records_checksum(save);
    return true;
}

bool lp_records_unpack(const lp_records_save_t *save, lp_records_book_t *book)
{
    if (save == NULL || book == NULL || save->magic != LP_RECORDS_MAGIC || save->version != LP_RECORDS_VERSION ||
        save->checksum != lp_records_checksum(save) || !lp_records_book_is_valid(&save->book)) {
        return false;
    }
    *book = save->book;
    if (!book->can_undo) {
        lp_records_clear(&book->before_last);
    }
    return true;
}
