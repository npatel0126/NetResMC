#ifndef EVENTS_H
#define EVENTS_H

#include "graph.h"
#include "stats.h"

typedef struct {
    float node_fail_prob;
    float link_fail_prob;
    float attack_prob;      /* chance per tick that a DDoS burst hits */
    int repair_time_node;   /* ticks until a failed node comes back online */
    int repair_time_link;
} EventConfig;

void events_apply_failures(Graph *g, EventConfig *cfg, Stats *stats, unsigned int *seed);
void events_apply_attacks(Graph *g, EventConfig *cfg, Stats *stats, unsigned int *seed);
void events_tick_repairs(Graph *g);

#endif
