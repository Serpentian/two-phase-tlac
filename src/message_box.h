#pragma once

#include "message.h"
#include <pthread.h>

typedef struct MessageNode {
	Message msg;
	struct MessageNode *next;
} MessageNode;

typedef struct MessageBox {
	/* Polymorphic ops */
	void (*put)(struct MessageBox *self, const Message *m);
	/* Returns 1 if message written to out, 0 if empty. */
	int  (*take)(struct MessageBox *self, Message *out);
	void (*destroy)(struct MessageBox *self);

	/* Implementation fields */
	pthread_mutex_t mu;
	MessageNode *head;
	MessageNode *tail;
	int unordered; /* 0 = FIFO, 1 = random */
} MessageBox;

MessageBox *message_box_create_queue(void);
MessageBox *message_box_create_unordered(void);
