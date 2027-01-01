#ifndef PROJECT_H
#define PROJECT_H

#include <stdbool.h>

#ifndef CDN_BASE
#define CDN_BASE "https://cdn.emtypyie.in/dev"
#endif

void project_list(void);
void project_info(const char *name);
void project_get(const char *name);
void project_flash(const char *name);
void project_remove(const char *name);
void project_docs(const char *name);
void project_issue(const char *name);

/* Run an installed project. Returns false when the CDN does not know the name. */
bool project_run(const char *name);

/* /<project> --upgrade | -v | rebuild | verify | deps | info */
void project_subcommand(const char *name, const char *subcommand);

#endif
