#pragma once
#include "tree.h"

#include <QString>
#include <QStringList>
#include <memory>

namespace TreeRegistry {

QStringList keys();   // sidebar order
std::unique_ptr<Tree> create(const QString &key);   // nullptr for an unknown key
QString displayName(const QString &key);   // e.g. "AVL Tree" for "AVL"

}
