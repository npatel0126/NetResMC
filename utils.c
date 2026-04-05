#include <stdlib.h>
#include <time.h>
#include "utils.h"

/* standard LCG constants from Numerical Recipes.
   not cryptographically secure but plenty good for Monte Carlo work. */
float rand_float(unsigned int *seed) {
    *seed = (*seed) * 1664525u + 1013904223u;
    return (float)((*seed) >> 1) / (float)(1u << 31);
}

int rand_int(unsigned int *seed, int lo, int hi) {
    if (lo >= hi) return lo;
    float f = rand_float(seed);
    return lo + (int)(f * (hi - lo + 1));
}

int rand_chance(unsigned int *seed, float p) {
    return rand_float(seed) < p;
}

/* Fisher-Yates in-place shuffle */
void shuffle(unsigned int *seed, int *arr, int n) {
    for (int i = n - 1; i > 0; i--) {
        int j = rand_int(seed, 0, i);
        int tmp = arr[i];
        arr[i] = arr[j];
        arr[j] = tmp;
    }
}

int clamp(int val, int lo, int hi) {
    if (val < lo) return lo;
    if (val > hi) return hi;
    return val;
}

long time_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}
