#include <stdio.h>
#include <stdlib.h>
#include "packet.h"

Packet *packet_create(int id, int src, int dst, int size, int ttl, int tick, PacketType type) {
    Packet *p = (Packet *)malloc(sizeof(Packet));
    if (!p) return NULL;

    p->id          = id;
    p->src         = src;
    p->dst         = dst;
    p->size        = size;
    p->ttl         = ttl;
    p->created_at  = tick;
    p->delivered_at = -1;
    p->hops        = 0;
    p->type        = type;
    p->dropped     = 0;
    p->delivered   = 0;
    p->next_hop    = -1;
    p->delay_accum = 0;

    return p;
}

void packet_free(Packet *p) {
    free(p);
}

/* mostly used for debugging individual packets */
void packet_print(Packet *p) {
    const char *t = "normal";
    if (p->type == PKT_RESPONSE) t = "response";
    if (p->type == PKT_ATTACK)   t = "attack";

    printf("pkt %d [%s] %d->%d ttl=%d hops=%d born=%d %s\n",
           p->id, t, p->src, p->dst, p->ttl, p->hops, p->created_at,
           p->dropped ? "dropped" : (p->delivered ? "delivered" : "in-flight"));
}
