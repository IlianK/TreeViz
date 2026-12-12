#include "avltree.h"

#include <QtGlobal>

namespace {
const QStringList kRebalance = {
    "rebalance(a):   // balance = left - right height",
    "  if balance(a) > 1:   // left side too tall",
    "    if balance(a.left) < 0: rotateLeft(a.left)",
    "    rotateRight(a)",
    "  else:   // right side too tall",
    "    if balance(a.right) > 0: rotateRight(a.right)",
    "    rotateLeft(a)",
};

QString signedText(int b)
{
    return b > 0 ? QString("+%1").arg(b) : QString::number(b);
}
}

QStringList AvlTree::pseudocode(Operation op) const
{
    QStringList lines = SearchTree::pseudocode(op);
    if (op == Operation::Insert)
        lines << "  for each ancestor a, bottom up:";
    else if (op == Operation::Remove)
        lines << "  for each ancestor of the removed node, bottom up:";
    else
        return lines;
    lines << "    update height(a)"
          << "    if |balance(a)| > 1: rebalance(a)"
          << "" << kRebalance;
    return lines;
}

// Insert: lines 7 to 9 walk up, rebalance starts at line 11
void AvlTree::afterInsert(int node)
{
    retrace(t.nodes[node].parent, 8, 11);
}

// Remove: lines 9 to 11 walk up, rebalance starts at line 13
void AvlTree::afterRemove(int lowest)
{
    retrace(lowest, 10, 13);
}

void AvlTree::onRotated(int lower, int upper)
{
    updateHeight(lower);
    updateHeight(upper);
}

void AvlTree::updateHeight(int id)
{
    n(id).height = 1 + qMax(heightOf(t.nodes[id].left), heightOf(t.nodes[id].right));
}

void AvlTree::retrace(int node, int checkLine, int rebalanceHeader)
{
    for (int a = node; a >= 0; a = t.nodes[a].parent) {
        updateHeight(a);
        const int b = balance(a);
        record(checkLine, a, QString("height(%1) = %2, balance %3").arg(keyText(a)).arg(t.nodes[a].height)
                                 .arg(signedText(b)));
        if (b > 1 || b < -1) {
            record(checkLine + 1, a, QString("%1 is out of balance (%2): rebalance").arg(keyText(a)).arg(signedText(b)));
            a = rebalance(a, rebalanceHeader);
        }
    }
}

int AvlTree::rebalance(int a, int header)
{
    const bool leftHeavy = balance(a) > 1;
    const int c = child(a, leftHeavy);
    const bool inner = leftHeavy ? balance(c) < 0 : balance(c) > 0;
    record(leftHeavy ? header + 1 : header + 4, a,
           QString("%1 side of %2 is too tall: %3 case").arg(leftHeavy ? "Left" : "Right", keyText(a),
                                                            inner ? (leftHeavy ? "left-right" : "right-left")
                                                                  : (leftHeavy ? "left-left" : "right-right")));
    if (inner)
        rotate(c, leftHeavy, leftHeavy ? header + 2 : header + 5);
    rotate(a, !leftHeavy, leftHeavy ? header + 3 : header + 6);
    return t.nodes[a].parent;
}
