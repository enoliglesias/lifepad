#include "lifepad/shots.h"

#include <string.h>

#define NAME_PREFIX "SHOT"
#define NAME_SUFFIX ".BMP"
#define NAME_DIGITS 4u
#define NAME_LEN (sizeof NAME_PREFIX - 1 + NAME_DIGITS + sizeof NAME_SUFFIX - 1)

int lp_shot_number(const char *name)
{
    if (name == NULL || strlen(name) != NAME_LEN || strncmp(name, NAME_PREFIX, sizeof NAME_PREFIX - 1) != 0 ||
        strcmp(name + sizeof NAME_PREFIX - 1 + NAME_DIGITS, NAME_SUFFIX) != 0) {
        return -1;
    }
    int number = 0;
    for (size_t i = sizeof NAME_PREFIX - 1; i < sizeof NAME_PREFIX - 1 + NAME_DIGITS; i++) {
        if (name[i] < '0' || name[i] > '9') {
            return -1;
        }
        number = number * 10 + (name[i] - '0');
    }
    return number;
}

size_t lp_shots_keep(int *numbers, size_t count, size_t max, int number)
{
    if (numbers == NULL || count > max || number < 0) {
        return count;
    }
    size_t at = count;
    while (at > 0 && numbers[at - 1] < number) {
        at--;
    }
    if (at >= max) {
        return count;
    }
    const size_t kept = count < max ? count + 1 : max;
    memmove(numbers + at + 1, numbers + at, (kept - 1 - at) * sizeof numbers[0]);
    numbers[at] = number;
    return kept;
}
