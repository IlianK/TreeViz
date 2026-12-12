#include "treeview.h"
#include "trees/treeregistry.h"

#include <QPainter>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <tuple>

using namespace Palette;

namespace {
constexpr int kFrameMs = 16;
constexpr double kMaxRadius = 19.0;
constexpr double kMaxLevelGap = 72.0;
constexpr double kMaxColumn = 56.0;   // binary trees: one node per column
constexpr double kMaxCell = 34.0;     // B-trees: one key per cell
constexpr double kBoxGap = 0.5;       // B-trees: cells between neighbouring boxes
constexpr double kMinArrayCell = 10.0;
constexpr double kMaxArrayCell = 34.0;
constexpr double kIndexHeight = 14.0;   // array indexes above the cells, if they fit
constexpr double kMaxArrayShare = 0.4;  // of the height, at most

double indexHeight(double cell)
{
    return cell >= 18 ? kIndexHeight : 0.0;
}
constexpr int kKeyItem = 1 << 20;
constexpr int kCellItem = 1 << 21;

QPointF lerp(const QPointF &a, const QPointF &b, double t)
{
    return a + (b - a) * t;
}

double ease(double t)
{
    return t * t * (3.0 - 2.0 * t);
}

QColor mix(const QColor &a, const QColor &b, double t)
{
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t, a.alphaF() + (b.alphaF() - a.alphaF()) * t);
}

// "insert(42)", "inOrder()"
QString opTitle(const Step &s)
{
    const bool keyed = s.op == Operation::Insert || s.op == Operation::Remove || s.op == Operation::Search;
    return operationName(s.op) + (keyed ? QString("(%1)").arg(s.key) : QString("()"));
}

// Tidy layout: each subtree sits as close to its siblings as their outlines allow,
// level by level. Offsets are in columns (B-trees: key cells), relative to the parent.
struct Outline {
    QVector<double> left, right;   // outermost x per depth, relative to the subtree's root
};

void mergeOutline(Outline &into, const Outline &o, double dx, int depth)
{
    for (int i = 0; i < o.left.size(); ++i) {
        const double lo = o.left[i] + dx, hi = o.right[i] + dx;
        if (i + depth < into.left.size()) {
            into.left[i + depth] = qMin(into.left[i + depth], lo);
            into.right[i + depth] = qMax(into.right[i + depth], hi);
        } else {
            into.left << lo;
            into.right << hi;
        }
    }
}

double halfWidth(const TreeState &t, int id)
{
    return t.multiway ? qMax(1, int(t[id].keys.size())) / 2.0 : 0.0;
}

Outline placeSubtree(const TreeState &t, int id, QHash<int, double> &offset)
{
    const double half = halfWidth(t, id);
    Outline out{{-half}, {half}};
    QVector<int> kids;
    for (int c : t.children(id))
        if (c >= 0) kids << c;
    if (kids.isEmpty()) return out;

    if (!t.multiway && kids.size() == 1) {
        // A single child still leans to its side, so left and right stay readable
        const double dx = t[id].left >= 0 ? -0.5 : 0.5;
        offset[kids[0]] = dx;
        mergeOutline(out, placeSubtree(t, kids[0], offset), dx, 1);
        return out;
    }
    const double gap = t.multiway ? kBoxGap : 1.0;
    Outline row;
    QVector<double> xs;
    for (int c : kids) {
        const Outline o = placeSubtree(t, c, offset);
        double x = 0.0;
        if (!xs.isEmpty()) {
            x = -1e9;
            for (int i = 0; i < qMin(row.right.size(), o.left.size()); ++i)
                x = qMax(x, row.right[i] - o.left[i] + gap);
        }
        mergeOutline(row, o, x, 0);
        xs << x;
    }
    const double mid = (xs.first() + xs.last()) / 2;   // the parent sits centred over its children
    for (int i = 0; i < kids.size(); ++i)
        offset[kids[i]] = xs[i] - mid;
    mergeOutline(out, row, -mid, 1);
    return out;
}

QString counted(int n, const QString &word)
{
    return QString("%1 %2%3").arg(n).arg(word, n == 1 ? "" : "s");
}
}

TreeView::TreeView(QWidget *parent)
    : QWidget(parent)
    , model(TreeRegistry::create(key))
{
    setMinimumSize(300, 200);
    timer = new QTimer(this);
    timer->setTimerType(Qt::PreciseTimer);
    timer->setInterval(kFrameMs);
    connect(timer, &QTimer::timeout, this, &TreeView::onTick);
}

TreeView::~TreeView() = default;

const Step &TreeView::current() const
{
    return shown >= 0 ? steps[shown] : idle;
}

const TreeState &TreeView::tree() const
{
    return current().tree;
}

QStringList TreeView::pseudocode() const
{
    return model->pseudocode(current().op);
}

QString TreeView::structureName() const
{
    return key == "Heap" ? "heap" : "tree";
}

// --- What to show --------------------------------------------------------

void TreeView::chooseTree(const QString &newKey)
{
    auto next = TreeRegistry::create(newKey);
    if (!next) return;
    setRunning(false);

    // Where each key is drawn now, so it can slide to its place in the new tree
    const Scene old = drawnScene();
    const TreeState oldTree = current().tree;
    QHash<int, QPointF> keyAt;
    QHash<int, QColor> colorAt;
    for (int id = 0; id < oldTree.nodes.size(); ++id) {
        if (!oldTree[id].used) continue;
        if (oldTree.multiway) {
            for (int k : oldTree[id].keys)
                keyAt[k] = old.at.value(kKeyItem + k);
        } else if (!keyAt.contains(oldTree[id].key)) {
            keyAt[oldTree[id].key] = old.at.value(id);
            colorAt[oldTree[id].key] = fillOf(oldTree, id);
        }
    }

    key = newKey;
    model = std::move(next);
    model->build(builtKeys);
    for (const auto &change : history)
        model->apply(change.first, change.second);
    idle = Step();
    const Operation shownOp = current().op;
    idle.op = model->supports(shownOp) && !isTraversal(shownOp) ? shownOp : Operation::Insert;
    idle.key = current().key;
    idle.tree = model->state();
    steps.clear();
    shown = -1;
    building = false;

    Scene start;
    start.r = old.r;
    fromColor.clear();
    const TreeState &t = idle.tree;
    for (int id = 0; id < t.nodes.size(); ++id) {
        if (!t[id].used) continue;
        if (t.multiway) {
            for (int k : t[id].keys)
                if (keyAt.contains(k)) start.at[kKeyItem + k] = keyAt[k];
        } else if (keyAt.contains(t[id].key)) {
            start.at[id] = keyAt[t[id].key];
            fromColor[id] = colorAt.value(t[id].key, kNode);
        }
    }
    startTransition(start);
    emit codeChanged(TreeRegistry::displayName(key), pseudocode());
    emitState();
}

void TreeView::build(const QVector<int> &keys, bool animate)
{
    setRunning(false);
    builtKeys = keys;
    history.clear();
    model->clear();
    steps.clear();
    shown = -1;
    opStart = 0;
    idle = Step();
    idle.tree = model->state();
    from = Scene();
    fromColor.clear();
    progress = 1.0;
    building = animate && !keys.isEmpty();
    if (building) {
        QVector<QPair<Operation, int>> ops;
        for (int k : keys)
            ops << qMakePair(Operation::Insert, k);
        load(ops);
    } else {
        model->build(keys);
        idle.tree = model->state();
    }
    emit codeChanged(TreeRegistry::displayName(key), pseudocode());
    emitState();
    update();
    if (building) play();
}

void TreeView::load(const QVector<QPair<Operation, int>> &ops)
{
    setRunning(false);
    model->clear();
    steps.clear();
    shown = -1;
    opStart = 0;
    idle = Step();
    idle.tree = model->state();
    from = Scene();
    fromColor.clear();
    progress = 1.0;
    int comparisons = 0, restructures = 0;
    for (const auto &op : ops) {
        QVector<Step> recorded = model->apply(op.first, op.second);
        for (Step &s : recorded) {
            s.comparisons += comparisons;
            s.restructures += restructures;
        }
        comparisons = recorded.last().comparisons;
        restructures = recorded.last().restructures;
        steps += recorded;
    }
    emitState();
    update();
}

void TreeView::setLaneMode()
{
    laneMode = true;
    margin = 12;
}

void TreeView::advance(int count)
{
    if (!running || isFinished()) return;
    show(qMin(shown + count, int(steps.size()) - 1), true);
    if (isFinished()) {
        setRunning(false);
        emit finished(summary());
    }
}

QVector<int> TreeView::keysInOrder() const
{
    QVector<int> order;
    for (int k : builtKeys)
        if (!order.contains(k)) order << k;
    for (const auto &change : history) {
        if (change.first == Operation::Insert && !order.contains(change.second)) order << change.second;
        if (change.first == Operation::Remove) order.removeAll(change.second);
    }
    return order;
}

void TreeView::clear()
{
    build({});
}

void TreeView::run(Operation op, int k)
{
    if (!model->supports(op)) return;
    if (op == Operation::Insert || op == Operation::Remove)
        history << qMakePair(op, k);
    if (op == Operation::ExtractMin && model->state().root >= 0)
        history << qMakePair(Operation::Remove, model->state()[model->state().root].key);   // the same change
    if (isFinished()) {
        // Nothing left to play: start a fresh list from what is on screen
        idle.tree = current().tree;
        idle.op = current().op;
        idle.key = current().key;
        steps.clear();
        shown = -1;
    }
    building = false;
    opStart = steps.size();
    steps += model->apply(op, k);
    play();
}

// --- Playback ------------------------------------------------------------

void TreeView::play()
{
    if (isFinished()) {
        if (!laneMode) restart();
        return;
    }
    setRunning(true);
}

void TreeView::pause()
{
    setRunning(false);
}

void TreeView::stepOnce()
{
    setRunning(false);
    if (isFinished()) return;
    show(shown + 1, true);
    if (isFinished()) emit finished(summary());
}

void TreeView::restart()
{
    if (steps.isEmpty()) return;
    setRunning(false);
    show(opStart, true);
    setRunning(true);
}

void TreeView::setStepsPerSecond(double sps)
{
    stepsPerSecond = qMax(0.1, sps);
}

void TreeView::setRightInset(int px)
{
    rightInset = qMax(0, px);
    from = Scene();   // jump, don't slide
    update();
}

void TreeView::setRunning(bool on)
{
    if (on == running) return;
    running = on;
    if (on) {
        stepBudget = 1.0;   // the first step shows right away
        frameClock.start();
        timer->start();
    }
    emit runningChanged(on);
}

void TreeView::onTick()
{
    if (progress < 1.0) {
        progress = qMin(1.0, transitionClock.elapsed() / double(qMax(1, transitionMs())));
        update();
    }
    if (running && !laneMode) {
        stepBudget += stepsPerSecond * qMin<qint64>(frameClock.restart(), 100) / 1000.0;
        if (stepBudget >= 1.0) {
            const int advance = int(stepBudget);
            stepBudget -= advance;
            show(qMin(shown + advance, int(steps.size()) - 1), true);
            if (isFinished()) {
                setRunning(false);
                emit finished(summary());
            }
        }
    }
    if (!running && progress >= 1.0)
        timer->stop();
}

void TreeView::show(int index, bool animate)
{
    const Scene start = drawnScene();
    QHash<int, QColor> colors;
    const TreeState &t = current().tree;
    for (int id = 0; id < t.nodes.size(); ++id)
        if (t[id].used) colors[id] = fillOf(t, id);

    const bool newOp = shown < 0 || index < 0 || steps[index].op != current().op || steps[index].key != current().key;
    shown = index;
    fromColor = colors;
    startTransition(start);
    if (!animate) progress = 1.0;
    if (newOp)
        emit codeChanged(QString("%1: %2").arg(TreeRegistry::displayName(key), opTitle(current())), pseudocode());
    emitState();
}

void TreeView::startTransition(const Scene &start)
{
    from = start;
    progress = 0.0;
    transitionClock.start();
    timer->start();
    update();
}

int TreeView::transitionMs() const
{
    return qBound(0, int(800.0 / stepsPerSecond), 450);
}

void TreeView::emitState()
{
    const Step &s = current();
    emit codeLineChanged(s.line);
    emit statsChanged(s.comparisons, s.restructures, s.tree.height(), s.tree.keyCount());
    emit noteChanged(s.note);
}

QString TreeView::summary() const
{
    if (steps.isEmpty()) return QString();
    const Step &last = steps.last();
    if (building)
        return QString("Inserted all %1 keys with %2: height %3")
            .arg(builtKeys.size()).arg(counted(last.comparisons, "comparison")).arg(last.tree.height());
    bool found = false;
    for (int i = opStart; i < steps.size(); ++i)
        found = found || steps[i].found >= 0;
    const QString cost = counted(last.comparisons, "comparison")
        + (last.restructures > 0 ? " and " + model->restructureText(last.restructures, last.op) : QString());
    const QString where = structureName();
    switch (last.op) {
    case Operation::Insert:
        return found ? QString("%1 is already in the %2").arg(last.key).arg(where)
                     : QString("Inserted %1 with %2").arg(last.key).arg(cost);
    case Operation::Remove:
        return found ? QString("Removed %1 with %2").arg(last.key).arg(cost)
                     : QString("%1 is not in the %2 (%3)").arg(last.key).arg(where, cost);
    case Operation::Search:
        return found ? QString("Found %1 with %2").arg(last.key).arg(cost)
                     : QString("%1 is not in the %2 (%3)").arg(last.key).arg(where, cost);
    case Operation::ExtractMin:
        if (steps[opStart].tree.root < 0) return "The heap is empty";
        return QString("Extracted the minimum, %1, with %2").arg(steps[opStart].tree[steps[opStart].tree.root].key).arg(cost);
    default:
        return last.note;   // traversals: what they visited
    }
}

// --- Layout --------------------------------------------------------------

TreeView::Scene TreeView::layout(const Step &s) const
{
    Scene sc;
    const TreeState &t = s.tree;
    const double w = width() - rightInset - 2 * margin;
    double bottom = height() - margin;   // the tree goes above this

    // Heap array: rows of cells along the bottom
    if (!t.array.isEmpty()) {
        // The largest cells whose rows fit in their share of the height
        const int n = t.array.size();
        const double share = kMaxArrayShare * (height() - 2 * margin);
        double cell = kMaxArrayCell;
        auto rowsFor = [&](double c) { const int per = qMax(1, int(w / c)); return (n + per - 1) / per; };
        while (cell > kMinArrayCell && rowsFor(cell) * (cell + indexHeight(cell)) > share)
            cell -= 1.0;
        const int perRow = qMax(1, int(w / cell));
        const int cols = qMin(n, perRow);
        const int rows = (n + perRow - 1) / perRow;
        sc.cell = qMin(cell, w / cols);
        const double rowHeight = sc.cell + indexHeight(sc.cell);
        const double top = bottom - rows * rowHeight + indexHeight(sc.cell);
        const double left = margin + (w - cols * sc.cell) / 2;
        for (int i = 0; i < n; ++i)
            sc.at[kCellItem + t.array[i]] = QPointF(left + (i % perRow + 0.5) * sc.cell,
                                                    top + (i / perRow) * rowHeight + sc.cell / 2);
        bottom -= rows * rowHeight + 14;
    }

    // Traversal output: enough lines for every key
    if (isTraversal(s.op)) {
        const QFontMetricsF fm(font());
        const double label = fm.horizontalAdvance("Visited:  ");
        const double token = fm.horizontalAdvance("99") + fm.horizontalAdvance("  ");   // the widest key
        const int perLine = qMax(1, int((w - label) / token));
        const int lines = qMax(1, (t.keyCount() + perLine - 1) / perLine);
        sc.output = QRectF(margin, bottom - lines * fm.height(), w, lines * fm.height());
        bottom -= lines * fm.height() + 14;
    }
    if (t.root < 0) return sc;

    QHash<int, double> offset;
    const Outline o = placeSubtree(t, t.root, offset);
    const double minX = *std::min_element(o.left.cbegin(), o.left.cend());
    const double maxX = *std::max_element(o.right.cbegin(), o.right.cend());
    const double span = maxX - minX + (t.multiway ? 0.0 : 1.0);   // binary nodes are points: add a column

    const int h = t.height();
    const double room = bottom - margin;
    const double unit = qMin(t.multiway ? kMaxCell : kMaxColumn, w / span);
    sc.unit = unit;
    sc.r = t.multiway ? qBound(6.0, qMin(unit * 0.75, room / h * 0.3), 15.0)
                      : qBound(3.0, qMin(unit * 0.42, room / h * 0.32), kMaxRadius);
    const double level = h > 1 ? qMin(kMaxLevelGap, (room - 2 * sc.r) / (h - 1)) : 0.0;
    const double originX = margin + (w - unit * span) / 2 + (t.multiway ? 0.0 : unit / 2) - minX * unit;

    // Top down: a node's x is its parent's plus its offset
    QVector<std::tuple<int, double, int>> stack{{t.root, 0.0, 0}};
    while (!stack.isEmpty()) {
        const auto [id, x, depth] = stack.takeLast();
        const QPointF c(originX + x * unit, margin + sc.r + depth * level);
        sc.at[id] = c;
        if (t.multiway) {
            sc.half[id] = halfWidth(t, id) * unit;
            const QVector<int> &keys = t[id].keys;
            for (int j = 0; j < keys.size(); ++j)
                sc.at[kKeyItem + keys[j]] = QPointF(c.x() - sc.half[id] + (j + 0.5) * unit, c.y());
        }
        for (int child : t.children(id))
            if (child >= 0) stack << std::make_tuple(child, x + offset[child], depth + 1);
    }
    return sc;
}

TreeView::Scene TreeView::drawnScene() const
{
    const Scene to = layout(current());
    const TreeState &t = current().tree;
    const double e = ease(progress);
    Scene sc = to;
    for (auto it = to.at.cbegin(); it != to.at.cend(); ++it) {
        const int item = it.key();
        QPointF start;
        if (from.at.contains(item))
            sc.at[item] = lerp(from.at[item], it.value(), e);
        else if (item < kKeyItem && startOf(t, item, start))
            sc.at[item] = lerp(start, it.value(), e);
    }
    for (auto it = to.half.cbegin(); it != to.half.cend(); ++it)
        sc.half[it.key()] = from.half.value(it.key(), it.value()) + (it.value() - from.half.value(it.key(), it.value())) * e;
    if (from.r > 0) sc.r = from.r + (to.r - from.r) * e;
    return sc;
}

// A new B-tree box starts where its keys were, as in a split; other new nodes grow out of their parent
bool TreeView::startOf(const TreeState &t, int id, QPointF &start) const
{
    if (t.multiway) {
        QPointF sum;
        int known = 0;
        for (int k : t[id].keys)
            if (from.at.contains(kKeyItem + k)) {
                sum += from.at[kKeyItem + k];
                ++known;
            }
        if (known > 0) start = sum / known;
        return known > 0;
    }
    if (t[id].parent < 0 || !from.at.contains(t[id].parent)) return false;
    start = from.at[t[id].parent];
    return true;
}

QColor TreeView::fillOf(const TreeState &t, int id) const
{
    if (key == "RedBlack") return t[id].red ? kRed : kBlack;
    return kNode;
}

void TreeView::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    from = Scene();
}

// --- Painting ------------------------------------------------------------

void TreeView::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), kBackground);
    p.setRenderHint(QPainter::Antialiasing);

    const Step &s = current();
    const TreeState &t = s.tree;
    const Scene to = layout(s);
    const Scene sc = drawnScene();
    const double e = ease(progress);
    const double r = sc.r;
    auto alphaOf = [&](int item) {
        QPointF start;
        const bool known = from.at.contains(item) || from.at.isEmpty()
                        || (t.multiway && item < kKeyItem && startOf(t, item, start));
        return known ? 1.0 : e;
    };
    auto ringOf = [&](int id) {
        if (id == s.found) return kFound;
        if (id == s.focus) return kFocus;
        if (s.path.contains(id)) return kPath;
        return QColor(Qt::transparent);
    };

    if (t.root < 0) {
        p.setPen(kEdge);
        QFont f = font();
        f.setPointSizeF(f.pointSizeF() * 1.3);
        p.setFont(f);
        p.drawText(QRect(0, 0, width() - rightInset, height()), Qt::AlignCenter,
                   QString("The %1 is empty: insert a key, or press Build").arg(structureName()));
        return;
    }

    QFont keyFont = font();
    keyFont.setBold(true);
    keyFont.setPixelSize(qMax(6, int(r * 0.9)));
    QFont smallFont = font();
    smallFont.setPixelSize(qMax(6, int(r * 0.7)));

    // Edges: binary trees centre to centre; B-trees from the gap between two keys
    p.setPen(QPen(kEdge, qMax(1.0, r / 8)));
    for (int id = 0; id < t.nodes.size(); ++id) {
        const int parent = t[id].used ? t[id].parent : -1;
        if (parent < 0) continue;
        if (!t.multiway) {
            p.drawLine(sc.at[parent], sc.at[id]);
            continue;
        }
        const QPointF pc = sc.at[parent];
        const QVector<int> &keys = t[parent].keys;
        const int i = t[parent].children.indexOf(id);
        double x = pc.x() - sc.half[parent];
        if (i >= keys.size())
            x = pc.x() + sc.half[parent];
        else if (i > 0)
            x = (sc.at[kKeyItem + keys[i - 1]].x() + sc.at[kKeyItem + keys[i]].x()) / 2;
        p.drawLine(QPointF(x, pc.y() + r), sc.at[id] - QPointF(0, r));
    }

    for (int id = 0; id < t.nodes.size(); ++id) {
        if (!t[id].used) continue;
        const QPointF c = sc.at[id];
        const QColor ring = ringOf(id);
        const double ringWidth = qMax(2.0, r / 5);
        QColor fill = fillOf(t, id);
        if (fromColor.contains(id)) fill = mix(fromColor[id], fill, e);
        fill.setAlphaF(fill.alphaF() * alphaOf(id));

        if (t.multiway) {
            const double half = sc.half[id];
            const QRectF box(c.x() - half, c.y() - r, 2 * half, 2 * r);
            if (ring != Qt::transparent) {
                p.setPen(Qt::NoPen);
                p.setBrush(ring);
                p.drawRoundedRect(box.adjusted(-ringWidth, -ringWidth, ringWidth, ringWidth), r / 2 + ringWidth,
                                  r / 2 + ringWidth);
            }
            p.setPen(Qt::NoPen);
            p.setBrush(fill);
            p.drawRoundedRect(box, r / 2, r / 2);
            const QVector<int> &keys = t[id].keys;
            p.setPen(QPen(kBackground, 1.5));
            for (int j = 1; j < keys.size(); ++j) {
                const double x = (sc.at[kKeyItem + keys[j - 1]].x() + sc.at[kKeyItem + keys[j]].x()) / 2;
                p.drawLine(QPointF(x, box.top() + 3), QPointF(x, box.bottom() - 3));
            }
            continue;   // keys are drawn on top, after every box
        }

        if (ring != Qt::transparent) {
            p.setPen(Qt::NoPen);
            p.setBrush(ring);
            p.drawEllipse(c, r + ringWidth, r + ringWidth);
        }
        p.setPen(key == "RedBlack" && !t[id].red ? QPen(kEdge, 1.2) : Qt::NoPen);
        p.setBrush(fill);
        p.drawEllipse(c, r, r);
        if (r >= 7) {
            p.setPen(kText);
            p.setFont(keyFont);
            p.drawText(QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r), Qt::AlignCenter, QString::number(t[id].key));
        }
        if (key == "AVL" && r >= 9) {
            // Balance factor above the node: height(left) - height(right)
            auto h = [&](int n) { return n < 0 ? 0 : t[n].height; };
            const int b = h(t[id].left) - h(t[id].right);
            p.setFont(smallFont);
            p.setPen(std::abs(b) > 1 ? kRed : kDim);
            p.drawText(QRectF(c.x() + r * 0.7, c.y() - r * 1.9, 3 * r, r), Qt::AlignLeft | Qt::AlignVCenter,
                       b > 0 ? QString("+%1").arg(b) : QString::number(b));
        }
    }

    // B-tree keys slide on their own: in a split, the middle key moves up into the parent
    if (t.multiway) {
        QFont boxFont = keyFont;
        boxFont.setPixelSize(qMax(6, int(qMin(r * 0.9, sc.unit * 0.62))));
        p.setFont(boxFont);
        for (int id = 0; id < t.nodes.size(); ++id) {
            if (!t[id].used) continue;
            for (int k : t[id].keys) {
                QColor text = kText;
                text.setAlphaF(alphaOf(kKeyItem + k));
                p.setPen(text);
                const QPointF c = sc.at[kKeyItem + k];
                p.drawText(QRectF(c.x() - r * 1.5, c.y() - r, 3 * r, 2 * r), Qt::AlignCenter, QString::number(k));
            }
        }
    }

    // Heap array: the same nodes, in array order
    if (!t.array.isEmpty()) {
        const double cell = sc.cell;
        QFont indexFont = font();
        indexFont.setPixelSize(10);
        QFont cellFont = font();
        cellFont.setBold(true);
        cellFont.setPixelSize(qBound(8, int(cell * 0.42), 14));
        for (int i = 0; i < t.array.size(); ++i) {
            const QPointF slot = to.at[kCellItem + t.array[i]];
            p.setFont(indexFont);
            p.setPen(kDim);
            if (indexHeight(cell) > 0)
                p.drawText(QRectF(slot.x() - cell / 2, slot.y() - cell / 2 - kIndexHeight, cell, kIndexHeight),
                           Qt::AlignCenter, QString::number(i));
        }
        p.setFont(cellFont);
        for (int i = 0; i < t.array.size(); ++i) {
            const int id = t.array[i];
            const QPointF c = sc.at[kCellItem + id];
            const QRectF box(c.x() - cell / 2 + 1, c.y() - cell / 2 + 1, cell - 2, cell - 2);
            const QColor ring = ringOf(id);
            QColor fill = kNode;
            fill.setAlphaF(alphaOf(kCellItem + id));
            p.setPen(ring != Qt::transparent ? QPen(ring, 2.5) : Qt::NoPen);
            p.setBrush(fill);
            p.drawRoundedRect(box, 3, 3);
            p.setPen(kText);
            if (cell >= 12) p.drawText(box, Qt::AlignCenter, QString::number(t[id].key));
        }
    }

    // Traversal output, wrapped; the keys of the latest visit are highlighted
    if (isTraversal(s.op)) {
        const QFontMetricsF fm(font());
        const double label = fm.horizontalAdvance("Visited:  ");
        const double space = fm.horizontalAdvance("  ");
        const bool sameOp = shown > 0 && steps[shown - 1].op == s.op;
        const int fresh = s.line == 0 ? 0 : s.output.size() - (sameOp ? steps[shown - 1].output.size() : 0);
        p.setFont(font());
        p.setPen(kDim);
        p.drawText(QPointF(to.output.left(), to.output.top() + fm.ascent()), "Visited:");
        double x = to.output.left() + label, y = to.output.top() + fm.ascent();
        for (int j = 0; j < s.output.size(); ++j) {
            const QString text = QString::number(s.output[j]);
            if (x + fm.horizontalAdvance(text) > to.output.right()) {
                x = to.output.left() + label;
                y += fm.height();
            }
            p.setPen(j >= s.output.size() - fresh ? kFocus : kText);
            p.drawText(QPointF(x, y), text);
            x += fm.horizontalAdvance(text) + space;
        }
    }
}
