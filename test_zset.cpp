
#include "zset.h"

#include <cassert>
#include <cstddef>
#include <iostream>
#include <set>
#include <string>
#include <vector>

#define CONTAINER_OF(ptr, type, member) \
    ((type *)((char *)(ptr) - offsetof(type, member)))

static ZNode *to_znode(AVLNode *node) {
    return CONTAINER_OF(node, ZNode, tree);
}

// Collect elements using AVL inorder traversal.
static void inorder(
    AVLNode *root,
    std::vector<std::pair<double, std::string>> &result
) {
    if (!root) return;

    inorder(root->left, result);

    ZNode *node = to_znode(root);

    result.push_back({
        node->score,
        std::string(node->name, node->len)
    });

    inorder(root->right, result);
}

// Verify AVL ordering and subtree counts.
static void verify_tree(ZSet &zset) {
    std::vector<std::pair<double, std::string>> actual;
    inorder(zset.root, actual);

    assert(std::is_sorted(actual.begin(), actual.end()));

    assert((size_t)avl_cnt(zset.root) == actual.size());

    for (const auto &[score, name] : actual) {
        ZNode *node = zset_lookup(
            &zset,
            name.data(),
            name.size()
        );

        assert(node != nullptr);
        assert(node->score == score);
    }
}

int main() {
    ZSet zset;

    std::cout << "Test 1: Insert elements\n";

    assert(zset_insert(&zset, "Aman", 4, 80));
    assert(zset_insert(&zset, "Rahul", 5, 90));
    assert(zset_insert(&zset, "Karan", 5, 70));

    assert(hm_size(&zset.hmap) == 3);
    verify_tree(zset);

    std::cout << "Test 2: Lookup by name\n";

    ZNode *aman = zset_lookup(&zset, "Aman", 4);
    assert(aman != nullptr);
    assert(aman->score == 80);

    assert(zset_lookup(&zset, "Unknown", 7) == nullptr);

    std::cout << "Test 3: Update existing element\n";

    // Existing name: should update, not insert.
    assert(!zset_insert(&zset, "Aman", 4, 95));

    aman = zset_lookup(&zset, "Aman", 4);
    assert(aman != nullptr);
    assert(aman->score == 95);

    assert(hm_size(&zset.hmap) == 3);
    verify_tree(zset);

    std::cout << "Test 4: Equal scores\n";

    assert(zset_insert(&zset, "Praveen", 7, 95));
    assert(zset_insert(&zset, "Arun", 4, 95));

    verify_tree(zset);

    std::cout << "Test 5: Delete an element\n";

    ZNode *rahul = zset_lookup(&zset, "Rahul", 5);
    assert(rahul != nullptr);

    zset_delete(&zset, rahul);

    assert(zset_lookup(&zset, "Rahul", 5) == nullptr);
    assert(hm_size(&zset.hmap) == 4);

    verify_tree(zset);

    std::cout << "Test 6: Delete missing element\n";

    assert(zset_lookup(&zset, "Rahul", 5) == nullptr);

    std::cout << "Test 7: Clear sorted set\n";

    zset_clear(&zset);

    assert(zset.root == nullptr);
    assert(hm_size(&zset.hmap) == 0);

    std::cout << "\nAll sorted-set tests passed!\n";

    return 0;
}
