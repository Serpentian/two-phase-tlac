#pragma once

#include "message_box.h"
#include "message.h"
#include <pthread.h>

typedef MessageBox *(*MessageBoxCtor)(void);

typedef struct BucketEntry {
	char *recipient;
	MessageBox *box;
	struct BucketEntry *next;
} BucketEntry;

typedef struct MessageBucket {
	pthread_mutex_t mu;
	BucketEntry *head;
	MessageBoxCtor ctor;
} MessageBucket;

MessageBucket *message_bucket_create(MessageBoxCtor ctor);
void message_bucket_destroy(MessageBucket *b);

void message_bucket_put(MessageBucket *b, const Message *m);

/* Returns 1 if message available, 0 otherwise. */
int message_bucket_take(MessageBucket *b, const char *recipient, Message *out);
