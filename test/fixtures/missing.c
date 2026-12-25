/* Refers to a function nothing defines. */
extern int absent(void);
int use(void) { return absent(); }
