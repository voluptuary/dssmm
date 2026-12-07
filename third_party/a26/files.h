#ifndef VCSFILES_H
#define VCSFILES_H

int
loadCart( char *name);

/* Restore power-on bank layout after a restart; cart contents are unchanged. */
void restoreCartBank(void);

#endif
