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

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/user.h>

#include "app.h"

#define SHELLUI_TITLE_ID "NPXS20001"

typedef struct app_info {
  uint32_t app_id;
  uint64_t unknown1;
  char title_id[14];
  char unknown2[0x3c];
} app_info_t;

int sceKernelGetAppInfo(pid_t pid, app_info_t *info);
int sceSystemServiceGetAppIdOfBigApp(void);

static int
title_id_valid(const char *title_id) {
  if(strlen(title_id) != 9) {
    return 0;
  }

  for(int i = 0; i < 9; i++) {
    if(i < 4 ? (title_id[i] < 'A' || title_id[i] > 'Z')
             : (title_id[i] < '0' || title_id[i] > '9')) {
      return 0;
    }
  }

  return 1;
}

/* Check whether a process is the foreground game: its app id must match the
 * big app, it needs a well-formed title id, and ShellUI, Sce* system
 * processes and the ps2 emulator compiler are excluded. */
static int
game_process(const struct kinfo_proc *ki, int app_id, app_info_t *info) {
  if(sceKernelGetAppInfo(ki->ki_pid, info) || (int)info->app_id != app_id) {
    return 0;
  }

  info->title_id[sizeof(info->title_id) - 1] = 0;

  return title_id_valid(info->title_id)
         && strcmp(info->title_id, SHELLUI_TITLE_ID)
         && strncmp(ki->ki_comm, "Sce", 3)
         && strncmp(ki->ki_comm, "ps2-emu-compiler", 16);
}

int
app_title_id(char *title_id, size_t size) {
  int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 };
  int app_id = sceSystemServiceGetAppIdOfBigApp();
  app_info_t info;
  size_t buf_size;
  void *buf;
  int found = -1;

  if(app_id <= 0 || sysctl(mib, 4, NULL, &buf_size, NULL, 0)) {
    return -1;
  }

  if(!(buf = malloc(buf_size))) {
    return -1;
  }

  if(sysctl(mib, 4, buf, &buf_size, NULL, 0)) {
    free(buf);
    return -1;
  }

  for(void *ptr = buf; ptr < buf + buf_size && found;) {
    struct kinfo_proc *ki = (struct kinfo_proc *)ptr;

    ptr += ki->ki_structsize;
    if(game_process(ki, app_id, &info) && strlen(info.title_id) < size) {
      strcpy(title_id, info.title_id);
      found = 0;
    }
  }

  free(buf);

  return found;
}
