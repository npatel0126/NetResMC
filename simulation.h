#ifndef SIMULATION_H
#define SIMULATION_H

#include "graph.h"
#include "stats.h"
#include "events.h"

typedef struct {
    int num_nodes;
    int num_links;
    int ticks;
    int trials;
    int traffic_rate;       /* packets generated per tick from clients */
    float fail_prob_node;
    float fail_prob_link;
    float attack_prob;
    int repair_time_node;
    int repair_time_link;
    int write_csv;
    char csv_filename[128];
} SimConfig;

/* top-level entry point - forks workers and collects results */
void sim_run(SimConfig *cfg);

/* runs a single trial in the calling process */
void sim_run_trial(Graph *g, SimConfig *cfg, Stats *stats, int trial, unsigned int seed);

void sim_build_network(Graph *g, SimConfig *cfg, unsigned int seed);
void sim_generate_traffic(Graph *g, SimConfig *cfg, Stats *stats, int tick,
                          Packet **pkt_pool, int *pkt_count, int *next_id,
                          unsigned int *seed);
void sim_process_queues(Graph *g, Stats *stats, int tick,
                        Packet **pkt_pool, int pkt_count);

#endif
