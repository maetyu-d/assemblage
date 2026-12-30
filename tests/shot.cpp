// Draws the window to a picture, without showing it: shot OUT.png PIECE [turns] [select N | carry | belt N]
// PIECE is a .turnings file, or the key of one of the pieces that come with Turnings. turns is how far the floor has turned.
#include "ui/window.h"
#include <QApplication>
#include <QtTest>
using namespace turnings;
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    if (argc < 3) return 2;
    Window w({QStringLiteral(DEFS_DIR)});
    w.setSimulate(true);
    w.resize(1280, 800);
    w.show();
    const QString piece = QString::fromLocal8Bit(argv[2]);
    if (piece.endsWith(QStringLiteral(".turnings"))) { if (!w.openFile(piece)) return 1; }
    else w.openExample(piece);
    w.canvas->holdAt(argc > 3 ? atof(argv[3]) : 0.0);
    const QString state = argc > 4 ? QString::fromLocal8Bit(argv[4]) : QString();
    QTest::qWait(50);
    if (state == u"select" && argc > 5) {
        // The Nth part, counting up the first sculpture's trunk and into its arms.
        QList<PartId> ids;
        const std::function<void(const Stack &)> all = [&](const Stack &s) { for (const Part &p : s) { ids << p.id; all(p.left); all(p.right); } };
        for (const Sculpture &s : w.canvas->document().sculptures) all(s.stack);
        w.canvas->select(ids.value(atoi(argv[5])));
    }
    if (state == u"carry") {
        const Document &d = w.canvas->document();
        const QPointF from = w.canvas->partCentre(d.sculptures[1].stack[0].id), to = w.canvas->seatAt({{d.sculptures[0].id, 0}, 0});
        QTest::mousePress(w.canvas, Qt::LeftButton, {}, from.toPoint());
        QTest::mouseMove(w.canvas, from.toPoint() + QPoint(8, 8));
        QTest::mouseMove(w.canvas, to.toPoint() + QPoint(6, -8));
    }
    if (state == u"belt" && argc > 5) {
        // A belt on its way from the selected part of the first sculpture to the foot of the last.
        const Document &d = w.canvas->document();
        w.canvas->select(d.sculptures[0].stack.at(size_t(atoi(argv[5]))).id);
        const QPointF from = w.canvas->pulleyAt(w.canvas->selected()), to = w.canvas->footAt(d.sculptures.back().id);
        QTest::mousePress(w.canvas, Qt::LeftButton, {}, from.toPoint());
        QTest::mouseMove(w.canvas, from.toPoint() + QPoint(8, 8));
        QTest::mouseMove(w.canvas, to.toPoint());
    }
    QTest::qWait(50);
    return w.grab().save(QString::fromLocal8Bit(argv[1])) ? 0 : 1;
}
