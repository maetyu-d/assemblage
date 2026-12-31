// Draws the window to a picture, without showing it: shot OUT.png PIECE [turns] [select N | near N | carry | belt N | block FROM TO DY [drop] | choose WHAT | menu X Y | new X Y | keys DDL | flip]
// block takes the block of a totem that reads like FROM to DY below the word of the one that reads like TO, and choose opens the list on one.
// menu is a right click at a place in the floor, and new is the list for a new totem there. keys presses
// d, u, l and r for the arrows, t for Tab, e for Enter and x to pick up, in turn.
// HOUR in the environment is the hour of the sky, from 0, dawn, to 1, night.
// SIZE in the environment is the size of the window, as 1440x802.
// FOLD in the environment folds the rack away.
// GALLERY in the environment puts the white gallery behind.
// PIECE is a .turnings file, or the key of one of the pieces that come with Totems II. turns is how far the floor has turned.
#include "ui/window.h"
#include <QApplication>
#include <QMenu>
#include <QPainter>
#include <QtTest>
using namespace turnings;
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    if (argc < 3) return 2;
    QPalette dark;                                       // as macOS has it. There is nobody to ask here
    for (auto [role, colour] : {std::pair{QPalette::Window, QColor(0x1a, 0x1a, 0x1c)}, {QPalette::WindowText, QColor(0xf4, 0xef, 0xe4)}, {QPalette::Base, QColor(0x28, 0x28, 0x2a)}, {QPalette::Text, QColor(0xf4, 0xef, 0xe4)},
                                {QPalette::Button, QColor(0x3a, 0x3a, 0x3d)}, {QPalette::ButtonText, QColor(0xf4, 0xef, 0xe4)}, {QPalette::PlaceholderText, QColor(0x99, 0x99, 0x99)}}) dark.setColor(role, colour);
    QApplication::setPalette(dark);
    Window w({QStringLiteral(DEFS_DIR)});
    w.setSimulate(true);
    const QStringList size = qEnvironmentVariable("SIZE", QStringLiteral("1280x800")).split(u'x');
    w.resize(size[0].toInt(), size.value(1).toInt());
    w.show();
    const QString piece = QString::fromLocal8Bit(argv[2]);
    if (piece.endsWith(QStringLiteral(".turnings"))) { if (!w.openFile(piece)) return 1; }
    else w.openExample(piece);
    w.canvas->holdAt(argc > 3 ? atof(argv[3]) : 0.0);
    if (qEnvironmentVariableIsSet("HOUR")) w.canvas->scene().setHour(qEnvironmentVariable("HOUR").toDouble());
    const QString state = argc > 4 ? QString::fromLocal8Bit(argv[4]) : QString();
    QTest::qWait(50);
    if (state == u"select" && argc > 5) {
        // The Nth part, counting up the first sculpture's trunk and into its arms.
        QList<PartId> ids;
        const std::function<void(const Stack &)> all = [&](const Stack &s) { for (const Part &p : s) { ids << p.id; all(p.left); all(p.right); } };
        for (const Sculpture &s : w.canvas->document().sculptures) all(s.stack);
        w.canvas->select(ids.value(atoi(argv[5])));
    }
    if (state == u"near" && argc > 5) {                    // come near the Nth stack
        w.canvas->select(w.canvas->document().sculptures.at(size_t(atoi(argv[5]))).id);
        w.canvas->frameSelected();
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
    QPixmap over;
    if ((state == u"block" && argc > 7) || (state == u"choose" && argc > 5)) {
        Canvas *c = w.canvas;
        const auto find = [&](const char *text) { for (PartId id : c->drums()) if (!c->blockAt(id, QString::fromUtf8(text)).isNull()) return id; return PartId(0); };
        const PartId a = find(argv[5]);
        c->select(a);
        QTest::qWait(50);
        const auto at = [&](const char *text) { return (c->blockAt(find(text), QString::fromUtf8(text)) + QPointF(8, 0)).toPoint(); };
        const QPoint from = at(argv[5]);
        if (state == u"choose") {
            QTest::mouseDClick(c, Qt::LeftButton, {}, from);
            QTest::qWait(50);
        } else {
            const QPoint to = at(argv[6]) + QPoint(0, atoi(argv[7]));
            QTest::mousePress(c, Qt::LeftButton, {}, from);
            QTest::mouseMove(c, from + QPoint(9, 1));
            QTest::mouseMove(c, to);
            if (argc > 8) QTest::mouseRelease(c, Qt::LeftButton, {}, to);
        }
    }
    if (qEnvironmentVariableIsSet("FOLD")) QTest::keyClick(w.canvas, Qt::Key_H, Qt::ShiftModifier);
    if (qEnvironmentVariableIsSet("GALLERY")) w.canvas->setGallery(true);
    if (state == u"flip") w.canvas->faceSelected();        // everything, front on
    if (state == u"keys" && argc > 5)                      // one by one: d down, u up, l left, r right, t Tab, e Enter, x pick up
        for (const QChar k : QString::fromLocal8Bit(argv[5])) {
            static const QHash<QChar, Qt::Key> keys{{u'd', Qt::Key_Down}, {u'u', Qt::Key_Up}, {u'l', Qt::Key_Left}, {u'r', Qt::Key_Right}, {u't', Qt::Key_Tab}, {u'e', Qt::Key_Return}, {u'x', Qt::Key_X}};
            QTest::keyClick(w.canvas, keys.value(k));
        }
    if ((state == u"menu" || state == u"new") && argc > 6) {
        const QPoint p(atoi(argv[5]), atoi(argv[6]));
        if (state == u"new") QTest::mouseDClick(w.canvas, Qt::LeftButton, {}, p);
        else {
            QContextMenuEvent ev(QContextMenuEvent::Mouse, p, w.canvas->mapToGlobal(p));
            QApplication::sendEvent(w.canvas, &ev);
            if (auto *m = w.canvas->findChild<QMenu *>(QStringLiteral("menu"))) {
                QTest::qWait(700);
                const QPoint at = w.canvas->mapTo(&w, p);
                over = w.grab();
                QPainter paint(&over);
                const QPixmap menu = m->grab();
                paint.drawPixmap(QPoint(std::min(at.x(), w.width() - m->width() - 8), std::min(at.y(), w.height() - m->height() - 8)), menu);
            }
        }
    }
    QTest::qWait(state == u"select" || state == u"near" || state == u"keys" ? 700 : 50);      // what the bench came down on is brought up from under it
    if (!over.isNull()) return over.save(QString::fromLocal8Bit(argv[1])) ? 0 : 1;
    return w.grab().save(QString::fromLocal8Bit(argv[1])) ? 0 : 1;
}
