#pragma once
#include "searchtree.h"

// Keeps every node's two subtrees within one level of each other's height,
// rotating on the way back up after an insert or remove.
class AvlTree : public SearchTree
{
public:
    QStringList pseudocode(Operation op) const override;

protected:
    void afterInsert(int node) override;
    void afterRemove(int lowest) override;
    void onRotated(int lower, int upper) override;

private:
    int heightOf(int id) const { return id < 0 ? 0 : t.nodes[id].height; }
    int balance(int id) const { return heightOf(t.nodes[id].left) - heightOf(t.nodes[id].right); }
    void updateHeight(int id);
    void retrace(int node, int checkLine, int rebalanceHeader);
    int rebalance(int a, int header);   // returns the subtree's new root
};
