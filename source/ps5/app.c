/* Copyright (C) 2026 ItsJokerZz

This program is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the
Free Software Foundation; either version 3, or (at your option) any
later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; see the file COPYING. If not, see
<http://www.gnu.org/licenses/>.  */

#include <string.h>

#include "app.h"

#define SHELLUI_TITLE_ID "NPXS40087"

int sceSystemServiceGetAppIdOfRunningBigApp(void);
int sceSystemServiceGetAppTitleId(int app_id, char *title_id);

int
app_title_id(char *title_id, size_t size) {
  char buf[16] = { 0 };
  int app_id = sceSystemServiceGetAppIdOfRunningBigApp();

  if(app_id < 0 || sceSystemServiceGetAppTitleId(app_id, buf) || !buf[0]
     || !strcmp(buf, SHELLUI_TITLE_ID) || strlen(buf) >= size) {
    return -1;
  }

  strcpy(title_id, buf);

  return 0;
}
