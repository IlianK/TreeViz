#pragma once
#include "tree.h"

// Min-heap in an array: every parent is at most as large as its children,
// so the smallest key sits at the root. Drawn as the tree the array encodes.
class BinaryHeap : public Tree
{
public:
    QStringList pseudocode(Operation op) const override;
    bool supports(Operation) const override { return true; }
    QString restructureLabel() const override { return "Swaps"; }
    QString restructureText(int count, Operation op) const override;
    void clear() override;

protected:
    void insertKey(int key) override;
    void removeKey(int key) override;
    void searchKey(int key) override;
    void extractMin() override;

private:
    QVector<int> a;   // node ids in array order

    int keyAt(int i) const { return t.nodes[a[i]].key; }
    void relink();   // tree links and the array, from a
    void swapAt(int i, int j, int line);
    int siftUp(int i, int loopLine, int swapLine);   // returns where the key ended
    void siftDown(int i, int loopLine, int childLine, int stopLine, int swapLine);
    int scan(int key, int line, int foundLine);       // index of key, or -1
};
