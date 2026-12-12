#pragma once
#include "searchtree.h"

// Every node is red or black: no red node has a red child, and every path down
// from a node passes the same number of black nodes. Fixed by recolouring and rotating.
class RedBlackTree : public SearchTree
{
public:
    QStringList pseudocode(Operation op) const override;

protected:
    void afterInsert(int node) override;
    void removeKey(int key) override;

private:
    bool isRed(int id) const { return id >= 0 && t.nodes[id].red; }
    void fixDoubleBlack(int x, int xParent);
};
