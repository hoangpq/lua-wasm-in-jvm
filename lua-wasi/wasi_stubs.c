#include <stdio.h>

FILE *tmpfile(void) { return NULL; }
int system(const char *cmd) { (void)cmd; return -1; }
char *tmpnam(char *s) { (void)s; return NULL; }
