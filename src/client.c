#include "network_manager.h"
#include "transaction_manager.h"
#include "resource_manager.h"
#include "tracing.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <unistd.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <sys/socket.h>

static int connect_to_host(const char *hostname, int port) {
	struct addrinfo hints;
	memset(&hints, 0, sizeof(hints));
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_family = AF_UNSPEC;

	char port_str[32];
	snprintf(port_str, sizeof(port_str), "%d", port);

	struct addrinfo *res = NULL;
	int rc = getaddrinfo(hostname, port_str, &hints, &res);
	if (rc != 0 || !res) return -1;

	int fd = -1;
	for (struct addrinfo *p = res; p; p = p->ai_next) {
		fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
		if (fd < 0) continue;
		if (connect(fd, p->ai_addr, p->ai_addrlen) == 0) break;
		close(fd);
		fd = -1;
	}

	freeaddrinfo(res);
	return fd;
}

int
main(int argc, char **argv)
{
	if (argc < 6) {
		printf("Missing arguments. hostname, port, type={tm, rm}, "
	 	       "rmName, duration expected.\n");
		return -1;
	}

	const char *hostname = argv[1];
	int port = atoi(argv[2]);
	const char *type = argv[3];
	const char *manager_name = argv[4];

	int nb_managers = argc - 6;
	int duration = atoi(argv[argc - 1]);

	int fd = connect_to_host(hostname, port);
	if (fd < 0) {
		printf("Server not found or connect failed.\n");
		return -1;
	}

	NetworkManager nm;
	if (!network_manager_init(&nm, fd)) {
		close(fd);
		printf("I/O error: failed to init network manager\n");
		return -1;
	}

	tla_tracer_t *tracer = tracer_create(manager_name);
	if (!tracer) {
		printf("Failed to create the tracer");
		return -1;
	}

	if (strcmp(type, "tm") == 0) {
		/* TM: rmNames are argv[5]..argv[5+nb_managers-1] */
		char **rm_names = NULL;
		int rm_count = nb_managers;

		if (rm_count > 0) {
			rm_names = &argv[5];
		}

		TransactionManager tm;
		if (!tm_init(&tm, &nm, manager_name, rm_names, rm_count,
	       		     duration, tracer)) {
			printf("I/O error: failed to init TM\n");
			network_manager_close(&nm);
			tla_tracer_destroy(tracer);
			return 0;
		}

		(void)tm_run(&tm);
		tm_free(&tm);
	} else if (strcmp(type, "rm") == 0) {
		/* RM: tmName is argv[5] */
		const char *tm_name = argv[5];

		ResourceManager rm;
		if (!rm_init(&rm, &nm, manager_name, tm_name, duration,
	       		     tracer)) {
			printf("I/O error: failed to init RM\n");
			network_manager_close(&nm);
			tla_tracer_destroy(tracer);
			return 0;
		}

		(void)rm_run(&rm);
		rm_free(&rm);
	} else {
		printf("Expected type is tm or rm.\n");
		network_manager_close(&nm);
		tla_tracer_destroy(tracer);
		return 0;
	}

	/* Send bye to server (kill the server thread). */
	network_manager_send_raw(&nm, "bye");
	network_manager_close(&nm);
	tla_tracer_destroy(tracer);
	return 0;
}
