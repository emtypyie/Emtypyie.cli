#ifndef RUNTIME_H
#define RUNTIME_H

#include <stdbool.h>

/* Install GCC/G++ (w64devkit) under ~/.emtypyie/runtimes. Windows only. */
void runtime_install_compiler(const char *name);

/* Install (or verify) the isolated local Python and put it first on PATH.
 * Windows: Python embeddable package under ~/.emtypyie/runtimes/python.
 * POSIX:   a venv at the same location.
 * Returns true when the local interpreter is ready. */
bool runtime_ensure_python(void);

/* Where the local Python interpreter lives, installed or not. */
const char *runtime_python_exe(void);

#endif
