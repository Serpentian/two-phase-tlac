#pragma once

#include <stdint.h>

typedef struct tla_tracer tla_tracer_t;

tla_tracer_t *
tracer_create(const char *name);

/* Minimal API expected by twophase implementation */
void
notify_change(tla_tracer_t* t,
	      const char* variable,
	      const char* field_or_null,
	      const char* op,
	      const char* value_kind,
	      const char* value_s1,
	      const char* value_s2);

int64_t
tracer_log(tla_tracer_t* t,
	   const char* event_name,
	   const char* arg0_or_null);
