#pragma once

#include "message.h"
#include <stdio.h>

typedef struct NetworkManager {
	int sock_fd;
	FILE *stream;
} NetworkManager;

typedef enum NmStatus {
	NM_OK = 0,
	NM_TIMEOUT = 1,
	NM_IO = 2
} NmStatus;

int network_manager_init(NetworkManager *nm, int sock_fd);
void network_manager_close(NetworkManager *nm);

/* Sends "s:<msg>\n", reads one line reply. Returns 1 if ack-like, 0 on error. */
int network_manager_send(NetworkManager *nm, const Message *m);

/* Receives by polling: writes "r:<proc>\n" until non-null or timeout. */
NmStatus network_manager_receive(NetworkManager *nm, const char *process_name, int timeout_ms, Message *out);

void network_manager_send_raw(NetworkManager *nm, const char *s);
