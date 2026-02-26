#include "message_bucket.h"
#include "message_box.h"
#include "message.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

#include <unistd.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <sys/socket.h>

typedef struct ServerThreadArgs {
	int client_fd;
	MessageBucket *bucket;
} ServerThreadArgs;

static void *server_thread_main(void *arg) {
	ServerThreadArgs *a = (ServerThreadArgs*)arg;
	int fd = a->client_fd;
	MessageBucket *bucket = a->bucket;
	free(a);

	FILE *stream = fdopen(fd, "r+");
	if (!stream) {
		close(fd);
		return NULL;
	}
	setvbuf(stream, NULL, _IOLBF, 0);

	char line[4096];
	while (fgets(line, sizeof(line), stream)) {
		/* Strip newline(s). */
		size_t n = strlen(line);
		while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) {
			line[n - 1] = '\0';
			n--;
		}

		if (strcmp(line, "bye") == 0) break;

		if (strncmp(line, "s:", 2) == 0) {
			const char *msg_data = line + 2;
			Message m = {0};
			if (message_parse(&m, msg_data) == 0) {
				message_bucket_put(bucket, &m);
				fprintf(stream, "ack\n");
				printf("   Message sent: %s\n", msg_data);
				message_free(&m);
			} else {
				fprintf(stream, "null\n");
			}
		} else if (strncmp(line, "r:", 2) == 0) {
			const char *dest = line + 2;
			Message m = {0};
			int ok = message_bucket_take(bucket, dest, &m);
			if (ok) {
				char *ser = message_serialize(&m);
				if (ser) {
					fprintf(stream, "%s\n", ser);
					free(ser);
				} else {
					fprintf(stream, "null\n");
				}
				message_free(&m);
			} else {
				fprintf(stream, "null\n");
			}
		} else {
			/* Unknown command, ignore. */
			fprintf(stream, "null\n");
		}
	}

	fclose(stream);
	return NULL;
}

static int listen_on_port(int port) {
	int fd = socket(AF_INET, SOCK_STREAM, 0);
	if (fd < 0) return -1;

	int yes = 1;
	setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

	struct sockaddr_in addr;
	memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_addr.s_addr = htonl(INADDR_ANY);
	addr.sin_port = htons((uint16_t)port);

	if (bind(fd, (struct sockaddr*)&addr, sizeof(addr)) != 0) {
		close(fd);
		return -1;
	}

	if (listen(fd, 64) != 0) {
		close(fd);
		return -1;
	}

	return fd;
}

int main(int argc, char **argv) {
	if (argc < 2) return 0;

	int port = atoi(argv[1]);

	MessageBoxCtor ctor = message_box_create_queue;
	if (argc > 2 && strcmp(argv[2], "unordered") == 0) {
		ctor = message_box_create_unordered;
	}

	MessageBucket *bucket = message_bucket_create(ctor);
	if (!bucket) {
		fprintf(stderr, "Failed to create message bucket\n");
		return 1;
	}

	int listen_fd = listen_on_port(port);
	if (listen_fd < 0) {
		fprintf(stderr, "Server exception: cannot listen on port %d\n", port);
		message_bucket_destroy(bucket);
		return 1;
	}

	while (1) {
		struct sockaddr_in client_addr;
		socklen_t len = sizeof(client_addr);
		int client_fd = accept(listen_fd, (struct sockaddr*)&client_addr, &len);
		if (client_fd < 0) continue;

		ServerThreadArgs *args = (ServerThreadArgs*)calloc(1, sizeof(ServerThreadArgs));
		args->client_fd = client_fd;
		args->bucket = bucket;

		pthread_t th;
		pthread_create(&th, NULL, server_thread_main, args);
		pthread_detach(th);
	}

	/* Not reached in current design. */
	close(listen_fd);
	message_bucket_destroy(bucket);
	return 0;
}
