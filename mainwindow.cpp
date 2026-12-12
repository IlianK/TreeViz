#include "mainwindow.h"
#include "codedrawer.h"
#include "inputs.h"
#include "raceview.h"
#include "treeview.h"
#include "trees/treeregistry.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QSlider>
#include <QSpinBox>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QtMath>
#include <functional>
#include <tuple>

namespace {
const char *kSelectedStyle = "background-color: #4e6ef2; color: white; font-weight: bold;";
const int kCounts[] = {7, 15, 31, 63};
constexpr int kDefaultCount = 1;   // 15 keys

// Spin box that runs an action when Return is pressed in it
class KeySpinBox : public QSpinBox
{
public:
    using QSpinBox::QSpinBox;
    std::function<void()> onReturn;

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        QSpinBox::keyPressEvent(event);
        if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) && onReturn) onReturn();
    }
};

// "a Red-Black Tree", "an AVL Tree"
QString withArticle(const QString &name)
{
    return (QString("AEIOU").contains(name[0]) ? "an " : "a ") + name;
}

QPushButton *toolButton(const QString &text, const QString &icon, QWidget *parent)
{
    auto *b = new QPushButton(QIcon(":/icons/icons/" + icon), text, parent);
    b->setIconSize(QSize(25, 25));
    b->setMinimumSize(90, 36);
    b->setMaximumHeight(36);
    return b;
}

QLabel *groupLabel(const QString &text, QWidget *parent)
{
    auto *l = new QLabel(text, parent);
    QFont f = l->font();
    f.setBold(true);
    l->setFont(f);
    l->setAlignment(Qt::AlignCenter);
    return l;
}

// A small circle, optionally with a ring around it, as drawn in the tree
QPixmap swatch(const QColor &fill, const QColor &ring = Qt::transparent)
{
    QPixmap pm(14, 14);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    if (ring != Qt::transparent) {
        p.setBrush(ring);
        p.drawEllipse(QRectF(0.5, 0.5, 13, 13));
    }
    p.setBrush(fill);
    p.drawEllipse(ring != Qt::transparent ? QRectF(3, 3, 8, 8) : QRectF(1.5, 1.5, 11, 11));
    return pm;
}
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("TreeViz");

    auto *central = new QWidget(this);
    auto *columns = new QHBoxLayout(central);
    columns->setContentsMargins(9, 9, 9, 0);
    columns->setSpacing(12);

    // The tree view sits in a host that the pseudocode drawer slides over
    auto *host = new QWidget(central);
    auto *hostLayout = new QVBoxLayout(host);
    hostLayout->setContentsMargins(0, 0, 0, 0);
    treeView = new TreeView(host);
    hostLayout->addWidget(treeView);
    codeDrawer = new CodeDrawer(host);
    treeView->setRightInset(codeDrawer->coveredWidth());

    // The single view, Race and Compare all share the space under the toolbar
    pages = new QStackedWidget(central);
    raceView = new RaceView(RaceView::Mode::Duel, pages);
    compareView = new RaceView(RaceView::Mode::Grid, pages);
    pages->addWidget(host);
    pages->addWidget(raceView);
    pages->addWidget(compareView);

    auto *right = new QVBoxLayout;
    right->setSpacing(6);
    right->addWidget(createToolbar());
    right->addWidget(createStatsRow());
    right->addWidget(pages, 1);
    right->addWidget(createLegend(central));

    columns->addWidget(createSidebar());
    columns->addLayout(right, 1);
    setCentralWidget(central);

    connect(codeDrawer, &CodeDrawer::coveredWidthChanged, treeView, &TreeView::setRightInset);
    connect(treeView, &TreeView::codeChanged, codeDrawer, &CodeDrawer::setCode);
    connect(treeView, &TreeView::codeLineChanged, codeDrawer, &CodeDrawer::setCurrentLine);
    connect(treeView, &TreeView::statsChanged, this, [this](int comparisons, int restructures, int height, int keys) {
        const QLocale loc;
        comparisonsLabel->setText("Comparisons: " + loc.toString(comparisons));
        restructuresLabel->setText(treeView->restructureLabel() + ": " + loc.toString(restructures));
        heightLabel->setText("Height: " + loc.toString(height));
        keysLabel->setText("Keys: " + loc.toString(keys));
    });
    connect(treeView, &TreeView::noteChanged, this, [this](const QString &note) {
        if (treeView->isRunning() || !treeView->isFinished())
            statusBar()->showMessage(note);
    });
    connect(treeView, &TreeView::runningChanged, this, &MainWindow::updateButtons);
    connect(treeView, &TreeView::finished, this, [this](const QString &s) {
        statusBar()->showMessage(s);
        updateButtons();
    });
    for (RaceView *race : {raceView, compareView}) {
        connect(race, &RaceView::runningChanged, this, &MainWindow::updateButtons);
        connect(race, &RaceView::raceFinished, this, [this, race](const QString &s) {
            if (race == activeRace)   // a hidden race re-ranking must not overwrite the message
                statusBar()->showMessage(s);
        });
    }

    onSpeedChanged(speedSlider->value());
    updateForTree();
    build();
    statusBar()->showMessage("Type a key and press Insert, Remove or Search. "
                             "Build makes a new tree from the chosen keys");
    resize(1280, 800);
}

// --- Sidebar --------------------------------------------------------------

QWidget *MainWindow::createSidebar()
{
    auto *content = new QWidget;
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(0, 0, 4, 0);
    v->setSpacing(5);

    auto *title = new QLabel("TreeViz", content);
    QFont f = title->font();
    f.setPointSize(15);
    f.setBold(true);
    title->setFont(f);
    title->setAlignment(Qt::AlignCenter);
    v->addWidget(title);

    v->addWidget(groupLabel("Trees", content));
    const QHash<QString, QString> tips = {
        {"BST", "No balancing: sorted keys turn it into a long list"},
        {"AVL", "Rotates whenever one subtree gets two levels taller than the other"},
        {"RedBlack", "Colors nodes red or black, and recolors or rotates to keep paths similar"},
        {"BTree", "Up to 3 keys per node; full nodes split, so every leaf stays at the same depth"},
        {"Heap", "Every parent is smaller than its children: the minimum is always at the root.\n"
                 "Stored as an array, drawn below the tree"},
    };
    for (const QString &key : TreeRegistry::keys()) {
        auto *b = new QPushButton(TreeRegistry::displayName(key), content);
        b->setToolTip(tips.value(key));
        treeButtons.insert(b, key);
        connect(b, &QPushButton::clicked, this, [this, b] { selectTree(b); });
        v->addWidget(b);
        if (key == treeView->treeKey()) {
            b->setStyleSheet(kSelectedStyle);
            selectedButton = b;
        }
    }

    v->addWidget(groupLabel("Compare", content));
    raceButton = new QPushButton("Race", content);
    raceButton->setToolTip("Two trees side by side, doing the same operations");
    compareButton = new QPushButton("Compare all", content);
    compareButton->setToolTip("Every tree at once, doing the same operations, ranked at the end");
    auto *compareRow = new QHBoxLayout;
    compareRow->setSpacing(5);
    for (QPushButton *b : {raceButton, compareButton}) {
        b->setCheckable(true);
        b->setStyleSheet(QString("QPushButton:checked { %1 }").arg(kSelectedStyle));
        b->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);   // the two share the width
        compareRow->addWidget(b);
    }
    v->addLayout(compareRow);
    connect(raceButton, &QPushButton::toggled, this, [this](bool on) {
        setRaceMode(on ? raceView : (activeRace == raceView ? nullptr : activeRace));
    });
    connect(compareButton, &QPushButton::toggled, this, [this](bool on) {
        setRaceMode(on ? compareView : (activeRace == compareView ? nullptr : activeRace));
    });

    v->addSpacing(6);
    operationsBox = createOperations(content);
    v->addWidget(operationsBox);
    v->addSpacing(6);
    traversalsBox = createTraversals(content);
    v->addWidget(traversalsBox);
    v->addStretch();

    auto *scroll = new QScrollArea(this);
    scroll->setWidget(content);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFixedWidth(196);
    return scroll;
}

QWidget *MainWindow::createOperations(QWidget *parent)
{
    auto *box = new QWidget(parent);
    auto *grid = new QGridLayout(box);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(5);
    grid->addWidget(groupLabel("Operations", box), 0, 0, 1, 3);

    auto *spin = new KeySpinBox(box);
    keySpin = spin;
    spin->setRange(1, Inputs::kMaxKey);
    spin->setValue(42);
    spin->setMinimumHeight(30);
    spin->setToolTip("The key to insert, remove or search for. Press Return to insert it.");
    spin->onReturn = [this] { runOperation(Operation::Insert, keySpin->value()); };
    spin->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    grid->addWidget(new QLabel("Key", box), 1, 0);
    grid->addWidget(spin, 1, 1, 1, 2);

    const QVector<QPair<QString, Operation>> ops = {
        {"Insert", Operation::Insert}, {"Remove", Operation::Remove}, {"Search", Operation::Search}};
    for (int i = 0; i < ops.size(); ++i) {
        auto *b = new QPushButton(ops[i].first, box);
        b->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);   // three share the width
        const Operation op = ops[i].second;
        connect(b, &QPushButton::clicked, this, [this, op] { runOperation(op, keySpin->value()); });
        grid->addWidget(b, 2, i);
    }
    auto *random = new QPushButton("Insert a random key", box);
    random->setToolTip("Insert a key that isn't in the tree yet");
    connect(random, &QPushButton::clicked, this, &MainWindow::insertRandomKey);
    grid->addWidget(random, 3, 0, 1, 3);
    extractButton = new QPushButton("Extract the minimum", box);
    extractButton->setToolTip("Heaps only: remove the key at the root, the smallest one");
    connect(extractButton, &QPushButton::clicked, this, [this] { runOperation(Operation::ExtractMin, 0); });
    grid->addWidget(extractButton, 4, 0, 1, 3);
    return box;
}

QWidget *MainWindow::createTraversals(QWidget *parent)
{
    auto *box = new QWidget(parent);
    auto *grid = new QGridLayout(box);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(5);
    grid->addWidget(groupLabel("Traversals", box), 0, 0, 1, 2);
    const QVector<std::tuple<QString, Operation, QString>> traversals = {
        {"In-order", Operation::InOrder, "Left subtree, node, right subtree: a search tree's keys in sorted order"},
        {"Pre-order", Operation::PreOrder, "Node first, then its subtrees: the order to copy a tree in"},
        {"Post-order", Operation::PostOrder, "Subtrees first, then the node: the order to delete a tree in"},
        {"Level-order", Operation::LevelOrder, "Level by level from the root, left to right"},
    };
    for (int i = 0; i < traversals.size(); ++i) {
        const auto &[text, op, tip] = traversals[i];
        auto *b = new QPushButton(text, box);
        b->setToolTip(tip);
        b->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        const Operation traversal = op;
        connect(b, &QPushButton::clicked, this, [this, traversal] { runOperation(traversal, 0); });
        grid->addWidget(b, 1 + i / 2, i % 2);
    }
    return box;
}

QWidget *MainWindow::createLegend(QWidget *parent)
{
    auto *box = new QWidget(parent);
    auto *row = new QHBoxLayout(box);
    row->setContentsMargins(0, 2, 0, 4);
    row->setSpacing(5);

    auto item = [&](QHBoxLayout *layout, QWidget *owner, const QPixmap &icon, const QString &text) {
        auto *l = new QLabel(owner);
        l->setPixmap(icon);
        layout->addWidget(l);
        layout->addWidget(new QLabel(text, owner));
        layout->addSpacing(12);
    };
    // Node colors depend on the tree, so they sit in their own swappable groups
    legendNode = new QWidget(box);
    auto *nodeRow = new QHBoxLayout(legendNode);
    nodeRow->setContentsMargins(0, 0, 0, 0);
    nodeRow->setSpacing(5);
    item(nodeRow, legendNode, swatch(Palette::kNode), "Node");
    legendRedBlack = new QWidget(box);
    auto *rbRow = new QHBoxLayout(legendRedBlack);
    rbRow->setContentsMargins(0, 0, 0, 0);
    rbRow->setSpacing(5);
    item(rbRow, legendRedBlack, swatch(Palette::kRed), "Red node");
    item(rbRow, legendRedBlack, swatch(Palette::kBlack, Palette::kEdge), "Black node");
    row->addWidget(legendNode);
    row->addWidget(legendRedBlack);
    item(row, box, swatch(Palette::kNode, Palette::kPath), "Compared");
    item(row, box, swatch(Palette::kNode, Palette::kFocus), "Current");
    item(row, box, swatch(Palette::kNode, Palette::kFound), "Found");
    row->addStretch();
    legendRedBlack->setVisible(treeView->treeKey() == "RedBlack");
    legendNode->setVisible(treeView->treeKey() != "RedBlack");
    return box;
}

// --- Toolbar and stats ----------------------------------------------------

QWidget *MainWindow::createToolbar()
{
    auto *row = new QWidget(this);
    auto *h = new QHBoxLayout(row);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(6);

    shapeCombo = new QComboBox(row);
    for (const QString &shape : Inputs::shapes())
        shapeCombo->addItem(Inputs::displayName(shape), shape);
    shapeCombo->setMinimumHeight(36);
    shapeCombo->setToolTip("The order in which Build inserts the keys. Sorted keys show why balancing matters.");
    connect(shapeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] { build(); });

    countCombo = new QComboBox(row);
    for (int count : kCounts)
        countCombo->addItem(QString("%1 keys").arg(count), count);
    countCombo->setCurrentIndex(kDefaultCount);
    countCombo->setMinimumHeight(36);
    connect(countCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] { build(); });

    auto *buildButton = toolButton("Build", "shuffle-svgrepo-com.svg", row);
    buildButton->setToolTip("Build a new tree from new keys of the chosen order");
    connect(buildButton, &QPushButton::clicked, this, &MainWindow::build);
    animateBuild = new QCheckBox("Animate", row);
    animateBuild->setToolTip("Build step by step, inserting one key after another");

    auto *restart = toolButton("Restart", "restart-svgrepo-com.svg", row);
    restart->setToolTip("Replay the latest operation from its start");
    playButton = toolButton("Play", "play-svgrepo-com.svg", row);
    playButton->setToolTip("Continue the operation; once it has finished, play it again");
    pauseButton = toolButton("Pause", "pause-svgrepo-com.svg", row);
    auto *step = toolButton("Step", "rewind-forward-svgrepo-com.svg", row);
    step->setToolTip("Show the next step of the operation");
    clearButton = toolButton("Clear", "eraser.svg", row);
    clearButton->setToolTip("Remove every node");

    connect(restart, &QPushButton::clicked, this, [this] {
        if (activeRace) {
            activeRace->restart();
            statusBar()->showMessage("Race reset: press Play to start");
            updateButtons();
            return;
        }
        treeView->restart();
    });
    connect(playButton, &QPushButton::clicked, this, [this] {
        if (activeRace) {
            activeRace->play();
            statusBar()->showMessage(QString("Race: %1…").arg(activeRace->title()));
            return;
        }
        treeView->play();
    });
    connect(pauseButton, &QPushButton::clicked, this, [this] {
        if (activeRace) {
            activeRace->pause();
            statusBar()->showMessage("Paused");
            return;
        }
        treeView->pause();
        statusBar()->showMessage("Paused: " + statusBar()->currentMessage());
    });
    connect(step, &QPushButton::clicked, this, [this] {
        if (activeRace) {
            activeRace->stepOnce();
            if (!activeRace->isFinished())
                statusBar()->showMessage("Race: one step for every lane (press Play to continue)");
            return;
        }
        treeView->stepOnce();
    });
    connect(clearButton, &QPushButton::clicked, this, [this] {
        treeView->clear();
        updateButtons();
        statusBar()->showMessage("Empty tree: insert keys one by one");
    });

    h->addWidget(shapeCombo);
    h->addWidget(countCombo);
    h->addWidget(buildButton);
    h->addWidget(animateBuild);
    for (QPushButton *b : {restart, playButton, pauseButton, step, clearButton})
        h->addWidget(b);
    h->addStretch();
    return row;
}

QWidget *MainWindow::createStatsRow()
{
    auto *row = new QWidget(this);
    auto *h = new QHBoxLayout(row);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(10);

    h->addWidget(new QLabel("Speed", row));
    speedSlider = new QSlider(Qt::Horizontal, row);
    speedSlider->setRange(0, 100);
    speedSlider->setValue(45);
    speedSlider->setFixedWidth(180);
    connect(speedSlider, &QSlider::valueChanged, this, &MainWindow::onSpeedChanged);
    h->addWidget(speedSlider);
    h->addSpacing(24);

    singleStats = new QWidget(row);
    auto *stats = new QHBoxLayout(singleStats);
    stats->setContentsMargins(0, 0, 0, 0);
    stats->setSpacing(10);
    comparisonsLabel = new QLabel(singleStats);
    comparisonsLabel->setToolTip("Key comparisons made by the current operation, or by the whole animated build");
    restructuresLabel = new QLabel(singleStats);
    heightLabel = new QLabel(singleStats);
    heightLabel->setToolTip("Levels from the root to the deepest node");
    keysLabel = new QLabel(singleStats);
    for (QLabel *l : {comparisonsLabel, restructuresLabel, heightLabel, keysLabel}) {
        stats->addWidget(l);
        stats->addSpacing(14);
    }
    h->addWidget(singleStats);

    // Races: what every lane does, and what decides the ranking
    raceOptions = new QWidget(row);
    auto *pick = new QHBoxLayout(raceOptions);
    pick->setContentsMargins(0, 0, 0, 0);
    pick->setSpacing(8);
    auto *workload = new QComboBox(raceOptions);
    workload->addItem("Insert the keys", int(RaceView::Workload::Insert));
    workload->addItem("Insert, then search each", int(RaceView::Workload::InsertSearch));
    workload->addItem("Insert, then remove each", int(RaceView::Workload::InsertRemove));
    workload->setToolTip("What every tree does with the keys on screen, in the order they were inserted");
    connect(workload, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, workload] {
        const auto w = RaceView::Workload(workload->currentData().toInt());
        raceView->setWorkload(w);
        compareView->setWorkload(w);
        updateButtons();
    });
    auto *metric = new QComboBox(raceOptions);
    metric->addItem("Comparisons", int(RaceView::Metric::Comparisons));
    metric->addItem("Height", int(RaceView::Metric::Height));
    metric->setToolTip("What decides the ranking, lower is better: all key comparisons, or the greatest\n"
                       "height reached. Changing it re-ranks a finished race.");
    connect(metric, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, metric] {
        const auto m = RaceView::Metric(metric->currentData().toInt());
        raceView->setMetric(m);
        compareView->setMetric(m);
    });
    pick->addWidget(new QLabel("Workload", raceOptions));
    pick->addWidget(workload);
    pick->addSpacing(14);
    pick->addWidget(new QLabel("Winner by", raceOptions));
    pick->addWidget(metric);
    raceOptions->hide();
    h->addWidget(raceOptions);
    h->addStretch();
    return row;
}

// --- Actions --------------------------------------------------------------

void MainWindow::selectTree(QPushButton *button)
{
    if (selectedButton) selectedButton->setStyleSheet("");
    button->setStyleSheet(kSelectedStyle);
    selectedButton = button;
    const QString key = treeButtons.value(button);
    treeView->chooseTree(key);
    updateForTree();
    updateButtons();
    statusBar()->showMessage(QString("The same keys in %1: height %2")
                                 .arg(withArticle(TreeRegistry::displayName(key))).arg(treeView->tree().height()));
}

// Controls and labels that depend on the kind of tree
void MainWindow::updateForTree()
{
    const QString key = treeView->treeKey();
    legendRedBlack->setVisible(key == "RedBlack");
    legendNode->setVisible(key != "RedBlack");
    extractButton->setEnabled(treeView->supports(Operation::ExtractMin));
    const QHash<QString, QString> restructureTips = {
        {"Rotations", "Rotations made by the current operation to rebalance the tree"},
        {"Swaps", "Swaps of a key with its parent or child, to restore heap order"},
        {"Splits & merges", "Nodes split when full, or fixed by borrowing and merging when empty"},
    };
    restructuresLabel->setToolTip(restructureTips.value(treeView->restructureLabel()));
}

void MainWindow::build()
{
    const QString shape = shapeCombo->currentData().toString();
    const int count = countCombo->currentData().toInt();
    const bool animate = animateBuild->isChecked();
    treeView->build(Inputs::make(shape, count, QRandomGenerator::global()->generate()), animate && !activeRace);
    raceView->setKeys(treeView->keysInOrder());
    compareView->setKeys(treeView->keysInOrder());
    updateButtons();
    if (activeRace) {
        statusBar()->showMessage(QString("New race: %1 %2. Press Play").arg(count).arg(Inputs::displayName(shape).toLower()));
        return;
    }
    if (animate) return;   // the status bar follows the inserts
    statusBar()->showMessage(QString("Built %1 from %2 %3: height %4")
                                 .arg(withArticle(TreeRegistry::displayName(treeView->treeKey())))
                                 .arg(count)
                                 .arg(Inputs::displayName(shape).toLower())
                                 .arg(treeView->tree().height()));
}

void MainWindow::runOperation(Operation op, int key)
{
    treeView->run(op, key);
}

void MainWindow::insertRandomKey()
{
    QVector<int> missing;
    const TreeState &t = treeView->tree();
    QVector<bool> used(Inputs::kMaxKey + 1, false);
    for (int k : t.sortedKeys())
        used[k] = true;
    for (int k = 1; k <= Inputs::kMaxKey; ++k)
        if (!used[k]) missing << k;
    if (missing.isEmpty()) {
        statusBar()->showMessage("Every key from 1 to 99 is already in the tree");
        return;
    }
    const int key = missing[QRandomGenerator::global()->bounded(int(missing.size()))];
    keySpin->setValue(key);
    runOperation(Operation::Insert, key);
}

// 0.5 to 60 steps per second, exponential so both ends are usable; races run 10 times faster
void MainWindow::onSpeedChanged(int value)
{
    const double sps = 0.5 * qPow(120.0, value / 100.0);
    treeView->setStepsPerSecond(sps);
    raceView->setStepsPerSecond(10 * sps);
    compareView->setStepsPerSecond(10 * sps);
    speedSlider->setToolTip(QString("Animation speed: %1 steps/s (races: %2)")
                                .arg(sps, 0, 'f', sps < 10 ? 1 : 0).arg(10 * sps, 0, 'f', 0));
}

void MainWindow::updateButtons()
{
    const bool running = activeRace ? activeRace->isRunning() : treeView->isRunning();
    const bool canPlay = activeRace ? !activeRace->isEmpty() : treeView->hasSteps();
    playButton->setEnabled(!running && canPlay);
    pauseButton->setEnabled(running);
}

void MainWindow::setRaceMode(RaceView *race)
{
    treeView->pause();
    raceView->pause();
    compareView->pause();
    activeRace = race;
    const bool on = race != nullptr;

    // Only one of Race / Compare all can be active
    const QSignalBlocker b1(raceButton), b2(compareButton);
    raceButton->setChecked(race == raceView);
    compareButton->setChecked(race == compareView);

    // The race uses the keys on screen, in the order they were inserted
    if (on) {
        const QVector<int> keys = treeView->keysInOrder();
        raceView->setKeys(keys);
        compareView->setKeys(keys);
    }
    pages->setCurrentIndex(race == raceView ? 1 : race == compareView ? 2 : 0);

    // Lanes pick their own trees and only replay the workload
    for (QPushButton *b : treeButtons.keys())
        b->setEnabled(!on);
    operationsBox->setEnabled(!on);
    traversalsBox->setEnabled(!on);
    animateBuild->setEnabled(!on);
    clearButton->setEnabled(!on);
    singleStats->setVisible(!on);
    raceOptions->setVisible(on);
    legendNode->setVisible(on || treeView->treeKey() != "RedBlack");
    legendRedBlack->setVisible(on || treeView->treeKey() == "RedBlack");
    updateButtons();

    if (on && race->isEmpty())
        statusBar()->showMessage("The tree is empty: press Build to get keys for the race");
    else if (race == raceView)
        statusBar()->showMessage("Race: pick a tree per lane and press Play");
    else if (race == compareView)
        statusBar()->showMessage("Compare all: press Play to race every tree through the same operations");
    else
        statusBar()->clearMessage();
}
