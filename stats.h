#ifndef STATS_H
#define STATS_H

typedef struct {
    long packets_generated;
    long packets_delivered;
    long packets_dropped;
    long total_latency;     /* sum of (delivered_at - created_at) across all delivered packets */
    int  max_latency;
    long node_failures;
    long link_failures;
    long attack_events;
    long queue_drops;       /* dropped because a queue was full / link was congested */
    long ttl_drops;         /* dropped because ttl hit 0 */
    long no_route_drops;    /* dropped because no path existed at that moment */
    int  critical_server_unreachable;
} Stats;

void stats_init(Stats *s);
void stats_record_delivery(Stats *s, int created_at, int delivered_at);
void stats_record_drop(Stats *s);
void stats_aggregate(Stats *total, Stats *trial);
void stats_print_trial(Stats *s, int trial_num);
void stats_print_final(Stats *total, int num_trials);
void stats_write_csv(Stats *trials, int num_trials, const char *filename);

#endif
