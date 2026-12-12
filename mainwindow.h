#pragma once
#include "trees/tree.h"

#include <QHash>
#include <QMainWindow>

class CodeDrawer;
class TreeView;
class QCheckBox;
class QComboBox;
class QStackedWidget;
class RaceView;
class QLabel;
class QPushButton;
class QSlider;
class QSpinBox;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private:
    TreeView *treeView = nullptr;
    CodeDrawer *codeDrawer = nullptr;

    QComboBox *shapeCombo = nullptr;
    QComboBox *countCombo = nullptr;
    QCheckBox *animateBuild = nullptr;
    QPushButton *extractButton = nullptr;
    QPushButton *playButton = nullptr;
    QPushButton *pauseButton = nullptr;
    QSlider *speedSlider = nullptr;
    QSpinBox *keySpin = nullptr;
    QLabel *comparisonsLabel = nullptr;
    QLabel *restructuresLabel = nullptr;
    QLabel *heightLabel = nullptr;
    QLabel *keysLabel = nullptr;
    QWidget *legendNode = nullptr;       // plain node: every tree but red-black
    QWidget *legendRedBlack = nullptr;   // red and black nodes

    QStackedWidget *pages = nullptr;
    RaceView *raceView = nullptr;
    RaceView *compareView = nullptr;
    RaceView *activeRace = nullptr;   // nullptr in the single view
    QPushButton *raceButton = nullptr;
    QPushButton *compareButton = nullptr;
    QPushButton *clearButton = nullptr;
    QWidget *operationsBox = nullptr;
    QWidget *traversalsBox = nullptr;
    QWidget *singleStats = nullptr;   // the stats row of the single view
    QWidget *raceOptions = nullptr;   // workload and ranking, in races

    QHash<QPushButton *, QString> treeButtons;   // button -> tree key
    QPushButton *selectedButton = nullptr;

    QWidget *createSidebar();
    QWidget *createOperations(QWidget *parent);
    QWidget *createTraversals(QWidget *parent);
    QWidget *createToolbar();
    QWidget *createStatsRow();
    QWidget *createLegend(QWidget *parent);
    void selectTree(QPushButton *button);
    void updateForTree();
    void updateButtons();
    void setRaceMode(RaceView *race);
    void build();
    void runOperation(Operation op, int key);
    void insertRandomKey();
    void onSpeedChanged(int value);
};
