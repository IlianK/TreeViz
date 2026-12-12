#include "binaryheap.h"

namespace {
const QStringList kSiftUp = {
    "siftUp(i):",
    "  while i > 0 and a[i] < a[parent(i)]:   // parent(i) = (i - 1) / 2",
    "    swap a[i] and a[parent(i)]; i = parent(i)",
};
const QStringList kSiftDown = {
    "siftDown(i):",
    "  while i has a child:   // children: 2i + 1 and 2i + 2",
    "    c = the smaller child of i",
    "    if a[i] <= a[c]: return",
    "    swap a[i] and a[c]; i = c",
};
}

QStringList BinaryHeap::pseudocode(Operation op) const
{
    switch (op) {
    case Operation::Insert:
        return QStringList{"insert(key):", "  append key at the end; i = its index", "  siftUp(i)", ""} + kSiftUp;
    case Operation::ExtractMin:
        return QStringList{"extractMin():", "  if the heap is empty: return none",
                           "  min = a[0]; move the last key to a[0]", "  siftDown(0)", "  return min", ""}
            + kSiftDown;
    case Operation::Remove:
        return QStringList{"remove(key):", "  i = index of key   // a full scan",
                           "  if key was not found: return", "  move the last key to a[i]",
                           "  siftUp(i); if it didn't move: siftDown(i)", ""}
            + kSiftUp + QStringList{""} + kSiftDown;
    case Operation::Search:
        return {"search(key):", "  for i = 0 to size - 1:   // heap order can't guide a search",
                "    if a[i] == key: return i", "  return none"};
    default:
        return Tree::pseudocode(op);
    }
}

QString BinaryHeap::restructureText(int count, Operation) const
{
    return count == 1 ? "1 swap" : QString("%1 swaps").arg(count);
}

void BinaryHeap::clear()
{
    Tree::clear();
    a.clear();
}

void BinaryHeap::relink()
{
    for (int i = 0; i < a.size(); ++i) {
        TreeNode &node = n(a[i]);
        node.parent = i > 0 ? a[(i - 1) / 2] : -1;
        node.left = 2 * i + 1 < a.size() ? a[2 * i + 1] : -1;
        node.right = 2 * i + 2 < a.size() ? a[2 * i + 2] : -1;
    }
    t.root = a.isEmpty() ? -1 : a[0];
    t.array = a;
}

void BinaryHeap::swapAt(int i, int j, int line)
{
    const int ki = keyAt(i), kj = keyAt(j);
    std::swap(a[i], a[j]);
    relink();
    ++restructures;
    record(line, a[j], QString("Swap %1 and %2").arg(ki).arg(kj));
}

// --- Operations ----------------------------------------------------------

void BinaryHeap::insertKey(int key)
{
    a << newNode(key, -1);
    relink();
    record(1, a.last(), QString("Append %1 at index %2").arg(key).arg(a.size() - 1));
    siftUp(a.size() - 1, 5, 6);
}

void BinaryHeap::extractMin()
{
    if (a.isEmpty()) {
        record(1, -1, "The heap is empty");
        return;
    }
    const int min = keyAt(0);
    record(2, a[0], QString("The smallest key, %1, is at the root").arg(min));
    const int last = a.takeLast();
    const int removed = a.isEmpty() ? last : a[0];
    if (!a.isEmpty()) a[0] = last;
    freeNode(removed);
    relink();
    if (a.isEmpty()) {
        record(2, -1, QString("%1 was the only key").arg(min));
    } else {
        record(2, a[0], QString("The last key, %1, moves to the root").arg(keyAt(0)));
        siftDown(0, 7, 8, 9, 10);
    }
    record(4, -1, QString("Removed the minimum, %1").arg(min));
}

void BinaryHeap::removeKey(int key)
{
    const int i = scan(key, 1, 1);
    if (i < 0) {
        record(2, -1, QString("%1 is not in the heap").arg(key));
        return;
    }
    const int removed = a[i];
    const int last = a.takeLast();
    if (i < a.size()) a[i] = last;
    freeNode(removed);
    relink();
    if (i >= a.size()) {
        record(3, -1, QString("%1 was the last key: nothing to move").arg(key));
        return;
    }
    record(3, a[i], QString("The last key, %1, moves to index %2").arg(keyAt(i)).arg(i));
    if (siftUp(i, 7, 8) == i)
        siftDown(i, 11, 12, 13, 14);
}

void BinaryHeap::searchKey(int key)
{
    if (scan(key, 1, 2) < 0)
        record(3, -1, QString("%1 is not in the heap").arg(key));
}

// --- Helpers -------------------------------------------------------------

int BinaryHeap::scan(int key, int line, int foundLine)
{
    for (int i = 0; i < a.size(); ++i) {
        path << a[i];
        ++comparisons;
        if (keyAt(i) == key) {
            record(foundLine, a[i], QString("Found %1 at index %2").arg(key).arg(i), a[i]);
            return i;
        }
        record(line, a[i], QString("a[%1] = %2, not %3").arg(i).arg(keyAt(i)).arg(key));
    }
    return -1;
}

int BinaryHeap::siftUp(int i, int loopLine, int swapLine)
{
    while (i > 0) {
        const int p = (i - 1) / 2;
        ++comparisons;
        if (!path.contains(a[p])) path << a[p];
        if (keyAt(i) >= keyAt(p)) {
            record(loopLine, a[i], QString("%1 >= its parent %2: in place").arg(keyAt(i)).arg(keyAt(p)));
            return i;
        }
        record(loopLine, a[i], QString("%1 < its parent %2: move up").arg(keyAt(i)).arg(keyAt(p)));
        swapAt(i, p, swapLine);
        i = p;
    }
    record(loopLine, a[0], QString("%1 reached the root").arg(keyAt(0)));
    return 0;
}

void BinaryHeap::siftDown(int i, int loopLine, int childLine, int stopLine, int swapLine)
{
    for (;;) {
        const int l = 2 * i + 1;
        if (l >= a.size()) {
            record(loopLine, a[i], QString("%1 has no children: in place").arg(keyAt(i)));
            return;
        }
        int c = l;
        if (l + 1 < a.size()) {
            ++comparisons;
            if (keyAt(l + 1) < keyAt(l)) c = l + 1;
        }
        if (!path.contains(a[c])) path << a[c];
        record(childLine, a[c], QString("The smaller child of %1 is %2").arg(keyAt(i)).arg(keyAt(c)));
        ++comparisons;
        if (keyAt(i) <= keyAt(c)) {
            record(stopLine, a[i], QString("%1 <= %2: in place").arg(keyAt(i)).arg(keyAt(c)));
            return;
        }
        swapAt(i, c, swapLine);
        i = c;
    }
}
