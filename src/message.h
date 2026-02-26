#pragma once

#include <stdint.h>
#include <stddef.h>

typedef struct Message {
	char *from;
	char *to;
	char *content;
	int64_t sender_clock;
} Message;

Message
message_make(const char *from, const char *to,
	     const char *content, int64_t sender_clock);
void
message_free(Message *m);

/* Serialize as: from;to;content;clock */
char *message_serialize(const Message *m);

/* Parse from serialized line (no trailing newline required). Returns 0 on success. */
int message_parse(Message *out, const char *line);
