// Measures how smoothly the window draws while a piece runs silently: frames PIECE [seconds] [OUT.png] [block]
// NEAR=N in the environment comes near its Nth stack first, with the map open.
// FLIP=1 sees everything front on.
// KEEP=1 keeps a copy of the piece twice a second all the while, and tells the longest that it held up the drawing.
// With block, a block is held in the hand all the while, over a totem with 1,800 letters of code.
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
    QTemporaryDir kept;
    const bool keep = qEnvironmentVariableIsSet("KEEP");
    Window w({QStringLiteral(DEFS_DIR), keep ? kept.path() : QString()});
    w.setSimulate(true);
    w.resize(1280, 800);
    if (qEnvironmentVariableIsSet("FULL")) w.showMaximized(); else w.show();
    const QString piece = QString::fromLocal8Bit(argv[1]);                 // a .turnings file, or the key of a piece
    if (!piece.endsWith(QStringLiteral(".turnings"))) w.openExample(piece);
    else if (!w.openFile(piece)) return 1;
    QTest::qWait(500);
    if (qEnvironmentVariableIsSet("FLIP")) w.canvas->faceSelected();             // everything front on, if any of it was not
    if (qEnvironmentVariableIsSet("GALLERY")) w.canvas->setGallery(true);
    PartId longOne = 0;
    if (argc > 4) w.canvas->edit([&](Document &d) {
        QString code;
        for (int i = 0; i < 20; ++i) code += QStringLiteral("(when (zmod clock 4) (play sine :freq (at (list 220 330 440 550) (/ clock 2)) :amp 0.1))\n");
        Part p = makeTotem(code);
        p.id = longOne = d.fresh();
        return d.stand({p}, 500, 0, false) != 0;
    });
    w.play();
    if (!QTest::qWaitFor([&] { return w.running(); }, 3000)) return 1;
    QTest::qWait(500);
    QTimer hand;
    int step = 0;
    if (longOne) {
        w.canvas->select(longOne);
        w.canvas->fit();
        QTest::qWait(300);
        const QPoint at = w.canvas->blockAt(longOne, QStringLiteral("(zmod clock 4)")).toPoint();
        QTest::mousePress(w.canvas, Qt::LeftButton, {}, at);
        QTest::mouseMove(w.canvas, at + QPoint(9, 0));
        QObject::connect(&hand, &QTimer::timeout, w.canvas, [&, at] { ++step; QTest::mouseMove(w.canvas, at + QPoint(step % 9, std::abs(step * 3 % 700 - 350))); });
        hand.start(8);
    }
    if (qEnvironmentVariableIsSet("NEAR")) {                      // come near its Nth stack
        w.canvas->select(w.canvas->document().sculptures.at(size_t(qEnvironmentVariableIntValue("NEAR"))).id);
        w.canvas->frameSelected();
    }
    QTimer copying;
    double held = 0;
    if (keep) {
        w.canvas->setSaved(false);
        QObject::connect(&copying, &QTimer::timeout, w.canvas, [&] {
            w.canvas->edit([](Document &d) { d.bpm = d.bpm == 120 ? 121 : 120; return true; });
            QElapsedTimer t;
            t.start();
            w.autosave();
            held = std::max(held, double(t.nsecsElapsed()) / 1e6);
        });
        copying.start(500);
    }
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
    if (keep) printf("keeping a copy held it up for %.2f ms at most\n", held);
    w.stop();
    w.canvas->setSaved();
    return 0;
}
