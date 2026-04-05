#ifndef UTILS_H
#define UTILS_H

/* LCG-based random float in [0, 1) - fast and good enough for simulation */
float rand_float(unsigned int *seed);

/* random integer in [lo, hi] inclusive */
int rand_int(unsigned int *seed, int lo, int hi);

/* returns 1 with probability p, 0 otherwise */
int rand_chance(unsigned int *seed, float p);

/* fisher-yates shuffle on an int array */
void shuffle(unsigned int *seed, int *arr, int n);

int clamp(int val, int lo, int hi);

/* milliseconds since some arbitrary point - used for wall-clock timing */
long time_ms(void);

#endif
