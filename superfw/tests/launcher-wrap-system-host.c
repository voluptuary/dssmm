#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>

static uint8_t wrap_list_mode;

#include WRAP_HELPERS_FILE

static void expect(bool condition, const char *message)
{
	if(!condition)
	{
		fprintf(stderr, "FAIL: %s\n", message);
		exit(1);
	}
}

int main(void)
{
	wrap_list_mode = 0;
	expect(!wrap_enabled_for("/GAMES"), "Off stays disabled outside SYSTEM");

	wrap_list_mode = 1;
	expect(wrap_enabled_for("/SYSTEM"), "On stays enabled at SYSTEM root");
	expect(wrap_enabled_for("/SYSTEM/SAVER"), "On stays enabled in SYSTEM");

	wrap_list_mode = 2;
	expect(wrap_enabled_for("/GAMES"), "On, Not SYSTEM wraps outside SYSTEM");
	expect(wrap_enabled_for(NULL), "pathless NOR/Recents is not SYSTEM browsing");
	expect(!wrap_enabled_for("/SYSTEM"), "SYSTEM root does not wrap");
	expect(!wrap_enabled_for("/system/saver"), "SYSTEM subdirectories do not wrap");
	expect(wrap_enabled_for("/SYSTEMATIC"), "SYSTEM-like sibling path still wraps");

	puts("Wrap around SYSTEM scope scenarios passed.");
	return 0;
}
