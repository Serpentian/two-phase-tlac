#include "message_box.h"
#include "common.h"

#include <stdlib.h>
#include <string.h>

static MessageNode *node_create_copy(const Message *m) {
	MessageNode *n = (MessageNode*)calloc(1, sizeof(MessageNode));
	if (!n) return NULL;
	n->msg = message_make(m->from, m->to, m->content, m->sender_clock);
	n->next = NULL;
	return n;
}

static void list_free(MessageNode *n) {
	while (n) {
		MessageNode *nx = n->next;
		message_free(&n->msg);
		free(n);
		n = nx;
	}
}

static void mb_put(MessageBox *self, const Message *m) {
	if (!self || !m) return;
	MessageNode *n = node_create_copy(m);
	if (!n) return;

	pthread_mutex_lock(&self->mu);
	if (!self->head) {
		self->head = self->tail = n;
	} else {
		self->tail->next = n;
		self->tail = n;
	}
	pthread_mutex_unlock(&self->mu);
}

static int mb_take_fifo(MessageBox *self, Message *out) {
	if (!self || !out) return 0;

	pthread_mutex_lock(&self->mu);
	MessageNode *h = self->head;
	if (!h) {
		pthread_mutex_unlock(&self->mu);
		return 0;
	}
	self->head = h->next;
	if (!self->head) self->tail = NULL;
	pthread_mutex_unlock(&self->mu);

	*out = h->msg; /* Move ownership to caller */
	free(h);
	return 1;
}

static int mb_take_unordered(MessageBox *self, Message *out) {
	if (!self || !out) return 0;

	pthread_mutex_lock(&self->mu);
	if (!self->head) {
		pthread_mutex_unlock(&self->mu);
		return 0;
	}

	/* Count nodes */
	int count = 0;
	for (MessageNode *p = self->head; p; p = p->next) count++;

	int idx = helper_next(count); /* [0, count-1] */

	MessageNode *prev = NULL;
	MessageNode *cur = self->head;
	for (int i = 0; i < idx; i++) {
		prev = cur;
		cur = cur->next;
	}

	/* Remove cur */
	if (prev) prev->next = cur->next;
	else self->head = cur->next;

	if (cur == self->tail) self->tail = prev;

	pthread_mutex_unlock(&self->mu);

	*out = cur->msg; /* Move ownership */
	free(cur);
	return 1;
}

static void mb_destroy(MessageBox *self) {
	if (!self) return;
	pthread_mutex_lock(&self->mu);
	MessageNode *h = self->head;
	self->head = self->tail = NULL;
	pthread_mutex_unlock(&self->mu);

	list_free(h);
	pthread_mutex_destroy(&self->mu);
	free(self);
}

static MessageBox *mb_create(int unordered) {
	MessageBox *b = (MessageBox*)calloc(1, sizeof(MessageBox));
	if (!b) return NULL;
	pthread_mutex_init(&b->mu, NULL);
	b->head = b->tail = NULL;
	b->unordered = unordered;

	b->put = mb_put;
	b->take = unordered ? mb_take_unordered : mb_take_fifo;
	b->destroy = mb_destroy;
	return b;
}

MessageBox *message_box_create_queue(void) {
	return mb_create(0);
}

MessageBox *message_box_create_unordered(void) {
	return mb_create(1);
}
