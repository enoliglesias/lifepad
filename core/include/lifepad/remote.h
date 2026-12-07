/* The Bluetooth LE remote that ends the active player's turn: its status as the UI reads it, and the rule that turns
 * its presses into End turns (see knowledge/domain/remote.md). No Bluetooth code; the host runs the radio. */
#ifndef LIFEPAD_REMOTE_H
#define LIFEPAD_REMOTE_H

#include <stdbool.h>
#include <stdint.h>

/* A remote's name, as it advertises it, with its NUL. */
#define LP_REMOTE_NAME_SIZE 32
/* Remotes listed while searching: what the Remote screen shows above its Cancel button. */
#define LP_REMOTE_FOUND_MAX 3
/* After a press that ends a turn, further presses do nothing for this long, in ms. */
#define LP_REMOTE_GUARD_MS 1000u

typedef enum {
    LP_REMOTE_NONE,      /* nothing paired; Bluetooth off */
    LP_REMOTE_SEARCHING, /* listing the remotes nearby */
    LP_REMOTE_PAIRING,   /* connecting to the remote picked and pairing with it */
    LP_REMOTE_WAITING,   /* paired, not connected: asleep, off or out of range */
    LP_REMOTE_CONNECTED, /* its presses arrive */
    LP_REMOTE_PAUSED,    /* paired, Bluetooth off while Wi-Fi is on */
    LP_REMOTE_FAILED,    /* the last pairing did not work; nothing paired */
} lp_remote_state_t;

typedef struct {
    char name[LP_REMOTE_NAME_SIZE];
    int8_t rssi; /* dBm */
} lp_remote_found_t;

typedef struct {
    lp_remote_state_t state;
    char name[LP_REMOTE_NAME_SIZE]; /* the paired remote, or the one picked while pairing and after a failure */
    int8_t battery;                 /* percent, or -1 when unknown or not connected */
    uint32_t presses;               /* presses since the host started; wraps */
    uint8_t found_count;            /* while searching or pairing, entries of `found` in use */
    lp_remote_found_t found[LP_REMOTE_FOUND_MAX]; /* in the order first seen; an entry keeps its place */
} lp_remote_status_t;

/* Turns the status's press counter into End turns. Start it with lp_remote_tracker_init. */
typedef struct {
    uint32_t presses;     /* the counter last seen, valid while `seen` */
    uint32_t accepted_ms; /* when the last End turn was given, valid while `accepted` */
    bool seen;
    bool accepted;
} lp_remote_tracker_t;

/* Starts `tracker` with nothing seen: the first counter lp_remote_take gets counts as already seen. Does nothing for
 * NULL. */
void lp_remote_tracker_init(lp_remote_tracker_t *tracker);

/* Takes `presses` as seen and returns true when it moved since the last call and no End turn was given in the
 * LP_REMOTE_GUARD_MS before `now_ms` (a millisecond clock that may wrap): one End turn, however many presses
 * arrived. False for a NULL `tracker`. */
bool lp_remote_take(lp_remote_tracker_t *tracker, uint32_t presses, uint32_t now_ms);

#endif
