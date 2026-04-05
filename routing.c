#include <string.h>
#include "routing.h"

/* BFS from src to dst, only walking links and nodes that are currently up.
   fills path[] with node ids and returns the length, or 0 if no path. */
int routing_shortest_path(Graph *g, int src, int dst, int *path, int max_len) {
    if (src == dst) {
        if (max_len > 0) path[0] = src;
        return 1;
    }

    int visited[MAX_NODES];
    int prev[MAX_NODES];
    int bfsq[MAX_NODES];
    memset(visited, 0, sizeof(visited));
    memset(prev, -1, sizeof(prev));

    int head = 0, tail = 0;
    bfsq[tail++] = src;
    visited[src] = 1;

    while (head < tail) {
        int cur = bfsq[head++];
        if (cur == dst) break;

        for (int nb = 0; nb < g->num_nodes; nb++) {
            if (visited[nb]) continue;
            int lid = graph_link_between(g, cur, nb);
            if (lid < 0) continue;
            if (!g->links[lid].active) continue;
            if (g->nodes[nb].status == NODE_DOWN) continue;
            visited[nb] = 1;
            prev[nb] = cur;
            bfsq[tail++] = nb;
        }
    }

    if (!visited[dst]) return 0;

    /* walk backwards from dst to src to reconstruct the path */
    int tmp[MAX_NODES];
    int len = 0;
    int cur = dst;
    while (cur != -1) {
        tmp[len++] = cur;
        cur = prev[cur];
    }

    if (len > max_len) return 0;

    /* reverse so path goes src -> dst */
    for (int i = 0; i < len; i++)
        path[i] = tmp[len - 1 - i];

    return len;
}

int routing_next_hop(Graph *g, int src, int dst) {
    if (src == dst) return dst;
    if (g->nodes[src].status == NODE_DOWN) return NO_PATH;
    if (g->nodes[dst].status == NODE_DOWN) return NO_PATH;

    int path[MAX_NODES];
    int len = routing_shortest_path(g, src, dst, path, MAX_NODES);
    if (len < 2) return NO_PATH;
    return path[1];
}

int routing_is_reachable(Graph *g, int src, int dst) {
    int path[MAX_NODES];
    return routing_shortest_path(g, src, dst, path, MAX_NODES) > 0;
}
