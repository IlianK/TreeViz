#include "inputs.h"

#include <QRandomGenerator>
#include <algorithm>

QStringList Inputs::shapes()
{
    return {"Random", "Ascending", "Descending", "ZigZag"};
}

QString Inputs::displayName(const QString &shape)
{
    if (shape == "Random") return "Random keys";
    if (shape == "Ascending") return "Ascending keys";
    if (shape == "Descending") return "Descending keys";
    if (shape == "ZigZag") return "Zig-zag keys";
    return shape;
}

QVector<int> Inputs::make(const QString &shape, int count, quint32 seed)
{
    QRandomGenerator rng(seed);
    count = qBound(0, count, kMaxKey);

    // A random choice of different keys; the shape only decides their order
    QVector<int> all(kMaxKey);
    for (int i = 0; i < kMaxKey; ++i)
        all[i] = i + 1;
    for (int i = 0; i < count; ++i)
        std::swap(all[i], all[i + rng.bounded(kMaxKey - i)]);
    QVector<int> keys = all.mid(0, count);

    if (shape == "Random") return keys;
    std::sort(keys.begin(), keys.end());
    if (shape == "Descending")
        std::reverse(keys.begin(), keys.end());
    if (shape == "ZigZag") {   // smallest, largest, second smallest, ...
        QVector<int> zigzag;
        for (int lo = 0, hi = keys.size() - 1; lo <= hi; ++lo, --hi) {
            zigzag << keys[lo];
            if (lo != hi) zigzag << keys[hi];
        }
        return zigzag;
    }
    return keys;
}
