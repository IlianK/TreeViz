#pragma once
#include "tree.h"

// Binary search tree without balancing. AVL and red-black trees extend it.
class SearchTree : public Tree
{
public:
    QStringList pseudocode(Operation op) const override;
    bool contains(int key) const override;

protected:
    // Lines shared by every tree's pseudocode
    struct InsertLines { int start = 1, duplicate = 3, descend = 5, attach = 6; };
    struct SearchLines { int start = 1, found = 3, descend = 4, missing = 5; };
    struct RemoveLines { int search = 1, missing = 2; };

    void insertKey(int key) override;
    void removeKey(int key) override;
    void searchKey(int key) override;
    virtual void afterInsert(int node) { Q_UNUSED(node); }
    virtual void afterRemove(int lowest) { Q_UNUSED(lowest); }   // lowest node whose subtree changed
    virtual void onRotated(int lower, int upper) { Q_UNUSED(lower); Q_UNUSED(upper); }

    int find(int key, int startLine, int foundLine, int descendLine);   // records the descent; -1 = missing
    void replaceChild(int parent, int oldChild, int newChild);
    void transplant(int u, int v);   // v takes u's place under u's parent
    int minimum(int node) const;
    void rotateLeft(int x, int line);
    void rotateRight(int x, int line);
    void rotate(int x, bool left, int line) { left ? rotateLeft(x, line) : rotateRight(x, line); }
    int child(int id, bool left) const { return left ? t.nodes[id].left : t.nodes[id].right; }
};
