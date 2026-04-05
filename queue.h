#ifndef QUEUE_H
#define QUEUE_H

#include "packet.h"
#include "graph.h"

/* circular buffer queue - defined in graph.h as PacketQueue,
   these are just the function prototypes */
int      queue_enqueue(PacketQueue *q, Packet *p);
Packet  *queue_dequeue(PacketQueue *q);
int      queue_is_empty(PacketQueue *q);
int      queue_is_full(PacketQueue *q);
void     queue_init(PacketQueue *q);

#endif
