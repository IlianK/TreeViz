#include "btree.h"

QStringList BTree::pseudocode(Operation op) const
{
    switch (op) {
    case Operation::Insert:
        return {
            "insert(key):",
            "  node = root; go down to the leaf where key belongs",
            "  if key is already in a node: return",
            "  put key into the leaf, in order",
            "  while node has more than 3 keys:",
            "    split node: its middle key moves up to the parent",
            "    node = parent   // a split root makes a new root",
        };
    case Operation::Remove:
        return {
            "remove(key):",
            "  node = the node holding key   // found as in search",
            "  if key is not in the tree: return",
            "  if node is a leaf: delete key from it",
            "  else: replace key by its predecessor, which leaves its leaf",
            "  while node is not the root and has no keys:",
            "    if a sibling has 2+ keys: borrow one through the parent",
            "    else: merge with a sibling and the key between them",
            "    node = parent",
            "  if the root has no keys: its child becomes the root",
        };
    case Operation::Search:
        return {
            "search(key):",
            "  node = root",
            "  while node is not empty:",
            "    i = first position with key <= node.keys[i]",
            "    if node.keys[i] == key: return node",
            "    node = node.children[i]   // none in a leaf",
            "  return none   // not in the tree",
        };
    default:
        return Tree::pseudocode(op);
    }
}

QString BTree::restructureText(int count, Operation op) const
{
    if (op == Operation::Insert) return count == 1 ? "1 split" : QString("%1 splits").arg(count);
    return count == 1 ? "1 borrow or merge" : QString("%1 borrows and merges").arg(count);
}

QString BTree::keysText(int id) const
{
    QStringList keys;
    for (int k : t.nodes[id].keys)
        keys << QString::number(k);
    return "[" + keys.join(" ") + "]";
}

int BTree::newBNode(int parent)
{
    return newNode(0, parent);
}

// Walks down like a search; on a miss, leaf is where the key would go
int BTree::locate(int key, int descendLine, int foundLine, int &index, int &leaf)
{
    index = -1;
    leaf = -1;
    int node = t.root;
    while (node >= 0) {
        path << node;
        const QVector<int> &keys = t.nodes[node].keys;
        int i = 0;
        while (i < keys.size()) {
            ++comparisons;
            if (keys[i] >= key) break;
            ++i;
        }
        if (i < keys.size() && keys[i] == key) {
            index = i;
            record(foundLine, node, QString("Found %1").arg(key), node);
            return node;
        }
        leaf = node;
        QString where;
        if (i == 0)
            where = QString("%1 < %2").arg(key).arg(keys.first());
        else if (i == keys.size())
            where = QString("%1 > %2").arg(key).arg(keys.last());
        else
            where = QString("%1 is between %2 and %3").arg(key).arg(keys[i - 1]).arg(keys[i]);
        if (isLeaf(node)) {
            record(descendLine, node, where + ", and this is a leaf");
            return -1;
        }
        record(descendLine, node, where + QString(": go to child %1").arg(i + 1));
        node = t.nodes[node].children[i];
    }
    return -1;
}

void BTree::searchKey(int key)
{
    int index, leaf;
    if (t.root < 0 || locate(key, 3, 4, index, leaf) < 0)
        record(6, -1, QString("%1 is not in the tree").arg(key));
}

void BTree::insertKey(int key)
{
    if (t.root < 0) {
        t.root = newBNode(-1);
        n(t.root).keys = {key};
        record(3, t.root, QString("%1 becomes the root").arg(key));
        return;
    }
    int index, leaf;
    const int holder = locate(key, 1, 2, index, leaf);
    if (holder >= 0) {
        record(2, holder, QString("%1 is already in the tree").arg(key));
        return;
    }
    QVector<int> &keys = n(leaf).keys;
    int pos = 0;
    while (pos < keys.size() && keys[pos] < key) ++pos;
    keys.insert(pos, key);
    record(3, leaf, QString("Put %1 into the leaf: %2").arg(key).arg(keysText(leaf)));
    for (int node = leaf; node >= 0 && t.nodes[node].keys.size() > kMaxKeys;) {
        split(node);
        node = t.nodes[node].parent;
    }
}

void BTree::split(int node)
{
    const QVector<int> keys = t.nodes[node].keys;
    const QVector<int> kids = t.nodes[node].children;
    const QString before = keysText(node);
    const int mid = keys.size() / 2;
    const int up = keys[mid];

    const int right = newBNode(t.nodes[node].parent);
    n(right).keys = keys.mid(mid + 1);
    if (!kids.isEmpty()) {
        n(right).children = kids.mid(mid + 1);
        for (int c : t.nodes[right].children)
            n(c).parent = right;
    }
    n(node).keys = keys.mid(0, mid);
    if (!kids.isEmpty()) n(node).children = kids.mid(0, mid + 1);

    int parent = t.nodes[node].parent;
    const bool newRoot = parent < 0;
    if (newRoot) {
        parent = newBNode(-1);
        n(parent).keys = {up};
        n(parent).children = {node, right};
        t.root = parent;
    } else {
        const int ci = childIndex(parent, node);
        n(parent).keys.insert(ci, up);
        n(parent).children.insert(ci + 1, right);
    }
    n(node).parent = parent;
    n(right).parent = parent;
    ++restructures;
    record(5, parent, QString("Split %1: %2 moves up%3").arg(before).arg(up).arg(newRoot ? ", into a new root" : ""));
}

void BTree::removeKey(int key)
{
    int index, leaf;
    const int holder = t.root < 0 ? -1 : locate(key, 1, 1, index, leaf);
    if (holder < 0) {
        record(2, -1, QString("%1 is not in the tree").arg(key));
        return;
    }
    int node = holder;
    if (isLeaf(holder)) {
        n(node).keys.remove(index);
        record(3, node, QString("Delete %1 from the leaf").arg(key));
    } else {
        // The predecessor is the largest key of the subtree left of key: always in a leaf
        node = t.nodes[holder].children[index];
        while (!isLeaf(node)) node = t.nodes[node].children.last();
        const int pred = n(node).keys.takeLast();
        n(holder).keys[index] = pred;
        record(4, holder, QString("Replace %1 by its predecessor %2, taken from a leaf").arg(key).arg(pred));
    }

    while (node != t.root && t.nodes[node].keys.size() < kMinKeys)
        node = fixUnderflow(node);

    if (t.nodes[t.root].keys.isEmpty()) {
        const int old = t.root;
        t.root = isLeaf(old) ? -1 : t.nodes[old].children.first();
        if (t.root >= 0) n(t.root).parent = -1;
        freeNode(old);
        record(9, t.root, t.root < 0 ? QString("The tree is empty") : QString("The empty root goes: the tree is one level lower"));
    }
}

int BTree::fixUnderflow(int node)
{
    const int p = t.nodes[node].parent;
    const int ci = childIndex(p, node);
    const QVector<int> &kids = t.nodes[p].children;
    const int ls = ci > 0 ? kids[ci - 1] : -1;
    const int rs = ci + 1 < kids.size() ? kids[ci + 1] : -1;

    // Borrow: a sibling's key moves up into the parent, the parent's key moves down
    if (ls >= 0 && t.nodes[ls].keys.size() > kMinKeys) {
        const int down = t.nodes[p].keys[ci - 1];
        n(node).keys.prepend(down);
        n(p).keys[ci - 1] = n(ls).keys.takeLast();
        if (!isLeaf(ls)) {
            const int c = n(ls).children.takeLast();
            n(node).children.prepend(c);
            n(c).parent = node;
        }
        ++restructures;
        record(6, node, QString("Borrow from the left: %1 moves up, %2 moves down").arg(t.nodes[p].keys[ci - 1]).arg(down));
        return node;
    }
    if (rs >= 0 && t.nodes[rs].keys.size() > kMinKeys) {
        const int down = t.nodes[p].keys[ci];
        n(node).keys.append(down);
        n(p).keys[ci] = n(rs).keys.takeFirst();
        if (!isLeaf(rs)) {
            const int c = n(rs).children.takeFirst();
            n(node).children.append(c);
            n(c).parent = node;
        }
        ++restructures;
        record(6, node, QString("Borrow from the right: %1 moves up, %2 moves down").arg(t.nodes[p].keys[ci]).arg(down));
        return node;
    }

    // Merge: left part, the key between them, right part
    const int left = ls >= 0 ? ls : node;
    const int right = ls >= 0 ? node : rs;
    const int sep = ls >= 0 ? ci - 1 : ci;
    const int down = t.nodes[p].keys[sep];
    n(left).keys << down << t.nodes[right].keys;
    for (int c : t.nodes[right].children) {
        n(left).children << c;
        n(c).parent = left;
    }
    n(p).keys.remove(sep);
    n(p).children.remove(sep + 1);
    freeNode(right);
    ++restructures;
    record(7, left, QString("Merge with a sibling: %1 comes down, giving %2").arg(down).arg(keysText(left)));
    return p;
}
