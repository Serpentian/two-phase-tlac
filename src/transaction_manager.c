#include "transaction_manager.h"
#include "two_phase.h"
#include "common.h"
#include "message.h"

#include "tracing.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static char *dupstr3(const char *s) {
	if (!s) return NULL;
	size_t n = strlen(s);
	char *p = (char*)malloc(n + 1);
	if (!p) return NULL;
	memcpy(p, s, n + 1);
	return p;
}

static int str_in_list(char **arr, int n, const char *s) {
	for (int i = 0; i < n; i++) {
		if (strcmp(arr[i], s) == 0) return 1;
	}
	return 0;
}

static void prepared_add(TransactionManager *tm, const char *rm) {
	if (str_in_list(tm->prepared, tm->prepared_count, rm)) return;

	if (tm->prepared_count == tm->prepared_cap) {
		int new_cap = tm->prepared_cap == 0 ? 8 : tm->prepared_cap * 2;
		char **p = (char**)realloc(tm->prepared,
					   (size_t)new_cap * sizeof(char*));
		if (!p) return;
		tm->prepared = p;
		tm->prepared_cap = new_cap;
	}
	tm->prepared[tm->prepared_count++] = dupstr3(rm);
}

static int rm_managed(TransactionManager *tm, const char *rm) {
	for (int i = 0; i < tm->rm_count; i++) {
		if (strcmp(tm->rm_names[i], rm) == 0) return 1;
	}
	return 0;
}

static int check_all_prepared(TransactionManager *tm) {
	return tm->prepared_count >= tm->rm_count;
}

static int tm_abort(TransactionManager *tm) {
	for (int i = 0; i < tm->rm_count; i++) {
		Message m = message_make(tm->name, tm->rm_names[i], MSG_ABORT, 0);
		int ok = network_manager_send(tm->nm, &m);
		message_free(&m);
		if (!ok) return -1;
	}
	printf("TM sends Abort\n");
	return 0;
}

static int tm_commit(TransactionManager *tm) {
	for (int i = 0; i < tm->rm_count; i++) {
		Message m = message_make(tm->name, tm->rm_names[i], MSG_COMMIT, 0);
		int ok = network_manager_send(tm->nm, &m);
		message_free(&m);
		if (!ok) return -1;
	}
	printf("TM sent Commits\n");
	return 0;
}

int tm_init(TransactionManager *tm, NetworkManager *nm, const char *name,
	    char **rm_names, int rm_count, int init_duration_ms,
	    tla_tracer_t *tracer) {
	if (!tm || !nm || !name || rm_count < 0) return 0;
	memset(tm, 0, sizeof(*tm));
	tm->nm = nm;
	tm->name = dupstr3(name);
	tm->rm_count = rm_count;
	tm->init_duration_ms = init_duration_ms;
	tm->tracer = tracer;

	if (rm_count > 0) {
		tm->rm_names = (char**)calloc((size_t)rm_count, sizeof(char*));
		if (!tm->rm_names) return 0;
		for (int i = 0; i < rm_count; i++) {
			tm->rm_names[i] = dupstr3(rm_names[i]);
		}
	}
	return tm->name != NULL;
}

void tm_free(TransactionManager *tm) {
	if (!tm) return;
	free(tm->name);
	for (int i = 0; i < tm->rm_count; i++) free(tm->rm_names[i]);
	free(tm->rm_names);

	for (int i = 0; i < tm->prepared_count; i++) free(tm->prepared[i]);
	free(tm->prepared);

	memset(tm, 0, sizeof(*tm));
}


void
tm_process_prepared_msg(TransactionManager *tm, Message *msg)
{
	if (strcmp(msg->content, MSG_PREPARED) == 0) {
		const char *rm = msg->from;
		if (!rm_managed(tm, rm))
			goto skip;

		prepared_add(tm, rm);
		/* tmPrepared := tmPrepared \cup {rm} */
		notify_change(tm->tracer, "tmPrepared", NULL,
			      "AddElement", "string", rm, NULL);
		/* Event: TMRcvPrepared(rm) */
		tracer_log(tm->tracer, "TMRcvPrepared", rm);
	}

skip:
	printf("TM received %s from %s => {", msg->content, msg->from);
	for (int i = 0; i < tm->prepared_count; i++)
		printf("%s%s", tm->prepared[i],
	 	       (i + 1 < tm->prepared_count) ? ", " : "");
	printf("}\n");
	message_free(msg);
}

int tm_run(TransactionManager *tm) {
	if (!tm)
		return -1;

	const int RECEIVE_TIMEOUT = 100;
	const int ABORT_TIMEOUT = 4000;

	/* Initialising phase */
	int64_t start = now_ms();
	sleep_ms(tm->init_duration_ms);
	int message_received;

retry:
	message_received = 0;
message_retry:
	if ((int)(now_ms() - start) > ABORT_TIMEOUT) {
		(void)tm_abort(tm);
		printf("-- TM  aborted (timeout)\n");
		return 0;
	}

	Message msg = {0};
	NmStatus st = network_manager_receive(
		tm->nm, tm->name, RECEIVE_TIMEOUT, &msg);
	if (st == NM_OK) {
		message_received = 1;
		tm_process_prepared_msg(tm, &msg);
	} else if (st == NM_TIMEOUT) {
		printf("TM received TIMEOUT\n");
	} else {
		return -1;
	}

	if (!message_received)
		goto message_retry;
	if (!check_all_prepared(tm))
		goto retry;

	if (tm_commit(tm) != 0)
		return -1;
	/* msgs := msgs \cup { [type |-> "Commit"] } */
	notify_change(tm->tracer, "msgs", NULL, "AddElement",
		"object_type", MSG_COMMIT, NULL);
	/* tmState := "done" */
	notify_change(tm->tracer, "tmState", NULL, "Update",
		"string", "done", NULL);
	/* Event: TMCommit */
	tracer_log(tm->tracer, "TMCommit", NULL);
	printf("-- TM  shutdown\n");
	return 0;
}
