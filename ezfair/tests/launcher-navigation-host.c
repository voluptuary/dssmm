#include <assert.h>
#include <stdio.h>

#include "launcher_navigation.h"

int main(void)
{
	unsigned int offset = 0;
	unsigned int index = LauncherNavigationStepIndex(0, 768, -1, 1);

	assert(index == 767);
	assert(LauncherNavigationShowIndex(index, 768, &offset) == 9);
	assert(offset == 758);
	index = LauncherNavigationStepIndex(index, 768, 1, 1);
	assert(index == 0);
	assert(LauncherNavigationShowIndex(index, 768, &offset) == 0);
	assert(offset == 0);

	assert(LauncherNavigationStepIndex(0, 4, -1, 1) == 3);
	assert(LauncherNavigationStepIndex(3, 4, 1, 1) == 0);
	assert(LauncherNavigationStepIndex(3, 4, 1, 0) == 3);
	assert(LauncherNavigationStepIndex(0, 1, -1, 1) == 0);
	assert(LauncherNavigationStepIndex(0, 0, 1, 1) == 0);

	offset = 400;
	assert(LauncherNavigationShowIndex(408, 403, &offset) == 9);
	assert(offset == 393);
	assert(LauncherNavigationShowIndex(402, 0, &offset) == 0);
	assert(offset == 0);
	assert(LauncherNavigationShowIndex(10, 20, &offset) == 9);
	assert(offset == 1);
	assert(LauncherNavigationShowIndex(0, 20, &offset) == 0);
	assert(offset == 0);

	assert(LauncherNavigationWrapAllowed(1, "/SYSTEM") == 1);
	assert(LauncherNavigationWrapAllowed(2, "/SYSTEM") == 0);
	assert(LauncherNavigationWrapAllowed(2, "/SYSTEM/GAME.GBA") == 0);
	assert(LauncherNavigationWrapAllowed(2, "/SYSTEM2") == 1);
	assert(LauncherNavigationWrapAllowed(2, "/ROMS") == 1);
	assert(LauncherNavigationWrapAllowed(0, "/ROMS") == 0);

	assert(LauncherNavigationNeighbour(0, 4, -1, 1) == 3);
	assert(LauncherNavigationNeighbour(3, 4, 1, 1) == 0);
	assert(LauncherNavigationNeighbour(2, 4, -1, 0) == 1);
	assert(LauncherNavigationNeighbour(0, 4, -1, 0) == 4);
	assert(LauncherNavigationNeighbour(3, 4, 1, 0) == 4);
	assert(LauncherNavigationNeighbour(0, 1, 1, 1) == 1);

	assert(LauncherNavigationFileIndex(0, 0, 0) == -1);
	assert(LauncherNavigationFileIndex(2, 3, 2) == -1);
	assert(LauncherNavigationFileIndex(3, 3, 2) == 0);
	assert(LauncherNavigationFileIndex(4, 3, 2) == 1);
	assert(LauncherNavigationFileIndex(5, 3, 2) == -1);

	puts("AIR launcher navigation scenarios passed.");
	return 0;
}
