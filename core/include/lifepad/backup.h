/* The settings backup: the settings and saved names as "key=value" text that later builds still read, whatever
 * the layout of lp_settings_t (see knowledge/domain/backup.md). Plain text with no file code; the host stores it. */
#ifndef LIFEPAD_BACKUP_H
#define LIFEPAD_BACKUP_H

#include <stdbool.h>
#include <stddef.h>

#include "lifepad/settings.h"

/* Bytes that always hold the text of any valid settings, with its NUL. */
#define LP_BACKUP_TEXT_MAX 1024

/* Writes `settings` as text ending with a "# end" line, NUL-terminated, and returns its length without the NUL.
 * Returns 0 (`out` untouched) for NULL arguments, settings that fail lp_settings_is_valid, or a text that does not
 * fit in `size`. */
size_t lp_backup_write(char *out, size_t size, const lp_settings_t *settings);

/* Reads a text written by lp_backup_write, from this build or another: starts from the defaults and applies each
 * line it understands through the settings setters, skipping unknown keys, bad values, lines without '=' and lines
 * of 64 bytes or more (those settings keep their defaults); seat names last, so the order of the lines does not
 * matter. Lines may end in "\n" or "\r\n", and a UTF-8 byte order mark may come first. Lines after "# end" are
 * ignored. Returns true when the result is valid; false (`settings` untouched) for NULL arguments, a text whose first
 * line is not "# Lifepad settings", one without the "# end" line (cut short), or a version this build cannot read
 * (newer, or not a number). */
bool lp_backup_read(const char *text, lp_settings_t *settings);

/* The word the text uses for `color` ("blue", "red", ...), or NULL for a value that is not a color. */
const char *lp_backup_color_key(lp_color_t color);

#endif
