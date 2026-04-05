#include <stdio.h>
#include "events.h"
#include "utils.h"
#include "queue.h"

/* randomly fail nodes and links this tick based on configured probabilities.
   servers are made a bit more resilient since they'd be hardened in real life. */
void events_apply_failures(Graph *g, EventConfig *cfg, Stats *stats, unsigned int *seed) {
    for (int i = 0; i < g->num_nodes; i++) {
        if (g->nodes[i].status == NODE_DOWN) continue;
        float p = cfg->node_fail_prob;
        if (g->nodes[i].type == NODE_SERVER) p *= 0.4f;
        if (rand_chance(seed, p)) {
            g->nodes[i].status = NODE_DOWN;
            g->nodes[i].repair_timer = cfg->repair_time_node;
            stats->node_failures++;
        }
    }

    for (int i = 0; i < g->num_links; i++) {
        if (!g->links[i].active) continue;
        /* combine the global link fail rate with the link's own inherent instability */
        float p = cfg->link_fail_prob + g->links[i].fail_prob;
        if (p > 0.95f) p = 0.95f;
        if (rand_chance(seed, p)) {
            g->links[i].active = 0;
            g->links[i].repair_timer = cfg->repair_time_link;
            stats->link_failures++;
        }
    }
}

/* simulate a DDoS-style burst attack that floods a target node's queue.
   we prefer routers and servers as targets since those hurt the most. */
void events_apply_attacks(Graph *g, EventConfig *cfg, Stats *stats, unsigned int *seed) {
    if (!rand_chance(seed, cfg->attack_prob)) return;

    stats->attack_events++;

    int candidates[MAX_NODES];
    int count = 0;
    for (int i = 0; i < g->num_nodes; i++) {
        if (g->nodes[i].status == NODE_UP &&
            (g->nodes[i].type == NODE_ROUTER || g->nodes[i].type == NODE_SERVER))
            candidates[count++] = i;
    }

    if (count == 0) return;

    int target = candidates[rand_int(seed, 0, count - 1)];
    int burst  = rand_int(seed, 10, 30);

    for (int i = 0; i < burst; i++) {
        if (queue_is_full(&g->nodes[target].queue)) break;
        Packet *ap = packet_create(-1, rand_int(seed, 0, g->num_nodes - 1),
                                   target, 1, 2, 0, PKT_ATTACK);
        if (!ap) break;
        ap->next_hop = target;
        if (!queue_enqueue(&g->nodes[target].queue, ap))
            packet_free(ap);
    }
}

/* count down repair timers and bring things back up when they expire */
void events_tick_repairs(Graph *g) {
    for (int i = 0; i < g->num_nodes; i++) {
        if (g->nodes[i].status == NODE_DOWN && g->nodes[i].repair_timer > 0) {
            g->nodes[i].repair_timer--;
            if (g->nodes[i].repair_timer == 0)
                g->nodes[i].status = NODE_UP;
        }
    }

    for (int i = 0; i < g->num_links; i++) {
        if (!g->links[i].active && g->links[i].repair_timer > 0) {
            g->links[i].repair_timer--;
            if (g->links[i].repair_timer == 0)
                g->links[i].active = 1;
        }
    }
}
