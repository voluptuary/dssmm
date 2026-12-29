#ifndef __CHEATS_H__
#define __CHEATS_H__

#define CHEAT_MAX 16
typedef struct { u8 count, sum_for; u16 sum; u8 code[CHEAT_MAX][4]; u8 stale, pad; u16 first; } cheat_state_t;	//equates.h CHEAT_STATE (72 bytes; io.s reads stale at 68)
typedef struct { const u8 *table, *first; } cheat_list_t;			//a game's cheats in a table

int cheat_table_skip(const u8 *p);
u32 cheat_key(const u8 *rom);
int cheat_game(cheat_list_t *l);
const u8 *cheat_next(const u8 *c);
const char *cheat_name(const cheat_list_t *l, const u8 *c);
int cheat_asks(const u8 *c);
void cheat_clear(void);
int cheat_is_on(const u8 *c, int *value);
int cheat_set(const u8 *c, int on, int value);
void cheat_apply(void);
void cheat_rebuild(void);
void cheat_stale(void);
int cheat_remember(void);
void cheat_restore(void);

#endif
