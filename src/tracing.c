#include "tracing.h"

#include "cJSON.h"
#include <string.h>
#include <stdio.h>

#include "trace/tla_tracer.h"
#include "clock/file_clock.h"

tla_tracer_t *
tracer_create(const char *name)
{
	char trace_path[256];
	snprintf(trace_path, sizeof(trace_path), "%s.ndjson", name);

	tlac_clock_t* clk = file_clock_create("twophase.clock", NULL);
	tla_tracer_t* tracer = NULL;
	if (clk) {
		tracer = tla_tracer_create(trace_path, clk);
		if (!tracer) {
			/* tracer takes ownership of clock only on success */
			clock_destroy(clk);
		}
	}
	return tracer;
}

/* value_kind:
 *   "string" -> args = ["value_s1"]
 *   "object_type" -> args = [ {"type": value_s1} ]
 *   "object_type_rm" -> args = [ {"type": value_s1, "rm": value_s2} ]
 *   "none" -> args = []
 */
void notify_change(tla_tracer_t* t,
		   const char* variable,
		   const char* field_or_null,
		   const char* op,
		   const char* value_kind,
		   const char* value_s1,
		   const char* value_s2) {
	if (!t || !variable || !op) return;

	cJSON* path = cJSON_CreateArray();
	cJSON* args = cJSON_CreateArray();
	if (!path || !args) {
		if (path) cJSON_Delete(path);
		if (args) cJSON_Delete(args);
		return;
	}

	if (field_or_null && field_or_null[0]) {
		cJSON_AddItemToArray(path, cJSON_CreateString(field_or_null));
	}

	if (value_kind && value_kind[0] && value_kind[0] != 'n') {
		if (strcmp(value_kind, "string") == 0) {
			cJSON_AddItemToArray(args, cJSON_CreateString(value_s1 ? value_s1 : ""));
		} else if (strcmp(value_kind, "object_type") == 0) {
			cJSON* obj = cJSON_CreateObject();
			cJSON_AddStringToObject(obj, "type", value_s1 ? value_s1 : "");
			cJSON_AddItemToArray(args, obj);
		} else if (strcmp(value_kind, "object_type_rm") == 0) {
			cJSON* obj = cJSON_CreateObject();
			cJSON_AddStringToObject(obj, "type", value_s1 ? value_s1 : "");
			cJSON_AddStringToObject(obj, "rm", value_s2 ? value_s2 : "");
			cJSON_AddItemToArray(args, obj);
		}
	}

	tla_tracer_notify_change(t, variable, path, op, args);

	cJSON_Delete(path);
	cJSON_Delete(args);
}

int64_t tracer_log(tla_tracer_t* t,
		   const char* event_name,
		   const char* arg0) {
	if (!t) return -1;

	cJSON* ev_args = NULL;
	if (arg0 && arg0[0]) {
		ev_args = cJSON_CreateArray();
		if (ev_args)
			cJSON_AddItemToArray(ev_args, cJSON_CreateString(arg0));
	}

	int64_t rc = tla_tracer_log(t, event_name ? event_name : "", ev_args, 0, "");
	if (ev_args) cJSON_Delete(ev_args);
	return rc;
}
