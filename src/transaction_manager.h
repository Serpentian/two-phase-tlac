#pragma once

#include "network_manager.h"
#include "trace/tla_tracer.h"

typedef struct TransactionManager {
	char *name;
	NetworkManager *nm;
	tla_tracer_t *tracer;

	char **rm_names;
	int rm_count;

	int init_duration_ms;

	/* Prepared set (unique) */
	char **prepared;
	int prepared_count;
	int prepared_cap;
} TransactionManager;

int tm_init(TransactionManager *tm, NetworkManager *nm, const char *name,
	    char **rm_names, int rm_count, int init_duration_ms,
	    tla_tracer_t *tracer);

void tm_free(TransactionManager *tm);

/* Returns 0 on success, non-zero on IO error. */
int tm_run(TransactionManager *tm);
