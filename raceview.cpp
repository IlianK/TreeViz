#include "raceview.h"
#include "treeview.h"
#include "trees/treeregistry.h"

#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <climits>

namespace {
const char *kBadgeStyle = "padding: 2px 10px; border-radius: 9px; font-weight: bold; color: white; background: %1;";
const char *kSmallBadgeStyle = "padding: 1px 6px; border-radius: 8px; font-weight: bold; color: white; background: %1;";
const char *kWinColor = "#2f9e5b";
const char *kLoseColor = "#5a6070";
const char *kDoneColor = "#4e6ef2";
constexpr int kGridColumns = 3;

// Label that shrinks with "…" instead of pushing its neighbours
class ElidedLabel : public QLabel
{
public:
    using QLabel::QLabel;
    QSize minimumSizeHint() const override { return QSize(0, QLabel::minimumSizeHint().height()); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setPen(palette().color(QPalette::WindowText));
        p.drawText(rect(), Qt::AlignLeft | Qt::AlignVCenter,
                   fontMetrics().elidedText(text(), Qt::ElideRight, width()));
    }
};

// "+0.3%", "+56%": one decimal only where it matters
QString percentMore(double value, double best)
{
    const double more = 100.0 * (value - best) / best;
    return QString("+%1%").arg(more, 0, 'f', more < 10.0 ? 1 : 0);
}

// "A, B and C"
QString joinNames(const QStringList &names)
{
    if (names.size() < 2) return names.join(QString());
    return QStringList(names.mid(0, names.size() - 1)).join(", ") + " and " + names.last();
}
}

// Live bars, one per tree, for the measure that decides the race
class ScoreBoard : public QWidget
{
public:
    struct Row {
        QString name;
        int value = 0;
        bool winner = false;
    };
    QString title;
    QVector<Row> rows;

    using QWidget::QWidget;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), Palette::kBackground);
        const QFontMetricsF fm(font());
        QFont bold = font();
        bold.setBold(true);
        p.setFont(bold);
        p.setPen(Palette::kText);
        const double pad = 12;
        p.drawText(QPointF(pad, pad + fm.ascent()), title);

        int top = 0;
        for (const Row &r : rows)
            top = qMax(top, r.value);
        const double rowHeight = qMin(46.0, (height() - 2 * pad - fm.height() - 8) / qMax(1, int(rows.size())));
        const double barWidth = width() - 2 * pad;
        double y = pad + fm.height() + 8;
        for (const Row &r : rows) {
            p.setFont(font());
            p.setPen(Palette::kDim);
            p.drawText(QPointF(pad, y + fm.ascent()), r.name);
            p.setPen(Palette::kText);
            const QString value = QLocale().toString(r.value);
            p.drawText(QPointF(pad + barWidth - fm.horizontalAdvance(value), y + fm.ascent()), value);
            const double barY = y + fm.height() + 2;
            const double barHeight = qMax(4.0, rowHeight - fm.height() - 10);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(48, 52, 64));
            p.drawRoundedRect(QRectF(pad, barY, barWidth, barHeight), 3, 3);
            if (top > 0 && r.value > 0) {
                p.setBrush(r.winner ? Palette::kFound : Palette::kPath);
                p.drawRoundedRect(QRectF(pad, barY, barWidth * r.value / top, barHeight), 3, 3);
            }
            y += rowHeight;
        }
    }
};

RaceView::RaceView(Mode raceMode, QWidget *parent)
    : QWidget(parent)
    , mode(raceMode)
{
    clock = new QTimer(this);
    clock->setTimerType(Qt::PreciseTimer);
    clock->setInterval(16);
    connect(clock, &QTimer::timeout, this, &RaceView::onClockTick);

    if (mode == Mode::Duel) {
        lanes.resize(2);
        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(12);
        layout->addWidget(createLane(0, "BST"), 1);
        layout->addWidget(createLane(1, "AVL"), 1);
    } else {
        const QStringList all = TreeRegistry::keys();
        lanes.resize(all.size());
        auto *layout = new QGridLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setHorizontalSpacing(12);
        layout->setVerticalSpacing(8);
        for (int i = 0; i < all.size(); ++i)
            layout->addWidget(createLane(i, all[i]), i / kGridColumns, i % kGridColumns);
        board = new ScoreBoard(this);
        board->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        layout->addWidget(board, all.size() / kGridColumns, all.size() % kGridColumns);
        for (int c = 0; c < kGridColumns; ++c)
            layout->setColumnStretch(c, 1);
        for (int r = 0; r < layout->rowCount(); ++r)
            layout->setRowStretch(r, 1);
    }
    updateBoard();
}

QWidget *RaceView::createLane(int index, const QString &key)
{
    Lane &lane = lanes[index];
    auto *box = new QWidget(this);
    box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);   // equal cells
    auto *v = new QVBoxLayout(box);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(mode == Mode::Grid ? 2 : 4);

    auto *header = new QHBoxLayout;
    header->setSpacing(8);
    if (mode == Mode::Duel) {
        lane.combo = new QComboBox(box);
        for (const QString &k : TreeRegistry::keys())
            lane.combo->addItem(TreeRegistry::displayName(k), k);
        lane.combo->setCurrentIndex(lane.combo->findData(key));
        header->addWidget(lane.combo);
    } else {
        lane.name = new ElidedLabel(TreeRegistry::displayName(key), box);
        lane.name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        QFont f = lane.name->font();
        f.setBold(true);
        lane.name->setFont(f);
        header->addWidget(lane.name, 1);
    }
    header->addStretch();
    lane.badge = new QLabel(box);
    lane.badge->hide();
    header->addWidget(lane.badge);
    v->addLayout(header);

    lane.stats = new ElidedLabel(box);
    lane.stats->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    if (mode == Mode::Grid) {
        QFont f = lane.stats->font();
        f.setPointSizeF(f.pointSizeF() * 0.9);
        lane.stats->setFont(f);
        lane.stats->setStyleSheet("color: #a0a6b4;");
    }
    v->addWidget(lane.stats);

    lane.view = new TreeView(box);
    lane.view->setLaneMode();
    lane.view->setMinimumSize(100, 80);
    lane.view->chooseTree(key);
    v->addWidget(lane.view, 1);

    connect(lane.view, &TreeView::statsChanged, this, [this, index](int comparisons, int, int height, int) {
        Lane &l = lanes[index];
        l.comparisons = comparisons;
        l.height = qMax(l.height, height);
        updateStats(index);
        updateBoard();
    });
    connect(lane.view, &TreeView::finished, this, [this, index] { onLaneFinished(index); });
    connect(lane.view, &TreeView::runningChanged, this, [this] { emit runningChanged(isRunning()); });
    if (lane.combo) {
        connect(lane.combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, index] {
            lanes[index].view->chooseTree(lanes[index].combo->currentData().toString());
            restart();   // a fair race needs both lanes to start together
        });
    }
    return box;
}

QVector<QPair<Operation, int>> RaceView::operations() const
{
    QVector<QPair<Operation, int>> ops;
    for (int k : keys)
        ops << qMakePair(Operation::Insert, k);
    if (workload == Workload::InsertSearch)
        for (int k : keys)
            ops << qMakePair(Operation::Search, k);
    if (workload == Workload::InsertRemove)
        for (int k : keys)
            ops << qMakePair(Operation::Remove, k);
    return ops;
}

void RaceView::updateStats(int index)
{
    const Lane &l = lanes[index];
    const QLocale loc;
    const QString text = QString::fromUtf8("%1 comparisons · height %2").arg(loc.toString(l.comparisons)).arg(l.height);
    l.stats->setText(mode == Mode::Duel ? QString("Comparisons: %1     Greatest height: %2")
                                              .arg(loc.toString(l.comparisons)).arg(l.height)
                                        : text);
}

void RaceView::updateBoard()
{
    if (!board) return;
    board->title = metric == Metric::Comparisons ? "Comparisons so far" : "Greatest height so far";
    board->rows.clear();
    const bool done = allFinished() && !keys.isEmpty();
    int best = INT_MAX;
    for (const Lane &l : lanes)
        best = qMin(best, metricValue(l));
    for (const Lane &l : lanes)
        board->rows << ScoreBoard::Row{laneName(l), metricValue(l), done && metricValue(l) == best};
    board->update();
}

void RaceView::setKeys(const QVector<int> &newKeys)
{
    keys = newKeys;
    restart();
}

void RaceView::setWorkload(Workload w)
{
    workload = w;
    restart();
}

void RaceView::setMetric(Metric m)
{
    metric = m;
    updateBoard();
    if (allFinished() && !keys.isEmpty())
        announceResult();   // re-rank the finished race
}

void RaceView::play()
{
    if (keys.isEmpty()) return;
    if (allFinished())
        restart();   // replay the same race
    for (Lane &l : lanes)
        if (!l.finished)
            l.view->play();
    carry = 1.0;   // the first step shows right away
    frameClock.start();
    clock->start();
}

void RaceView::pause()
{
    clock->stop();
    for (Lane &l : lanes)
        l.view->pause();
}

void RaceView::onClockTick()
{
    carry += stepsPerSecond * qMin<qint64>(frameClock.restart(), 100) / 1000.0;
    const int steps = int(carry);
    carry -= steps;
    bool anyRunning = false;
    for (Lane &l : lanes) {
        if (!l.view->isRunning()) continue;
        if (steps > 0) l.view->advance(steps);
        anyRunning = true;
    }
    if (!anyRunning)
        clock->stop();
}

// One step for every lane, so stepping stays fair
void RaceView::stepOnce()
{
    clock->stop();
    for (Lane &l : lanes)
        if (!l.finished)
            l.view->stepOnce();
}

void RaceView::restart()
{
    clock->stop();
    const auto ops = operations();
    for (int i = 0; i < lanes.size(); ++i) {
        Lane &l = lanes[i];
        l.finished = false;
        l.comparisons = 0;
        l.height = 0;
        l.badge->hide();
        l.view->load(ops);
        updateStats(i);
    }
    updateBoard();
}

void RaceView::setStepsPerSecond(double sps)
{
    stepsPerSecond = qMax(1.0, sps);
    for (Lane &l : lanes)
        l.view->setStepsPerSecond(sps);
}

bool RaceView::isRunning() const
{
    for (const Lane &l : lanes)
        if (l.view->isRunning())
            return true;
    return false;
}

QString RaceView::title() const
{
    if (mode == Mode::Grid)
        return QString("all %1 trees").arg(lanes.size());
    return laneName(lanes[0]) + " vs " + laneName(lanes[1]);
}

QString RaceView::laneName(const Lane &lane) const
{
    return lane.combo ? lane.combo->currentText() : lane.name->text();
}

int RaceView::metricValue(const Lane &l) const
{
    return metric == Metric::Comparisons ? l.comparisons : l.height;
}

QString RaceView::metricText(int value) const
{
    return metric == Metric::Comparisons ? QLocale().toString(value) + (value == 1 ? " comparison" : " comparisons")
                                         : QString("height %1").arg(value);
}

bool RaceView::allFinished() const
{
    for (const Lane &l : lanes)
        if (!l.finished)
            return false;
    return true;
}

void RaceView::setBadge(Lane &lane, const QString &text, const char *color)
{
    // Style first, so the size fits the text
    lane.badge->setStyleSheet(QString(mode == Mode::Grid ? kSmallBadgeStyle : kBadgeStyle).arg(color));
    lane.badge->setMinimumWidth(0);
    lane.badge->setMaximumWidth(QWIDGETSIZE_MAX);
    lane.badge->setText(text);
    lane.badge->setFixedWidth(lane.badge->sizeHint().width());
    lane.badge->show();
}

void RaceView::onLaneFinished(int index)
{
    Lane &lane = lanes[index];
    lane.finished = true;
    setBadge(lane, mode == Mode::Grid ? QString::fromUtf8("✓") : QString("Finished"), kDoneColor);
    if (allFinished())
        announceResult();
}

// Rank the lanes, lower is better (equal values share a rank)
void RaceView::announceResult()
{
    QVector<Lane *> ranked;
    for (Lane &l : lanes)
        ranked << &l;
    std::stable_sort(ranked.begin(), ranked.end(),
                     [this](const Lane *a, const Lane *b) { return metricValue(*a) < metricValue(*b); });

    const int best = metricValue(*ranked.first());
    const int worst = metricValue(*ranked.last());
    QStringList winnerNames, lastNames;
    for (const Lane *l : ranked) {
        if (metricValue(*l) == best) winnerNames << laneName(*l);
        if (metricValue(*l) == worst) lastNames << laneName(*l);
    }
    const bool allTie = winnerNames.size() == ranked.size();

    for (Lane *l : ranked) {
        const int value = metricValue(*l);
        const int rank = 1 + int(std::count_if(ranked.cbegin(), ranked.cend(),
                                               [&](const Lane *o) { return metricValue(*o) < value; }));
        const QString behind = best > 0 ? percentMore(value, best) : "+" + QLocale().toString(value);
        if (mode == Mode::Grid)
            setBadge(*l, rank == 1 ? QString("#1") : QString("#%1 %2").arg(rank).arg(behind),
                     rank == 1 ? kWinColor : kLoseColor);
        else if (rank == 1)
            setBadge(*l, allTie ? QString("Tie") : QString("Winner"), kWinColor);
        else
            setBadge(*l, behind + (metric == Metric::Comparisons ? " comparisons" : " height"), kLoseColor);
    }
    updateBoard();

    const QString lead = winnerNames.size() > 1 ? "Tie: " + joinNames(winnerNames) : winnerNames.first() + " wins";
    if (allTie) {
        emit raceFinished(QString("Tie: all with %1").arg(metricText(best)));
    } else if (mode == Mode::Grid) {
        emit raceFinished(QString("%1 with %2; %3 %4 last with %5")
                              .arg(lead, metricText(best), joinNames(lastNames), lastNames.size() > 1 ? "are" : "is",
                                   metricText(worst)));
    } else {
        QStringList parts;
        for (const Lane *l : ranked)
            parts << QString("%1: %2").arg(laneName(*l), metricText(metricValue(*l)));
        emit raceFinished(QString::fromUtf8("%1 — %2").arg(lead, parts.join(", ")));
    }
}
