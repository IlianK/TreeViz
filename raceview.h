#pragma once
#include "trees/tree.h"

#include <QElapsedTimer>
#include <QVector>
#include <QWidget>

class QComboBox;
class QLabel;
class QTimer;
class TreeView;
class ScoreBoard;

// Trees racing through the same operations. One clock gives every lane the
// same number of steps per frame; the ranking compares their work.
class RaceView : public QWidget
{
    Q_OBJECT
public:
    enum class Mode {
        Duel,   // two lanes, each with a tree picker
        Grid    // every tree, plus a live scoreboard
    };

    // What decides the ranking; lower is better
    enum class Metric { Comparisons, Height };

    // What every lane does with the keys
    enum class Workload { Insert, InsertSearch, InsertRemove };

    explicit RaceView(Mode mode, QWidget *parent = nullptr);

    void setKeys(const QVector<int> &keys);   // in insertion order; restarts the race
    void setWorkload(Workload w);
    void setMetric(Metric m);
    void play();
    void pause();
    void stepOnce();
    void restart();
    void setStepsPerSecond(double sps);

    bool isRunning() const;
    bool isFinished() const { return allFinished(); }
    bool isEmpty() const { return keys.isEmpty(); }
    QString title() const;   // e.g. "Binary Search Tree vs AVL Tree"

signals:
    void runningChanged(bool running);
    void raceFinished(const QString &summary);

private:
    struct Lane {
        QComboBox *combo = nullptr;   // Duel only
        QLabel *name = nullptr;       // Grid only
        QLabel *stats = nullptr;
        QLabel *badge = nullptr;
        TreeView *view = nullptr;
        int comparisons = 0;
        int height = 0;   // the greatest reached so far
        bool finished = false;
    };
    Mode mode;
    Metric metric = Metric::Comparisons;
    Workload workload = Workload::Insert;
    QVector<int> keys;
    QVector<Lane> lanes;
    ScoreBoard *board = nullptr;   // Grid only

    QTimer *clock = nullptr;
    QElapsedTimer frameClock;
    double stepsPerSecond = 40.0;
    double carry = 0.0;   // fraction of a step left from the last frame
    void onClockTick();

    QWidget *createLane(int index, const QString &key);
    QVector<QPair<Operation, int>> operations() const;
    QString laneName(const Lane &lane) const;
    int metricValue(const Lane &lane) const;
    QString metricText(int value) const;
    void updateStats(int index);
    void updateBoard();
    void onLaneFinished(int index);
    void announceResult();
    void setBadge(Lane &lane, const QString &text, const char *color);
    bool allFinished() const;
};
