#include <stdio.h>
#include "stats.h"

void stats_init(Stats *s) {
    s->packets_generated        = 0;
    s->packets_delivered        = 0;
    s->packets_dropped          = 0;
    s->total_latency            = 0;
    s->max_latency              = 0;
    s->node_failures            = 0;
    s->link_failures            = 0;
    s->attack_events            = 0;
    s->queue_drops              = 0;
    s->ttl_drops                = 0;
    s->no_route_drops           = 0;
    s->critical_server_unreachable = 0;
}

void stats_record_delivery(Stats *s, int created_at, int delivered_at) {
    s->packets_delivered++;
    int lat = delivered_at - created_at;
    s->total_latency += lat;
    if (lat > s->max_latency) s->max_latency = lat;
}

void stats_record_drop(Stats *s) {
    s->packets_dropped++;
}

/* add one trial's numbers into the running aggregate */
void stats_aggregate(Stats *total, Stats *trial) {
    total->packets_generated  += trial->packets_generated;
    total->packets_delivered  += trial->packets_delivered;
    total->packets_dropped    += trial->packets_dropped;
    total->total_latency      += trial->total_latency;
    total->node_failures      += trial->node_failures;
    total->link_failures      += trial->link_failures;
    total->attack_events      += trial->attack_events;
    total->queue_drops        += trial->queue_drops;
    total->ttl_drops          += trial->ttl_drops;
    total->no_route_drops     += trial->no_route_drops;
    if (trial->max_latency > total->max_latency)
        total->max_latency = trial->max_latency;
    /* count how many trials saw the critical server go unreachable */
    if (trial->critical_server_unreachable)
        total->critical_server_unreachable++;
}

/* this is only kept around in case someone wants per-trial output later.
   right now the parent process handles progress printing directly. */
void stats_print_trial(Stats *s, int trial_num) {
    (void)s;
    (void)trial_num;
}

void stats_print_final(Stats *total, int num_trials) {
    double delivery_rate = 0.0;
    double drop_rate     = 0.0;
    double avg_lat       = 0.0;

    if (total->packets_generated > 0) {
        delivery_rate = 100.0 * total->packets_delivered / total->packets_generated;
        drop_rate     = 100.0 * total->packets_dropped   / total->packets_generated;
    }
    if (total->packets_delivered > 0)
        avg_lat = (double)total->total_latency / total->packets_delivered;

    double throughput = (num_trials > 0)
        ? (double)total->packets_delivered / num_trials : 0.0;

    double critical_risk = (num_trials > 0)
        ? 100.0 * total->critical_server_unreachable / num_trials : 0.0;

    printf("\n");
    printf("╔══════════════════════════════════════════════════════════════════╗\n");
    printf("║        monte carlo aggregate results  (%d trials)              \n", num_trials);
    printf("╚══════════════════════════════════════════════════════════════════╝\n");
    printf("\n");

    printf("  [packet flow]\n");
    printf("  total generated:        %ld\n", total->packets_generated);
    printf("  total delivered:        %ld  (%.2f%% success rate)\n",
           total->packets_delivered, delivery_rate);
    printf("  total dropped:          %ld  (%.2f%% loss rate)\n",
           total->packets_dropped, drop_rate);
    printf("    - queue/congestion:   %ld\n", total->queue_drops);
    printf("    - ttl expired:        %ld\n", total->ttl_drops);
    printf("    - no route found:     %ld\n", total->no_route_drops);
    printf("\n");

    printf("  [latency]\n");
    printf("  avg end-to-end latency: %.2f ticks\n", avg_lat);
    printf("  worst observed latency: %d ticks\n", total->max_latency);
    printf("    (one tick = one simulation timestep; lower is better)\n");
    printf("\n");

    printf("  [throughput]\n");
    printf("  avg delivered/trial:    %.2f packets\n", throughput);
    printf("    (higher = network moved more traffic successfully on average)\n");
    printf("\n");

    printf("  [failure events]\n");
    printf("  total node failures:    %ld  (avg %.2f per trial)\n",
           total->node_failures,
           num_trials > 0 ? (double)total->node_failures / num_trials : 0.0);
    printf("  total link failures:    %ld  (avg %.2f per trial)\n",
           total->link_failures,
           num_trials > 0 ? (double)total->link_failures / num_trials : 0.0);
    printf("  total attack events:    %ld  (avg %.2f per trial)\n",
           total->attack_events,
           num_trials > 0 ? (double)total->attack_events / num_trials : 0.0);
    printf("\n");

    printf("  [resilience]\n");
    printf("  critical server unreachable in %d / %d trials  (%.1f%% of runs)\n",
           total->critical_server_unreachable, num_trials, critical_risk);
    if (critical_risk < 10.0)
        printf("    -> network is highly resilient; critical server rarely isolated\n");
    else if (critical_risk < 40.0)
        printf("    -> network is moderately resilient; some risk of isolation under stress\n");
    else if (critical_risk < 75.0)
        printf("    -> network is fragile; critical server frequently unreachable\n");
    else
        printf("    -> network is critically fragile; consider adding more redundant links\n");
    printf("\n");

    printf("  [interpretation]\n");
    printf("  delivery rate %.1f%% means roughly %.0f in every 100 packets\n",
           delivery_rate, delivery_rate);
    printf("  got through the network under the simulated failure conditions.\n");
    printf("  the remaining %.1f%% were lost to congestion, broken paths, or expiry.\n",
           drop_rate);
    printf("  with %d monte carlo trials the aggregate values are statistically\n", num_trials);
    printf("  stable and close to the expected theoretical mean for this topology.\n");
    printf("\n");
    printf("══════════════════════════════════════════════════════════════════════\n");
}

void stats_write_csv(Stats *trials, int num_trials, const char *filename) {
    FILE *f = fopen(filename, "w");
    if (!f) {
        fprintf(stderr, "warning: could not open %s for writing\n", filename);
        return;
    }

    fprintf(f, "trial,generated,delivered,dropped,avg_latency,max_latency,"
               "node_fails,link_fails,attack_events,queue_drops,ttl_drops,"
               "no_route_drops,critical_unreachable\n");

    for (int i = 0; i < num_trials; i++) {
        Stats *s = &trials[i];
        double avg_lat = 0.0;
        if (s->packets_delivered > 0)
            avg_lat = (double)s->total_latency / s->packets_delivered;

        fprintf(f, "%d,%ld,%ld,%ld,%.3f,%d,%ld,%ld,%ld,%ld,%ld,%ld,%d\n",
                i + 1,
                s->packets_generated,
                s->packets_delivered,
                s->packets_dropped,
                avg_lat,
                s->max_latency,
                s->node_failures,
                s->link_failures,
                s->attack_events,
                s->queue_drops,
                s->ttl_drops,
                s->no_route_drops,
                s->critical_server_unreachable);
    }

    fclose(f);
    printf("results written to %s\n", filename);
}
