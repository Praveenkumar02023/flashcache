
#include "zset.h"

#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Convert an embedded node pointer back to its containing object.
#define ZSET_CONTAINER_OF(ptr, type, member) \
    ((type *)((char *)(ptr) - offsetof(type, member)))

// --------------------------------------------------
// 1. Hash function
// --------------------------------------------------

static uint64_t zset_hash(const char *data, size_t len) {
    uint64_t h = 14695981039346656037ULL;

    for (size_t i = 0; i < len; i++) {
        h ^= (uint8_t)data[i];
        h *= 1099511628211ULL;
    }

    return h;
}

// --------------------------------------------------
// 2. Allocate and free ZNode
// --------------------------------------------------

static ZNode *znode_new(
    const char *name,
    size_t len,
    double score
) {
    ZNode *node = (ZNode *)malloc(sizeof(ZNode) + len);

    if (!node) {
        return NULL;
    }

    avl_init(&node->tree);

    node->hmap.next = NULL;
    node->hmap.hcode = zset_hash(name, len);

    node->score = score;
    node->len = len;

    memcpy(node->name, name, len);

    return node;
}

static void znode_del(ZNode *node) {
    free(node);
}

// --------------------------------------------------
// 3. Hash table lookup helper
// --------------------------------------------------

struct HKey {
    HNode node;
    const char *name = NULL;
    size_t len = 0;
};

static bool hcmp(HNode *node, HNode *key) {
    ZNode *znode =
        ZSET_CONTAINER_OF(node, ZNode, hmap);

    HKey *hkey =
        ZSET_CONTAINER_OF(key, HKey, node);

    if (znode->len != hkey->len) {
        return false;
    }

    return memcmp(
        znode->name,
        hkey->name,
        znode->len
    ) == 0;
}

// --------------------------------------------------
// 4. Compare two ZNodes by (score, name)
// --------------------------------------------------

static bool zless(
    const ZNode *a,
    const ZNode *b
) {
    if (a->score != b->score) {
        return a->score < b->score;
    }

    size_t min_len =
        a->len < b->len ? a->len : b->len;

    int cmp = memcmp(a->name, b->name, min_len);

    if (cmp != 0) {
        return cmp < 0;
    }

    return a->len < b->len;
}

// --------------------------------------------------
// 5. Insert a node into the AVL tree
// --------------------------------------------------

static void tree_insert(ZSet *zset, ZNode *node) {
    AVLNode *parent = NULL;
    AVLNode **from = &zset->root;

    while (*from) {
        parent = *from;

        ZNode *current =
            ZSET_CONTAINER_OF(parent, ZNode, tree);

        from = zless(node, current)
            ? &parent->left
            : &parent->right;
    }

    *from = &node->tree;
    node->tree.parent = parent;

    zset->root = avl_fix(&node->tree);
}

// --------------------------------------------------
// 6. Update an existing node's score
// --------------------------------------------------

static void zset_update(
    ZSet *zset,
    ZNode *node,
    double score
) {
    // Remove from its old AVL position.
    zset->root = avl_del(&node->tree);

    // Reset the embedded AVL node.
    avl_init(&node->tree);

    // Update the score.
    node->score = score;

    // Insert at its new sorted position.
    tree_insert(zset, node);
}

// --------------------------------------------------
// 7. Lookup a node using its name
// --------------------------------------------------

ZNode *zset_lookup(
    ZSet *zset,
    const char *name,
    size_t len
) {
    HKey key = {};

    key.node.hcode = zset_hash(name, len);
    key.name = name;
    key.len = len;

    HNode *found = hm_lookup(
        &zset->hmap,
        &key.node,
        &hcmp
    );

    return found
        ? ZSET_CONTAINER_OF(found, ZNode, hmap)
        : NULL;
}

// --------------------------------------------------
// 8. Insert a new node or update an existing node
// --------------------------------------------------

bool zset_insert(
    ZSet *zset,
    const char *name,
    size_t len,
    double score
) {
    // Check whether this name already exists.
    ZNode *node = zset_lookup(zset, name, len);

    if (node) {
        zset_update(zset, node, score);
        return false;
    }

    // Allocate a new node.
    node = znode_new(name, len, score);

    if (!node) {
        return false;
    }

    // Insert the same object into both indexes.
    hm_insert(&zset->hmap, &node->hmap);
    tree_insert(zset, node);

    return true;
}

// --------------------------------------------------
// 9. Delete a node from both indexes
// --------------------------------------------------

void zset_delete(ZSet *zset, ZNode *node) {
    // Prepare a temporary hash-table key.
    HKey key = {};

    key.node.hcode = node->hmap.hcode;
    key.name = node->name;
    key.len = node->len;

    // Remove from the hash table.
    HNode *found = hm_delete(
        &zset->hmap,
        &key.node,
        &hcmp
    );

    assert(found == &node->hmap);

    // Remove from the AVL tree.
    zset->root = avl_del(&node->tree);

    // Release memory.
    znode_del(node);
}

// --------------------------------------------------
// 10. Clear the complete sorted set
// --------------------------------------------------

void zset_clear(ZSet *zset) {
    while (zset->root) {
        ZNode *node =
            ZSET_CONTAINER_OF(zset->root, ZNode, tree);

        zset_delete(zset, node);
    }
}


ZNode *zset_seekge(
    ZSet *zset,
    double score,
    const char *name,
    size_t len
) {
    AVLNode *cur = zset->root;
    AVLNode *found = NULL;

    // Temporary comparison key.
    ZNode key = {};
    key.score = score;
    key.len = len;

    // We only use the name for comparison.
    // Do not copy it into key.name (flexible array).
    //
    // Instead, compare manually below.

    while (cur) {
        ZNode *node =
            ZSET_CONTAINER_OF(cur, ZNode, tree);

        bool less = false;

        if (node->score != score) {
            less = node->score < score;
        } else {
            size_t min_len =
                node->len < len ? node->len : len;

            int cmp = memcmp(node->name, name, min_len);

            if (cmp != 0) {
                less = cmp < 0;
            } else {
                less = node->len < len;
            }
        }

        if (less) {
            cur = cur->right;
        } else {
            found = cur;
            cur = cur->left;
        }
    }

    return found
        ? ZSET_CONTAINER_OF(found, ZNode, tree)
        : NULL;
}

ZNode *znode_offset(ZNode *node, int64_t offset) {
    if (!node) {
        return NULL;
    }

    AVLNode *result = avl_offset(&node->tree, offset);

    return result
        ? ZSET_CONTAINER_OF(result, ZNode, tree)
        : NULL;
}