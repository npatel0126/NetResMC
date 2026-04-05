#ifndef ROUTING_H
#define ROUTING_H

#include "graph.h"
#include "packet.h"

#define NO_PATH -1

/* returns the next node a packet should go to on its way from src to dst,
   or NO_PATH if there's no route available right now */
int routing_next_hop(Graph *g, int src, int dst);

/* does a BFS and fills path[] with the node ids in order.
   returns the path length, or 0 if dst isn't reachable */
int routing_shortest_path(Graph *g, int src, int dst, int *path, int max_len);

/* quick yes/no reachability check */
int routing_is_reachable(Graph *g, int src, int dst);

#endif
