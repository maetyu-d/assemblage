// Measures how smoothly the window draws while a piece runs silently: frames PIECE [seconds]
// Prints how many times a second the floor was painted, how even the gaps were, and what each painting cost.
#include "ui/window.h"
#include <QApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QTimer>
#include <QScreen>
#include <QtTest>
#include <algorithm>
using namespace turnings;
struct Watch : QObject {
    QElapsedTimer clock;
    QList<double> at;
    bool eventFilter(QObject *, QEvent *e) override { if (e->type() == QEvent::Paint) at << double(clock.nsecsElapsed()) / 1e6; return false; }
};
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    if (argc < 2) return 2;
    Window w({QStringLiteral(DEFS_DIR)});
    w.setSimulate(true);
    w.resize(1280, 800);
    w.show();
    const QString piece = QString::fromLocal8Bit(argv[1]);                 // a .turnings file, or the key of a piece
    if (!piece.endsWith(QStringLiteral(".turnings"))) w.openExample(piece);
    else if (!w.openFile(piece)) return 1;
    QTest::qWait(500);
    w.play();
    if (!QTest::qWaitFor([&] { return w.running(); }, 3000)) return 1;
    QTest::qWait(500);
    Watch watch;
    watch.clock.start();
    w.canvas->installEventFilter(&watch);
    QEventLoop loop;                                // not qWait, which sleeps between looks and so spoils the timing
    QTimer::singleShot(int(1000 * (argc > 2 ? atof(argv[2]) : 4)), &loop, &QEventLoop::quit);
    loop.exec();
    if (argc > 3) w.grab().save(QString::fromLocal8Bit(argv[3]));               // as it looks while it plays
    w.canvas->removeEventFilter(&watch);
    QList<double> gaps;
    for (int i = 1; i < watch.at.size(); ++i) gaps << watch.at[i] - watch.at[i - 1];
    std::sort(gaps.begin(), gaps.end());
    if (gaps.size() < 10) { printf("hardly drawn at all\n"); return 1; }
    QImage image(w.canvas->size() * 2, QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(2);
    QElapsedTimer t;
    t.start();
    for (int i = 0; i < 100; ++i) w.canvas->render(&image);
    const double cost = double(t.nsecsElapsed()) / 1e8;
    printf("%s: display %.0f Hz, drawn %.1f times a second, gaps median %.1f ms, 95%% under %.1f ms, longest %.1f ms, one drawing %.2f ms\n", argv[1], w.screen()->refreshRate(),
           1000.0 * double(gaps.size()) / (watch.at.last() - watch.at.first()), gaps[gaps.size() / 2], gaps[gaps.size() * 95 / 100], gaps.last(), cost);
    w.stop();
    w.canvas->setSaved();
    return 0;
}
