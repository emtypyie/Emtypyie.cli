#ifndef SHELL_H
#define SHELL_H

/* Interactive shell. When stdin is not a terminal (the GUI wrapper), reads one
 * command per line and prints __EMT_READY__ whenever it is ready for the next. */
void shell_run(void);

#endif
