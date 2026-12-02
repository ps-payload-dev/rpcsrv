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

#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>

#include "app.h"
#include "log.h"
#include "rpc_serve.h"

#define CLIENT_LIMIT 8
#define POLL_MS 500
#define REPORT_MS 10000
#define SEND_TIMEOUT_S 2
#define ACCEPT_FAILURES 3

static long
now_ms(void) {
  struct timespec ts;

  clock_gettime(CLOCK_MONOTONIC, &ts);

  return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

static int
open_listener(uint16_t port) {
  struct sockaddr_in addr = { 0 };
  int on = 1;
  int fd;

  if((fd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
    LOG_PERROR("socket");
    return -1;
  }

  setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));

  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(port);

  if(bind(fd, (struct sockaddr *)&addr, sizeof(addr)) || listen(fd, 8)) {
    LOG_PERROR("bind");
    close(fd);
    return -1;
  }

  return fd;
}

static int
make_line(char *line, size_t size) {
  char title_id[16];

  if(app_title_id(title_id, sizeof(title_id))) {
    return snprintf(line, size, "No game running.\n");
  }

  return snprintf(line, size, "%s\n", title_id);
}

static int
send_line(int client, const char *line, int length) {
  return send(client, line, length, MSG_NOSIGNAL) == length;
}

static int
client_closed(int client) {
  char discard[64];
  ssize_t size = recv(client, discard, sizeof(discard), MSG_DONTWAIT);

  return size == 0
         || (size < 0 && errno != EAGAIN && errno != EWOULDBLOCK
             && errno != EINTR);
}

static void
drop_client(int *clients, int *count, int index) {
  close(clients[index]);
  clients[index] = clients[--*count];
}

static int
accept_client(int listener, int *clients, int *count) {
  struct timeval timeout = { SEND_TIMEOUT_S, 0 };
  char line[32];
  int length;
  int client = accept(listener, NULL, NULL);

  if(client < 0) {
    return errno == EINTR || errno == ECONNABORTED;
  }

  setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
  length = make_line(line, sizeof(line));

  if(*count >= CLIENT_LIMIT || !send_line(client, line, length)) {
    close(client);
    return 1;
  }

  clients[(*count)++] = client;

  return 1;
}

static int
reopen_listener(int listener, uint16_t port) {
  LOG_PRINTF("The listener on %d was lost; reopening\n", port);

  close(listener);
  sleep(1);

  while((listener = open_listener(port)) < 0) {
    sleep(1);
  }

  return listener;
}

static void
report_clients(int *clients, int *count, long *sent) {
  long now = now_ms();
  char line[32];
  int length;

  if(now - *sent < REPORT_MS) {
    return;
  }

  *sent = now;

  if(!*count) {
    return;
  }

  length = make_line(line, sizeof(line));

  for(int i = *count; i-- > 0;) {
    if(!send_line(clients[i], line, length)) {
      drop_client(clients, count, i);
    }
  }
}

/* Detect a resume from rest mode: CLOCK_MONOTONIC stops while suspended but
 * wall time does not, so a jump in (wall - monotonic) of over 5s means the
 * system slept and the listening socket must be reopened. */
static int
resumed_from_suspend(void) {
  static time_t last_offset;
  static int known;
  struct timespec mono;
  time_t offset;
  int resumed;

  if(clock_gettime(CLOCK_MONOTONIC, &mono)) {
    return 0;
  }
  offset = time(0) - mono.tv_sec;
  resumed = known && offset - last_offset > 5;
  last_offset = offset;
  known = 1;

  return resumed;
}

/* Poll loop serving the current title id to up to CLIENT_LIMIT clients. The
 * listener is rebuilt after a resume from rest mode, listener errors or
 * repeated accept failures; closed clients are detected via a peek recv. */
int
rpc_serve(uint16_t port) {
  struct pollfd watched[CLIENT_LIMIT + 1];
  int clients[CLIENT_LIMIT];
  int count = 0;
  int failures = 0;
  long sent = now_ms();
  int listener = open_listener(port);

  if(listener < 0) {
    return -1;
  }

  while(1) {
    int result;

    watched[0] = (struct pollfd){ listener, POLLIN, 0 };
    for(int i = 0; i < count; i++) {
      watched[i + 1] = (struct pollfd){ clients[i], POLLIN, 0 };
    }

    result = poll(watched, count + 1, POLL_MS);
    if(result < 0 && errno != EINTR) {
      break;
    }

    if(resumed_from_suspend()) {
      listener = reopen_listener(listener, port);
      failures = 0;
      continue;
    }

    if(result > 0) {
      for(int i = count; i > 0; i--) {
        if(watched[i].revents && client_closed(watched[i].fd)) {
          drop_client(clients, &count, i - 1);
        }
      }

      if(watched[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
        listener = reopen_listener(listener, port);
        failures = 0;
      } else if(watched[0].revents & POLLIN) {
        if(accept_client(listener, clients, &count)) {
          failures = 0;
        } else if(++failures >= ACCEPT_FAILURES) {
          listener = reopen_listener(listener, port);
          failures = 0;
        } else {
          usleep(100000);
        }
      }
    }

    report_clients(clients, &count, &sent);
  }

  for(int i = 0; i < count; i++) {
    close(clients[i]);
  }

  close(listener);

  return -1;
}
