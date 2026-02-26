#include "message_bucket.h"

#include <stdlib.h>
#include <string.h>

static char *dupstr2(const char *s) {
	if (!s) return NULL;
	size_t n = strlen(s);
	char *p = (char*)malloc(n + 1);
	if (!p) return NULL;
	memcpy(p, s, n + 1);
	return p;
}

MessageBucket *message_bucket_create(MessageBoxCtor ctor) {
	MessageBucket *b = (MessageBucket*)calloc(1, sizeof(MessageBucket));
	if (!b) return NULL;
	pthread_mutex_init(&b->mu, NULL);
	b->head = NULL;
	b->ctor = ctor;
	return b;
}

void message_bucket_destroy(MessageBucket *b) {
	if (!b) return;

	pthread_mutex_lock(&b->mu);
	BucketEntry *e = b->head;
	b->head = NULL;
	pthread_mutex_unlock(&b->mu);

	while (e) {
		BucketEntry *nx = e->next;
		free(e->recipient);
		if (e->box) e->box->destroy(e->box);
		free(e);
		e = nx;
	}

	pthread_mutex_destroy(&b->mu);
	free(b);
}

static BucketEntry *find_entry(BucketEntry *head, const char *recipient) {
	for (BucketEntry *e = head; e; e = e->next) {
		if (strcmp(e->recipient, recipient) == 0) return e;
	}
	return NULL;
}

void message_bucket_put(MessageBucket *b, const Message *m) {
	if (!b || !m || !m->to) return;

	pthread_mutex_lock(&b->mu);

	BucketEntry *e = find_entry(b->head, m->to);
	if (!e) {
		e = (BucketEntry*)calloc(1, sizeof(BucketEntry));
		if (e) {
			e->recipient = dupstr2(m->to);
			e->box = b->ctor ? b->ctor() : message_box_create_queue();
			e->next = b->head;
			b->head = e;
		}
	}

	if (e && e->box) {
		e->box->put(e->box, m);
	}

	pthread_mutex_unlock(&b->mu);
}

int message_bucket_take(MessageBucket *b, const char *recipient, Message *out) {
	if (!b || !recipient || !out) return 0;

	pthread_mutex_lock(&b->mu);
	BucketEntry *e = find_entry(b->head, recipient);
	MessageBox *box = e ? e->box : NULL;
	pthread_mutex_unlock(&b->mu);

	if (!box) return 0;
	return box->take(box, out);
}
