#include "message.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static char *
dupstr(const char *s) {
	if (!s) return NULL;
	size_t n = strlen(s);
	char *p = (char*)malloc(n + 1);
	if (!p) return NULL;
	memcpy(p, s, n + 1);
	return p;
}

Message
message_make(const char *from, const char *to, const char *content,
	     int64_t sender_clock) {
	Message m;
	m.from = dupstr(from);
	m.to = dupstr(to);
	m.content = dupstr(content);
	m.sender_clock = sender_clock;
	return m;
}

void
message_free(Message *m) {
	if (!m) return;
	free(m->from);
	free(m->to);
	free(m->content);
	m->from = m->to = m->content = NULL;
	m->sender_clock = 0;
}

char *
message_serialize(const Message *m) {
	if (!m || !m->from || !m->to || !m->content) return NULL;

	/* Compute length conservatively. */
	char clock_buf[32];
	snprintf(clock_buf, sizeof(clock_buf), "%lld", (long long)m->sender_clock);

	size_t len = strlen(m->from) + 1 + strlen(m->to) + 1 +
		strlen(m->content) + 1 + strlen(clock_buf);
	char *out = (char*)malloc(len + 1);
	if (!out)
		return NULL;

	snprintf(out, len + 1, "%s;%s;%s;%s",
		 m->from, m->to, m->content, clock_buf);
	return out;
}

int message_parse(Message *out, const char *line) {
	if (!out || !line) return -1;

	/* Work on a copy because strtok modifies the buffer. */
	char *buf = dupstr(line);
	if (!buf) return -1;

	char *save = NULL;
	char *c0 = strtok_r(buf, ";", &save);
	char *c1 = strtok_r(NULL, ";", &save);
	char *c2 = strtok_r(NULL, ";", &save);
	char *c3 = strtok_r(NULL, ";", &save);

	if (!c0 || !c1 || !c2 || !c3) {
		free(buf);
		return -1;
	}

	out->from = dupstr(c0);
	out->to = dupstr(c1);
	out->content = dupstr(c2);
	out->sender_clock = (int64_t)atoll(c3);

	free(buf);

	if (!out->from || !out->to || !out->content) {
		message_free(out);
		return -1;
	}
	return 0;
}
