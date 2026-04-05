#include "queue.h"

void queue_init(PacketQueue *q) {
    q->head  = 0;
    q->tail  = 0;
    q->count = 0;
}

int queue_is_empty(PacketQueue *q) {
    return q->count == 0;
}

int queue_is_full(PacketQueue *q) {
    return q->count >= MAX_QUEUE_SIZE;
}

/* returns 1 if the packet was queued, 0 if the queue was already full */
int queue_enqueue(PacketQueue *q, Packet *p) {
    if (queue_is_full(q)) return 0;
    q->items[q->tail] = p;
    q->tail = (q->tail + 1) % MAX_QUEUE_SIZE;
    q->count++;
    return 1;
}

/* returns NULL if the queue is empty */
Packet *queue_dequeue(PacketQueue *q) {
    if (queue_is_empty(q)) return NULL;
    Packet *p = q->items[q->head];
    q->head = (q->head + 1) % MAX_QUEUE_SIZE;
    q->count--;
    return p;
}
