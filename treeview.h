#pragma once
#include "trees/tree.h"

#include <QColor>
#include <QElapsedTimer>
#include <QHash>
#include <QPointF>
#include <QWidget>
#include <memory>

class QTimer;

namespace Palette {
const QColor kBackground(30, 32, 40);
const QColor kEdge(96, 104, 128);
const QColor kNode(70, 100, 170);
const QColor kRed(214, 72, 72);
const QColor kBlack(22, 22, 28);
const QColor kPath(96, 178, 255);
const QColor kFocus(250, 205, 80);
const QColor kFound(70, 200, 110);
const QColor kText(235, 238, 245);
const QColor kDim(160, 166, 180);
}

// Draws a tree and plays its recorded steps, sliding every node
// from where it was to where it is now.
class TreeView : public QWidget
{
    Q_OBJECT
public:
    explicit TreeView(QWidget *parent = nullptr);
    ~TreeView() override;

    void chooseTree(const QString &key);   // replays the same history in the new kind of tree
    void build(const QVector<int> &keys, bool animate = false);
    void load(const QVector<QPair<Operation, int>> &ops);   // from an empty tree, to play; totals add up
    void setLaneMode();             // for races: smaller margins, and advance() moves it on
    void advance(int count);        // shows count more steps while running
    void run(Operation op, int key);        // recorded and played right away
    void clear();

    void play();   // once finished, plays the latest operation again
    void pause();
    void stepOnce();
    void restart();   // replay the latest operation
    void setStepsPerSecond(double sps);
    void setRightInset(int px);

    bool isRunning() const { return running; }
    bool isFinished() const { return shown >= steps.size() - 1; }
    bool hasSteps() const { return !steps.isEmpty(); }   // something Play can show
    QString treeKey() const { return key; }
    QVector<int> keysInOrder() const;   // the keys on screen, in the order they were inserted
    QString restructureLabel() const { return model->restructureLabel(); }
    bool supports(Operation op) const { return model->supports(op); }
    QStringList pseudocode() const;
    const TreeState &tree() const;   // the tree on screen

signals:
    void codeChanged(const QString &title, const QStringList &lines);
    void codeLineChanged(int line);
    void statsChanged(int comparisons, int restructures, int height, int keys);
    void noteChanged(const QString &note);
    void runningChanged(bool running);
    void finished(const QString &summary);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    // Where everything is drawn. Items: nodes by id, B-tree keys at kKeyItem + key,
    // heap array cells at kCellItem + node id.
    struct Scene {
        QHash<int, QPointF> at;
        QHash<int, double> half;   // B-tree boxes: half their width
        double r = 0;              // node radius, or half a box's height
        double unit = 0;           // B-trees: width of one key
        double cell = 0;           // heap array cell size
        QRectF output;             // where a traversal's output goes
    };

    QString key = "AVL";
    std::unique_ptr<Tree> model;
    QVector<QPair<Operation, int>> history;   // every change since the last build, to replay
    QVector<int> builtKeys;
    bool building = false;   // the steps on screen are an animated build

    QVector<Step> steps;   // recorded, played in order
    int shown = -1;        // index of the step on screen, -1 = none recorded
    int opStart = 0;       // first step of the latest operation
    Step idle;             // what to draw when no step is shown

    QTimer *timer = nullptr;
    QElapsedTimer frameClock;
    bool running = false;
    double stepsPerSecond = 4.0;
    double stepBudget = 0.0;
    int rightInset = 0;
    int margin = 24;
    bool laneMode = false;

    // Animation from the previous step's scene to the current one
    Scene from;
    QHash<int, QColor> fromColor;
    double progress = 1.0;
    QElapsedTimer transitionClock;

    const Step &current() const;
    void show(int index, bool animate);
    void startTransition(const Scene &start);
    void setRunning(bool on);
    void onTick();
    void emitState();
    Scene layout(const Step &s) const;
    Scene drawnScene() const;   // the current scene, mid-slide included
    bool startOf(const TreeState &t, int id, QPointF &start) const;   // for a node new to the scene
    QColor fillOf(const TreeState &t, int id) const;
    int transitionMs() const;
    QString summary() const;
    QString structureName() const;   // "tree" or "heap"
};
