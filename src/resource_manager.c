#include "resource_manager.h"
#include "two_phase.h"
#include "common.h"
#include "message.h"

#include "tracing.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static char *dupstr4(const char *s) {
	if (!s) return NULL;
	size_t n = strlen(s);
	char *p = (char*)malloc(n + 1);
	if (!p) return NULL;
	memcpy(p, s, n + 1);
	return p;
}

static const char *rm_state_str(RmState s) {
	switch (s) {
		case RM_WORKING: return "working";
		case RM_PREPARED: return "prepared";
		case RM_COMMITTED: return "committed";
		case RM_ABORTED: return "aborted";
		default: return "unknown";
	}
}

int
rm_init(ResourceManager *rm, NetworkManager *nm, const char *name,
	const char *tm_name, int task_duration_ms, tla_tracer_t *tracer)
{
	if (!rm || !nm || !name || !tm_name) return 0;
	memset(rm, 0, sizeof(*rm));
	rm->nm = nm;
	rm->name = dupstr4(name);
	rm->tm_name = dupstr4(tm_name);
	rm->state = RM_WORKING;
	rm->tracer = tracer;

	const int MAX_TASK_DURATION = 100;
	if (task_duration_ms == -1) {
		rm->task_duration_ms = helper_next(MAX_TASK_DURATION);
	} else {
		rm->task_duration_ms = task_duration_ms;
	}

	printf("RM %s WORKING - %d ms\n", rm->name, rm->task_duration_ms);
	return rm->name && rm->tm_name;
}

void rm_free(ResourceManager *rm) {
	if (!rm) return;
	free(rm->name);
	free(rm->tm_name);
	memset(rm, 0, sizeof(*rm));
}

static void rm_working(ResourceManager *rm) {
	sleep_ms(rm->task_duration_ms);
}

static int rm_send_prepared(ResourceManager *rm) {
	if (rm->state != RM_PREPARED) {
		rm->state = RM_PREPARED;
		/* rmState[rm] := "prepared" */
		notify_change(rm->tracer, "rmState", rm->name, "Update",
			      "string", "prepared", NULL);
		/* msgs := msgs \cup { [type |-> "Prepared", rm |-> rm] } */
		notify_change(rm->tracer, "msgs", NULL, "AddElement",
			      "object_type_rm", MSG_PREPARED, rm->name);
		/* Event: RMPrepare(rm) */
		tracer_log(rm->tracer, "RMPrepare", rm->name);
	}

	Message m = message_make(rm->name, rm->tm_name, MSG_PREPARED, 0);
	int ok = network_manager_send(rm->nm, &m);
	message_free(&m);

	if (!ok) return -1;

	printf("RM %s sent %s\n", rm->name, MSG_PREPARED);
	return 0;
}

static void rm_handle_message(ResourceManager *rm, const Message *msg) {
	if (strcmp(msg->content, MSG_COMMIT) == 0) {
		rm->state = RM_COMMITTED;
		/* rmState[rm] := "committed" */
		notify_change(rm->tracer, "rmState", rm->name, "Update",
			      "string", "committed", NULL);
		/* Event: RMRcvCommitMsg(rm) */
		tracer_log(rm->tracer, "RMRcvCommitMsg", rm->name);
	} else if (strcmp(msg->content, MSG_ABORT) == 0) {
		rm->state = RM_ABORTED;
		/* rmState[rm] := "aborted" */
		notify_change(rm->tracer, "rmState", rm->name, "Update",
			      "string", "aborted", NULL);
		/* Event: RMRcvAbortMsg(rm) */
		tracer_log(rm->tracer, "RMRcvAbortMsg", rm->name);
	}

	printf("RM %s received: %s from %s (state=%s)\n",
	rm->name, msg->content, msg->from, rm_state_str(rm->state));
}

int rm_run(ResourceManager *rm) {
	if (!rm) return -1;

	const int PROBABILITY_TO_ABORT = 100;
	const int ABORT_TIMEOUT = 2000;

	int64_t start = now_ms();

	int possible_abort = helper_next(PROBABILITY_TO_ABORT);
	if (possible_abort == 1) {
		printf("-- RM %s ABORT (simulated crash)\n", rm->name);
		return 0;
	}

	rm_working(rm);

	while (1) {
		if (rm_send_prepared(rm) != 0) return -1;

		Message msg = {0};
		NmStatus st = network_manager_receive(
			rm->nm, rm->name, rm->task_duration_ms * 2, &msg);
		if (st == NM_OK) {
			rm_handle_message(rm, &msg);
			message_free(&msg);
			printf("-- RM %s shutdown\n", rm->name);
			return 0;
		} else if (st == NM_TIMEOUT) {
			printf("-- RM %s received TIMEOUT\n", rm->name);
		} else {
			return -1;
		}

		if ((int)(now_ms() - start) > ABORT_TIMEOUT) {
			printf("-- RM %s aborted (timeout)\n", rm->name);
			return 0;
		}
	}
}
