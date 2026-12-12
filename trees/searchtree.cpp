#include "searchtree.h"

#include <QtGlobal>

// --- Operations ----------------------------------------------------------

QStringList SearchTree::pseudocode(Operation op) const
{
    switch (op) {
    case Operation::Insert:
        return {
            "insert(key):",
            "  parent = none; node = root",
            "  while node is not empty:",
            "    if key == node.key: return   // no duplicates",
            "    parent = node",
            "    node = key < node.key ? node.left : node.right",
            "  attach new node(key) below parent",
        };
    case Operation::Remove:
        return {
            "remove(key):",
            "  node = search(key)",
            "  if node is none: return   // not in the tree",
            "  if node.left is empty: replace node by node.right",
            "  else if node.right is empty: replace node by node.left",
            "  else:",
            "    s = minimum(node.right)   // next larger key",
            "    if s is not node.right: replace s by s.right",
            "    replace node by s",
        };
    case Operation::Search:
        return {
            "search(key):",
            "  node = root",
            "  while node is not empty:",
            "    if key == node.key: return node",
            "    node = key < node.key ? node.left : node.right",
            "  return none   // not in the tree",
        };
    default:
        return Tree::pseudocode(op);
    }
}

bool SearchTree::contains(int key) const
{
    int node = t.root;
    while (node >= 0) {
        if (key == t.nodes[node].key) return true;
        node = key < t.nodes[node].key ? t.nodes[node].left : t.nodes[node].right;
    }
    return false;
}

void SearchTree::searchKey(int key)
{
    const SearchLines l;
    if (find(key, l.start, l.found, l.descend) < 0)
        record(l.missing, -1, QString("%1 is not in the tree").arg(key));
}

void SearchTree::insertKey(int key)
{
    const InsertLines l;
    if (find(key, l.start, l.duplicate, l.descend) >= 0) {
        record(l.duplicate, path.isEmpty() ? -1 : path.last(), QString("%1 is already in the tree").arg(key));
        return;
    }
    const int parent = path.isEmpty() ? -1 : path.last();
    const int node = newNode(key, parent);
    if (parent < 0)
        t.root = node;
    else if (key < t.nodes[parent].key)
        n(parent).left = node;
    else
        n(parent).right = node;
    record(l.attach, node, parent < 0 ? QString("%1 becomes the root").arg(key)
                                      : QString("Attach %1 %2 of %3").arg(key)
                                            .arg(key < t.nodes[parent].key ? "left" : "right")
                                            .arg(keyText(parent)));
    afterInsert(node);
}

void SearchTree::removeKey(int key)
{
    const RemoveLines l;
    const int node = find(key, l.search, l.search, l.search);
    if (node < 0) {
        record(l.missing, -1, QString("%1 is not in the tree").arg(key));
        return;
    }
    // Lines 3 to 8 of the plain BST pseudocode
    const TreeNode z = t.nodes[node];
    int lowest = z.parent;
    int focus = z.parent;
    int line;
    QString note;
    if (z.left < 0 || z.right < 0) {
        const int child = z.left < 0 ? z.right : z.left;
        line = z.left < 0 ? 3 : 4;
        note = child < 0 ? QString("%1 is a leaf: remove it").arg(key)
                         : QString("%1 has one child: %2 takes its place").arg(key).arg(keyText(child));
        transplant(node, child);
        if (child >= 0) focus = child;
    } else {
        const int s = minimum(z.right);
        record(6, s, QString("%1 has two children; the next larger key is %2").arg(key).arg(keyText(s)));
        if (s != z.right) {
            lowest = t.nodes[s].parent;
            transplant(s, t.nodes[s].right);
            n(s).right = z.right;
            n(z.right).parent = s;
        } else {
            lowest = s;
        }
        transplant(node, s);
        n(s).left = z.left;
        n(z.left).parent = s;
        line = 8;
        focus = s;
        note = QString("%1 takes the place of %2").arg(keyText(s)).arg(key);
    }
    freeNode(node);
    record(line, focus, note);
    afterRemove(lowest);
}

// --- Helpers -------------------------------------------------------------

int SearchTree::find(int key, int startLine, int foundLine, int descendLine)
{
    path.clear();
    record(startLine, t.root, t.root < 0 ? QString("The tree is empty") : QString("Start at the root"));
    int node = t.root;
    while (node >= 0) {
        path << node;
        ++comparisons;
        const int nodeKey = t.nodes[node].key;
        if (key == nodeKey) {
            record(foundLine, node, QString("Found %1").arg(key), node);
            return node;
        }
        const bool left = key < nodeKey;
        record(descendLine, node, QString("%1 %2 %3: go %4").arg(key).arg(left ? "<" : ">").arg(nodeKey)
                                      .arg(left ? "left" : "right"));
        node = left ? t.nodes[node].left : t.nodes[node].right;
    }
    return -1;
}

void SearchTree::replaceChild(int parent, int oldChild, int newChild)
{
    if (parent < 0)
        t.root = newChild;
    else if (t.nodes[parent].left == oldChild)
        n(parent).left = newChild;
    else
        n(parent).right = newChild;
    if (newChild >= 0)
        n(newChild).parent = parent;
}

void SearchTree::transplant(int u, int v)
{
    replaceChild(t.nodes[u].parent, u, v);
}

int SearchTree::minimum(int node) const
{
    while (t.nodes[node].left >= 0)
        node = t.nodes[node].left;
    return node;
}

void SearchTree::rotateLeft(int x, int line)
{
    const int y = t.nodes[x].right;
    n(x).right = t.nodes[y].left;
    if (t.nodes[y].left >= 0) n(t.nodes[y].left).parent = x;
    replaceChild(t.nodes[x].parent, x, y);
    n(y).left = x;
    n(x).parent = y;
    onRotated(x, y);
    ++restructures;
    record(line, y, QString("Rotate left at %1: %2 moves up").arg(keyText(x)).arg(keyText(y)));
}

void SearchTree::rotateRight(int x, int line)
{
    const int y = t.nodes[x].left;
    n(x).left = t.nodes[y].right;
    if (t.nodes[y].right >= 0) n(t.nodes[y].right).parent = x;
    replaceChild(t.nodes[x].parent, x, y);
    n(y).right = x;
    n(x).parent = y;
    onRotated(x, y);
    ++restructures;
    record(line, y, QString("Rotate right at %1: %2 moves up").arg(keyText(x)).arg(keyText(y)));
}
