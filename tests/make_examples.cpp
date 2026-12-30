#include "core/examples.h"
#include <QDir>
#include <QFile>
using namespace turnings;
int main(int argc, char **argv) {
    if (argc < 2) return 2;
    const QDir dir(QString::fromLocal8Bit(argv[1]));
    dir.mkpath(QStringLiteral("."));
    int n = 0;
    for (const Example &e : examples()) {
        QFile f(dir.filePath(QStringLiteral("%1-%2.turnings").arg(++n).arg(QLatin1String(e.key))));
        if (!f.open(QIODevice::WriteOnly) || f.write(toJson(e.make())) < 0) return 1;
    }
    return 0;
}
