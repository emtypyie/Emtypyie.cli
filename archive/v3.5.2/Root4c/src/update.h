#ifndef UPDATE_H
#define UPDATE_H

#include <stdbool.h>

/* Look for a newer release on a background thread. At most one request a day:
 * the answer is cached in ~/.emtypyie/update-check.json, shared with the npm CLI. */
void update_check_start(void);

/* Print the update notice once, if the check has found something by now.
 * Waits up to `wait_ms` for a check that is still running. */
void update_check_notice(int wait_ms);

/* Download and install the latest release, then restart. Returns only when
 * there was nothing to do or something failed. */
bool self_update(void);

/* Delete the previous exe left behind by an update. */
void update_cleanup(void);

#endif
