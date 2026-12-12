#pragma once
#include "tree.h"

// B-tree of order 4 (a 2-3-4 tree): every node holds 1 to 3 keys and all
// leaves sit at the same depth. Full nodes split; nodes left empty borrow or merge.
class BTree : public Tree
{
public:
    static constexpr int kMaxKeys = 3;
    static constexpr int kMinKeys = 1;

    BTree() { t.multiway = true; }
    QStringList pseudocode(Operation op) const override;
    QString restructureLabel() const override { return "Splits & merges"; }
    QString restructureText(int count, Operation op) const override;

protected:
    void insertKey(int key) override;
    void removeKey(int key) override;
    void searchKey(int key) override;

private:
    int locate(int key, int descendLine, int foundLine, int &index, int &leaf);   // node with key, or -1
    int newBNode(int parent);
    void split(int node);
    int fixUnderflow(int node);   // returns the node to check next
    int childIndex(int parent, int child) const { return t.nodes[parent].children.indexOf(child); }
    bool isLeaf(int id) const { return t.nodes[id].children.isEmpty(); }
    QString keysText(int id) const;
};
