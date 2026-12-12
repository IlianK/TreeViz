#pragma once
#include <QString>
#include <QStringList>
#include <QVector>

// Keys to build a tree from, all different and between 1 and kMaxKey
namespace Inputs {

constexpr int kMaxKey = 99;

QStringList shapes();   // "Random", "Ascending", ...
QString displayName(const QString &shape);
QVector<int> make(const QString &shape, int count, quint32 seed);

}
