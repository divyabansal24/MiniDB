#pragma once
#include <vector>

// B+ Tree that maps an INT key to the row numbers that have that key.
// Same key can appear in many rows (e.g. many students with cgpa 8),
// so each key keeps a list of row numbers.
class BPlusTree {
public:
    BPlusTree(int maxKeys = 32);
    ~BPlusTree();

    BPlusTree(const BPlusTree&) = delete;
    BPlusTree& operator=(const BPlusTree&) = delete;

    void insert(long long key, int rowId);
    std::vector<int> find(long long key) const;

    // rows with key between low and high. hasLow/hasHigh = false means no limit on that side
    std::vector<int> range(bool hasLow, long long low, bool lowInclusive,
                           bool hasHigh, long long high, bool highInclusive) const;

    int height() const;
    int keyCount() const { return totalKeys; }

private:
    struct Node {
        bool leaf = true;
        std::vector<long long> keys;
        std::vector<Node*> children;          // only for inner nodes
        std::vector<std::vector<int>> rows;   // only for leaves, rows[i] belongs to keys[i]
        Node* next = nullptr;                 // only for leaves, the leaf to the right
    };

    Node* root;
    int maxKeys;
    int totalKeys = 0;

    Node* findLeaf(long long key) const;
    Node* leftmostLeaf() const;
    bool insertInto(Node* node, long long key, int rowId, long long& upKey, Node*& newNode);
    void freeNode(Node* node);
};
