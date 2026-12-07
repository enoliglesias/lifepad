#include <stdio.h>
#include <stdlib.h>

#include "lifepad/remote.h"

/* assert() is compiled out in Release builds, so tests use their own check. */
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                             \
        }                                                                        \
    } while (0)

static lp_remote_tracker_t started(void)
{
    lp_remote_tracker_t tracker;
    lp_remote_tracker_init(&tracker);
    return tracker;
}

static void the_first_counter_is_already_seen(void)
{
    lp_remote_tracker_t tracker = started();
    CHECK(!lp_remote_take(&tracker, 7, 5000));
    CHECK(!lp_remote_take(&tracker, 7, 9000));
    CHECK(lp_remote_take(&tracker, 8, 9100));
}

static void a_zero_first_counter_is_seen_too(void)
{
    lp_remote_tracker_t tracker = started();
    CHECK(!lp_remote_take(&tracker, 0, 0));
    CHECK(lp_remote_take(&tracker, 1, 10));
}

static void a_press_ends_one_turn(void)
{
    lp_remote_tracker_t tracker = started();
    CHECK(!lp_remote_take(&tracker, 0, 1000));
    CHECK(lp_remote_take(&tracker, 1, 1100));
    CHECK(!lp_remote_take(&tracker, 1, 1200));
    CHECK(!lp_remote_take(&tracker, 1, 9000));
}

static void several_presses_between_calls_end_one_turn(void)
{
    lp_remote_tracker_t tracker = started();
    CHECK(!lp_remote_take(&tracker, 0, 0));
    CHECK(lp_remote_take(&tracker, 4, 100));
    CHECK(!lp_remote_take(&tracker, 4, 200));
}

static void presses_within_the_guard_are_dropped(void)
{
    lp_remote_tracker_t tracker = started();
    CHECK(!lp_remote_take(&tracker, 0, 0));
    CHECK(lp_remote_take(&tracker, 1, 1000));
    CHECK(!lp_remote_take(&tracker, 2, 1000 + LP_REMOTE_GUARD_MS - 1));
    /* The dropped press is seen, so it does not act once the guard is over. */
    CHECK(!lp_remote_take(&tracker, 2, 1000 + LP_REMOTE_GUARD_MS + 500));
    CHECK(lp_remote_take(&tracker, 3, 1000 + LP_REMOTE_GUARD_MS + 600));
}

static void the_guard_ends_at_its_length(void)
{
    lp_remote_tracker_t tracker = started();
    CHECK(!lp_remote_take(&tracker, 0, 0));
    CHECK(lp_remote_take(&tracker, 1, 500));
    CHECK(lp_remote_take(&tracker, 2, 500 + LP_REMOTE_GUARD_MS));
}

static void a_dropped_press_does_not_extend_the_guard(void)
{
    lp_remote_tracker_t tracker = started();
    CHECK(!lp_remote_take(&tracker, 0, 0));
    CHECK(lp_remote_take(&tracker, 1, 1000));
    CHECK(!lp_remote_take(&tracker, 2, 1900));
    CHECK(lp_remote_take(&tracker, 3, 2000));
}

static void the_first_press_has_no_guard(void)
{
    lp_remote_tracker_t tracker = started();
    CHECK(!lp_remote_take(&tracker, 0, 0));
    CHECK(lp_remote_take(&tracker, 1, 0));
}

static void the_counter_may_wrap(void)
{
    lp_remote_tracker_t tracker = started();
    CHECK(!lp_remote_take(&tracker, UINT32_MAX, 0));
    CHECK(lp_remote_take(&tracker, 0, 100));
    CHECK(!lp_remote_take(&tracker, 0, 5000));
}

static void the_clock_may_wrap(void)
{
    lp_remote_tracker_t tracker = started();
    CHECK(!lp_remote_take(&tracker, 0, UINT32_MAX - 2000));
    CHECK(lp_remote_take(&tracker, 1, UINT32_MAX - 100));
    CHECK(!lp_remote_take(&tracker, 2, 100));
    CHECK(lp_remote_take(&tracker, 3, LP_REMOTE_GUARD_MS));
}

static void null_takes_nothing(void)
{
    lp_remote_tracker_init(NULL);
    CHECK(!lp_remote_take(NULL, 1, 1000));
}

int main(void)
{
    the_first_counter_is_already_seen();
    a_zero_first_counter_is_seen_too();
    a_press_ends_one_turn();
    several_presses_between_calls_end_one_turn();
    presses_within_the_guard_are_dropped();
    the_guard_ends_at_its_length();
    a_dropped_press_does_not_extend_the_guard();
    the_first_press_has_no_guard();
    the_counter_may_wrap();
    the_clock_may_wrap();
    null_takes_nothing();
    printf("remote: all tests passed\n");
    return 0;
}
