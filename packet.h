#ifndef PACKET_H
#define PACKET_H

typedef enum {
    PKT_NORMAL,
    PKT_RESPONSE,
    PKT_ATTACK
} PacketType;

typedef struct Packet {
    int id;
    int src;
    int dst;
    int size;           /* arbitrary units, doesn't affect routing logic */
    int ttl;            /* decremented each hop; packet dropped when it hits 0 */
    int created_at;     /* tick it was generated */
    int delivered_at;   /* tick it reached dst, or -1 if not delivered */
    int hops;
    PacketType type;
    int dropped;
    int delivered;
    int next_hop;       /* node we're sending this to right now */
    int delay_accum;    /* running total of link delays encountered */
} Packet;

Packet *packet_create(int id, int src, int dst, int size, int ttl, int tick, PacketType type);
void packet_free(Packet *p);
void packet_print(Packet *p);

#endif
