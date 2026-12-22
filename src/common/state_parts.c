#include "common/state_parts.h"

#include <stdlib.h>
#include <string.h>

#define PARTS_MAX 96

static struct {
    const char *name;
    void *data;
    size_t size;
} s_parts[PARTS_MAX];
static int s_part_count;

void state_part_add(const char *name, void *data, size_t size) {
    for (int i = 0; i < s_part_count; i++) {
        if (s_parts[i].data == data) {
            return;
        }
    }
    if (s_part_count == PARTS_MAX) {
        abort(); /* a part left out would restore wrong, silently */
    }
    s_parts[s_part_count].name = name;
    s_parts[s_part_count].data = data;
    s_parts[s_part_count].size = size;
    s_part_count++;
}

size_t state_parts_size(void) {
    size_t total = 0;
    for (int i = 0; i < s_part_count; i++) {
        total += s_parts[i].size;
    }
    return total;
}

void state_parts_save(uint8_t *destination) {
    for (int i = 0; i < s_part_count; i++) {
        memcpy(destination, s_parts[i].data, s_parts[i].size);
        destination += s_parts[i].size;
    }
}

void state_parts_load(const uint8_t *source) {
    for (int i = 0; i < s_part_count; i++) {
        memcpy(s_parts[i].data, source, s_parts[i].size);
        source += s_parts[i].size;
    }
}

/* FNV-1a over every name and size, in order. */
uint32_t state_parts_layout(void) {
    uint32_t hash = 2166136261u;
    for (int i = 0; i < s_part_count; i++) {
        for (const char *c = s_parts[i].name; *c; c++) {
            hash = (hash ^ (uint8_t)*c) * 16777619u;
        }
        hash = (hash ^ (uint32_t)s_parts[i].size) * 16777619u;
    }
    return hash;
}
