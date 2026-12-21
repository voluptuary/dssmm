/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "posix-fatfs-fixture.h"
#include "favourite.h"

int main(void) {
  char tmp[] = "/tmp/dssmm-favourites-XXXXXX";
  assert(mkdtemp(tmp));
  strcpy(root, tmp);
  assert(f_mkdir("/SYSTEM") == FR_OK);

  t_favourites favourites, loaded;
  assert(favourite_load(&favourites));
  assert(favourites.count == 0 && !favourites.blocked);
  assert(favourite_find(&favourites, "/ROMS/A.gba") < 0);

  assert(favourite_toggle(&favourites, "/ROMS/A.gba"));
  assert(favourite_toggle(&favourites, "/ROMS/B.gba"));
  assert(favourites.count == 2 && favourite_find(&favourites, "/ROMS/B.gba") == 1);
  assert(favourite_toggle(&favourites, "/ROMS/A.gba"));
  assert(favourites.count == 1 && favourite_find(&favourites, "/ROMS/A.gba") < 0);
  assert(favourite_find(&favourites, "/ROMS/B.gba") == 0);
  assert(!favourite_toggle(&favourites, "relative.gba"));
  assert(favourite_save(&favourites));

  char text[4096];
  read_file(FAVOURITES_FILEPATH, text, sizeof(text));
  assert(!strcmp(text, "/ROMS/B.gba\n"));

  /* CRLF, comments, blank and non-absolute rows are skipped; duplicates are
     kept in file order like the DE cache. */
  write_file(FAVOURITES_FILEPATH, "# comment\r\n/ROMS/C.gba\r\n\r\nnot-a-path\r\n/ROMS/C.gba\r\n");
  assert(favourite_load(&loaded));
  assert(loaded.count == 2 && !strcmp(loaded.path[0], "/ROMS/C.gba") &&
         !strcmp(loaded.path[1], "/ROMS/C.gba"));

  /* Capacity: ten paths are kept and the eleventh is refused. */
  loaded.count = 0;
  for (unsigned i = 0; i < FAVOURITE_MAX_ENTRIES; ++i) {
    char path[32];
    snprintf(path, sizeof(path), "/ROMS/%u.gba", i);
    assert(favourite_toggle(&loaded, path));
  }
  assert(!favourite_toggle(&loaded, "/ROMS/overflow.gba"));
  assert(loaded.count == FAVOURITE_MAX_ENTRIES);

  /* More rows than the cache holds must block saving instead of dropping
     them on the next write. */
  {
    char many[FAVOURITE_MAX_ENTRIES + 2][32];
    char file_text[sizeof(many)] = "";
    for (unsigned i = 0; i < FAVOURITE_MAX_ENTRIES + 1; ++i) {
      snprintf(many[i], sizeof(many[i]), "/ROMS/%u.gba\n", i);
      strcat(file_text, many[i]);
    }
    write_file(FAVOURITES_FILEPATH, file_text);
    assert(favourite_load(&loaded) && loaded.blocked &&
           loaded.count == FAVOURITE_MAX_ENTRIES);
  }

  /* A row too long for the cache blocks saving so it cannot be dropped. */
  char row[FAVOURITE_PATH_MAX + 8];
  row[0] = '/';
  memset(row + 1, 'x', FAVOURITE_PATH_MAX + 5);
  row[FAVOURITE_PATH_MAX + 6] = '\n';
  row[FAVOURITE_PATH_MAX + 7] = 0;
  write_file(FAVOURITES_FILEPATH, row);
  assert(favourite_load(&loaded) && loaded.blocked);
  char preserved[4096];
  read_file(FAVOURITES_FILEPATH, preserved, sizeof(preserved));
  assert(!favourite_save(&loaded));
  read_file(FAVOURITES_FILEPATH, text, sizeof(text));
  assert(!strcmp(text, preserved));

  /* A short write reports failure and keeps the previous file. */
  write_file(FAVOURITES_FILEPATH, "/KEEP.gba\n");
  assert(favourite_load(&favourites) && favourites.count == 1);
  assert(favourite_toggle(&favourites, "/NEW.gba"));
  short_write = 1;
  assert(!favourite_save(&favourites));
  short_write = 0;
  read_file(FAVOURITES_FILEPATH, text, sizeof(text));
  assert(!strcmp(text, "/KEEP.gba\n"));

  /* A failed install rename restores the previous file and the next save
     succeeds. */
  fail_rename_from = FAVOURITES_FILEPATH ".tmp";
  assert(!favourite_save(&favourites));
  fail_rename_from = 0;
  read_file(FAVOURITES_FILEPATH, text, sizeof(text));
  assert(!strcmp(text, "/KEEP.gba\n"));
  assert(favourite_save(&favourites));
  assert(favourite_load(&loaded) && loaded.count == 2);

  /* An interrupted install is recovered from the backup on the next load. */
  assert(f_rename(FAVOURITES_FILEPATH, FAVOURITES_FILEPATH ".bak") == FR_OK);
  assert(favourite_load(&loaded) && loaded.count == 2);
  assert(f_stat(FAVOURITES_FILEPATH ".bak", 0) == FR_NO_FILE);

  /* A failed read keeps the loaded list from becoming a save source. */
  read_error = 1;
  assert(!favourite_load(&favourites));
  read_error = 0;
  assert(!favourite_save(&favourites));
  assert(favourite_load(&favourites));

  assert(f_unlink(FAVOURITES_FILEPATH) == FR_OK);
  char q[1024];
  path(q, "/SYSTEM");
  assert(!rmdir(q));
  assert(!rmdir(root));
  puts("Favourites: shared path list load/save, toggles, capacity, overflow block, "
       "short-write and rename rollback passed.");
  return 0;
}
