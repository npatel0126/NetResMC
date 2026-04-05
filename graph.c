#include <stdio.h>
#include <string.h>
#include "graph.h"
#include "queue.h"

/* set up the graph and split nodes into clients, routers, and servers.
   roughly a third each - not exact if num_nodes isn't divisible by 3 */
void graph_init(Graph *g, int num_nodes, int num_links) {
    (void)num_links;
    memset(g, 0, sizeof(Graph));
    g->num_nodes = num_nodes;
    g->num_links = 0;

    int third = num_nodes / 3;

    for (int i = 0; i < num_nodes; i++) {
        g->nodes[i].id = i;
        g->nodes[i].status = NODE_UP;
        g->nodes[i].repair_timer = 0;
        g->nodes[i].packets_forwarded = 0;
        g->nodes[i].packets_dropped = 0;
        queue_init(&g->nodes[i].queue);

        if (i < third) {
            g->nodes[i].type = NODE_CLIENT;
            g->nodes[i].capacity = 8;
        } else if (i < 2 * third) {
            g->nodes[i].type = NODE_ROUTER;
            g->nodes[i].capacity = 20;  /* routers can handle more throughput */
        } else {
            g->nodes[i].type = NODE_SERVER;
            g->nodes[i].capacity = 16;
        }
    }
}

void graph_add_link(Graph *g, int a, int b, int bw, int delay, float fail_prob) {
    if (g->num_links >= MAX_LINKS) return;
    if (a < 0 || b < 0 || a >= g->num_nodes || b >= g->num_nodes) return;

    int id = g->num_links;
    g->links[id].id = id;
    g->links[id].node_a = a;
    g->links[id].node_b = b;
    g->links[id].bandwidth = bw;
    g->links[id].delay = delay;
    g->links[id].fail_prob = fail_prob;
    g->links[id].active = 1;
    g->links[id].repair_timer = 0;
    g->links[id].load = 0;

    /* store id+1 so we can tell the difference between "no link" (0) and link 0 */
    g->adj[a][b] = id + 1;
    g->adj[b][a] = id + 1;

    g->num_links++;
}

/* reset per-tick load counters before each tick starts */
void graph_reset_loads(Graph *g) {
    for (int i = 0; i < g->num_links; i++)
        g->links[i].load = 0;
}

/* returns the link id between a and b, or -1 if no direct link exists */
int graph_link_between(Graph *g, int a, int b) {
    if (a < 0 || b < 0 || a >= g->num_nodes || b >= g->num_nodes) return -1;
    int entry = g->adj[a][b];
    if (entry == 0) return -1;
    return entry - 1;
}

void graph_print(Graph *g) {
    printf("network: %d nodes, %d links\n", g->num_nodes, g->num_links);
    for (int i = 0; i < g->num_nodes; i++) {
        const char *t = "client";
        if (g->nodes[i].type == NODE_ROUTER) t = "router";
        if (g->nodes[i].type == NODE_SERVER) t = "server";
        printf("  node %d [%s] %s cap=%d\n", i, t,
               g->nodes[i].status == NODE_UP ? "up" : "down",
               g->nodes[i].capacity);
    }
    for (int i = 0; i < g->num_links; i++) {
        printf("  link %d: %d<->%d bw=%d delay=%d fp=%.2f %s\n",
               i, g->links[i].node_a, g->links[i].node_b,
               g->links[i].bandwidth, g->links[i].delay,
               g->links[i].fail_prob,
               g->links[i].active ? "up" : "down");
    }
}
