#pragma once
#include <QDir>
#include <QString>
namespace OCC { namespace FileSystem {
inline QString longWinPath(const QString &inpath) { auto str = QDir::toNativeSeparators(inpath); return (str.length() < 240 || str.startsWith(QStringLiteral(R"(\\?\)"))) ? str : QStringLiteral(R"(\\?\)") + str; }
} }
