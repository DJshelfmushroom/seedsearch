#pragma once
#include "util.h"

#ifndef SEEDSEARCH_PARSEARGS_H
#define SEEDSEARCH_PARSEARGS_H
#include <stdbool.h>

int parse_group(char *text, Group *g);
int64_t parse_args(int argc, char **argv, char** patterns, int64_t* endseed, int64_t* maxhits, enum BiomeID* biome, bool* json);
#endif //SEEDSEARCH_PARSEARGS_H
