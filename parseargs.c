#include "parseargs.h"
#include "util.h"
#include <stdio.h>
#include <unistd.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <getopt.h>
#include <limits.h>

int parse_group(char *text, Group *g) {
    g->count = 0;
    // loop through the text, splitting by "+". when strtok returns NULL, the loop exits.
    for (char *term = strtok(text, "+"); term; term = strtok(NULL, "+"), g->count++) {
        if (g->count >= MAX_TERMS) return term - text; // improper group, too many terms.
        Term* t = &(g->terms[g->count]);
        t->dist = 96;
        t->from = FROM_SPAWN;
        char* at = strchr(term, '@');
        if (at != NULL) {
            *at = '\0'; // structure:123@anchor becomes "structure:123" and "anchor"
            int anchor = str2struct(at + 1);
            if (anchor < 0) return at + 1 - text; // anchor isn't a structure
            // get the closest anchor (not the first)
            for (int k = g->count - 1; k >= 0 && t->from == FROM_SPAWN; k--) {
                if (g->terms[k].type == anchor) t->from = k;
            }
            if (t->from == FROM_SPAWN) return at + 1 - text; // anchor has to come earlier in the group
        }
        char* colon = strchr(term, ':');
        if (colon != NULL){
            // there is a colon, but we can't use strtok again. split the string at the colon by replacing the colon with a null terminator, splitting it into two strings.
            *colon = '\0'; // structure:123 becomes "structure" and "123"
            int64_t dist;
            if (!parse_i64(colon + 1, &dist) || dist <= 0 || dist > 2048) {
                return colon + 1 - text; // not a number, or not a sensible distance
            }
            t->dist = (int)dist;
        }
        t->type = str2struct(term);
        if (t->type == 20 || t->type == 21) return term - text; // end gateway or end city TODO:implement
        StructureConfig sc;
        if (t->type < 0 || !getConfig(t->type, &sc)) return term - text; // not a structure
    }
    return g->count > 0?-1:0; // false for an empty group
}

static void usage(FILE* out, const char* prog) {
    fprintf(out, "\nusage: %s [options] <filter> [filter]...\n\n"
                 "Options:\n"
                 "  -s, --seed=SEED    first seed to check (default: random)\n"
                 "  -e, --end=SEED     last seed to check, included (default: run until Ctrl-C)\n"
                 "  -m, --max-hits=N   stop after N hits (default: unlimited)\n"
                 "  -b, --biome=NAME   only accept seeds whose spawn is in this overworld biome\n"
                 "  -o, --outfile=FILE send output to a file instead of stdout\n"
                 "  -j, --json         output as json\n"
                 "  -l, --list         list all avaliable structures\n"
                 "  -h, --help         show this help\n\n"
                 "A filter is a list of structure names joined with + signs, each with an optional :distance to check from spawn (default 96, max 2048).\n"
                 "For example, ruined_portal+fortress:128\n\n"
                 "Add @name after a structure to measure its distance from an earlier structure in the group instead of from spawn.\n"
                 "For example, ruined_portal+bastion_remnant:64@ruined_portal+fortress:128@bastion_remnant\n\n"
                 "Separate filters with spaces to accept seeds that match any of them.\n", prog);
}

static void list(FILE* out) {
    fprintf(out, "\nAvailable structures:\n");
    for (int i = 0; i < FEATURE_NUM; i++) {
        const char* str = struct2str(i);
        if (str == NULL) continue;
        StructureConfig sc;
        if (!(getStructureConfig(i, MC, &sc) && sc.dim != DIM_END)) continue;
        fprintf(out, "\t%s\n", struct2str(i));
    }
}

int64_t parse_args(int argc, char *argv[], char* patterns[], int64_t* endseed, int64_t* maxhits, enum BiomeID* biome, bool* json) {
    int opt;
    static struct option longopts[] = {
        {"help", no_argument, 0, 'h'},
        {"list", no_argument, 0, 'l'},
        {"seed", required_argument, 0, 's'},
        {"end", required_argument, 0, 'e'},
        {"max-hits", required_argument, 0, 'm'},
        {"biome", required_argument, 0, 'b'},
        {"json", no_argument, 0, 'j'},
        {"out", required_argument, 0, 'o'},
        {0,0,0,0}
    };
    uint64_t rng;
    setSeed(&rng, time(NULL));
    int64_t seed = (int64_t) nextLong(&rng);
    while ((opt = getopt_long(argc, argv, "s:e:m:b:jo:hl", longopts, NULL)) != -1) {
        switch (opt) {
            case 's':
                if (!parse_i64(optarg, &seed)) {
                    fprintf(stderr, "invalid seed: %s\n", optarg);
                    exit(1);
                }
                break;
            case 'e':
                if (!parse_i64(optarg, endseed)) {
                    fprintf(stderr, "invalid end seed: %s\n", optarg);
                    exit(1);
                }
                break;
            case 'h':
                usage(stderr, argv[0]);
                exit(0);
                break;
            case 'm':
                if (!parse_i64(optarg, maxhits) || *maxhits < 0 || *maxhits > INT_MAX) {
                    fprintf(stderr, "invalid max hits value: %s\n", optarg);
                    exit(1);
                }
                break;
            case 'l':
                list(stdout);
                exit(0);
                break;
            case 'b':
                if (!biomeExists(MC,str2biome(optarg))) {
                    fprintf(stderr, "invalid biome value: %s\n", optarg);
                    exit(1);
                } else if (getDimension(str2biome(optarg)) != DIM_OVERWORLD) {
                    fprintf(stderr, "not an overworld biome: %s (spawn is always in the overworld)\n", optarg);
                    exit(1);
                } else {
                    *biome = str2biome(optarg);
                }
                break;
            case 'j':
                *json = true;
                break;
            case 'o':
                outfile = fopen(optarg, "a");
                if (outfile == NULL) {
                    fprintf(stderr, "invalid outfile %s\n", optarg);
                    exit(1);
                }
                break;
            case '?':
                usage(stderr, argv[0]);
                exit(1);
                break;
            default:
                fprintf(stderr, "%s: bug: unhandled option value %d\n", argv[0], opt);
                abort();
        }
    }
    if (*endseed < seed) {
        fprintf(stderr, "end seed must be larger than starting seed: %"PRId64" < %"PRId64"\n", *endseed, seed);
        exit(1);
    }
    if (optind >= argc) { // nothing to search for
        usage(stderr, argv[0]);
        exit(1);
    }
    int c = 0;
    for (int i = optind; i < argc; i++, c++) {
        patterns[c] = argv[i];
    }
    patterns[c] = NULL;
    return seed;
}