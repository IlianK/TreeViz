#pragma once
#include <QString>
#include <QStringList>
#include <QVector>

struct TreeNode {
    int key = 0;             // binary trees and heaps
    int left = -1;
    int right = -1;
    QVector<int> keys;       // B-trees: the node's keys, in order
    QVector<int> children;   // B-trees: one more than keys, or none in a leaf
    int parent = -1;
    bool used = false;
    bool red = true;   // red-black trees only; new nodes start red
    int height = 1;    // AVL trees only
};

// A tree at one moment. Node ids stay the same while nodes move,
// so the view can animate each node from its old place to its new one.
struct TreeState {
    QVector<TreeNode> nodes;   // by id; unused ids are free
    int root = -1;
    bool multiway = false;     // B-trees: nodes hold several keys
    QVector<int> array;        // heaps: node ids in array order

    const TreeNode &operator[](int id) const { return nodes[id]; }
    int size() const;       // nodes
    int keyCount() const;
    int height() const;     // 0 = empty, 1 = only a root
    QVector<int> children(int id) const;   // binary: {left, right}, -1 where empty
    QVector<int> keysOf(int id) const;
    QVector<int> inOrder() const;          // binary trees: node ids, left to right
    QVector<int> sortedKeys() const;
};

enum class Operation { Insert, Remove, Search, ExtractMin, InOrder, PreOrder, PostOrder, LevelOrder };

bool isTraversal(Operation op);
QString operationName(Operation op);   // "insert", "in-order", ...

// One recorded step of an operation: the tree after it, and what it did
struct Step {
    TreeState tree;
    Operation op = Operation::Insert;
    int key = 0;
    int line = -1;          // pseudocode line it executed
    int focus = -1;         // node it worked on
    int found = -1;         // node a search ended on
    QVector<int> path;      // nodes compared on the way down, or visited by a traversal
    QVector<int> output;    // keys a traversal has visited so far
    QString note;           // "42 > 30: go right"
    int comparisons = 0;    // totals within the operation so far
    int restructures = 0;   // rotations, swaps, or splits and merges
};

// Any tree whose operations are recorded step by step, so they can be replayed and animated
class Tree
{
public:
    virtual ~Tree() = default;

    virtual QStringList pseudocode(Operation op) const;   // traversals here; the rest in subclasses
    virtual bool supports(Operation op) const { return op != Operation::ExtractMin; }
    virtual QString restructureLabel() const { return "Rotations"; }   // what restructures counts
    virtual QString restructureText(int count, Operation op) const;   // "2 rotations"
    virtual bool contains(int key) const;

    QVector<Step> apply(Operation op, int key);   // performs it and returns its steps
    void build(const QVector<int> &keys);         // inserts without recording
    virtual void clear();
    const TreeState &state() const { return t; }

protected:
    TreeState t;
    QVector<int> freeIds;
    QVector<int> path;
    QVector<int> output;
    int comparisons = 0;
    int restructures = 0;

    virtual void insertKey(int key) = 0;
    virtual void removeKey(int key) = 0;
    virtual void searchKey(int key) = 0;
    virtual void extractMin() {}

    void record(int line, int focus, const QString &note, int found = -1);
    bool recording() const { return steps != nullptr; }
    int newNode(int key, int parent);
    void freeNode(int id);
    TreeNode &n(int id) { return t.nodes[id]; }
    QString keyText(int id) const { return QString::number(t.nodes[id].key); }

private:
    QVector<Step> *steps = nullptr;   // nullptr while building: nothing is recorded
    Operation currentOp = Operation::Insert;
    int currentKey = 0;

    void traverse(Operation op);
    void visit(int id, int line);
};
