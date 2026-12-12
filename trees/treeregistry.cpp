#include "treeregistry.h"
#include "avltree.h"
#include "binaryheap.h"
#include "btree.h"
#include "redblacktree.h"
#include "searchtree.h"

#include <functional>

namespace {
struct Entry {
    QString key;
    QString name;
    std::function<std::unique_ptr<Tree>()> make;
};

template <typename T>
Entry entry(const char *key, const char *name)
{
    return {key, name, [] { return std::unique_ptr<Tree>(new T); }};
}

const QVector<Entry> &entries()
{
    static const QVector<Entry> all = {
        entry<SearchTree>("BST", "Binary Search Tree"),
        entry<AvlTree>("AVL", "AVL Tree"),
        entry<RedBlackTree>("RedBlack", "Red-Black Tree"),
        entry<BTree>("BTree", "B-Tree (2-3-4)"),
        entry<BinaryHeap>("Heap", "Binary Heap"),
    };
    return all;
}
}

QStringList TreeRegistry::keys()
{
    QStringList list;
    for (const Entry &e : entries())
        list << e.key;
    return list;
}

std::unique_ptr<Tree> TreeRegistry::create(const QString &key)
{
    for (const Entry &e : entries())
        if (e.key == key) return e.make();
    return nullptr;
}

QString TreeRegistry::displayName(const QString &key)
{
    for (const Entry &e : entries())
        if (e.key == key) return e.name;
    return key;
}
