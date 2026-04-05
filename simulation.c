#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include "simulation.h"
#include "graph.h"
#include "packet.h"
#include "queue.h"
#include "routing.h"
#include "events.h"
#include "stats.h"
#include "utils.h"

#define MAX_PACKETS_PER_TRIAL  16384
#define DEFAULT_TTL            20
#define N_WORKERS              4

/* the parent and children talk through pipes using these message types.
   each message is a fixed-size struct so reads and writes are simple. */
#define MSG_PROGRESS  1   /* worker telling parent how many it has done so far */
#define MSG_TRIAL     2   /* one completed trial's Stats */
#define MSG_DONE      3   /* worker is finished, no more messages coming */

typedef struct {
    int type;
    int trial_idx;   /* which global trial this Stats belongs to */
    int completed;   /* used by MSG_PROGRESS */
    Stats s;
} PipeMsg;

/* write exactly n bytes, retrying on short writes */
static int write_all(int fd, const void *buf, size_t n) {
    const char *p = (const char *)buf;
    size_t left = n;
    while (left > 0) {
        ssize_t w = write(fd, p, left);
        if (w <= 0) return 0;
        p    += w;
        left -= (size_t)w;
    }
    return 1;
}

/* read exactly n bytes, returns 0 on EOF or error */
static int read_all(int fd, void *buf, size_t n) {
    char *p = (char *)buf;
    size_t left = n;
    while (left > 0) {
        ssize_t r = read(fd, p, left);
        if (r <= 0) return 0;
        p    += r;
        left -= (size_t)r;
    }
    return 1;
}

static int send_msg(int fd, const PipeMsg *m) {
    return write_all(fd, m, sizeof(PipeMsg));
}

/* build a random connected network for this trial.
   we always start with a spanning tree to guarantee connectivity,
   then add extra links on top of that. */
void sim_build_network(Graph *g, SimConfig *cfg, unsigned int seed) {
    graph_init(g, cfg->num_nodes, cfg->num_links);

    int n = cfg->num_nodes;

    int order[MAX_NODES];
    for (int i = 0; i < n; i++) order[i] = i;
    shuffle(&seed, order, n);

    for (int i = 1; i < n; i++) {
        int a  = order[i];
        int b  = order[rand_int(&seed, 0, i - 1)];
        int bw    = rand_int(&seed, 3, 12);
        int delay = rand_int(&seed, 1, 5);
        float fp  = rand_float(&seed) * 0.08f;
        graph_add_link(g, a, b, bw, delay, fp);
    }

    /* keep trying to add extra links until we hit the target count */
    int extra    = cfg->num_links - (n - 1);
    int attempts = 0;
    while (extra > 0 && attempts < 500) {
        int a = rand_int(&seed, 0, n - 1);
        int b = rand_int(&seed, 0, n - 1);
        if (a == b || graph_link_between(g, a, b) >= 0) {
            attempts++;
            continue;
        }
        int bw    = rand_int(&seed, 2, 15);
        int delay = rand_int(&seed, 1, 6);
        float fp  = rand_float(&seed) * 0.1f;
        graph_add_link(g, a, b, bw, delay, fp);
        extra--;
        attempts = 0;
    }
}

/* generate new packets for this tick and drop them into source node queues */
void sim_generate_traffic(Graph *g, SimConfig *cfg, Stats *stats, int tick,
                          Packet **pkt_pool, int *pkt_count, int *next_id,
                          unsigned int *seed) {
    int clients[MAX_NODES], servers[MAX_NODES];
    int nc = 0, ns = 0;

    for (int i = 0; i < g->num_nodes; i++) {
        if (g->nodes[i].status == NODE_DOWN) continue;
        if (g->nodes[i].type == NODE_CLIENT) clients[nc++] = i;
        if (g->nodes[i].type == NODE_SERVER) servers[ns++] = i;
    }

    if (nc == 0 || ns == 0) return;

    /* add a little randomness to how many packets get generated each tick */
    int to_gen = cfg->traffic_rate + rand_int(seed, 0, cfg->traffic_rate / 2 + 1);

    for (int i = 0; i < to_gen; i++) {
        if (*pkt_count >= MAX_PACKETS_PER_TRIAL) break;

        int src = clients[rand_int(seed, 0, nc - 1)];
        int dst = servers[rand_int(seed, 0, ns - 1)];

        /* 15% of packets are responses going server -> client */
        PacketType ptype = PKT_NORMAL;
        if (rand_chance(seed, 0.15f)) {
            ptype = PKT_RESPONSE;
            int tmp = src; src = dst; dst = tmp;
        }

        if (src == dst) continue;

        int size = rand_int(seed, 1, 8);
        Packet *p = packet_create(*next_id, src, dst, size, DEFAULT_TTL, tick, ptype);
        if (!p) continue;

        (*next_id)++;
        stats->packets_generated++;

        if (g->nodes[src].status == NODE_UP) {
            if (!queue_enqueue(&g->nodes[src].queue, p)) {
                p->dropped = 1;
                stats_record_drop(stats);
                stats->queue_drops++;
            }
        } else {
            p->dropped = 1;
            stats_record_drop(stats);
            stats->no_route_drops++;
        }

        pkt_pool[*pkt_count] = p;
        (*pkt_count)++;
    }
}

/* process all node queues for one tick.
   we stage forwarded packets first so a packet can't be processed
   twice in the same tick by getting moved into a queue we haven't visited yet. */
void sim_process_queues(Graph *g, Stats *stats, int tick,
                        Packet **pkt_pool, int pkt_count) {
    (void)pkt_pool;
    (void)pkt_count;

    Packet *to_forward[MAX_NODES][MAX_QUEUE_SIZE];
    int fwd_count[MAX_NODES];
    memset(fwd_count, 0, sizeof(fwd_count));

    for (int ni = 0; ni < g->num_nodes; ni++) {
        Node *nd = &g->nodes[ni];

        if (nd->status == NODE_DOWN) {
            /* drain queued packets - they can't go anywhere */
            while (!queue_is_empty(&nd->queue)) {
                Packet *p = queue_dequeue(&nd->queue);
                if (p && !p->dropped && !p->delivered) {
                    p->dropped = 1;
                    stats_record_drop(stats);
                    stats->no_route_drops++;
                }
            }
            continue;
        }

        int processed = 0;
        while (!queue_is_empty(&nd->queue) && processed < nd->capacity) {
            Packet *p = queue_dequeue(&nd->queue);
            if (!p) break;
            if (p->dropped || p->delivered) continue;

            p->ttl--;
            if (p->ttl <= 0) {
                p->dropped = 1;
                stats_record_drop(stats);
                stats->ttl_drops++;
                processed++;
                continue;
            }

            if (ni == p->dst) {
                p->delivered    = 1;
                p->delivered_at = tick;
                stats_record_delivery(stats, p->created_at, p->delivered_at);
                processed++;
                continue;
            }

            int hop = routing_next_hop(g, ni, p->dst);
            if (hop == NO_PATH) {
                p->dropped = 1;
                stats_record_drop(stats);
                stats->no_route_drops++;
                processed++;
                continue;
            }

            int lid = graph_link_between(g, ni, hop);
            if (lid < 0 || !g->links[lid].active) {
                /* link just went down - requeue if there's room, otherwise drop */
                if (!queue_is_full(&nd->queue)) {
                    queue_enqueue(&nd->queue, p);
                } else {
                    p->dropped = 1;
                    stats_record_drop(stats);
                    stats->no_route_drops++;
                }
                processed++;
                continue;
            }

            if (g->links[lid].load >= g->links[lid].bandwidth) {
                p->dropped = 1;
                stats_record_drop(stats);
                stats->queue_drops++;
                processed++;
                continue;
            }

            g->links[lid].load++;
            p->hops        += 1;
            p->delay_accum += g->links[lid].delay;
            p->next_hop     = hop;

            if (fwd_count[hop] < MAX_QUEUE_SIZE) {
                to_forward[hop][fwd_count[hop]++] = p;
            } else {
                p->dropped = 1;
                stats_record_drop(stats);
                stats->queue_drops++;
            }

            nd->packets_forwarded++;
            processed++;
        }
    }

    /* now actually move the staged packets into their destination queues */
    for (int ni = 0; ni < g->num_nodes; ni++) {
        for (int j = 0; j < fwd_count[ni]; j++) {
            Packet *p = to_forward[ni][j];
            if (p->dropped || p->delivered) continue;
            if (!queue_enqueue(&g->nodes[ni].queue, p)) {
                p->dropped = 1;
                stats_record_drop(stats);
                stats->queue_drops++;
            }
        }
    }
}

/* run one complete trial: build the network, simulate ticks, collect stats */
void sim_run_trial(Graph *g, SimConfig *cfg, Stats *stats, int trial,
                   unsigned int seed) {
    (void)trial;
    stats_init(stats);
    sim_build_network(g, cfg, seed);

    /* track the first server we find as the "critical" one for reachability */
    int critical_server = -1;
    for (int i = 0; i < g->num_nodes; i++) {
        if (g->nodes[i].type == NODE_SERVER) {
            critical_server = i;
            break;
        }
    }

    EventConfig ecfg;
    ecfg.node_fail_prob   = cfg->fail_prob_node;
    ecfg.link_fail_prob   = cfg->fail_prob_link;
    ecfg.attack_prob      = cfg->attack_prob;
    ecfg.repair_time_node = cfg->repair_time_node;
    ecfg.repair_time_link = cfg->repair_time_link;

    Packet **pkt_pool = (Packet **)malloc(MAX_PACKETS_PER_TRIAL * sizeof(Packet *));
    if (!pkt_pool) {
        fprintf(stderr, "worker: out of memory for packet pool\n");
        return;
    }
    int pkt_count = 0;
    int next_id   = 0;

    for (int tick = 0; tick < cfg->ticks; tick++) {
        graph_reset_loads(g);

        events_apply_failures(g, &ecfg, stats, &seed);
        events_apply_attacks(g, &ecfg, stats, &seed);

        if (critical_server >= 0) {
            if (g->nodes[critical_server].status == NODE_DOWN) {
                stats->critical_server_unreachable = 1;
            } else {
                int reachable = 0;
                for (int i = 0; i < g->num_nodes && !reachable; i++) {
                    if (g->nodes[i].type == NODE_CLIENT &&
                        g->nodes[i].status == NODE_UP)
                        reachable = routing_is_reachable(g, i, critical_server);
                }
                if (!reachable)
                    stats->critical_server_unreachable = 1;
            }
        }

        sim_generate_traffic(g, cfg, stats, tick,
                             pkt_pool, &pkt_count, &next_id, &seed);
        sim_process_queues(g, stats, tick, pkt_pool, pkt_count);
        events_tick_repairs(g);
    }

    /* run a few extra drain ticks so packets that are almost there can finish */
    for (int i = 0; i < 15; i++)
        sim_process_queues(g, stats, cfg->ticks + i, pkt_pool, pkt_count);

    /* anything still in-flight at this point we count as lost */
    for (int i = 0; i < pkt_count; i++) {
        Packet *p = pkt_pool[i];
        if (p && !p->delivered && !p->dropped) {
            p->dropped = 1;
            stats_record_drop(stats);
            stats->no_route_drops++;
        }
    }

    for (int i = 0; i < pkt_count; i++) packet_free(pkt_pool[i]);
    free(pkt_pool);
}

/* each child process runs this.
   it handles a slice of the total trials, sending each result back to
   the parent through a pipe as a PipeMsg. */
static void worker_run(int pipe_fd, SimConfig *cfg,
                       int start, int count, unsigned int base_seed) {
    Graph *g = (Graph *)malloc(sizeof(Graph));
    if (!g) {
        fprintf(stderr, "worker: failed to allocate graph\n");
        _exit(1);
    }

    int progress_interval = count / 10;
    if (progress_interval < 1) progress_interval = 1;

    PipeMsg msg;

    for (int i = 0; i < count; i++) {
        int global_idx = start + i;

        /* each trial gets its own seed derived from the base so results
           are reproducible but every trial is genuinely independent */
        unsigned int trial_seed = base_seed ^ (unsigned int)(global_idx * 2654435761u);

        Stats s;
        sim_run_trial(g, cfg, &s, global_idx + 1, trial_seed);

        memset(&msg, 0, sizeof(msg));
        msg.type      = MSG_TRIAL;
        msg.trial_idx = global_idx;
        msg.s         = s;
        if (!send_msg(pipe_fd, &msg)) break;

        if ((i + 1) % progress_interval == 0) {
            memset(&msg, 0, sizeof(msg));
            msg.type      = MSG_PROGRESS;
            msg.completed = i + 1;
            if (!send_msg(pipe_fd, &msg)) break;
        }
    }

    memset(&msg, 0, sizeof(msg));
    msg.type = MSG_DONE;
    send_msg(pipe_fd, &msg);

    free(g);
    _exit(0);
}

/* top-level runner.
   forks N_WORKERS children, gives each a slice of the trial range,
   then sits in a select() loop collecting results until everyone is done. */
void sim_run(SimConfig *cfg) {
    int total = cfg->trials;
    int nw    = N_WORKERS;
    if (nw > total) nw = total;

    printf("starting monte carlo simulation: %d trials x %d ticks  (%d workers)\n\n",
           total, cfg->ticks, nw);

    Stats *trial_stats = (Stats *)calloc((size_t)total, sizeof(Stats));
    if (!trial_stats) {
        fprintf(stderr, "failed to allocate stats array\n");
        return;
    }

    int    pipes[N_WORKERS][2];
    pid_t  pids[N_WORKERS];

    unsigned int base_seed = (unsigned int)time_ms();
    long t_start = time_ms();

    for (int w = 0; w < nw; w++) {
        if (pipe(pipes[w]) < 0) {
            perror("pipe");
            free(trial_stats);
            return;
        }

        /* divide work as evenly as possible; workers with index < remainder
           get one extra trial to soak up any leftover */
        int slice    = total / nw;
        int rem      = total % nw;
        int count    = slice + (w < rem ? 1 : 0);
        int start    = 0;
        for (int k = 0; k < w; k++)
            start += slice + (k < rem ? 1 : 0);

        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            free(trial_stats);
            return;
        }

        if (pid == 0) {
            /* child: close all read ends and any write ends we don't own */
            for (int k = 0; k < nw; k++) {
                close(pipes[k][0]);
                if (k != w) close(pipes[k][1]);
            }
            worker_run(pipes[w][1], cfg, start, count, base_seed);
            /* worker_run exits via _exit, never returns */
        }

        /* parent closes its copy of the write end */
        close(pipes[w][1]);
        pids[w] = pid;
    }

    /* collect results from all workers using select() so we don't
       block waiting on one slow worker while others have data ready */
    int done_count  = 0;
    int trials_done = 0;

    int progress_step = total / 10;
    if (progress_step < 1) progress_step = 1;
    int next_progress = progress_step;

    while (done_count < nw) {
        fd_set rfds;
        FD_ZERO(&rfds);
        int maxfd = -1;

        for (int w = 0; w < nw; w++) {
            if (pipes[w][0] >= 0) {
                FD_SET(pipes[w][0], &rfds);
                if (pipes[w][0] > maxfd) maxfd = pipes[w][0];
            }
        }

        if (maxfd < 0) break;

        int sel = select(maxfd + 1, &rfds, NULL, NULL, NULL);
        if (sel < 0) break;

        for (int w = 0; w < nw; w++) {
            if (pipes[w][0] < 0) continue;
            if (!FD_ISSET(pipes[w][0], &rfds)) continue;

            PipeMsg msg;
            if (!read_all(pipes[w][0], &msg, sizeof(PipeMsg))) {
                /* pipe closed unexpectedly - treat as done */
                close(pipes[w][0]);
                pipes[w][0] = -1;
                done_count++;
                continue;
            }

            switch (msg.type) {
                case MSG_TRIAL:
                    if (msg.trial_idx >= 0 && msg.trial_idx < total)
                        trial_stats[msg.trial_idx] = msg.s;
                    trials_done++;
                    while (trials_done >= next_progress && next_progress <= total) {
                        printf("  completed %d / %d trials\n", trials_done, total);
                        fflush(stdout);
                        next_progress += progress_step;
                    }
                    break;

                case MSG_PROGRESS:
                    /* we track progress ourselves via MSG_TRIAL so ignore these */
                    break;

                case MSG_DONE:
                    close(pipes[w][0]);
                    pipes[w][0] = -1;
                    done_count++;
                    break;

                default:
                    close(pipes[w][0]);
                    pipes[w][0] = -1;
                    done_count++;
                    break;
            }
        }
    }

    for (int w = 0; w < nw; w++) {
        int status;
        waitpid(pids[w], &status, 0);
    }

    long t_end = time_ms();

    Stats aggregate;
    stats_init(&aggregate);
    for (int t = 0; t < total; t++)
        stats_aggregate(&aggregate, &trial_stats[t]);

    stats_print_final(&aggregate, total);
    printf("wall time: %ld ms  (%d parallel workers)\n\n", t_end - t_start, nw);

    if (cfg->write_csv)
        stats_write_csv(trial_stats, total, cfg->csv_filename);

    free(trial_stats);
}
