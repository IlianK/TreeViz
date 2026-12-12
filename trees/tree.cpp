#include "tree.h"

#include <QtGlobal>
#include <algorithm>
#include <functional>

// --- TreeState -----------------------------------------------------------

int TreeState::size() const
{
    int count = 0;
    for (const TreeNode &node : nodes)
        if (node.used) ++count;
    return count;
}

int TreeState::keyCount() const
{
    if (!multiway) return size();
    int count = 0;
    for (const TreeNode &node : nodes)
        if (node.used) count += node.keys.size();
    return count;
}

QVector<int> TreeState::children(int id) const
{
    return multiway ? nodes[id].children : QVector<int>{nodes[id].left, nodes[id].right};
}

QVector<int> TreeState::keysOf(int id) const
{
    return multiway ? nodes[id].keys : QVector<int>{nodes[id].key};
}

int TreeState::height() const
{
    // Breadth-first, one level at a time
    QVector<int> level;
    if (root >= 0) level << root;
    int h = 0;
    while (!level.isEmpty()) {
        ++h;
        QVector<int> next;
        for (int id : level)
            for (int c : children(id))
                if (c >= 0) next << c;
        level = next;
    }
    return h;
}

QVector<int> TreeState::inOrder() const
{
    QVector<int> order, stack;
    int node = root;
    while (node >= 0 || !stack.isEmpty()) {
        while (node >= 0) {
            stack << node;
            node = nodes[node].left;
        }
        node = stack.takeLast();
        order << node;
        node = nodes[node].right;
    }
    return order;
}

QVector<int> TreeState::sortedKeys() const
{
    QVector<int> keys;
    for (const TreeNode &node : nodes)
        if (node.used) keys << (multiway ? node.keys : QVector<int>{node.key});
    std::sort(keys.begin(), keys.end());
    return keys;
}

bool isTraversal(Operation op)
{
    return op == Operation::InOrder || op == Operation::PreOrder || op == Operation::PostOrder
        || op == Operation::LevelOrder;
}

QString operationName(Operation op)
{
    switch (op) {
    case Operation::Insert:     return "insert";
    case Operation::Remove:     return "remove";
    case Operation::Search:     return "search";
    case Operation::ExtractMin: return "extractMin";
    case Operation::InOrder:    return "inOrder";
    case Operation::PreOrder:   return "preOrder";
    case Operation::PostOrder:  return "postOrder";
    case Operation::LevelOrder: return "levelOrder";
    }
    return QString();
}

// --- Operations ----------------------------------------------------------

QStringList Tree::pseudocode(Operation op) const
{
    const bool multi = t.multiway;
    switch (op) {
    case Operation::InOrder:
        if (multi)
            return {"inOrder(node):", "  if node is empty: return", "  for i = 0 to node.keys.size - 1:",
                    "    inOrder(node.children[i])", "    visit(node.keys[i])", "  inOrder(last child of node)"};
        return {"inOrder(node):", "  if node is empty: return", "  inOrder(node.left)", "  visit(node)",
                "  inOrder(node.right)"};
    case Operation::PreOrder:
        if (multi)
            return {"preOrder(node):", "  if node is empty: return", "  visit(every key of node)",
                    "  for each child c of node: preOrder(c)"};
        return {"preOrder(node):", "  if node is empty: return", "  visit(node)", "  preOrder(node.left)",
                "  preOrder(node.right)"};
    case Operation::PostOrder:
        if (multi)
            return {"postOrder(node):", "  if node is empty: return", "  for each child c of node: postOrder(c)",
                    "  visit(every key of node)"};
        return {"postOrder(node):", "  if node is empty: return", "  postOrder(node.left)", "  postOrder(node.right)",
                "  visit(node)"};
    case Operation::LevelOrder:
        return {"levelOrder():", "  queue = [root]   // if not empty", "  while queue is not empty:",
                "    node = queue.popFront(); visit(node)", "    add the children of node to the queue"};
    default:
        return {};
    }
}

QString Tree::restructureText(int count, Operation) const
{
    return count == 1 ? "1 rotation" : QString("%1 rotations").arg(count);
}

bool Tree::contains(int key) const
{
    return t.sortedKeys().contains(key);
}

QVector<Step> Tree::apply(Operation op, int key)
{
    QVector<Step> recorded;
    steps = &recorded;
    currentOp = op;
    currentKey = key;
    comparisons = 0;
    restructures = 0;
    path.clear();
    output.clear();

    const bool keyed = op == Operation::Insert || op == Operation::Remove || op == Operation::Search;
    record(0, -1, keyed ? QString("%1(%2)").arg(operationName(op)).arg(key) : operationName(op) + "()");
    switch (op) {
    case Operation::Insert:     insertKey(key); break;
    case Operation::Remove:     removeKey(key); break;
    case Operation::Search:     searchKey(key); break;
    case Operation::ExtractMin: extractMin(); break;
    default:                    traverse(op); break;
    }
    steps = nullptr;
    return recorded;
}

void Tree::build(const QVector<int> &keys)
{
    for (int key : keys)
        insertKey(key);
}

void Tree::clear()
{
    t = TreeState{{}, -1, t.multiway, {}};
    freeIds.clear();
}

void Tree::record(int line, int focus, const QString &note, int found)
{
    if (!steps) return;
    Step s;
    s.tree = t;
    s.op = currentOp;
    s.key = currentKey;
    s.line = line;
    s.focus = focus;
    s.found = found;
    s.path = path;
    s.output = output;
    s.note = note;
    s.comparisons = comparisons;
    s.restructures = restructures;
    steps->append(s);
}

int Tree::newNode(int key, int parent)
{
    TreeNode node;
    node.key = key;
    node.parent = parent;
    node.used = true;
    if (!freeIds.isEmpty()) {
        const int id = freeIds.takeLast();
        t.nodes[id] = node;
        return id;
    }
    t.nodes << node;
    return t.nodes.size() - 1;
}

void Tree::freeNode(int id)
{
    t.nodes[id] = TreeNode();
    freeIds << id;
}

// --- Traversals ----------------------------------------------------------

void Tree::visit(int id, int line)
{
    if (!path.contains(id)) path << id;
    const QVector<int> keys = t.keysOf(id);
    output << keys;
    QStringList text;
    for (int k : keys)
        text << QString::number(k);
    record(line, id, "Visit " + text.join(", "));
}

void Tree::traverse(Operation op)
{
    if (t.root < 0) {
        record(1, -1, "The tree is empty");
        return;
    }
    const bool multi = t.multiway;
    if (op == Operation::LevelOrder) {
        QVector<int> queue{t.root};
        for (int head = 0; head < queue.size(); ++head) {
            visit(queue[head], 3);
            for (int c : t.children(queue[head]))
                if (c >= 0) queue << c;
        }
    } else {
        // Recursive, as in the pseudocode; depth is at most the tree's height
        std::function<void(int)> walk = [&](int id) {
            if (id < 0) return;
            const QVector<int> kids = t.children(id);
            if (op == Operation::PreOrder) {
                visit(id, 2);
                for (int c : kids) walk(c);
            } else if (op == Operation::PostOrder) {
                for (int c : kids) walk(c);
                visit(id, multi ? 3 : 4);
            } else if (!multi) {
                walk(kids[0]);
                visit(id, 3);
                walk(kids[1]);
            } else {
                // B-tree in-order: a child, then the key after it, and so on
                const QVector<int> keys = t.keysOf(id);
                for (int i = 0; i < keys.size(); ++i) {
                    if (i < kids.size()) walk(kids[i]);
                    if (!path.contains(id)) path << id;
                    output << keys[i];
                    record(4, id, QString("Visit %1").arg(keys[i]));
                }
                if (!kids.isEmpty()) walk(kids.last());
            }
        };
        walk(t.root);
    }
    QStringList text;
    for (int k : output)
        text << QString::number(k);
    record(0, -1, QString("Visited %1 keys: %2").arg(output.size()).arg(text.join(" ")));
}
