#include "common.h"

#include <time.h>
#include <unistd.h>
#include <stdlib.h>

/* Return monotonic time in milliseconds. */
int64_t now_ms(void) {
	struct timespec ts;
#if defined(CLOCK_MONOTONIC)
	clock_gettime(CLOCK_MONOTONIC, &ts);
#else
	clock_gettime(CLOCK_REALTIME, &ts);
#endif
	return (int64_t)ts.tv_sec * 1000 + (int64_t)(ts.tv_nsec / 1000000);
}

void sleep_ms(int ms) {
	if (ms <= 0) return;
	usleep((useconds_t)ms * 1000);
}

int helper_next(int bound) {
	if (bound <= 0)
		return 0;
	/* Use rand() for simplicity; seed it once. */
	static int seeded = 0;
	if (!seeded) {
		srand(42);
		seeded = 1;
	}
	double r = (double)rand() / (double)RAND_MAX; /* [0,1] */
	int v = (int)(r * (double)bound);
	if (v >= bound) v = bound - 1;
	if (v < 0) v = 0;
	return v;
}
