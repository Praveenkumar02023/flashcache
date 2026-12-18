
#pragma once

#include "avl.h"
#include "hashtable.h"

#include <stddef.h>
#include <stdint.h>

// Sorted Set: maintains two indexes.
struct ZSet {
    AVLNode *root = NULL;
    HMap hmap;
};

// One element in the sorted set.
struct ZNode {
    AVLNode tree;
    HNode hmap;

    double score = 0;
    size_t len = 0;

    char name[0];
};

// Insert a new element or update an existing element.
bool zset_insert(
    ZSet *zset,
    const char *name,
    size_t len,
    double score
);

// Find an element using its name.
ZNode *zset_lookup(
    ZSet *zset,
    const char *name,
    size_t len
);

// Remove an element from the sorted set.
void zset_delete(
    ZSet *zset,
    ZNode *node
);

// Release all elements and reset the sorted set.
void zset_clear(ZSet *zset);


// Find the first element >= (score, name).
ZNode *zset_seekge(
    ZSet *zset,
    double score,
    const char *name,
    size_t len
);

// Move relative to the given node.
ZNode *znode_offset(ZNode *node, int64_t offset);