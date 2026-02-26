#include "network_manager.h"
#include "common.h"

#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static int read_line(FILE *f, char *buf, size_t cap) {
	if (!f || !buf || cap == 0) return 0;
	if (!fgets(buf, (int)cap, f)) return 0;
	size_t n = strlen(buf);
	while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) {
		buf[n - 1] = '\0';
		n--;
	}
	return 1;
}

int network_manager_init(NetworkManager *nm, int sock_fd) {
	if (!nm) return 0;
	nm->sock_fd = sock_fd;

	nm->stream = fdopen(sock_fd, "r+");
	if (!nm->stream) return 0;

	/* Line-buffered output for interactive request/response. */
	setvbuf(nm->stream, NULL, _IOLBF, 0);
	return 1;
}

void network_manager_close(NetworkManager *nm) {
	if (!nm) return;
	if (nm->stream) {
		fclose(nm->stream);
		nm->stream = NULL;
	} else if (nm->sock_fd >= 0) {
		close(nm->sock_fd);
	}
	nm->sock_fd = -1;
}

int network_manager_send(NetworkManager *nm, const Message *m) {
	if (!nm || !nm->stream || !m) return 0;
	char *ser = message_serialize(m);
	if (!ser) return 0;

	fprintf(nm->stream, "s:%s\n", ser);
	fflush(nm->stream);
	free(ser);

	char line[4096];
	if (!read_line(nm->stream, line, sizeof(line))) return 0;

	return strcmp(line, "null") != 0;
}

NmStatus network_manager_receive(NetworkManager *nm, const char *process_name, int timeout_ms, Message *out) {
	if (!nm || !nm->stream || !process_name || !out) return NM_IO;

	int64_t start = now_ms();
	while (1) {
		fprintf(nm->stream, "r:%s\n", process_name);
		fflush(nm->stream);

		char line[4096];
		if (!read_line(nm->stream, line, sizeof(line))) return NM_IO;

		if (strcmp(line, "null") != 0) {
			Message tmp = {0};
			if (message_parse(&tmp, line) != 0) return NM_IO;
			*out = tmp; /* Move ownership */
			return NM_OK;
		}

		sleep_ms(5);

		if ((int)(now_ms() - start) > timeout_ms) {
			return NM_TIMEOUT;
		}
	}
}

void network_manager_send_raw(NetworkManager *nm, const char *s) {
	if (!nm || !nm->stream || !s) return;
	fprintf(nm->stream, "%s\n", s);
	fflush(nm->stream);
}
