#ifndef GRAPH_H
#define GRAPH_H

#include <stdlib.h>

#define MAX_NODES 64
#define MAX_LINKS 256
#define MAX_QUEUE_SIZE 128

typedef enum {
    NODE_CLIENT,
    NODE_ROUTER,
    NODE_SERVER
} NodeType;

typedef enum {
    NODE_UP,
    NODE_DOWN
} NodeStatus;

/* forward declare Packet so Node can hold a queue of them */
typedef struct Packet Packet;

typedef struct {
    Packet *items[MAX_QUEUE_SIZE];
    int head;
    int tail;
    int count;
} PacketQueue;

typedef struct {
    int id;
    NodeType type;
    NodeStatus status;
    int capacity;       /* how many packets this node can process per tick */
    int repair_timer;   /* ticks left before a downed node comes back */
    PacketQueue queue;
    int packets_forwarded;
    int packets_dropped;
} Node;

typedef struct {
    int id;
    int node_a;
    int node_b;
    int bandwidth;      /* max packets we allow through per tick */
    int delay;          /* propagation delay in ticks */
    float fail_prob;    /* per-tick chance of this link dying on its own */
    int active;
    int repair_timer;
    int load;           /* packets routed through this tick so far */
} Link;

typedef struct {
    Node nodes[MAX_NODES];
    Link links[MAX_LINKS];
    int num_nodes;
    int num_links;
    /* adj[i][j] stores link_id + 1 so that 0 means no connection */
    int adj[MAX_NODES][MAX_NODES];
} Graph;

void graph_init(Graph *g, int num_nodes, int num_links);
void graph_add_link(Graph *g, int a, int b, int bw, int delay, float fail_prob);
void graph_reset_loads(Graph *g);
int  graph_link_between(Graph *g, int a, int b);
void graph_print(Graph *g);

#endif
