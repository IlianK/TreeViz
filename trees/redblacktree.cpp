#include "redblacktree.h"

QStringList RedBlackTree::pseudocode(Operation op) const
{
    switch (op) {
    case Operation::Insert: {
        QStringList lines = SearchTree::pseudocode(op);
        lines.last() = "  attach new red node n(key) below parent";
        return lines << "  while n.parent is red:   // red-red conflict"
                     << "    p = n.parent; g = p.parent; u = sibling of p"
                     << "    if u is red:"
                     << "      p.color = u.color = black; g.color = red; n = g"
                     << "    else:"
                     << "      if n is an inner grandchild: rotate at p; n = old p"
                     << "      p.color = black; g.color = red; rotate at g"
                     << "  root.color = black";
    }
    case Operation::Remove:
        return {
            "remove(key):",
            "  z = search(key)",
            "  if z is none: return   // not in the tree",
            "  if z has < 2 children: replace z by its child x",
            "  else:",
            "    y = minimum(z.right); x = y.right   // next larger key",
            "    replace z by y; y takes the color of z",
            "  if the removed color was black: fixDoubleBlack(x)",
            "",
            "fixDoubleBlack(x):   // paths through x lack one black",
            "  while x is not the root and x is black:",
            "    s = sibling of x",
            "    if s is red: recolor s, x.parent; rotate toward x",
            "    if s has no red child: s.color = red; x = x.parent",
            "    else:",
            "      if s's far child is black: recolor; rotate at s",
            "      recolor; rotate x.parent toward x; x = root",
            "  x.color = black",
        };
    default:
        return SearchTree::pseudocode(op);
    }
}

void RedBlackTree::afterInsert(int node)
{
    int z = node;
    while (isRed(t.nodes[z].parent)) {
        const int p = t.nodes[z].parent;
        const int g = t.nodes[p].parent;   // exists: a red node is never the root here
        const bool pIsLeft = t.nodes[g].left == p;
        const int u = child(g, !pIsLeft);
        record(8, z, QString("%1 and its parent %2 are both red").arg(keyText(z), keyText(p)));
        if (isRed(u)) {
            n(p).red = false;
            n(u).red = false;
            n(g).red = true;
            record(10, g, QString("Uncle %1 is red: recolor, then continue at %2").arg(keyText(u), keyText(g)));
            z = g;
            continue;
        }
        if (child(p, !pIsLeft) == z) {   // inner grandchild: line it up first
            rotate(p, pIsLeft, 12);
            z = p;
        }
        const int parent = t.nodes[z].parent;
        n(parent).red = false;
        n(g).red = true;
        rotate(g, !pIsLeft, 13);
    }
    if (isRed(t.root)) {
        n(t.root).red = false;
        record(14, t.root, QString("The root %1 turns black").arg(keyText(t.root)));
    } else {
        record(14, z, t.nodes[z].parent < 0 ? QString("No conflict left") : QString("The parent is black: no conflict"));
    }
}

void RedBlackTree::removeKey(int key)
{
    const RemoveLines l;
    const int z = find(key, l.search, l.search, l.search);
    if (z < 0) {
        record(l.missing, -1, QString("%1 is not in the tree").arg(key));
        return;
    }
    const TreeNode zn = t.nodes[z];
    int x, xParent;
    bool removedBlack;
    if (zn.left < 0 || zn.right < 0) {
        x = zn.left < 0 ? zn.right : zn.left;
        xParent = zn.parent;
        removedBlack = !zn.red;
        transplant(z, x);
        freeNode(z);
        record(3, x >= 0 ? x : xParent, x < 0 ? QString("%1 is a leaf: remove it").arg(key)
                                              : QString("%1 has one child: %2 takes its place").arg(key).arg(keyText(x)));
    } else {
        const int y = minimum(zn.right);
        record(5, y, QString("%1 has two children; the next larger key is %2").arg(key).arg(keyText(y)));
        removedBlack = !t.nodes[y].red;
        x = t.nodes[y].right;
        if (t.nodes[y].parent == z) {
            xParent = y;
        } else {
            xParent = t.nodes[y].parent;
            transplant(y, x);
            n(y).right = zn.right;
            n(zn.right).parent = y;
        }
        transplant(z, y);
        n(y).left = zn.left;
        n(zn.left).parent = y;
        n(y).red = zn.red;
        freeNode(z);
        record(6, y, QString("%1 takes the place and color of %2").arg(keyText(y)).arg(key));
    }
    if (!removedBlack) {
        record(7, -1, "A red node was removed: nothing to fix");
        return;
    }
    record(7, x >= 0 ? x : xParent, "A black node was removed: one side lacks a black");
    fixDoubleBlack(x, xParent);
}

void RedBlackTree::fixDoubleBlack(int x, int xParent)
{
    while (x != t.root && !isRed(x)) {
        const bool xIsLeft = t.nodes[xParent].left == x;
        record(10, x >= 0 ? x : xParent, x >= 0 ? QString("Paths through %1 lack one black").arg(keyText(x))
                                                : QString("Paths through the empty spot below %1 lack one black")
                                                      .arg(keyText(xParent)));
        int s = child(xParent, !xIsLeft);   // exists: the other side has a black to spare
        if (isRed(s)) {
            n(s).red = false;
            n(xParent).red = true;
            rotate(xParent, xIsLeft, 12);
            s = child(xParent, !xIsLeft);
        }
        if (!isRed(t.nodes[s].left) && !isRed(t.nodes[s].right)) {
            n(s).red = true;
            record(13, xParent, QString("Sibling %1 has no red child: make it red, move up to %2")
                                    .arg(keyText(s), keyText(xParent)));
            x = xParent;
            xParent = t.nodes[x].parent;
            continue;
        }
        if (!isRed(child(s, !xIsLeft))) {   // far child black, near child red
            n(child(s, xIsLeft)).red = false;
            n(s).red = true;
            rotate(s, !xIsLeft, 15);
            s = child(xParent, !xIsLeft);
        }
        n(s).red = t.nodes[xParent].red;
        n(xParent).red = false;
        n(child(s, !xIsLeft)).red = false;
        rotate(xParent, xIsLeft, 16);
        x = t.root;
        xParent = -1;
    }
    if (x >= 0 && isRed(x)) {
        n(x).red = false;
        record(17, x, QString("%1 turns black: the missing black is back").arg(keyText(x)));
    } else {
        record(17, x, "Every path has the same number of blacks again");
    }
}
