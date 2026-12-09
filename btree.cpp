#include "btree.h"
#include <algorithm>

using namespace std;

BPlusTree::BPlusTree(int maxKeys) : maxKeys(maxKeys < 3 ? 3 : maxKeys) {
    root = new Node();
}

BPlusTree::~BPlusTree() {
    freeNode(root);
}

void BPlusTree::freeNode(Node* node) {
    if (!node->leaf)
        for (Node* c : node->children) freeNode(c);
    delete node;
}

// walk down from the root to the leaf where this key should be
BPlusTree::Node* BPlusTree::findLeaf(long long key) const {
    Node* node = root;
    while (!node->leaf) {
        int i = upper_bound(node->keys.begin(), node->keys.end(), key) - node->keys.begin();
        node = node->children[i];
    }
    return node;
}

BPlusTree::Node* BPlusTree::leftmostLeaf() const {
    Node* node = root;
    while (!node->leaf) node = node->children[0];
    return node;
}

vector<int> BPlusTree::find(long long key) const {
    Node* leaf = findLeaf(key);
    auto it = lower_bound(leaf->keys.begin(), leaf->keys.end(), key);
    if (it == leaf->keys.end() || *it != key) return {};
    return leaf->rows[it - leaf->keys.begin()];
}

vector<int> BPlusTree::range(bool hasLow, long long low, bool lowInclusive,
                             bool hasHigh, long long high, bool highInclusive) const {
    vector<int> result;
    Node* leaf = hasLow ? findLeaf(low) : leftmostLeaf();

    // leaves are linked left to right, so we just keep walking until we pass 'high'
    while (leaf) {
        for (size_t i = 0; i < leaf->keys.size(); i++) {
            long long k = leaf->keys[i];
            if (hasLow && (k < low || (k == low && !lowInclusive))) continue;
            if (hasHigh && (k > high || (k == high && !highInclusive))) return result;
            result.insert(result.end(), leaf->rows[i].begin(), leaf->rows[i].end());
        }
        leaf = leaf->next;
    }
    return result;
}

void BPlusTree::insert(long long key, int rowId) {
    long long upKey;
    Node* newNode = nullptr;

    if (insertInto(root, key, rowId, upKey, newNode)) {
        // root was split, so the tree grows one level taller
        Node* newRoot = new Node();
        newRoot->leaf = false;
        newRoot->keys.push_back(upKey);
        newRoot->children.push_back(root);
        newRoot->children.push_back(newNode);
        root = newRoot;
    }
}

// returns true if 'node' had to split. Then upKey and newNode tell the parent
// which key to add and what the new right-hand node is.
bool BPlusTree::insertInto(Node* node, long long key, int rowId, long long& upKey, Node*& newNode) {
    if (node->leaf) {
        int pos = lower_bound(node->keys.begin(), node->keys.end(), key) - node->keys.begin();

        if (pos < (int)node->keys.size() && node->keys[pos] == key) {
            node->rows[pos].push_back(rowId);   // key already there, just add the row
            return false;
        }

        node->keys.insert(node->keys.begin() + pos, key);
        node->rows.insert(node->rows.begin() + pos, vector<int>{rowId});
        totalKeys++;

        if ((int)node->keys.size() <= maxKeys) return false;

        // leaf is too full: move the right half into a new leaf
        int mid = node->keys.size() / 2;
        Node* right = new Node();
        right->keys.assign(node->keys.begin() + mid, node->keys.end());
        right->rows.assign(node->rows.begin() + mid, node->rows.end());
        node->keys.resize(mid);
        node->rows.resize(mid);

        right->next = node->next;
        node->next = right;

        upKey = right->keys[0];   // in a B+ tree the first key of the right leaf is copied up
        newNode = right;
        return true;
    }

    int i = upper_bound(node->keys.begin(), node->keys.end(), key) - node->keys.begin();
    long long childUpKey;
    Node* childNew = nullptr;

    if (!insertInto(node->children[i], key, rowId, childUpKey, childNew)) return false;

    node->keys.insert(node->keys.begin() + i, childUpKey);
    node->children.insert(node->children.begin() + i + 1, childNew);

    if ((int)node->keys.size() <= maxKeys) return false;

    // inner node is too full: split it, and the middle key moves up (not copied)
    int mid = node->keys.size() / 2;
    Node* right = new Node();
    right->leaf = false;
    right->keys.assign(node->keys.begin() + mid + 1, node->keys.end());
    right->children.assign(node->children.begin() + mid + 1, node->children.end());

    upKey = node->keys[mid];
    node->keys.resize(mid);
    node->children.resize(mid + 1);

    newNode = right;
    return true;
}

int BPlusTree::height() const {
    int h = 1;
    Node* node = root;
    while (!node->leaf) {
        node = node->children[0];
        h++;
    }
    return h;
}
