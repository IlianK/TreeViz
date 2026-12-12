#include "inputs.h"
#include "trees/btree.h"
#include "trees/treeregistry.h"

#include <QRandomGenerator>
#include <QtTest>
#include <cmath>
#include <functional>
#include <set>

namespace {

// Links agree both ways, every node is reachable exactly once, nothing else is used
void checkLinks(const TreeState &t)
{
    if (t.root < 0) {
        QCOMPARE(t.size(), 0);
        return;
    }
    QVERIFY(t[t.root].used);
    QCOMPARE(t[t.root].parent, -1);
    int reached = 0;
    QVector<int> stack{t.root};
    while (!stack.isEmpty()) {
        const int id = stack.takeLast();
        QVERIFY(t[id].used);
        ++reached;
        for (int c : t.children(id)) {
            if (c < 0) continue;
            QCOMPARE(t[c].parent, id);
            stack << c;
        }
        QVERIFY(reached <= t.size());   // no cycles
    }
    QCOMPARE(reached, t.size());
}

// Keys left to right: in-order for binary trees, child-key-child for B-trees
QVector<int> inOrderKeys(const TreeState &t)
{
    QVector<int> keys;
    std::function<void(int)> walk = [&](int id) {
        if (id < 0) return;
        if (!t.multiway) {
            walk(t[id].left);
            keys << t[id].key;
            walk(t[id].right);
            return;
        }
        const TreeNode &node = t[id];
        for (int i = 0; i < node.keys.size(); ++i) {
            if (i < node.children.size()) walk(node.children[i]);
            keys << node.keys[i];
        }
        if (!node.children.isEmpty()) walk(node.children.last());
    };
    walk(t.root);
    return keys;
}

// The array is a complete tree and the links follow it
void checkHeapShape(const TreeState &t)
{
    QCOMPARE(t.array.size(), t.size());
    QCOMPARE(t.root, t.array.isEmpty() ? -1 : t.array.first());
    for (int i = 0; i < t.array.size(); ++i) {
        const TreeNode &node = t[t.array[i]];
        QVERIFY(node.used);
        QCOMPARE(node.left, 2 * i + 1 < t.array.size() ? t.array[2 * i + 1] : -1);
        QCOMPARE(node.right, 2 * i + 2 < t.array.size() ? t.array[2 * i + 2] : -1);
    }
}

// Holds at every step: structure, and search order where the tree has one
void checkShape(const QString &key, const TreeState &t)
{
    checkLinks(t);
    if (QTest::currentTestFailed()) return;
    if (key == "Heap") {
        checkHeapShape(t);
        return;
    }
    QCOMPARE(t.multiway, key == "BTree");
    const QVector<int> keys = inOrderKeys(t);
    for (int i = 1; i < keys.size(); ++i)
        QVERIFY(keys[i - 1] < keys[i]);
    if (t.multiway)
        for (const TreeNode &node : t.nodes)
            if (node.used)
                QVERIFY(node.children.isEmpty() || node.children.size() == node.keys.size() + 1);
}

int checkAvlNode(const TreeState &t, int id)
{
    if (id < 0) return 0;
    const int l = checkAvlNode(t, t[id].left);
    const int r = checkAvlNode(t, t[id].right);
    if (QTest::currentTestFailed()) return 0;
    [&] {
        QVERIFY2(std::abs(l - r) <= 1, qPrintable(QString("node %1 unbalanced").arg(t[id].key)));
        QCOMPARE(t[id].height, 1 + qMax(l, r));
    }();
    return 1 + qMax(l, r);
}

// Black nodes on every path down from id, or -1 if paths differ
int blackHeight(const TreeState &t, int id)
{
    if (id < 0) return 1;
    if (t[id].red)
        for (int c : {t[id].left, t[id].right})
            if (c >= 0 && t[c].red) return -1;   // red-red
    const int l = blackHeight(t, t[id].left);
    const int r = blackHeight(t, t[id].right);
    if (l < 0 || l != r) return -1;
    return l + (t[id].red ? 0 : 1);
}

// Depth of the leaves below id, or -1 if they differ or a node has a bad key count
int checkBNode(const TreeState &t, int id)
{
    const TreeNode &node = t[id];
    if (node.keys.size() < BTree::kMinKeys || node.keys.size() > BTree::kMaxKeys) return -1;
    if (node.children.isEmpty()) return 1;
    int depth = -2;
    for (int c : node.children) {
        const int d = checkBNode(t, c);
        if (d < 0 || (depth != -2 && d != depth)) return -1;
        depth = d;
    }
    return depth + 1;
}

// Holds after every operation
void checkInvariants(const QString &key, const TreeState &t)
{
    checkShape(key, t);
    if (key == "AVL")
        checkAvlNode(t, t.root);
    if (key == "RedBlack") {
        QVERIFY(t.root < 0 || !t[t.root].red);
        QVERIFY(blackHeight(t, t.root) > 0);
    }
    if (key == "BTree")
        QVERIFY(t.root < 0 || checkBNode(t, t.root) > 0);
    if (key == "Heap")
        for (int i = 1; i < t.array.size(); ++i)
            QVERIFY(t[t.array[(i - 1) / 2]].key <= t[t.array[i]].key);
}

// Same used nodes with the same links, keys and colors
bool sameTree(const TreeState &a, const TreeState &b)
{
    if (a.root != b.root || a.size() != b.size() || a.array != b.array || a.multiway != b.multiway)
        return false;
    for (int id = 0; id < a.nodes.size(); ++id) {
        const TreeNode &x = a[id];
        if (!x.used) continue;
        if (id >= b.nodes.size()) return false;
        const TreeNode &y = b[id];
        if (!y.used || x.key != y.key || x.left != y.left || x.right != y.right || x.parent != y.parent
            || x.red != y.red || x.height != y.height || x.keys != y.keys || x.children != y.children)
            return false;
    }
    return true;
}

// Expected traversal output, computed independently of the trees
QVector<int> expectedOrder(const TreeState &t, Operation op)
{
    QVector<int> out;
    if (op == Operation::InOrder) return inOrderKeys(t);
    if (op == Operation::LevelOrder) {
        QVector<int> queue;
        if (t.root >= 0) queue << t.root;
        for (int i = 0; i < queue.size(); ++i) {
            out << t.keysOf(queue[i]);
            for (int c : t.children(queue[i]))
                if (c >= 0) queue << c;
        }
        return out;
    }
    std::function<void(int)> walk = [&](int id) {
        if (id < 0) return;
        if (op == Operation::PreOrder) out << t.keysOf(id);
        for (int c : t.children(id)) walk(c);
        if (op == Operation::PostOrder) out << t.keysOf(id);
    };
    walk(t.root);
    return out;
}

const QVector<Operation> kTraversals = {Operation::InOrder, Operation::PreOrder, Operation::PostOrder,
                                        Operation::LevelOrder};

}

class TestTrees : public QObject
{
    Q_OBJECT
private slots:
    void registry();
    void randomOperations_data();
    void randomOperations();
    void traversals();
    void sortedInputHeights_data();
    void sortedInputHeights();
    void buildMatchesInserts();
    void emptyAndMissing();
    void heapExtractsInOrder();
    void inputs();
};

void TestTrees::registry()
{
    QCOMPARE(TreeRegistry::keys(), QStringList({"BST", "AVL", "RedBlack", "BTree", "Heap"}));
    for (const QString &key : TreeRegistry::keys()) {
        auto tree = TreeRegistry::create(key);
        QVERIFY(tree != nullptr);
        QVERIFY(TreeRegistry::displayName(key) != key);
        QCOMPARE(tree->supports(Operation::ExtractMin), key == "Heap");
        for (Operation op : kTraversals)
            QVERIFY(tree->supports(op));
    }
    QVERIFY(TreeRegistry::create("nope") == nullptr);
}

void TestTrees::randomOperations_data()
{
    QTest::addColumn<QString>("key");
    QTest::addColumn<quint32>("seed");
    for (const QString &key : TreeRegistry::keys())
        for (quint32 seed = 1; seed <= 12; ++seed)
            QTest::newRow(qPrintable(QString("%1 seed %2").arg(key).arg(seed))) << key << seed;
}

// Random operations against std::multiset, checking every recorded step.
// Heaps keep duplicates; search trees ignore them.
void TestTrees::randomOperations()
{
    QFETCH(QString, key);
    QFETCH(quint32, seed);
    QRandomGenerator rng(seed);
    auto tree = TreeRegistry::create(key);
    const bool heap = key == "Heap";
    std::multiset<int> reference;
    const int maxKey = seed % 2 ? 40 : 99;   // small key range: many duplicates and misses

    for (int i = 0; i < 400; ++i) {
        const int k = 1 + rng.bounded(maxKey);
        const int r = rng.bounded(heap ? 12 : 10);
        const Operation op = r < 5 ? Operation::Insert : r < 8 ? Operation::Remove
                           : r < 10 ? Operation::Search : Operation::ExtractMin;
        const bool wasThere = reference.count(k) > 0;
        const QStringList code = tree->pseudocode(op);
        const QVector<Step> steps = tree->apply(op, k);

        QVERIFY(!steps.isEmpty());
        QCOMPARE(steps.first().line, 0);
        int comparisons = 0, restructures = 0;
        bool found = false;
        for (const Step &s : steps) {
            QVERIFY2(s.line >= 0 && s.line < code.size() && !code[s.line].trimmed().isEmpty(),
                     qPrintable(QString("bad line %1").arg(s.line)));
            QVERIFY(!s.note.isEmpty());
            QCOMPARE(s.key, k);
            QVERIFY(s.op == op);
            QVERIFY(s.comparisons >= comparisons && s.restructures >= restructures);
            comparisons = s.comparisons;
            restructures = s.restructures;
            checkShape(key, s.tree);
            if (QTest::currentTestFailed()) return;
            for (int id : {s.focus, s.found})
                QVERIFY(id < 0 || (id < s.tree.nodes.size() && s.tree[id].used));
            for (int id : s.path)
                QVERIFY(id < s.tree.nodes.size());
            if (s.found >= 0) {
                QVERIFY(s.tree.keysOf(s.found).contains(k));
                found = true;
            }
        }
        QVERIFY(sameTree(steps.last().tree, tree->state()));
        if (op == Operation::Search || op == Operation::Remove)
            QCOMPARE(found, wasThere);

        if (op == Operation::Insert && (heap || !wasThere)) reference.insert(k);
        if (op == Operation::Remove && wasThere) reference.erase(reference.find(k));
        if (op == Operation::ExtractMin && !reference.empty()) reference.erase(reference.begin());
        QCOMPARE(tree->state().sortedKeys(), QVector<int>(reference.begin(), reference.end()));
        QCOMPARE(tree->contains(k), reference.count(k) > 0);
        checkInvariants(key, tree->state());
        if (QTest::currentTestFailed()) return;
        if (key == "BST" || (key == "BTree" && op == Operation::Search))
            QCOMPARE(steps.last().restructures, 0);
    }
}

void TestTrees::traversals()
{
    for (const QString &key : TreeRegistry::keys()) {
        auto tree = TreeRegistry::create(key);
        for (Operation op : kTraversals) {
            const QVector<Step> empty = tree->apply(op, 0);
            QCOMPARE(empty.last().output.size(), 0);
        }
        tree->build(Inputs::make("Random", 40, 11));
        const TreeState before = tree->state();
        for (Operation op : kTraversals) {
            const QStringList code = tree->pseudocode(op);
            const QVector<Step> steps = tree->apply(op, 0);
            for (const Step &s : steps) {
                QVERIFY(s.line >= 0 && s.line < code.size() && !code[s.line].trimmed().isEmpty());
                QVERIFY(sameTree(s.tree, before));   // traversals change nothing
            }
            QCOMPARE(steps.last().output, expectedOrder(before, op));
            QCOMPARE(steps.last().path.size(), before.size());   // every node visited
            if (key != "Heap" && op == Operation::InOrder)
                QCOMPARE(steps.last().output, before.sortedKeys());
        }
    }
}

void TestTrees::sortedInputHeights_data()
{
    QTest::addColumn<QString>("key");
    QTest::addColumn<int>("maxHeight");   // for 63 ascending keys
    QTest::newRow("BST") << "BST" << 63;
    QTest::newRow("AVL") << "AVL" << 6;            // a perfect tree: 2^6 - 1 = 63 nodes
    QTest::newRow("RedBlack") << "RedBlack" << 10;   // at most 2 log2(n + 1)
    QTest::newRow("BTree") << "BTree" << 6;        // at least two children per inner node
    QTest::newRow("Heap") << "Heap" << 6;          // always complete
}

void TestTrees::sortedInputHeights()
{
    QFETCH(QString, key);
    QFETCH(int, maxHeight);
    auto tree = TreeRegistry::create(key);
    for (int k = 1; k <= 63; ++k)
        tree->apply(Operation::Insert, k);
    QCOMPARE(tree->state().keyCount(), 63);
    if (key == "BST" || key == "Heap")
        QCOMPARE(tree->state().height(), maxHeight);
    else
        QVERIFY(tree->state().height() <= maxHeight);
}

void TestTrees::buildMatchesInserts()
{
    for (const QString &key : TreeRegistry::keys()) {
        const QVector<int> keys = Inputs::make("Random", 40, 7);
        auto built = TreeRegistry::create(key);
        auto inserted = TreeRegistry::create(key);
        built->build(keys);
        for (int k : keys)
            inserted->apply(Operation::Insert, k);
        QVERIFY(sameTree(built->state(), inserted->state()));
        built->clear();
        QCOMPARE(built->state().size(), 0);
        QCOMPARE(built->state().root, -1);
        QCOMPARE(built->state().multiway, key == "BTree");
    }
}

void TestTrees::emptyAndMissing()
{
    for (const QString &key : TreeRegistry::keys()) {
        auto tree = TreeRegistry::create(key);
        for (Operation op : {Operation::Search, Operation::Remove, Operation::ExtractMin}) {
            if (!tree->supports(op)) continue;
            const QVector<Step> steps = tree->apply(op, 5);
            QVERIFY(steps.size() >= 2);
            QCOMPARE(steps.last().tree.size(), 0);
        }
        tree->apply(Operation::Insert, 5);
        QCOMPARE(tree->state().height(), 1);
        const int before = tree->state().keyCount();
        tree->apply(Operation::Insert, 5);   // duplicate
        QCOMPARE(tree->state().keyCount(), before + (key == "Heap" ? 1 : 0));
        tree->apply(Operation::Remove, 5);
        if (key == "Heap") tree->apply(Operation::Remove, 5);
        QCOMPARE(tree->state().root, -1);
    }
}

void TestTrees::heapExtractsInOrder()
{
    auto heap = TreeRegistry::create("Heap");
    const QVector<int> keys = Inputs::make("Random", 50, 5);
    heap->build(keys);
    QVector<int> extracted;
    while (heap->state().root >= 0) {
        extracted << heap->state()[heap->state().root].key;
        heap->apply(Operation::ExtractMin, 0);
    }
    QVector<int> sorted = keys;
    std::sort(sorted.begin(), sorted.end());
    QCOMPARE(extracted, sorted);
}

void TestTrees::inputs()
{
    for (const QString &shape : Inputs::shapes()) {
        QVERIFY(!Inputs::displayName(shape).isEmpty());
        for (int count : {0, 1, 2, 15, 50, Inputs::kMaxKey}) {
            const QVector<int> keys = Inputs::make(shape, count, 3);
            QCOMPARE(keys.size(), count);
            QCOMPARE(int(std::set<int>(keys.begin(), keys.end()).size()), count);
            for (int k : keys)
                QVERIFY(k >= 1 && k <= Inputs::kMaxKey);
            QCOMPARE(keys, Inputs::make(shape, count, 3));
            if (shape == "Ascending") QVERIFY(std::is_sorted(keys.begin(), keys.end()));
            if (shape == "Descending") QVERIFY(std::is_sorted(keys.rbegin(), keys.rend()));
            if (shape == "ZigZag" && count >= 3) QVERIFY(keys[0] < keys[2] && keys[2] < keys[1]);
        }
    }
    QVERIFY(Inputs::make("Random", 30, 1) != Inputs::make("Random", 30, 2));
}

QTEST_APPLESS_MAIN(TestTrees)
#include "tst_trees.moc"
