/*
 * monte carlo network resilience simulator
 *
 * simulates a computer network as a graph under random traffic, node/link
 * failures, congestion, and DDoS-style attack bursts. runs many independent
 * trials with different random seeds and aggregates statistics across all of
 * them to characterize network resilience.
 *
 * build:  make
 * run:    make run
 *    or:  ./netmc [options]
 *
 * options:
 *   -n <nodes>       number of nodes        (default 20)
 *   -l <links>       number of links        (default 35)
 *   -t <ticks>       ticks per trial        (default 200)
 *   -T <trials>      number of MC trials    (min 100, no upper limit; prompted if omitted)
 *   -r <rate>        packets/tick           (default 5)
 *   -f <prob>        node failure prob      (default 0.01)
 *   -F <prob>        link failure prob      (default 0.015)
 *   -a <prob>        attack event prob      (default 0.03)
 *   -R <ticks>       node repair time       (default 15)
 *   -L <ticks>       link repair time       (default 8)
 *   -o <file>        write CSV output to file
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "simulation.h"

static void usage(const char *prog) {
    fprintf(stderr,
        "usage: %s [-n nodes] [-l links] [-t ticks] [-T trials]\n"
        "          [-r rate] [-f node_fail_p] [-F link_fail_p] [-a attack_p]\n"
        "          [-R node_repair] [-L link_repair] [-o csv_file]\n",
        prog);
}

static void defaults(SimConfig *cfg) {
    cfg->num_nodes       = 20;
    cfg->num_links       = 35;
    cfg->ticks           = 200;
    cfg->trials          = 0;      /* 0 means not set yet — will prompt */
    cfg->traffic_rate    = 5;
    cfg->fail_prob_node  = 0.01f;
    cfg->fail_prob_link  = 0.015f;
    cfg->attack_prob     = 0.03f;
    cfg->repair_time_node = 15;
    cfg->repair_time_link = 8;
    cfg->write_csv       = 0;
    strcpy(cfg->csv_filename, "results.csv");
}

static void print_config(SimConfig *cfg) {
    printf("configuration:\n");
    printf("  nodes:           %d\n", cfg->num_nodes);
    printf("  links:           %d\n", cfg->num_links);
    printf("  ticks/trial:     %d\n", cfg->ticks);
    printf("  trials:          %d\n", cfg->trials);
    printf("  traffic rate:    %d pkts/tick\n", cfg->traffic_rate);
    printf("  node fail prob:  %.4f\n", cfg->fail_prob_node);
    printf("  link fail prob:  %.4f\n", cfg->fail_prob_link);
    printf("  attack prob:     %.4f\n", cfg->attack_prob);
    printf("  node repair:     %d ticks\n", cfg->repair_time_node);
    printf("  link repair:     %d ticks\n", cfg->repair_time_link);
    if (cfg->write_csv)
        printf("  csv output:      %s\n", cfg->csv_filename);
    printf("\n");
}

static int parse_args(int argc, char **argv, SimConfig *cfg) {
    for (int i = 1; i < argc; i++) {
        if (argv[i][0] != '-' || argv[i][1] == '\0') {
            fprintf(stderr, "unknown argument: %s\n", argv[i]);
            return 0;
        }
        char flag = argv[i][1];
        if (i + 1 >= argc && strchr("nltrfFaTRL", flag)) {
            fprintf(stderr, "flag -%c requires a value\n", flag);
            return 0;
        }
        switch (flag) {
            case 'n': cfg->num_nodes        = atoi(argv[++i]); break;
            case 'l': cfg->num_links        = atoi(argv[++i]); break;
            case 't': cfg->ticks            = atoi(argv[++i]); break;
            case 'T': cfg->trials           = atoi(argv[++i]); break;
            case 'r': cfg->traffic_rate     = atoi(argv[++i]); break;
            case 'f': cfg->fail_prob_node   = (float)atof(argv[++i]); break;
            case 'F': cfg->fail_prob_link   = (float)atof(argv[++i]); break;
            case 'a': cfg->attack_prob      = (float)atof(argv[++i]); break;
            case 'R': cfg->repair_time_node = atoi(argv[++i]); break;
            case 'L': cfg->repair_time_link = atoi(argv[++i]); break;
            case 'o':
                cfg->write_csv = 1;
                strncpy(cfg->csv_filename, argv[++i], 127);
                cfg->csv_filename[127] = '\0';
                break;
            case 'h':
                usage(argv[0]);
                return 0;
            default:
                fprintf(stderr, "unknown flag: -%c\n", flag);
                return 0;
        }
    }
    return 1;
}

/* asks the user how many trials to run if they didn't pass -T */
static void flush_line(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

static int prompt_trials(void) {
    int trials = 0;

    printf("how many Monte Carlo trials would you like to run?\n\n");
    printf("  [1] 100 trials  - quick estimate, higher variance\n");
    printf("  [2] 500 trials  - good balance of speed and accuracy\n");
    printf("  [3] 1000 trials - high confidence, slower\n");
    printf("  [4] 5000 trials - very stable results, takes a while\n");
    printf("  [5] custom      - enter your own number (minimum 100)\n");
    printf("\n");

    while (1) {
        printf("select an option [1-5]: ");
        fflush(stdout);

        int choice = 0;
        if (scanf("%d", &choice) != 1) {
            flush_line();
            printf("  please enter a number between 1 and 5.\n");
            continue;
        }
        flush_line();

        switch (choice) {
            case 1: trials = 100;  break;
            case 2: trials = 500;  break;
            case 3: trials = 1000; break;
            case 4: trials = 5000; break;
            case 5:
                while (1) {
                    printf("  enter number of trials (minimum 100): ");
                    fflush(stdout);
                    if (scanf("%d", &trials) != 1) {
                        flush_line();
                        printf("  please enter a whole number.\n");
                        continue;
                    }
                    flush_line();
                    if (trials < 100) {
                        printf("  minimum is 100, try again.\n");
                        continue;
                    }
                    break;
                }
                break;
            default:
                printf("  invalid option, choose 1 through 5.\n");
                continue;
        }

        printf("\n  running %d trials. starting simulation...\n\n", trials);
        break;
    }

    return trials;
}

static int validate_config(SimConfig *cfg) {
    if (cfg->num_nodes < 3 || cfg->num_nodes > MAX_NODES) {
        fprintf(stderr, "nodes must be between 3 and %d\n", MAX_NODES);
        return 0;
    }
    /* need at least a spanning tree worth of links */
    if (cfg->num_links < cfg->num_nodes - 1) {
        fprintf(stderr, "need at least %d links for %d nodes\n",
                cfg->num_nodes - 1, cfg->num_nodes);
        return 0;
    }
    if (cfg->num_links > MAX_LINKS) {
        fprintf(stderr, "max links is %d\n", MAX_LINKS);
        return 0;
    }
    if (cfg->ticks < 1) {
        fprintf(stderr, "ticks must be >= 1\n");
        return 0;
    }
    /* trials == 0 means not yet set; it will be prompted for in main */
    if (cfg->trials != 0 && cfg->trials < 100) {
        fprintf(stderr, "trials must be >= 100\n");
        return 0;
    }
    if (cfg->traffic_rate < 1) {
        fprintf(stderr, "traffic rate must be >= 1\n");
        return 0;
    }
    if (cfg->fail_prob_node < 0 || cfg->fail_prob_node > 1 ||
        cfg->fail_prob_link < 0 || cfg->fail_prob_link > 1 ||
        cfg->attack_prob    < 0 || cfg->attack_prob    > 1) {
        fprintf(stderr, "probabilities must be in [0, 1]\n");
        return 0;
    }
    return 1;
}

int main(int argc, char **argv) {
    SimConfig cfg;
    defaults(&cfg);

    if (!parse_args(argc, argv, &cfg)) {
        usage(argv[0]);
        return 1;
    }

    if (!validate_config(&cfg)) {
        return 1;
    }

    printf("=== monte carlo network resilience simulator ===\n\n");

    /* if the user didn't pass -T, ask them now */
    if (cfg.trials == 0)
        cfg.trials = prompt_trials();

    print_config(&cfg);

    sim_run(&cfg);

    return 0;
}
