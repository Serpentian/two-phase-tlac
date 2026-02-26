#pragma once

#include "network_manager.h"
#include "trace/tla_tracer.h"

typedef enum RmState {
	RM_WORKING,
	RM_PREPARED,
	RM_COMMITTED,
	RM_ABORTED
} RmState;

typedef struct ResourceManager {
	char *name;
	char *tm_name;
	NetworkManager *nm;
	tla_tracer_t *tracer;

	RmState state;
	int task_duration_ms;
} ResourceManager;

int
rm_init(ResourceManager *rm, NetworkManager *nm, const char *name,
	const char *tm_name, int task_duration_ms, tla_tracer_t *tracer);

void
rm_free(ResourceManager *rm);

/* Returns 0 on success, non-zero on IO error. */
int
rm_run(ResourceManager *rm);
