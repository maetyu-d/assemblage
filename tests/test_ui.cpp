// The gestures, made with real mouse events on a window that is never shown on a screen.
#include "core/examples.h"
#include "sc/wav.h"
#include "ui/window.h"
#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRandomGenerator>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QStatusBar>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <QToolBar>
#include <QPlainTextEdit>
#include <QSpinBox>
#include <QtTest>
using namespace totems;

class TestUi : public QObject {
    Q_OBJECT
    std::unique_ptr<Window> w;
    Canvas *c = nullptr;
    void drag(QPointF from, QPointF to, Qt::KeyboardModifiers mods = {}) {
        QTest::mousePress(c, Qt::LeftButton, mods, from.toPoint());
        QTest::mouseMove(c, from.toPoint() + QPoint(7, 7));
        QTest::mouseMove(c, ((from + to) / 2).toPoint());
        QTest::mouseMove(c, to.toPoint());
        QTest::mouseRelease(c, Qt::LeftButton, mods, to.toPoint());
    }
    // Totems, each on a foot of its own, spread along the floor.
    QList<PartId> floorOf(const QStringList &codes) {
        Document d;
        QList<PartId> ids;
        for (int i = 0; i < codes.size(); ++i) {
            Part p = makeTotem(codes[i]);
            p.id = d.fresh();
            ids << p.id;
            d.stand({p}, i * 330, 0, true);
        }
        c->setDocument(d);
        c->holdAt(0.0);
        c->fit();
        QTest::qWait(20);
        return ids;
    }
    void pick(PartId id) { c->select(id); QTest::qWait(20); }        // the bench opens for it, and the floor makes room
    QString on(PartId id) { return c->document().part(id)->face().simplified(); }
    // Lets go above or below the middle of a block, or on it.
    QPointF at(PartId id, const char *text, double dy = 0) { return c->blockAt(id, QString::fromLatin1(text)) + QPointF(8, dy); }
private Q_SLOTS:
    void init() {
        w = std::make_unique<Window>(Paths{QStringLiteral(DEFS_DIR)});
        w->setSimulate(true);
        w->resize(1280, 800);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w.get()));
        c = w->canvas;
        c->holdAt(0.0);
    }
    void cleanup() { w.reset(); }

    void theFirstGesture() {
        // Drop the gear that lies on the floor under the turning drum, then take it back.
        const Document before = c->document();
        const PartId drum = before.sculptures[0].stack[0].id, gear = before.sculptures[1].stack[0].id;
        drag(c->partCentre(gear), c->seatAt({{before.sculptures[0].id, 0}, 0}) + QPointF(4, -6));
        const Document &after = c->document();
        QCOMPARE(after.sculptures[0].stack.size(), size_t(2));
        QCOMPARE(after.sculptures[0].stack[0].id, gear);
        QCOMPARE(after.sculptures[0].stack[1].id, drum);
        QCOMPARE(after.sculptures.size(), before.sculptures.size() - 1);     // the empty place on the floor is forgotten
        QCOMPARE(c->selected(), gear);
        c->undo();
        QVERIFY(c->document() == before);
        c->redo();
        QCOMPARE(c->document().sculptures[0].stack[0].id, gear);
    }
    void stackingOnTop() {
        const Document before = c->document();
        const PartId cam = before.sculptures[2].stack[0].id;
        drag(c->partCentre(cam), c->seatAt({{before.sculptures[0].id, 0}, 1}) + QPointF(0, -8));
        QCOMPARE(c->document().sculptures[0].stack.size(), size_t(2));
        QCOMPARE(c->document().sculptures[0].stack[1].id, cam);
    }
    void liftingAPartLiftsWhatItHoldsUp() {
        w->openExample(QStringLiteral("clockwork"));
        c->holdAt(0.0);
        QTest::qWait(30);
        const Document before = c->document();
        const Stack &trunk = before.sculptures[0].stack;
        const PartId shine = trunk[2].id;
        // Out onto the floor, well to the right: everything above the shine cam comes too.
        drag(c->partCentre(shine), QPointF(c->width() - 60, c->height() - 60));
        QCOMPARE(c->document().sculptures[0].stack.size(), size_t(2));
        QCOMPARE(c->document().sculptures.size(), size_t(2));
        QCOMPARE(c->document().sculptures[1].stack.size(), trunk.size() - 2);
        QVERIFY(!c->document().sculptures[1].foot);
        c->undo();
        // With Shift, the one part alone slips out and the rest drops down.
        drag(c->partCentre(shine), QPointF(c->width() - 60, c->height() - 60), Qt::ShiftModifier);
        QCOMPARE(c->document().sculptures[0].stack.size(), trunk.size() - 1);
        QCOMPARE(c->document().sculptures[1].stack.size(), size_t(1));
        c->undo();
        // With Alt, a copy.
        drag(c->partCentre(shine), QPointF(c->width() - 60, c->height() - 60), Qt::AltModifier | Qt::ShiftModifier);
        QCOMPARE(c->document().sculptures[0].stack.size(), trunk.size());
        QCOMPARE(c->document().sculptures[1].stack.size(), size_t(1));
        QVERIFY(c->document().sculptures[1].stack[0].id != shine);
    }
    void pluggingIntoAnArm() {
        w->openExample(QStringLiteral("phase"));
        c->holdAt(0.0);
        QTest::qWait(30);
        const Document before = c->document();
        const Part &yoke = before.sculptures[0].stack[0];
        const PartId slip = yoke.right[0].id;
        // The slip moves from the right arm to the left one, under everything there.
        drag(c->partCentre(slip), c->seatAt({{yoke.id, 1}, 0}) + QPointF(0, -6), Qt::ShiftModifier);
        const Part &now = c->document().sculptures[0].stack[0];
        QCOMPARE(now.left.size(), size_t(3));
        QCOMPARE(now.left[0].id, slip);
        QCOMPARE(now.right.size(), size_t(2));
    }
    void fromTheRackAndBack() {
        const Document before = c->document();
        drag(c->rackTile(QStringLiteral("kick")), c->seatAt({{before.sculptures[0].id, 0}, 1}) + QPointF(0, -8));
        QCOMPARE(c->document().sculptures[0].stack.size(), size_t(2));
        const PartId kick = c->document().sculptures[0].stack[1].id;
        QCOMPARE(c->document().part(kick)->sound, QStringLiteral("kick"));
        // A new foot.
        drag(c->rackTile(QStringLiteral("foot")), QPointF(c->width() - 200, c->height() - 120));
        QCOMPARE(c->document().sculptures.size(), before.sculptures.size() + 1);
        QVERIFY(c->document().sculptures.back().foot);
        // Back to the rack: gone.
        drag(c->partCentre(kick), QPointF(40, 300), Qt::ShiftModifier);
        QCOMPARE(c->document().sculptures[0].stack.size(), size_t(1));
    }
    void pegs() {
        const PartId drum = c->document().sculptures[0].stack[0].id;
        const QPointF empty = c->holeAt(drum, 1), full = c->holeAt(drum, 0);
        QVERIFY(!empty.isNull() && !full.isNull());
        QTest::mouseClick(c, Qt::LeftButton, {}, empty.toPoint());
        QCOMPARE(c->document().part(drum)->pegs[1], quint8(kMedium));
        QTest::mouseClick(c, Qt::LeftButton, {}, full.toPoint() + QPoint(0, 2));
        QCOMPARE(c->document().part(drum)->pegs[0], quint8(kLong));
        QCOMPARE(c->selected(), drum);
        // And on the bench, where the rim is rolled out.
        Strip *strip = w->bench->strip();
        QVERIFY(strip->isVisible());
        QCOMPARE(strip->count(), 16);
        QTest::mouseClick(strip, Qt::LeftButton, {}, strip->cell(5).center().toPoint());
        QCOMPARE(c->document().part(drum)->pegs[5], quint8(kMedium));
        QTest::mousePress(strip, Qt::LeftButton, {}, strip->cell(5).center().toPoint());
        QTest::mouseMove(strip, strip->cell(5).center().toPoint() + QPoint(0, -10));
        QTest::mouseMove(strip, strip->cell(5).center().toPoint() + QPoint(0, -16));
        QTest::mouseRelease(strip, Qt::LeftButton, {}, strip->cell(5).center().toPoint() + QPoint(0, -16));
        QCOMPARE(c->document().part(drum)->pegs[5], quint8(kLong));
    }
    void reshapingADrumByHand() {
        const PartId drum = c->document().sculptures[0].stack[0].id;
        c->select(drum);
        QTest::qWait(20);
        const QPointF centre = c->partCentre(drum);
        const Part before = *c->document().part(drum);
        // The handle on the right edge: pull it out and the drum is wider, so lower.
        const double zoom = (centre.x() - c->seatAt({{c->document().sculptures[0].id, 0}, 0}).x()) / (form::radius(before) * 0.55);
        const QPointF right = c->seatAt({{c->document().sculptures[0].id, 0}, 0}) + QPointF((form::radius(before) + 7) * zoom, -form::height(before) / 2 * zoom);
        drag(right, right + QPointF(30, 0));
        QVERIFY(c->document().part(drum)->pitch < before.pitch);
        c->undo();
        QCOMPARE(c->document().part(drum)->pitch, before.pitch);
    }
    void theBench() {
        const PartId drum = c->document().sculptures[0].stack[0].id;
        c->select(drum);
        auto *holes = w->bench->findChild<QSpinBox *>(QStringLiteral("holes"));
        QVERIFY(holes);
        QCOMPARE(holes->value(), 16);
        holes->setValue(12);
        QCOMPARE(c->document().part(drum)->pegs.size(), 12);
        auto *pitch = w->bench->findChild<QSpinBox *>(QStringLiteral("pitch"));
        pitch->setValue(-7);
        pitch->setValue(-8);
        QCOMPARE(c->document().part(drum)->pitch, -8);
        c->undo();                                             // the two steps of one spin count as one
        QCOMPARE(c->document().part(drum)->pitch, 0);
    }
    void belts() {
        const Document before = c->document();
        const PartId lead = before.sculptures[0].id, drum = before.sculptures[0].stack[0].id;
        drag(c->rackTile(QStringLiteral("foot")), QPointF(c->width() - 330, c->height() - 90));
        drag(c->rackTile(QStringLiteral("foot")), QPointF(c->width() - 120, c->height() - 90));
        const PartId a = c->document().sculptures[c->document().sculptures.size() - 2].id, b = c->document().sculptures.back().id;
        const auto beltOf = [&](PartId s) { return c->document().sculpture(s)->belt; };
        // Pull a belt from the drum to a foot.
        QVERIFY(c->pulleyAt(drum).isNull());
        c->select(drum);
        drag(c->pulleyAt(drum), c->footAt(a));
        QCOMPARE(beltOf(a), drum);
        QCOMPARE(c->selected(), a);
        c->undo();
        QCOMPARE(beltOf(a), PartId(0));
        c->redo();
        // One foot drives the next, but the last cannot drive the first.
        c->select(a);
        drag(c->pulleyAt(a), c->footAt(b));
        QCOMPARE(beltOf(b), a);
        c->select(b);
        drag(c->pulleyAt(b), c->footAt(lead));
        QCOMPARE(beltOf(lead), PartId(0));
        // Let go where nothing is, a new belt comes to nothing.
        const Document made = c->document();
        c->select(drum);
        drag(c->pulleyAt(drum), QPointF(c->width() - 30, 30));
        QVERIFY(c->document() == made);
        // Take hold of a belt: to another foot, and then off.
        c->unbelt(b);
        c->select(0);
        drag(c->beltAt(a), c->footAt(b));
        QCOMPARE(beltOf(a), PartId(0));
        QCOMPARE(beltOf(b), drum);
        c->select(0);
        drag(c->beltAt(b), QPointF(c->width() - 30, 30));
        QCOMPARE(beltOf(b), PartId(0));
        // The bench can take it off too, and a belt goes with the part it came from.
        c->select(drum);
        drag(c->pulleyAt(drum), c->footAt(a));
        QTest::qWait(20);                                      // the bench clears away the fields it had before
        auto *off = w->bench->findChild<QPushButton *>(QStringLiteral("unbelt"));
        QVERIFY(off && off->isVisible());
        off->click();
        QCOMPARE(beltOf(a), PartId(0));
        c->undo();
        QCOMPARE(beltOf(a), drum);
        c->select(drum);
        c->removeSelected();
        QCOMPARE(beltOf(a), PartId(0));
    }
    void castings() {
        const PartId lead = c->document().sculptures[0].id, drum = c->document().sculptures[0].stack[0].id;
        // Drop the frame on a drum, and the drum is a casting.
        drag(c->rackTile(QStringLiteral("casting")), c->seatAt({{lead, 0}, 0}) + QPointF(4, -6));
        const Part made = c->document().sculptures[0].stack[0];
        QCOMPARE(made.kind, Kind::Cast);
        QCOMPARE(made.left[0].id, drum);
        QCOMPARE(c->selected(), made.id);
        // Pour another by dragging a copy to the floor, picked up by its tag.
        drag(c->partCentre(made.id), QPointF(c->width() - 120, c->height() - 60), Qt::AltModifier);
        QCOMPARE(c->document().poured(made.mould), 2);
        const Part copy = c->document().sculptures.back().stack[0];
        // Click a hole in the copy, and the first has the peg too. One undo takes both out.
        const QPointF hole = c->holeAt(copy.left[0].id, 1);
        QTest::mouseClick(c, Qt::LeftButton, {}, hole.toPoint());
        QCOMPARE(c->document().part(copy.left[0].id)->pegs[1], quint8(kMedium));
        QCOMPARE(c->document().part(drum)->pegs[1], quint8(kMedium));
        c->undo();
        QCOMPARE(c->document().part(drum)->pegs[1], quint8(0));
        // Slip a gear inside, above the drum: both have it.
        const PartId gear = c->document().sculptures[1].stack[0].id;
        drag(c->partCentre(gear), c->seatAt({{made.id, 1}, 1}) + QPointF(0, -2));
        QCOMPARE(c->document().part(made.id)->left.size(), size_t(2));
        QCOMPARE(c->document().part(copy.id)->left.size(), size_t(2));
        // Melt one from the bench.
        c->select(made.id);
        QTest::qWait(20);
        auto *melt = w->bench->findChild<QPushButton *>(QStringLiteral("melt"));
        QVERIFY(melt && melt->isVisible());
        melt->click();
        QCOMPARE(c->document().sculptures[0].stack.size(), size_t(2));
        QCOMPARE(c->document().poured(made.mould), 1);
    }
    void aClutchOnTheBench() {
        drag(c->rackTile(QStringLiteral("clutch")), c->seatAt({{c->document().sculptures[0].id, 0}, 0}) + QPointF(4, -6));
        const PartId id = c->document().sculptures[0].stack[0].id;
        QVERIFY(isClutch(*c->document().part(id)));
        QCOMPARE(c->selected(), id);
        QTest::qWait(20);
        Strip *strip = w->bench->strip();
        QVERIFY(strip->isVisible());
        QCOMPARE(strip->count(), 4);
        QTest::mouseClick(strip, Qt::LeftButton, {}, strip->cell(1).center().toPoint());
        QCOMPARE(c->document().part(id)->steps, (QList<int>{1, 0, 1, 0}));
        auto *steps = w->bench->findChild<QSpinBox *>(QStringLiteral("steps"));
        QVERIFY(steps);
        steps->setValue(6);
        QCOMPARE(c->document().part(id)->steps, (QList<int>{1, 0, 1, 0, 1, 1}));
    }
    void theRestOfAnInstrument() {
        const PartId drum = c->document().sculptures[0].stack[0].id;
        c->select(drum);
        QTest::qWait(20);
        const auto box = [&](const char *name) { return w->bench->findChild<QDoubleSpinBox *>(QString::fromLatin1(name)); };
        QVERIFY(box("level") && box("width") && box("cutoff") && !box("resonance"));
        QCOMPARE(box("width")->value(), 0.5);
        box("width")->setValue(0.2);
        box("width")->setValue(0.25);
        box("level")->setValue(0.6);
        QCOMPARE(c->document().part(drum)->tone.value(QStringLiteral("width")), 0.25);
        c->undo();
        c->undo();                                             // the two steps of one spin count as one
        QVERIFY(c->document().part(drum)->tone.isEmpty());
        QCOMPARE(box("width")->value(), 0.5);
        c->redo();
        c->redo();
        // Set back to how it comes, it is not kept.
        box("width")->setValue(0.5);
        QCOMPARE(c->document().part(drum)->tone.keys(), QStringList{QStringLiteral("level")});
        box("width")->setValue(0.3);
        // Another instrument has controls of its own; the level stays.
        auto *sound = w->bench->findChild<QComboBox *>(QStringLiteral("sound"));
        sound->setCurrentIndex(sound->findData(QStringLiteral("acid")));
        Q_EMIT sound->activated(sound->currentIndex());
        QTest::qWait(20);
        QCOMPARE(c->document().part(drum)->tone.keys(), QStringList{QStringLiteral("level")});
        QVERIFY(box("resonance") && box("glide") && box("wave") && box("sweep") && !box("width"));
        box("glide")->setValue(-7);
        QCOMPARE(c->document().part(drum)->tone.value(QStringLiteral("glide")), -7.0);
    }
    void coloursSayWhatTotemsSays() {
        // The panels and pieces of Totems' guide: what an operation does, and what kind of value a number is.
        const QColor orange(238, 124, 24), teal(18, 150, 150), green(70, 156, 66), navy(46, 74, 146), red(222, 38, 38), blue(56, 172, 246);
        for (const GearKind k : {GearKind::Ratio, GearKind::Back, GearKind::Turn, GearKind::Slip, GearKind::Swing, GearKind::Ratchet, GearKind::Index}) QCOMPARE(colourOf(makeGear(k)), teal);
        QCOMPARE(colourOf(makeGear(GearKind::Clutch)), green);
        QCOMPARE(colourOf(makeCam(CamKind::Climb)), green);
        for (const CamKind k : {CamKind::Lift, CamKind::Glide}) { QCOMPARE(colourOf(makeCam(k)), navy); QCOMPARE(stepsOf(makeCam(k)), red); }
        for (const CamKind k : {CamKind::Reach, CamKind::Shine, CamKind::Lean, CamKind::Tone}) { QCOMPARE(colourOf(makeCam(k)), navy); QCOMPARE(stepsOf(makeCam(k)), blue); }
        QCOMPARE(colourOf(makeYoke()), orange);
        QCOMPARE(colourOf(makeLanding()), orange);
        // A foot takes the material of its first sound, wherever that is, and is marble when there is none.
        Sculpture s;
        const QColor bare = footOf(s);
        s.stack = {makeYoke()};
        QCOMPARE(footOf(s), bare);
        Part drum = makeDrum(QStringLiteral("acid")), other = makeDrum(QStringLiteral("pad"));
        s.stack[0].right = {drum};
        s.stack.push_back(other);
        const QColor brass = footOf(s);
        QVERIFY(brass != bare);
        s.stack.pop_back();
        QCOMPARE(footOf(s), brass);
    }
    void turningAPartFaceOn() {
        const PartId foot = c->document().sculptures[0].id, drum = c->document().sculptures[0].stack[0].id;
        c->select(drum);
        QTest::qWait(20);
        auto *round = w->bench->findChild<QCheckBox *>(QStringLiteral("round"));
        QVERIFY(round && !round->isChecked());
        round->click();
        QVERIFY(c->document().part(drum)->round && round->isChecked());
        // Hole 0 is at the wire, which is the top; hole 4 has gone a quarter of the way back; and holes can still be clicked.
        const QPointF top = c->holeAt(drum, 0), left = c->holeAt(drum, 4), bottom = c->holeAt(drum, 8);
        QVERIFY(top.y() < left.y() && left.y() < bottom.y() && left.x() < top.x());
        QTest::mouseClick(c, Qt::LeftButton, {}, c->holeAt(drum, 1).toPoint());
        QCOMPARE(c->document().part(drum)->pegs[1], quint8(kMedium));
        QTest::mouseClick(c, Qt::LeftButton, {}, left.toPoint());
        QCOMPARE(c->document().part(drum)->pegs[4], quint8(kLong));
        // The handle on the hub: in towards the middle rings longer.
        const Part before = *c->document().part(drum);
        const QPointF middle = (top + bottom) / 2;
        const double zoom = (bottom.y() - top.y()) / (form::radius(before) + form::hub(before));
        const QPointF hub = middle - QPointF(form::hub(before) * zoom, 0);
        drag(hub, hub + QPointF(12, 0));
        QVERIFY(c->document().part(drum)->ring > before.ring);
        QCOMPARE(c->document().part(drum)->pitch, before.pitch);
        c->undo();
        // All of a sculpture at once, from its foot.
        drag(c->rackTile(QStringLiteral("gear")), c->seatAt({{foot, 0}, 0}) + QPointF(4, -6));
        c->select(foot);
        QTest::qWait(20);
        auto *all = w->bench->findChild<QPushButton *>(QStringLiteral("allRound"));
        QVERIFY(all && all->isEnabled());
        all->click();
        for (const Part &p : c->document().sculpture(foot)->stack) QVERIFY(p.round);
        all->click();
        for (const Part &p : c->document().sculpture(foot)->stack) QVERIFY(!p.round);
    }
    void aStrikerFromTheRack() {
        const PartId foot = c->document().sculptures[0].id;
        QVERIFY(c->rackTile(QStringLiteral("foot")).y() + 17 < c->height());                      // the whole rack still fits
        drag(c->rackTile(QStringLiteral("striker")), c->seatAt({{foot, 0}, 1}) + QPointF(4, -6));
        QCOMPARE(c->document().sculptures[0].stack.size(), size_t(2));
        const PartId id = c->document().sculptures[0].stack[1].id;
        QVERIFY(isStriker(*c->document().part(id)));
        QTest::qWait(20);
        c->grab();
        QVERIFY(c->flowAt(id).knock.on);
        QCOMPARE(c->flowAt(id).knock.by, c->document().sculptures[0].stack[0].id);                // which is ringed while it is selected
        const auto spins = w->bench->findChildren<QSpinBox *>();
        QCOMPARE(spins.size(), 1);
        spins[0]->setValue(5);
        QCOMPARE(c->document().part(id)->a, 5);
    }
    void aGateHearsADrum() {
        const PartId foot = c->document().sculptures[0].id, first = c->document().sculptures[0].stack[0].id;
        drag(c->rackTile(QStringLiteral("kick")), c->seatAt({{foot, 0}, 1}) + QPointF(4, -6));
        drag(c->rackTile(QStringLiteral("gate")), c->seatAt({{foot, 0}, 1}) + QPointF(4, -6));
        const Stack &s = c->document().sculptures[0].stack;
        QCOMPARE(s.size(), size_t(3));
        QCOMPARE(s[1].kind, Kind::Gate);
        const PartId gate = s[1].id;
        QCOMPARE(c->selected(), gate);
        QTest::qWait(20);
        // Drag its ring to the drum, and again to stop.
        drag(c->earAt(gate), c->partCentre(first));
        QCOMPARE(c->document().part(gate)->hears, QList<PartId>{first});
        QCOMPARE(c->selected(), gate);
        c->grab();
        drag(c->earAt(gate), c->partCentre(first));
        QVERIFY(c->document().part(gate)->hears.isEmpty());
        drag(c->earAt(gate), QPointF(c->width() - 60, 60));                                       // to nothing: nothing
        QVERIFY(c->document().part(gate)->hears.isEmpty());
        // The same from the bench, where every drum is listed.
        auto *hears = w->bench->findChild<QPushButton *>(QStringLiteral("hears"));
        QVERIFY(hears);
        Q_EMIT hears->menu()->aboutToShow();
        QCOMPARE(hears->menu()->actions().size(), c->drums().size());
        hears->menu()->actions().at(0)->trigger();
        QCOMPARE(c->document().part(gate)->hears, QList<PartId>{c->drums()[0]});
        QCOMPARE(hears->text(), c->drumName(c->drums()[0]));
        auto *opens = w->bench->findChild<QComboBox *>(QStringLiteral("gateOpens"));
        opens->setCurrentIndex(1);
        Q_EMIT opens->activated(1);
        QVERIFY(c->document().part(gate)->unless);
        auto *timing = w->bench->findChild<QComboBox *>(QStringLiteral("timing"));
        Q_EMIT timing->activated(0);
        QCOMPARE(c->document().part(gate)->a, 0);
        QVERIFY(!w->bench->findChild<QSpinBox *>(QStringLiteral("parts"))->isVisible());
        Q_EMIT timing->activated(1);
        QCOMPARE(c->document().part(gate)->a, 1);
        for (double t : {0.0, 0.3, 1.7}) { c->holdAt(t); c->grab(); }
    }
    void aTotemStandsAmongTheRest() {
        // From the rack onto a drum, like any other part, and a cam is slipped under it.
        const PartId foot = c->document().sculptures[0].id, first = c->document().sculptures[0].stack[0].id;
        drag(c->rackTile(QStringLiteral("tune")), c->seatAt({{foot, 0}, 1}) + QPointF(4, -4) * c->zoom());
        QCOMPARE(c->document().sculptures[0].stack.size(), size_t(2));
        const PartId t = c->document().sculptures[0].stack[1].id;
        QCOMPARE(c->document().part(t)->kind, Kind::Totem);
        QCOMPARE(c->selected(), t);
        drag(c->rackTile(QStringLiteral("lift")), c->seatAt({{foot, 0}, 1}) + QPointF(4, -6));
        QCOMPARE(c->document().sculptures[0].stack[2].id, t);
        c->select(t);
        QTest::qWait(20);                                                                        // the fields of what was selected before are gone
        // What is written on it is on the bench, and is carved again as it is typed, when it can be read.
        auto *code = w->bench->findChild<QPlainTextEdit *>(QStringLiteral("code"));
        auto *problem = w->bench->findChild<QLabel *>(QStringLiteral("problem"));
        QVERIFY(code && problem);
        QCOMPARE(code->toPlainText(), c->document().part(t)->code);
        const QString before = c->document().part(t)->code;
        code->setPlainText(QStringLiteral("(when (zmod clock 4) (play sine :freq 330"));
        QCOMPARE(c->document().part(t)->code, before);                                           // not yet: it goes on as it was
        QVERIFY(problem->text().contains(QStringLiteral("missing")));
        code->setPlainText(QStringLiteral("(when (zmod clock 4) (play sine :freq 330))"));
        QCOMPARE(c->document().part(t)->code, QStringLiteral("(when (zmod clock 4) (play sine :freq 330))"));
        QVERIFY(problem->text().isEmpty());
        code->setPlainText(QStringLiteral("(when (zmod clock 4) (play trumpet))"));
        QVERIFY(problem->text().contains(QStringLiteral("trumpet")));
        QVERIFY(c->document().part(t)->code.contains(QStringLiteral("sine")));
        code->setPlainText(QStringLiteral("(when (zmod clock 4) (play sine :freq 330))"));
        // Typing goes to the code, and does not start the floor or take the part away.
        code->setFocus();
        QTextCursor cur = code->textCursor();
        cur.movePosition(QTextCursor::End);
        code->setTextCursor(cur);
        QTest::keyClick(code, Qt::Key_Space);
        QTest::keyClick(code, Qt::Key_Backspace);
        QVERIFY(!w->running());
        QVERIFY(c->document().part(t));
        // Stepping back puts the old code on the totem and on the bench.
        c->undo();
        QCOMPARE(c->document().part(t)->code, before);
        QCOMPARE(code->toPlainText(), before);
        // A number on it is dragged up and down where it stands.
        c->setFocus();
        code->setPlainText(QStringLiteral("(when (zmod clock 4) (play sine :freq 330 :amp 0.10))"));
        QTest::qWait(20);
        const QPointF four = c->numberAt(t, 0), amp = c->numberAt(t, 2);
        QVERIFY(!four.isNull() && !amp.isNull());
        drag(four, four - QPointF(0, 16));
        QCOMPARE(c->document().part(t)->code, QStringLiteral("(when (zmod clock 7) (play sine :freq 330 :amp 0.10))"));
        QCOMPARE(code->toPlainText(), c->document().part(t)->code);
        drag(four, four + QPointF(0, 60));                                                       // never to what cannot be: zmod needs more than 0
        QCOMPARE(c->document().part(t)->code, QStringLiteral("(when (zmod clock 1) (play sine :freq 330 :amp 0.10))"));
        drag(amp, amp - QPointF(0, 26));
        QCOMPARE(c->document().part(t)->code, QStringLiteral("(when (zmod clock 1) (play sine :freq 330 :amp 0.15))"));
        QCOMPARE(c->selected(), t);
        // It has a ring to hear with once its code listens, and that is dragged to a drum, as a gate's is.
        QVERIFY(c->earAt(t).isNull());
        code->setPlainText(QStringLiteral("(when (heard) (play clap))"));
        QTest::qWait(20);
        QVERIFY(!c->earAt(t).isNull());
        drag(c->earAt(t), c->partCentre(first));
        QCOMPARE(c->document().part(t)->hears, QList<PartId>{first});
        auto *hears = w->bench->findChild<QPushButton *>(QStringLiteral("hears"));
        QVERIFY(hears && hears->isVisible());
        QCOMPARE(hears->text(), QStringLiteral("hears ") + c->drumName(first));
        // A gate hears a totem, too.
        drag(c->rackTile(QStringLiteral("gate")), c->seatAt({{foot, 0}, 3}) + QPointF(4, -6));
        const PartId gate = c->document().sculptures[0].stack[3].id;
        QCOMPARE(c->document().part(gate)->kind, Kind::Gate);
        drag(c->earAt(gate), c->partCentre(t));
        QCOMPARE(c->document().part(gate)->hears, QList<PartId>{t});
        // What is wrong while it plays is said: nothing below shares this name.
        c->select(t);
        QTest::qWait(20);
        code = w->bench->findChild<QPlainTextEdit *>(QStringLiteral("code"));
        code->setPlainText(QStringLiteral("(play sine :freq root)"));
        for (double at : {0.0, 0.3, 1.7}) { c->holdAt(at); c->grab(); }
        QVERIFY(c->fault(t).contains(QStringLiteral("root")));
        QVERIFY(w->bench->findChild<QLabel *>(QStringLiteral("problem"))->text().contains(QStringLiteral("root")));
        // And it is saved, opened, and drawn in every piece that has one.
        const QByteArray saved = toJson(c->document());
        QVERIFY(fromJson(saved, nullptr));
        for (const char *piece : {"carved-and-turned", "knock-code", "one-root"}) {
            w->openExample(QString::fromLatin1(piece));
            for (double at : {0.0, 0.4, 2.2}) { c->holdAt(at); c->grab(); }
            for (PartId id : c->drums()) if (c->document().part(id)->kind == Kind::Totem) QVERIFY2(c->fault(id).isEmpty(), qPrintable(c->fault(id)));
        }
    }
    void blocksGoFromTotemToTotem() {
        QList<PartId> t = floorOf({QStringLiteral("(when (zmod clock 4) (play kick) (play hat :amp 0.5))"), QStringLiteral("(when (zmod clock 8) (play clap))"), QStringLiteral("(lift (mod clock 8))")});
        QString said;
        connect(c, &Canvas::said, this, [&](const QString &s) { said = s; });
        const Document before = c->document();
        // Until it is selected, a totem is moved whole.
        drag(at(t[0], "(play kick)"), at(t[0], "(play kick)") + QPointF(0, 150));
        QCOMPARE(on(t[0]), before.part(t[0])->code);
        QVERIFY(!(c->document() == before));
        c->undo();
        // Along inside the same one.
        pick(t[0]);
        drag(at(t[0], "(play hat :amp 0.5)"), at(t[0], "(play kick)", -6));
        QCOMPARE(on(t[0]), QStringLiteral("(when (zmod clock 4) (play hat :amp 0.5) (play kick))"));
        c->undo();
        QVERIFY(c->document() == before);
        // Into another, which is the one that is selected then. It is all one step back.
        pick(t[0]);
        drag(at(t[0], "(play hat :amp 0.5)"), at(t[1], "(play clap)", 20));
        QCOMPARE(on(t[0]), QStringLiteral("(when (zmod clock 4) (play kick))"));
        QCOMPARE(on(t[1]), QStringLiteral("(when (zmod clock 8) (play clap) (play hat :amp 0.5))"));
        QCOMPARE(c->selected(), t[1]);
        c->undo();
        QVERIFY(c->document() == before);
        // On top of another of its kind, they change places.
        pick(t[0]);
        drag(at(t[0], "(play kick)"), at(t[1], "(play clap)"));
        QCOMPARE(on(t[0]), QStringLiteral("(when (zmod clock 4) (play clap) (play hat :amp 0.5))"));
        QCOMPARE(on(t[1]), QStringLiteral("(when (zmod clock 8) (play kick))"));
        c->undo();
        // A copy leaves the first alone. What it takes the place of is laid on the floor, not lost.
        pick(t[0]);
        drag(at(t[0], "(zmod clock 4)"), at(t[1], "(zmod clock 8)"), Qt::AltModifier);
        QCOMPARE(on(t[0]), before.part(t[0])->code);
        QCOMPARE(on(t[1]), QStringLiteral("(when (zmod clock 4) (play clap))"));
        QCOMPARE(c->document().sculptures.size(), before.sculptures.size() + 1);
        QCOMPARE(c->document().sculptures.back().stack[0].code, QStringLiteral("(zmod clock 8)"));
        QVERIFY(!c->document().sculptures.back().foot);
        c->undo();
        // Where nothing fits, nothing happens. A test is no number to lift by.
        pick(t[0]);
        drag(at(t[0], "(zmod clock 4)"), at(t[2], "(mod clock 8)"));
        QVERIFY2(said.contains(QStringLiteral("fit")) || c->document() == before, qPrintable(said));
        QCOMPARE(on(t[2]), before.part(t[2])->code);
        // A control goes on another sound that has it, and not on the floor.
        pick(t[0]);
        drag(at(t[0], ":amp 0.5"), at(t[1], "(play clap)", 17));
        QCOMPARE(on(t[1]), QStringLiteral("(when (zmod clock 8) (play clap :amp 0.5))"));
        QCOMPARE(on(t[0]), QStringLiteral("(when (zmod clock 4) (play kick) (play hat))"));
        c->undo();
        pick(t[0]);
        drag(at(t[0], ":amp 0.5"), QPointF(c->width() - 60, c->height() - 40));
        QVERIFY(c->document() == before);
        // Escape puts it back, and so does letting go where it was.
        const QPoint kick = at(t[0], "(play kick)").toPoint();
        QTest::mousePress(c, Qt::LeftButton, {}, kick);
        QTest::mouseMove(c, kick + QPoint(20, 2));
        QTest::mouseMove(c, at(t[1], "(play clap)").toPoint());
        QTest::keyClick(c, Qt::Key_Escape);
        QTest::mouseRelease(c, Qt::LeftButton, {}, at(t[1], "(play clap)").toPoint());
        QVERIFY(c->document() == before);
        // With Shift it is the totem that moves, blocks or not.
        pick(t[0]);
        drag(at(t[0], "(play kick)"), at(t[0], "(play kick)") + QPointF(0, 150), Qt::ShiftModifier);
        QCOMPARE(on(t[0]), before.part(t[0])->code);
        QVERIFY(!(c->document() == before));
        c->undo();
        // Let go in the air over a stack, it comes down beside it, never behind.
        pick(t[0]);
        drag(at(t[0], "(play hat :amp 0.5)"), c->partCentre(t[1]) - QPointF(0, 200));
        QCOMPARE(c->document().sculptures.size(), before.sculptures.size() + 1);
        QVERIFY(std::fabs(c->document().sculptures.back().x - c->document().sculptures[1].x) > form::footRadius);
        c->undo();
        // To the rack, and it is gone.
        pick(t[0]);
        drag(at(t[0], "(play kick)"), QPointF(40, 300));
        QCOMPARE(on(t[0]), QStringLiteral("(when (zmod clock 4) (play hat :amp 0.5))"));
        QCOMPARE(c->document().sculptures.size(), before.sculptures.size());
    }
    // Blocks dragged from anywhere to anywhere, many times over: whatever is on the totems is all still somewhere, and what was playing still can.
    void noBlockIsEverLost() {
        const QStringList codes{QStringLiteral("(let ((root 110) (s (list 1 2 3))) (when (zmod clock 4) (play sine :freq (* root (at s clock)) :amp (/ 1 8))) (rotate s 1))"),
                                QStringLiteral("(when (= (mod clock 16) 7) (play kick) (play hat :amp (rand 0 0.4)))\n(lift (cycle (list 0 3 (+ 7 12))))"),
                                QStringLiteral("(share ((steps (list 1 2 3)) (n (len (list 4 5)))))\n(if (< clock 64) (play clap) (do (play kick :punch (- 3 2)) (play hat)))")};
        QList<PartId> t = floorOf(codes);
        const Document before = c->document();
        const auto words = [&] {
            QStringList out;
            for (const Sculpture &s : c->document().sculptures) for (const Part &p : s.stack) {
                const totem::CarvedPtr k = totem::carve(p.face());
                for (const totem::Node &n : k->nodes) if (n.tag == totem::Tag::Form && n.parent >= 0) out << n.value;
            }
            out.sort();
            return out;
        };
        const QStringList all = words();
        QRandomGenerator dice(7);
        int moved = 0, empties = 0;
        for (int i = 0; i < 400; ++i) {
            if (i % 40 == 0) { while (c->canUndo()) c->undo(); QVERIFY(c->document() == before); QTest::qWait(1); }
            const QList<PartId> on = c->drums();
            const PartId from = on[dice.bounded(int(on.size()))], to = on[dice.bounded(int(on.size()))];
            const auto some = [&](PartId id) {
                const totem::CarvedPtr k = totem::carve(c->document().part(id)->face());
                if (k->boxes.empty()) return c->partCentre(id);
                const totem::Box &b = k->boxes[size_t(dice.bounded(int(k->boxes.size())))];
                return c->blockAt(id, totem::textOf(*k, b.node).simplified());
            };
            c->select(from);
            QCoreApplication::processEvents();
            const QPointF a = some(from), z = i % 7 == 0 ? QPointF(200 + dice.bounded(c->width() - 220), dice.bounded(c->height())) : some(to) + QPointF(dice.bounded(20), dice.bounded(24) - 8);
            if (a.isNull() || a.x() < Canvas::kRack || z.x() < Canvas::kRack) continue;
            const Document was = c->document();
            QTest::mousePress(c, Qt::LeftButton, {}, a.toPoint());
            QTest::mouseMove(c, a.toPoint() + QPoint(9, 0));
            QTest::mouseMove(c, z.toPoint());
            QTest::mouseRelease(c, Qt::LeftButton, {}, z.toPoint());
            if (c->document() == was) continue;
            ++moved;
            const QStringList now = words();
            QVERIFY2(now == all, qPrintable(QStringLiteral("%1: %2 -> %3").arg(i).arg(all.join(u' '), now.join(u' '))));
            for (const Sculpture &s : c->document().sculptures) for (const Part &p : s.stack) {
                QVERIFY2(p.code.isEmpty() || totem::carve(p.code)->ok(), qPrintable(p.code));
                QVERIFY2(totem::carve(p.face())->readable(), qPrintable(p.face()));
                empties += !p.draft.isEmpty();
            }
            const Document made = c->document();
            c->undo();
            QVERIFY(c->document() == was);
            c->redo();
            QVERIFY(c->document() == made);
        }
        QVERIFY2(moved > 120 && empties > 20, qPrintable(QStringLiteral("%1 moved, %2 empty").arg(moved).arg(empties)));
    }
    void anEmptyPlaceIsLeftAndFilled() {
        QList<PartId> t = floorOf({QStringLiteral("(when (zmod clock 4) (play kick :amp 0.5))"), QStringLiteral("(list 1 2 3)")});
        const QString whole = c->document().part(t[0])->code;
        pick(t[0]);
        drag(at(t[0], "(zmod clock 4)"), QPointF(c->width() - 80, c->height() - 60));
        QCOMPARE(on(t[0]), QStringLiteral("(when ? (play kick :amp 0.5))"));
        QCOMPARE(c->document().part(t[0])->code, whole);                                // and it plays that still
        QVERIFY2(c->fault(t[0]).contains(QStringLiteral("empty place")), qPrintable(c->fault(t[0])));
        const PartId loose = c->document().sculptures.back().stack[0].id;
        QCOMPARE(on(loose), QStringLiteral("(zmod clock 4)"));
        QCOMPARE(c->selected(), loose);
        QCOMPARE(c->document().sculptures.size(), size_t(3));
        // The bench says the same as the totem.
        pick(t[0]);
        QTest::qWait(20);
        QCOMPARE(w->findChild<QPlainTextEdit *>(QStringLiteral("code"))->toPlainText().simplified(), on(t[0]));
        QVERIFY(w->findChild<QLabel *>(QStringLiteral("problem"))->text().contains(QStringLiteral("plays what it had")));
        // A number beside the hole can still be changed. That is not heard yet.
        const QPointF amp = c->numberAt(t[0], 0);
        drag(amp, amp - QPointF(0, 16));
        QVERIFY2(on(t[0]).startsWith(QStringLiteral("(when ? (play kick :amp 0.")) && !on(t[0]).contains(QStringLiteral("0.5")), qPrintable(on(t[0])));
        QCOMPARE(c->document().part(t[0])->code, whole);
        c->undo();
        // Put back, it is whole, and the loose totem that held it is gone.
        pick(loose);
        drag(at(loose, "(zmod clock 4)"), at(t[0], "?"));
        QCOMPARE(c->document().part(t[0])->code.simplified(), whole);
        QVERIFY(c->document().part(t[0])->draft.isEmpty());
        QVERIFY(!c->document().part(loose));
        QCOMPARE(c->document().sculptures.size(), size_t(2));
        // An item is dragged sideways out of a list, and up or down it is changed.
        pick(t[1]);
        const QPointF three = c->numberAt(t[1], 2), one = c->numberAt(t[1], 0);
        QTest::mousePress(c, Qt::LeftButton, {}, three.toPoint());
        QTest::mouseMove(c, three.toPoint() + QPoint(9, 0));
        const QPoint above = (one - QPointF(0, 2.7 * c->zoom())).toPoint();
        QTest::mouseMove(c, above);
        QTest::mouseRelease(c, Qt::LeftButton, {}, above);
        QCOMPARE(on(t[1]), QStringLiteral("(list 3 1 2)"));
    }
    void theLandMeetsTheFeet() {
        // One foot higher than the other: the land steps up to it, and lies under both. What is loose beside them lies on it too.
        const auto at = [](const std::vector<Ground> &g, double x) { for (const Ground &k : g) if (x >= k.from && x < k.to) return k.y; return 1e9; };
        const std::vector<Ground> two = groundUnder({{-100, 100, 0}, {300, 500, -80}}, 7);
        QCOMPARE(at(two, 0), 0.0);
        QCOMPARE(at(two, 400), -80.0);
        QCOMPARE(at(two, 200), 0.0);                                // between them it is level with the lower
        QVERIFY(at(two, -1000) > 0 && at(two, 1000) > -80);
        for (size_t i = 1; i < two.size(); ++i) QCOMPARE(two[i].from, two[i - 1].to);
        QCOMPARE(groundUnder({}, 7).size(), size_t(1));
        QCOMPARE(at(groundUnder({{0, 200, 0}, {100, 300, 50}}, 0), 20), 0.0);          // shoulder to shoulder
        Canvas *c = w->canvas;
        w->openExample(QStringLiteral("clockwork"));
        for (double t : {0.0, 0.3, 0.8}) {                          // parts ride and reach, and the land stays where it is
            c->holdAt(t);
            c->partCentre(0);
            const std::vector<Ground> g = c->ground();
            QCOMPARE(at(g, c->document().sculptures[0].x), c->document().sculptures[0].y);
            QCOMPARE(g[1].from, c->document().sculptures[0].x - form::footRadius - 54);
        }
        // Shadows fall away from the foot, on the ground only, and lean the other way in the evening.
        const auto within = [&] { QRectF r; for (const Shade &q : c->shades()) r |= c->scene().shadowOf(q); return r; };
        c->scene().setHour(0);
        const QRectF dawn = within();
        c->scene().setHour(0.7);
        const QRectF dusk = within();
        QVERIFY(dawn.top() >= c->document().sculptures[0].y - 0.01 && dawn.height() > 20);
        QVERIFY(dawn.right() > dusk.right() && dusk.left() < dawn.left());
        c->edit([](Document &d) { d.sculptures[0].foot = false; return true; });
        c->partCentre(0);
        QVERIFY(c->shades().empty());                            // what lies on the ground throws none
    }
    void fitsTheWindow() {
        Canvas *c = w->canvas;
        w->openExample(QStringLiteral("clockwork"));
        const auto fits = [&] {                                     // all in sight, and as large as that allows
            const double was = c->zoom();
            const QPointF at = c->onScreen({});
            c->fit();
            return std::fabs(c->zoom() - was) < 1e-9 && QLineF(at, c->onScreen({})).length() < 1e-6;
        };
        c->grab();
        const double small = c->zoom();
        w->resize(1700, 1000);
        QTRY_COMPARE(c->width(), 1700);
        c->grab();
        QVERIFY(c->zoom() > small && fits());
        // Moved by hand, it stays as it was put.
        c->zoomBy(0.5);
        const double mine = c->zoom();
        w->resize(1300, 820);
        QTRY_COMPARE(c->width(), 1300);
        c->grab();
        QCOMPARE(c->zoom(), mine);
    }
    void theRackFolds() {
        w->openExample(QStringLiteral("clockwork"));
        c->grab();
        const PartId cam = c->document().sculptures[0].stack[2].id;
        const double was = c->zoom();
        QTest::mouseClick(c, Qt::LeftButton, {}, c->foldAt().center().toPoint());
        QVERIFY(c->folded());
        QCOMPARE(c->rack(), Canvas::kStrip);
        c->grab();
        QVERIFY(c->zoom() >= was);                                  // there is more room, and it is used
        // A second click where the rack was does nothing by itself, and only a new one is on the floor.
        QTest::mouseDClick(c, Qt::LeftButton, {}, QPoint(Canvas::kRack - 15, 10));
        QVERIFY(c->folded());
        c->select(cam);
        QVERIFY(w->bench->isVisible());
        QCOMPARE(w->bench->x(), Canvas::kStrip);
        // What is dropped on the strip is taken away, as on the rack.
        const size_t parts = c->drums().size();
        const PartId drum = c->drums().back();
        drag(c->partCentre(drum), QPointF(8, 300));
        QCOMPARE(c->drums().size(), parts - 1);
        QVERIFY(c->folded());
        // A click anywhere on the strip brings it back, and so does the key. A view that was moved stays where it is.
        QTest::mouseClick(c, Qt::LeftButton, {}, QPoint(8, 300));
        QVERIFY(!c->folded() && c->rack() == Canvas::kRack);
        c->select(0);
        c->grab();
        c->zoomBy(0.8);
        const QPointF at = c->onScreen({});
        QTest::keyClick(c, Qt::Key_H, Qt::ShiftModifier);
        c->grab();
        QVERIFY(c->folded() && !c->bare());
        QCOMPARE(c->onScreen({}), at);
        QTest::keyClick(c, Qt::Key_H, Qt::ShiftModifier);
        QVERIFY(!c->folded());
    }
    // What lies behind keeps some of its work from one frame to the next. What it has been through must never show, nor any place where nothing is painted.
    void whatLiesBehindIsAlwaysWhole() {
        w->openExample(QStringLiteral("arpeggios-in-phase"));
        c->fit();
        struct Moment { double hour, zoom; QPointF pan; QSize size; bool gallery; double at; };
        const QPointF pan = c->onScreen({});
        const double zoom = c->zoom();
        const QList<Moment> moments = {{0, zoom, pan, {900, 600}, false, 0.4}, {0.3, zoom, pan, {900, 600}, false, 0.55}, {0.3, zoom, pan, {900, 600}, true, 0.55}, {0.3, zoom, pan, {900, 600}, true, 0.8},
            {0.3, zoom, pan + QPointF(31, -14), {900, 600}, true, 0.8}, {0.62, zoom, pan + QPointF(31, -14), {900, 600}, true, 0.8}, {0.62, zoom * 1.7, pan, {900, 600}, false, 0.8},
            {0.62, zoom * 1.7, pan, {700, 640}, true, 0.8}, {0.9, zoom * 0.4, pan + QPointF(200, 90), {700, 640}, true, 0.1}, {0.95, zoom * 0.4, pan + QPointF(200, 90), {700, 640}, false, 0.1},
            {1, zoom * 0.4, pan + QPointF(200, -900), {700, 640}, true, 0.1}, {0.1, zoom, pan + QPointF(0, 900), {900, 600}, true, 0.1}, {0.2, zoom, pan, {900, 600}, false, 0.4}, {0, zoom, pan, {900, 600}, true, 0.4}};
        for (const double dpr : {1.0, 1.25, 1.5, 2.0}) {
            Scene kept;
            for (const Moment &m : moments) {
                c->holdAt(m.at);
                c->setGallery(m.gallery);
                const std::vector<Shade> shades = c->shades();
                const auto painted = [&](Scene &s) {
                    s.setGallery(m.gallery);
                    s.setHour(m.hour);
                    QImage image((QSizeF(m.size) * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
                    image.fill(Qt::magenta);
                    image.setDevicePixelRatio(dpr);
                    QPainter p(&image);
                    s.paint(p, {QRect(100, 0, m.size.width() - 100, m.size.height()), double(m.size.height()), m.zoom, m.pan, dpr}, c->ground(), shades);
                    p.end();
                    return image;
                };
                Scene fresh;
                const QImage want = painted(fresh), once = painted(kept), again = painted(kept);
                QVERIFY2(once == want && again == want, qPrintable(QStringLiteral("at %1, %2").arg(m.hour).arg(dpr)));
                int bare = 0;
                for (int y = 0; y < want.height(); ++y)
                    for (int x = int(std::ceil(100 * dpr)); x < want.width(); ++x) bare += want.pixel(x, y) == QColor(Qt::magenta).rgb();
                QVERIFY2(!bare, qPrintable(QStringLiteral("%1 bare at %2, %3").arg(bare).arg(m.hour).arg(dpr)));
            }
        }
    }

    void theGallery() {
        Canvas *c = w->canvas;
        w->openExample(QStringLiteral("clockwork"));
        QTest::qWait(30);
        QVERIFY(!c->scene().gallery());
        const auto lightness = [&](QPoint at) { return c->grab().toImage().pixelColor(at * c->devicePixelRatioF()).lightness(); };
        const QPoint corner(c->width() - 12, 12);
        QVERIFY(lightness(corner) < 100);
        QTest::keyClick(c, Qt::Key_B);
        QVERIFY(c->scene().gallery());
        for (double hour : {0.0, 0.35, 0.7, 1.0}) { c->scene().setHour(hour); QVERIFY(lightness(corner) > 185); }       // pale at every hour
        // The plinth is right under the foot, and nothing that turns or rides moves it.
        const auto under = [&] { return c->onScreen(QPointF(c->document().sculptures[0].x + form::footRadius + 30, c->document().sculptures[0].y + 20)).toPoint(); };
        for (double t : {0.0, 0.3, 0.8}) { c->holdAt(t); QVERIFY(lightness(under()) > 230); }
        // Shadows are beside what throws them.
        c->scene().setHour(0);
        for (const Shade &q : c->shades()) { const QRectF s = c->scene().shadowOf(q); QCOMPARE(s.size(), q.box.size()); QVERIFY(s.left() > q.box.left() && s.top() > q.box.top()); }
        QTest::keyClick(c, Qt::Key_B);
        QVERIFY(!c->scene().gallery() && lightness(corner) < 100);
    }
    void theTopBar() {
        // Both arrows of the tempo are whole, and each does what it says.
        auto *tempo = w->findChild<Tempo *>();
        QVERIFY(tempo);
        c->edit([](Document &d) { d.bpm = 288; return true; });
        QVERIFY(tempo->whole());
        const QRect up = tempo->arrow(true), down = tempo->arrow(false);
        for (const QRect &r : {up, down}) QVERIFY2(tempo->rect().contains(r) && r.width() >= 12 && r.height() >= 8, qPrintable(QStringLiteral("%1 by %2").arg(r.width()).arg(r.height())));
        QVERIFY(!up.intersects(down));
        const int was = c->document().bpm;
        QTest::mouseClick(tempo, Qt::LeftButton, {}, up.center());
        QCOMPARE(c->document().bpm, was + 1);
        QTest::mouseClick(tempo, Qt::LeftButton, {}, down.center());
        QCOMPARE(c->document().bpm, was);
        // The counter: four beats to a turn, both from 1.
        for (const auto &[at, turn, beat] : {std::tuple{0.0, 1, 1}, {0.26, 1, 2}, {0.99, 1, 4}, {1.0, 2, 1}, {71.75, 72, 4}}) {
            c->holdAt(at);
            QCOMPARE(w->counter->turn(), turn);
            QCOMPARE(w->counter->beat(), beat);
        }
        c->holdAt({});
        QCOMPARE(w->counter->beat(), 0);
        w->play();
        QTRY_VERIFY_WITH_TIMEOUT(w->counter->beat() == 3, 5000);
        w->stop();
        QTRY_COMPARE_WITH_TIMEOUT(w->counter->beat(), 0, 3000);
        QCOMPARE(w->counter->turn(), 1);
    }
    void everyStackHasAName() {
        // It goes by what it plays, until it is given a name on the bench. The name is kept in the file.
        const PartId foot = c->document().sculptures[0].id;
        QCOMPARE(Canvas::titleOf(c->document().sculptures[0]), QStringLiteral("pulse"));
        c->grab();
        QVERIFY(!c->titleAt(foot).isEmpty());
        pick(foot);
        auto *name = w->bench->findChild<QLineEdit *>(QStringLiteral("name"));
        QVERIFY(name && name->isVisible());
        QCOMPARE(name->placeholderText(), QStringLiteral("pulse"));
        QTest::keyClicks(name, QStringLiteral("front beat"));
        QCOMPARE(Canvas::titleOf(c->document().sculptures[0]), QStringLiteral("front beat"));
        QCOMPARE(name->text(), QStringLiteral("front beat"));
        const auto back = fromJson(toJson(c->document()), nullptr);
        QVERIFY(back && back->sculptures[0].name == QStringLiteral("front beat"));
        c->undo();                                             // all of the typing is one step
        QVERIFY(c->document().sculptures[0].name.isEmpty());
        // One that plays nothing goes by what it does.
        const auto called = [](const char *code) { Sculpture s; s.stack.push_back(makeTotem(QString::fromUtf8(code))); return Canvas::titleOf(s); };
        QCOMPARE(called("(share ((root 110)))"), QStringLiteral("shares names"));
        QCOMPARE(called("(when (zmod clock 8)\n  (rotate (of 1 line) 1))"), QStringLiteral("rewrites"));
        QCOMPARE(called("(lift 3)"), QStringLiteral("no sound"));
        // From far off, each of a big piece's names has a place of its own, and stays the size it was.
        w->openExample(QStringLiteral("electropop"));
        c->fit();
        c->grab();
        QList<QRectF> all;
        for (const Sculpture &s : c->document().sculptures) if (s.foot) { QVERIFY(!s.name.isEmpty()); all << c->titleAt(s.id); }
        QCOMPARE(all.size(), 11);
        for (int i = 0; i < all.size(); ++i) {
            QCOMPARE(all[i].height(), 17.0);
            for (int k = 0; k < i; ++k) QVERIFY(!all[i].intersects(all[k]));
        }
    }
    void wordsAreReadOrLeftOut() {
        w->openExample(QStringLiteral("clockwork"));
        c->fit();
        c->grab();
        QVERIFY(c->wordsShown() && c->wordsDrawn() >= 4);
        c->zoomBy(0.4 / c->zoom());
        c->grab();
        QVERIFY(!c->wordsShown());
        QCOMPARE(c->wordsDrawn(), 0);
        // Those of what is selected are still there.
        for (const Part &p : c->document().sculptures[0].stack) if (p.kind == Kind::Cam && p.cam == CamKind::Shine) c->select(p.id);
        QVERIFY(c->selected());
        c->grab();
        QCOMPARE(c->wordsDrawn(), 1);
    }
    void beltsRunUnderTheLand() {
        w->openExample(QStringLiteral("arpeggios-in-phase"));
        c->fit();
        double feet = 0;
        for (const Sculpture &s : c->document().sculptures) if (s.foot) feet = std::max(feet, c->footAt(s.id).y());
        int belts = 0;
        for (const Sculpture &s : c->document().sculptures) {
            if (!s.belt) continue;
            ++belts;
            QVERIFY(c->beltAt(s.id).y() > feet);
            // Where they all share one run, it is the belt of the foot above that is taken hold of.
            QTest::mouseMove(c, c->beltAt(s.id).toPoint());
            QTest::mouseClick(c, Qt::LeftButton, {}, c->beltAt(s.id).toPoint());
            QCOMPARE(c->selected(), s.id);
        }
        QCOMPARE(belts, 8);
    }
    void whatSoundsIsLit() {
        c->holdAt({});
        w->openExample(QStringLiteral("acid"));
        c->fit();
        QTRY_VERIFY(!w->running());
        const auto lit = [&] { float most = 0; for (const Canvas::Block &b : c->skyline()) most = std::max(most, b.lit); return most; };
        c->grab();
        QCOMPARE(lit(), 0.0f);
        w->play();
        const bool shone = QTest::qWaitFor([&] { c->grab(); return lit() > 0.4f; }, 6000);
        QVERIFY2(shone, qPrintable(QStringLiteral("running %1, at turn %2, brightest %3").arg(w->running()).arg(c->floorTurns()).arg(lit())));
        w->stop();
        QTRY_VERIFY_WITH_TIMEOUT((c->grab(), lit() == 0.0f), 3000);
    }
    void theBenchOpensOverTheFloor() {
        QVERIFY(!w->bench->isVisible());
        QCOMPARE(c->covered(), 0);
        const int tall = c->height();
        const PartId gear = c->document().sculptures[1].stack[0].id, foot = c->document().sculptures[0].id;
        const QPointF was = c->partCentre(gear);
        c->select(gear);
        QVERIFY(w->bench->isVisible());
        QCOMPARE(c->covered(), w->bench->height());
        QCOMPARE(c->height(), tall);
        QCOMPARE(c->partCentre(gear), was);                    // nothing moves for it
        c->select(0);
        QVERIFY(!w->bench->isVisible());
        // But what it comes down on is brought up from under it.
        c->centreOn(QPointF(0, -tall / 2 / c->zoom() + 60 / c->zoom()));
        QVERIFY(c->footAt(foot).y() > tall - 128);
        c->select(foot);
        QTRY_VERIFY(c->footAt(foot).y() < tall - 128);
    }
private:
    // The menu that a right click opens at a place, as the words on it. what: the one to take.
    QStringList rightClick(QPoint p, const QString &what = {}) {
        QContextMenuEvent ev(QContextMenuEvent::Mouse, p, c->mapToGlobal(p));
        QApplication::sendEvent(c, &ev);
        auto *m = c->findChild<QMenu *>(QStringLiteral("menu"));
        if (!m) return {};
        QStringList all;
        QAction *pick = nullptr;
        QList<QAction *> acts = m->actions();
        if (QMenu *whole = m->findChild<QMenu *>(QStringLiteral("whole"))) acts += whole->actions();
        for (QAction *a : std::as_const(acts)) {
            const QString text = a->text().section(u'\t', 0, 0);
            if (!a->isSeparator() && a->isEnabled()) all << text;
            if (!pick && text == what && a->isEnabled()) pick = a;
        }
        if (pick) pick->trigger();
        m->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        return all;
    }
    bool choosing() const { return c->chooser() && c->chooser()->isVisible(); }
    void take(const QString &q) { c->chooser()->setQuery(q); c->chooser()->accept(); }
    QPoint openFloor() const { return QPoint(c->width() - 120, c->height() - 160); }

private Q_SLOTS:
    void rightClickPlacesATotem() {
        const Document was = c->document();
        QTest::qWait(30);                                       // it is fitted to the window as it is first drawn
        c->zoomBy(0.5);                                         // room beside what is there
        const QPoint p = openFloor();
        const QStringList all = rightClick(p, QStringLiteral("New Totem…"));
        for (const char *want : {"New Totem…", "New Part…", "New Foot", "Fit Everything", "Run"}) QVERIFY2(all.contains(QString::fromUtf8(want)), want);
        QVERIFY(choosing());
        QVERIFY(c->document() == was);                          // nothing is there until it is chosen
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
        QVERIFY(!choosing() && c->document() == was);
        rightClick(p, QStringLiteral("New Totem…"));
        take(QStringLiteral("kick"));
        QCOMPARE(c->document().sculptures.size(), was.sculptures.size() + 1);
        const Sculpture s = c->document().sculptures.back();
        QVERIFY(s.foot && s.stack.size() == 1);                 // on a foot, so that it plays
        QCOMPARE(c->selected(), s.stack[0].id);
        QCOMPARE(QString(s.stack[0].code).simplified(), QStringLiteral("(when (zmod clock 4) (play kick))"));
        QCOMPARE(c->fault(s.stack[0].id), QString());
        // And where the land was clicked, on top of it. So it does when the sky over it is clicked.
        QVERIFY(std::fabs(c->seatAt({{s.id, 0}, 0}).x() - p.x()) < 1);
        QCOMPARE(s.y, was.sculptures[0].y);
        c->undo();
        c->select(0);
        rightClick(QPoint(p.x(), 60), QStringLiteral("New Totem…"));
        take(QStringLiteral("kick"));
        QCOMPARE(c->document().sculptures.back().y, was.sculptures[0].y);
        c->undo();
        QVERIFY(c->document() == was);
        // Whatever can be written can be typed, and what cannot be read is not offered.
        c->select(0);
        QTest::mouseDClick(c, Qt::LeftButton, {}, p);
        QVERIFY(choosing());
        c->chooser()->setQuery(QStringLiteral("(play hat"));
        QVERIFY(c->chooser()->labels().isEmpty());
        take(QStringLiteral("(play hat)"));
        QCOMPARE(c->selectedPart()->code, QStringLiteral("(play hat)"));
        c->undo();
        // Nor does it stand in anything: a second at the same place goes beside the first.
        for (int i = 0; i < 2; ++i) { rightClick(p, QStringLiteral("New Totem…")); if (!choosing()) { c->select(0); QTest::keyClick(c, Qt::Key_N); } take(QStringLiteral("tune")); c->select(0); }
        const auto &all2 = c->document().sculptures;
        QCOMPARE(all2.size(), was.sculptures.size() + 2);
        QVERIFY(std::fabs(all2.back().x - all2[all2.size() - 2].x) > 100);
    }
    void rightClickPlacesParts() {
        const size_t was = c->document().sculptures.size();
        rightClick(openFloor(), QStringLiteral("New Part…"));
        QVERIFY(choosing());
        QVERIFY(!c->chooser()->labels().contains(QStringLiteral("casting")));
        take(QStringLiteral("clap"));
        QCOMPARE(c->document().sculptures.size(), was + 1);
        const PartId drum = c->selected(), on = c->document().sculptureOf(drum);
        const auto stack = [&] { return c->document().sculpture(on)->stack; };
        QVERIFY(c->document().sculpture(on)->foot && stack()[0].kind == Kind::Drum);
        // On top of it and underneath it, by the menu and by the keys.
        const QStringList all = rightClick(c->partCentre(drum).toPoint(), QStringLiteral("Put a Part Underneath…"));
        for (const char *want : {"Put a Totem on Top…", "Put a Part on Top…", "Pick Up", "Duplicate", "Take Away", "Set Down on the Floor", "Put the Brake On", "Cast It"}) QVERIFY2(all.contains(QString::fromUtf8(want)), want);
        take(QStringLiteral("lift"));
        QCOMPARE(stack().size(), size_t(2));
        QVERIFY(stack()[0].kind == Kind::Cam && stack()[1].id == drum);
        c->select(drum);
        QTest::keyClick(c, Qt::Key_N);
        QVERIFY(choosing());
        take(QStringLiteral("echo"));
        QVERIFY(stack().size() == 3 && stack()[2].kind == Kind::Totem);
        c->select(on);
        QTest::keyClick(c, Qt::Key_P);
        take(QStringLiteral("yoke"));
        QVERIFY(stack().size() == 4 && stack()[3].kind == Kind::Yoke);
        rightClick(c->partCentre(stack()[3].id).toPoint(), QStringLiteral("Put on the Right Arm…"));
        QVERIFY(choosing());
        take(QStringLiteral("hat"));
        QCOMPARE(stack()[3].right.size(), size_t(1));
        // A new foot by itself.
        c->select(0);
        c->fit();
        rightClick(QPoint(c->width() / 2, 60), QStringLiteral("New Foot"));
        QCOMPARE(c->document().sculptures.size(), was + 2);
        QVERIFY(c->document().sculptures.back().foot && c->document().sculptures.back().stack.empty());
        QCOMPARE(c->selected(), c->document().sculptures.back().id);
    }
    void pickedUpAndPutDown() {
        Document d;
        Stack one{makeGear(GearKind::Ratio), makeDrum(QStringLiteral("kick"))}, two{makeDrum(QStringLiteral("hat"))};
        d.renumber(one); d.renumber(two);
        const PartId gear = one[0].id, kick = one[1].id, hat = two[0].id;
        d.stand(one, -200, 0, true); d.stand(two, 200, 0, true);
        c->setDocument(d);
        QTest::qWait(30);                                       // it is fitted to the window as it is first drawn
        const Document was = c->document();
        const PartId right = was.sculptures[1].id;
        // Taken with a click and put down with another. The button is up in between.
        rightClick(c->partCentre(kick).toPoint(), QStringLiteral("Pick Up"));
        QVERIFY(c->pickedUp());
        QVERIFY(c->document() == was);
        const QPoint to = (c->seatAt({{right, 0}, 1})).toPoint();
        QTest::mouseMove(c, to);
        QTest::mouseClick(c, Qt::LeftButton, {}, to);
        QVERIFY(!c->pickedUp());
        QCOMPARE(c->document().sculpture(right)->stack.size(), size_t(2));
        QCOMPARE(c->selected(), kick);
        c->undo();
        // Escape and the right button put it back.
        c->select(kick);
        QTest::keyClick(c, Qt::Key_X);
        QVERIFY(c->pickedUp());
        QTest::keyClick(c, Qt::Key_Escape);
        QVERIFY(!c->pickedUp() && c->document() == was);
        QTest::keyClick(c, Qt::Key_X);
        QVERIFY(rightClick(to).isEmpty());
        QVERIFY(!c->pickedUp() && c->document() == was);
        // By the keys alone: the first place to the right of where it is.
        c->select(kick);
        QTest::keyClick(c, Qt::Key_X);
        QTest::keyClick(c, Qt::Key_Right);
        QTest::keyClick(c, Qt::Key_Return);
        QVERIFY(!c->pickedUp());
        QCOMPARE(c->document().sculptureOf(kick), right);
        QCOMPARE(c->document().sculptureOf(gear), was.sculptures[0].id);
        c->undo();
        // Set down on the floor with what it holds up, and a foot put under it again.
        c->select(gear);
        QTest::keyClick(c, Qt::Key_D, Qt::ShiftModifier);
        const PartId loose = c->document().sculptureOf(gear);
        QVERIFY(loose != was.sculptures[0].id && !c->document().sculpture(loose)->foot);
        QCOMPARE(c->document().sculptureOf(kick), loose);
        const double base = c->partCentre(gear).y();
        QTest::keyClick(c, Qt::Key_A);
        QVERIFY(c->document().sculpture(loose)->foot);
        QVERIFY(std::fabs(c->partCentre(gear).y() - base) < 1);
        QTest::keyClick(c, Qt::Key_A);
        QVERIFY(c->document().sculpture(loose)->braked);
        for (int i = 0; i < 3; ++i) c->undo();
        QVERIFY(c->document() == was);
        // Left goes to what a part stands on, and right to what is on that. Tab goes from stack to stack, and D copies.
        c->select(hat);
        QTest::keyClick(c, Qt::Key_Left);
        QCOMPARE(c->selected(), right);
        QTest::keyClick(c, Qt::Key_Tab);
        QCOMPARE(c->selected(), was.sculptures[0].id);
        QTest::keyClick(c, Qt::Key_Tab);
        QTest::keyClick(c, Qt::Key_Right);
        QCOMPARE(c->selected(), hat);
        QTest::keyClick(c, Qt::Key_D);
        QCOMPARE(c->document().count(), was.count() + 1);
        c->undo();
        // Level ground: every foot as low as the lowest, and none to the side.
        c->edit([&](Document &x) { x.sculptures[0].y = 120; return true; });
        QTest::keyClick(c, Qt::Key_G);
        QCOMPARE(c->document().sculptures[1].y, 120.0);
        QCOMPARE(c->document().sculptures[1].x, 200.0);
    }
    void blocksPickedUpAndControlsHidden() {
        Document d;
        Stack one{makeTotem(QStringLiteral("(when (zmod clock 4) (play kick) (play hat))"))}, two{makeTotem(QStringLiteral("(when (zmod clock 8) (play clap))"))};
        d.renumber(one); d.renumber(two);
        const PartId a = one[0].id, b = two[0].id;
        d.stand(one, -200, 0, true); d.stand(two, 200, 0, true);
        c->setDocument(d);
        QTest::qWait(30);                                       // it is fitted to the window as it is first drawn
        c->select(a);
        QTest::qWait(700);
        const QStringList all = rightClick(c->blockAt(a, QStringLiteral("(play hat)")).toPoint(), QStringLiteral("Pick Up"));
        QVERIFY(all.contains(QStringLiteral("Put a Totem on Top…")));             // in the menu inside it
        QVERIFY(c->pickedUp());
        const QPoint to = (c->blockAt(b, QStringLiteral("(play clap)")) + QPointF(0, 17)).toPoint();
        QTest::mouseMove(c, to);
        QTest::mouseClick(c, Qt::LeftButton, {}, to);
        QVERIFY(!c->pickedUp());
        QVERIFY(!c->document().part(a)->code.contains(QStringLiteral("hat")));
        QVERIFY2(c->document().part(b)->code.contains(QStringLiteral("hat")), qPrintable(c->document().part(b)->code));
        // H leaves only the floor, and brings the rest back.
        QTest::keyClick(c, Qt::Key_H);
        QVERIFY(c->bare() && !w->bench->isVisible() && !w->navigator->isVisible() && !w->findChild<QToolBar *>()->isVisible());
        c->select(0);
        rightClick(QPoint(40, 300), QStringLiteral("New Totem…"));               // where the rack was is floor now
        QVERIFY(choosing());
        QTest::keyClick(c->chooser()->findChild<QLineEdit *>(), Qt::Key_Escape);
        QTest::keyClick(c, Qt::Key_H);
        QVERIFY(!c->bare() && w->navigator->isVisible() && w->findChild<QToolBar *>()->isVisible());
        c->select(a);
        QVERIFY(w->bench->isVisible());
    }
    void comingNear() {
        w->openExample(QStringLiteral("arpeggios-in-phase"));
        c->fit();
        const double far = c->zoom();
        QVERIFY(far < 0.5);
        auto *map = w->navigator->overview();
        QVERIFY(!map->isVisible());                            // all of it is in sight
        // Clicking twice on a stack brings that one near, at the place that was clicked.
        const Sculpture &bass = c->document().sculptures[3];
        const PartId totem = bass.stack[1].id;
        const QPointF at = c->partCentre(totem);
        QTest::mouseClick(c, Qt::LeftButton, {}, at.toPoint());
        QTest::mouseDClick(c, Qt::LeftButton, {}, at.toPoint());
        QVERIFY(c->zoom() >= 1);
        QVERIFY(!c->chooser());                                // from so far off, it was no block that was meant
        QVERIFY(QRectF(c->rect()).contains(c->partCentre(totem)));
        QVERIFY(map->isVisible());
        QVERIFY(!w->navigator->geometry().intersects(w->bench->geometry()));
        // Drag the map, and the floor goes along.
        const QPointF before = c->inView().center();
        const QPoint grip = map->map().map(before).toPoint();
        QTest::mousePress(map, Qt::LeftButton, {}, grip);
        QTest::mouseMove(map, grip + QPoint(-20, 0));
        QTest::mouseRelease(map, Qt::LeftButton, {}, grip + QPoint(-20, 0));
        QVERIFY(c->inView().center().x() < before.x() - 100);
        // The buttons.
        const auto button = [&](const char *n) { w->navigator->findChild<QToolButton *>(QString::fromLatin1(n))->click(); };
        button("scale");
        QCOMPARE(c->zoom(), 1.0);
        button("zoomin");
        QCOMPARE(c->zoom(), 1.25);
        button("zoomout");
        QCOMPARE(c->zoom(), 1.0);
        c->select(0);
        button("fit");
        QCOMPARE(c->zoom(), far);
        QVERIFY(!map->isVisible());
        // F goes to what is selected.
        c->select(totem);
        QTest::keyClick(w.get(), Qt::Key_F);
        QVERIFY(c->zoom() >= 1);
    }
    void theHourFollowsTheMusic() {
        Scene s;
        const auto play = [&](double amp, int beats) { double most = 0; for (int i = 0; i < beats; ++i) { s.heard(amp); s.beat(); const double was = s.hour(); s.sail(1); most = std::max(most, std::fabs(s.hour() - was)); } return most; };
        QVERIFY(!s.sailing());
        QVERIFY(play(0.4, 100) < 0.013);                            // never faster than a night in twenty bars
        const double quiet = s.hour();
        QVERIFY(quiet > 0.1 && quiet < 0.4);
        play(6, 200);
        QVERIFY(s.hour() > 0.95);                                   // loud: night
        s.rest();
        for (int i = 0; i < 400; ++i) s.sail(1);
        QCOMPARE(s.hour(), 0.0);                                    // and back to dawn, where it rests
        QVERIFY(!s.sailing());
        // In the window: it goes on as the piece plays, and turns back when that stops.
        c->holdAt({});
        w->openExample(QStringLiteral("electropop"));
        w->canvas->edit([](Document &d) { d.bpm = 300; return true; });
        w->play();
        QTRY_VERIFY(w->running());
        QTRY_VERIFY_WITH_TIMEOUT(w->canvas->scene().hour() > 0.002, 8000);
        w->stop();
        QTRY_COMPARE_WITH_TIMEOUT(w->canvas->scene().goal(), 0.0, 3000);
        w->canvas->setSaved();
    }
    void blocksAreChosen() {
        QList<PartId> t = floorOf({QStringLiteral("(when ? (play kick))")});
        QVERIFY(c->document().part(t[0])->code == QStringLiteral("(when ? (play kick))"));
        c->edit([&](Document &d) { Part *p = d.part(t[0]); p->code.clear(); return write(*p, QStringLiteral("(when ? (play kick))")); });
        pick(t[0]);
        const auto shown = [&] { return c->chooser() && c->chooser()->isVisible(); };
        QTest::mouseClick(c, Qt::LeftButton, {}, at(t[0], "?").toPoint());
        QVERIFY(shown());
        const QStringList tests = c->chooser()->labels();
        for (const char *yes : {"zmod", "<", "not", "true", "below"}) QVERIFY2(tests.contains(QString::fromLatin1(yes)), qPrintable(QString::fromLatin1(yes) + u' ' + tests.join(u' ')));
        for (const char *no : {"+", "list", "play kick", "lift", "clock"}) QVERIFY2(!tests.contains(QString::fromLatin1(no)), no);
        c->chooser()->setQuery(QStringLiteral("zm"));
        QCOMPARE(c->chooser()->labels().first(), QStringLiteral("zmod"));
        c->chooser()->accept();
        QCOMPARE(on(t[0]), QStringLiteral("(when (zmod clock 4) (play kick))"));
        QVERIFY(c->document().part(t[0])->draft.isEmpty());
        // Anything that can be written there can be typed.
        rightClick(c->numberAt(t[0], 0).toPoint(), QStringLiteral("Change For…"));
        QVERIFY(shown());
        c->chooser()->setQuery(QStringLiteral("nonsense("));
        QVERIFY(c->chooser()->labels().isEmpty());
        c->chooser()->setQuery(QStringLiteral("12"));
        c->chooser()->accept();
        QCOMPARE(on(t[0]), QStringLiteral("(when (zmod clock 12) (play kick))"));
        // N adds to the end of it. What is typed then is looked for, the letter n and the space too, and neither adds another nor starts the piece.
        c->select(t[0]);                                        // the whole of it, and no block on it
        QTest::keyClick(c, Qt::Key_N);
        QVERIFY(shown());
        auto *box = c->chooser()->findChild<QLineEdit *>();
        QCOMPARE(QApplication::focusWidget(), box);
        for (const char k : {'p', ' ', 'n'}) QTest::keyClick(QApplication::focusWidget(), k);
        QCOMPARE(box->text(), QStringLiteral("p n"));
        QVERIFY(!w->running());
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
        QVERIFY(!shown());
        QCOMPARE(QApplication::focusWidget(), static_cast<QWidget *>(c));
        // A click anywhere else shuts it.
        c->select(t[0]);                                        // the whole of it, and no block on it
        QTest::keyClick(c, Qt::Key_N);
        QVERIFY(shown());
        QTest::mouseClick(c, Qt::LeftButton, {}, at(t[0], "(play kick)").toPoint());
        QVERIFY(!shown());
        QCOMPARE(c->selected(), t[0]);
        c->select(t[0]);                                        // the whole of it, and no block on it
        QTest::keyClick(c, Qt::Key_N);
        QVERIFY(shown());
        QVERIFY(c->chooser()->labels().contains(QStringLiteral("play hat")) && !c->chooser()->labels().contains(QStringLiteral("+")));
        c->chooser()->setQuery(QStringLiteral("lift"));
        c->chooser()->accept();
        QVERIFY(on(t[0]).endsWith(QStringLiteral("(lift (cycle (list 0 3 7 12)))")));
        // Down goes to the next, a click takes the one clicked, and the box says which is chosen for a screen reader. There are no rows for one to hold.
        c->select(t[0]);                                        // the whole of it, and no block on it
        QTest::keyClick(c, Qt::Key_N);
        QVERIFY(shown());
        QVERIFY(box->accessibleDescription().startsWith(c->chooser()->labels()[0]));
        QTest::keyClick(box, Qt::Key_Down);
        QVERIFY(box->accessibleDescription().startsWith(c->chooser()->labels()[1]));
        QVERIFY(c->chooser()->findChildren<QAbstractItemView *>().isEmpty());
        QWidget *rows = c->chooser()->findChild<QAbstractScrollArea *>()->viewport();
        QTest::mouseClick(rows, Qt::LeftButton, {}, QPoint(40, 2 * (rows->fontMetrics().height() + 6) + 5));
        QVERIFY(!shown());
        QVERIFY2(on(t[0]).endsWith(QStringLiteral("(play hat)")), qPrintable(on(t[0])));
        c->undo();
        // And the menu on a block does the rest.
        const auto menu = [&](const char *text, const QString &what) {
            const QPoint p = at(t[0], text).toPoint();
            QContextMenuEvent ev(QContextMenuEvent::Mouse, p, c->mapToGlobal(p));
            QApplication::sendEvent(c, &ev);
            auto *m = c->findChild<QMenu *>(QStringLiteral("menu"));
            if (!m) return QStringList();
            QStringList all;
            QAction *pick = nullptr;
            for (QAction *a : m->actions()) { const QString is = a->text().section(u'\t', 0, 0); if (!a->isSeparator()) all << is; if (is == what) pick = a; }
            if (pick) pick->trigger();
            m->close();
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            return all;
        };
        QStringList all = menu("(play kick)", QStringLiteral("Add Inside…"));
        for (const char *want : {"Change For…", "Put Round It…", "Add Before…", "Add After…", "Add Inside…", "Lay on the Floor", "Throw Away"}) QVERIFY2(all.contains(QString::fromUtf8(want)), want);
        QVERIFY(shown());
        QVERIFY(c->chooser()->labels().contains(QStringLiteral(":amp")));
        c->chooser()->setQuery(QStringLiteral(":amp"));
        c->chooser()->accept();
        QVERIFY2(on(t[0]).contains(QStringLiteral("(play kick :amp ")), qPrintable(on(t[0])));
        menu("(zmod clock 12)", QStringLiteral("Put Round It…"));
        QVERIFY(shown());
        c->chooser()->setQuery(QStringLiteral("not"));
        c->chooser()->accept();
        QVERIFY2(on(t[0]).startsWith(QStringLiteral("(when (not (zmod clock 12))")), qPrintable(on(t[0])));
        // Another sound, and what it has no use for comes off.
        c->edit([&](Document &d) { return write(*d.part(t[0]), QStringLiteral("(play sine :freq 330 :amp 0.1)")); });
        all = menu("sine", QStringLiteral("Another Sound…"));
        QVERIFY(shown());
        c->chooser()->setQuery(QStringLiteral("kick"));
        c->chooser()->accept();
        QVERIFY2(on(t[0]).startsWith(QStringLiteral("(play kick")) && on(t[0]).contains(QStringLiteral(":amp 0.1")), qPrintable(on(t[0])));
        QCOMPARE(c->fault(t[0]), QString());
        menu("(play kick :amp 0.1)", QStringLiteral("Throw Away"));
        if (on(t[0]) != QString()) menu(qPrintable(on(t[0])), QStringLiteral("Throw Away"));
        QCOMPARE(on(t[0]), QString());                                                  // an empty totem on a foot stays, to be built on
        QTest::keyClick(c, Qt::Key_N);
        QVERIFY(shown());
        c->chooser()->setQuery(QStringLiteral("play hat"));
        c->chooser()->accept();
        QCOMPARE(on(t[0]), QStringLiteral("(play hat)"));
    }

private:
    // ---- The keys, as they are in Totems

    void key(Qt::Key k, Qt::KeyboardModifiers m = {}) { QTest::keyClick(c, k, m); }
    QLineEdit *editor() const { auto *e = c->findChild<QLineEdit *>(QStringLiteral("editor")); return e && e->isVisible() ? e : nullptr; }
    void type(const QString &text, Qt::Key end = Qt::Key_Return) { QVERIFY(editor()); editor()->setText(text); QTest::keyClick(editor(), end); }

private Q_SLOTS:
    void arrowsAndTabReadTheTotems() {
        const QList<PartId> t = floorOf({QStringLiteral("(when (zmod clock 4) (play kick :amp 0.5))"), QStringLiteral("(play hat)")});
        QTest::qWait(30);
        c->select(0);
        key(Qt::Key_Tab);
        QCOMPARE(c->selected(), t[0]);
        QCOMPARE(c->selectedBlock(), QString());                // the whole of it
        // Down reads what is on it from the top, one word at a time.
        QStringList read;
        for (int i = 0; i < 8; ++i) { key(Qt::Key_Down); read << c->selectedBlock().simplified(); QCOMPARE(c->selected(), t[0]); }
        QCOMPARE(read, (QStringList{QStringLiteral("(when (zmod clock 4) (play kick :amp 0.5))"), QStringLiteral("(zmod clock 4)"), QStringLiteral("clock"), QStringLiteral("4"), QStringLiteral("(play kick :amp 0.5)"),
                                    QStringLiteral("kick"), QStringLiteral(":amp 0.5"), QStringLiteral("0.5")}));
        // Left goes out, and right in.
        key(Qt::Key_Left); QCOMPARE(c->selectedBlock(), QStringLiteral(":amp 0.5"));
        key(Qt::Key_Left); QVERIFY(c->selectedBlock().startsWith(QStringLiteral("(play")));
        key(Qt::Key_Right); QCOMPARE(c->selectedBlock(), QStringLiteral("kick"));
        key(Qt::Key_Right); QCOMPARE(c->selectedBlock(), QStringLiteral("kick"));                       // there is nothing in it
        for (int i = 0; i < 3; ++i) key(Qt::Key_Left);
        QCOMPARE(c->selectedBlock(), QString());
        QCOMPARE(c->selected(), t[0]);
        // Tab goes on to the next, from anywhere in it, and round again.
        key(Qt::Key_Down);
        key(Qt::Key_Tab); QCOMPARE(c->selected(), t[1]);
        QVERIFY(c->hasFocus() || !QApplication::focusWidget());
        key(Qt::Key_Tab); QCOMPARE(c->selected(), t[0]);
        key(Qt::Key_Backtab, Qt::ShiftModifier); QCOMPARE(c->selected(), t[1]);
        // A click selects the block that is clicked, at once.
        c->select(0);
        QTest::mouseClick(c, Qt::LeftButton, {}, at(t[1], "(play hat)").toPoint());
        QCOMPARE(c->selectedBlock(), QStringLiteral("(play hat)"));
    }
    void enterChangesABlock() {
        const QList<PartId> t = floorOf({QStringLiteral("(let ((steps (list 220 330))) (when (zmod clock 4) (play sine :freq (at steps clock) :amp 0.5)))"), QStringLiteral("(when ? (play kick))")});
        QTest::qWait(30);
        const auto to = [&](PartId id, const QString &text) { c->select(id); for (int i = 0; i < 40 && c->selectedBlock().simplified() != text; ++i) key(Qt::Key_Down); QCOMPARE(c->selectedBlock().simplified(), text); };
        // A number is typed over where it stands.
        to(t[0], QStringLiteral("4"));
        key(Qt::Key_Return);
        QVERIFY(editor());
        QCOMPARE(editor()->text(), QStringLiteral("4"));
        type(QStringLiteral("8"));
        QVERIFY(!editor());
        QVERIFY(on(t[0]).contains(QStringLiteral("(zmod clock 8)")));
        QCOMPARE(c->selectedBlock(), QStringLiteral("8"));
        // Escape leaves it. What cannot go there is said, and stays to be put right.
        key(Qt::Key_Return);
        type(QStringLiteral("5"), Qt::Key_Escape);
        QVERIFY(!editor() && on(t[0]).contains(QStringLiteral("(zmod clock 8)")));
        QString said;
        const auto listen = connect(c, &Canvas::said, this, [&](const QString &s) { if (!s.isEmpty()) said = s; });
        key(Qt::Key_Return);
        type(QStringLiteral("nobody"));
        QVERIFY(editor());
        QCOMPARE(said, QStringLiteral("Nothing here is called nobody"));
        type(QStringLiteral("8 8"));
        QVERIFY(editor());
        QTest::keyClick(editor(), Qt::Key_Escape);
        // Alt with the arrows steps it, and does not move the totem.
        const auto where = c->document().find(t[0]);
        QVERIFY(c->nudge(1));
        QVERIFY(on(t[0]).contains(QStringLiteral("(zmod clock 9)")));
        QVERIFY(c->document().find(t[0])->index == where->index);
        c->undo();
        to(t[0], QStringLiteral("0.5"));
        QVERIFY(c->nudge(-1));
        QVERIFY(on(t[0]).contains(QStringLiteral(":amp 0.49")));
        c->undo();
        // A name changes wherever it is used, or not at all.
        to(t[0], QStringLiteral("(steps (list 220 330))"));
        key(Qt::Key_Return);
        type(QStringLiteral("clock"));
        QVERIFY(editor());
        type(QStringLiteral("tune"));
        QVERIFY(!editor());
        QVERIFY2(on(t[0]).contains(QStringLiteral("((tune (list 220 330)))")) && on(t[0]).contains(QStringLiteral("(at tune clock)")) && !on(t[0]).contains(QStringLiteral("steps")), qPrintable(on(t[0])));
        // A sound has a list, and so has an empty place, which is where Enter on what it is in goes.
        to(t[0], QStringLiteral("sine"));
        key(Qt::Key_Return);
        QVERIFY(choosing());
        QTest::keyClick(c->chooser()->findChild<QLineEdit *>(), Qt::Key_Escape);
        c->select(t[1]);
        key(Qt::Key_Down);
        key(Qt::Key_Return);
        QVERIFY(choosing());
        QCOMPARE(c->selectedBlock(), QStringLiteral("?"));
        take(QStringLiteral("not"));
        QCOMPARE(on(t[1]), QStringLiteral("(when (not (zmod clock 4)) (play kick))"));
        QCOMPARE(c->selectedBlock(), QStringLiteral("(not (zmod clock 4))"));
        // Double-clicking is the same as Enter.
        QTest::mouseDClick(c, Qt::LeftButton, {}, c->numberAt(t[1], 0).toPoint());
        QTest::mouseRelease(c, Qt::LeftButton, {}, c->numberAt(t[1], 0).toPoint());
        QVERIFY(editor());
        type(QStringLiteral("2"), Qt::Key_Tab);
        QVERIFY(on(t[1]).contains(QStringLiteral("(zmod clock 2)")));
        // On a part that is no totem it goes to the bench, and Escape comes back.
        const PartId drum = [&] { PartId id = 0; c->edit([&](Document &d) { Stack s{makeDrum(QStringLiteral("clap"))}; d.renumber(s); id = s[0].id; return d.stand(std::move(s), 900, 0, true) != 0; }); return id; }();
        c->select(drum);
        bool asked = false;
        const auto bench = connect(c, &Canvas::benchAsked, this, [&] { asked = true; });
        key(Qt::Key_Return);
        QVERIFY(asked);
        QVERIFY(w->focusWidget() && w->bench->isAncestorOf(w->focusWidget()));
        QTest::keyClick(w->focusWidget(), Qt::Key_Escape);
        QCOMPARE(w->focusWidget(), static_cast<QWidget *>(c));
        QCOMPARE(c->selected(), drum);
        c->select(t[0]);
        key(Qt::Key_E);
        QVERIFY(qobject_cast<QPlainTextEdit *>(w->focusWidget()));
        QTest::keyClick(w->focusWidget(), Qt::Key_Escape);
        QCOMPARE(w->focusWidget(), static_cast<QWidget *>(c));
        disconnect(bench);
        disconnect(listen);
    }
    void rFlipsTheView() {
        w->openExample(QStringLiteral("clockwork"));
        QTest::qWait(30);
        const Document was = c->document();
        QList<bool> views;
        const std::function<void(const Stack &)> all = [&](const Stack &s) { for (const Part &p : s) { if (canRound(p)) views << p.round; all(p.left); all(p.right); } };
        const auto look = [&] { views.clear(); for (const Sculpture &s : c->document().sculptures) all(s.stack); return views; };
        auto *flip = w->findChild<QAction *>(QStringLiteral("flip"));
        QVERIFY(flip);
        // One part, and back.
        const Part *part = nullptr;
        for (const Part &p : was.sculptures[0].stack) if (canRound(p)) { part = &p; break; }
        QVERIFY(part && !part->round);
        c->select(part->id);
        key(Qt::Key_R);
        QVERIFY(c->document().part(part->id)->round);
        QCOMPARE(look().count(true), 1);
        QCOMPARE(c->selected(), part->id);
        key(Qt::Key_R);
        QVERIFY(c->document() == was);
        // Some of each, with nothing selected: all of them front on, then all side on. Each is one step to undo.
        key(Qt::Key_R);
        c->select(0);
        const double zoom = c->zoom();
        key(Qt::Key_R);
        QVERIFY(!look().contains(false));
        QVERIFY(c->zoom() < zoom);                              // it stands taller now, and is still all in sight
        key(Qt::Key_R);
        QVERIFY(!look().contains(true));
        QCOMPARE(c->zoom(), zoom);
        c->undo();
        QVERIFY(!look().contains(false));
        for (int i = 0; i < 2; ++i) c->undo();
        QCOMPARE(look().count(true), 0);
        // The menu does the same.
        flip->trigger();
        QVERIFY(!look().contains(false));
        // Where words are typed it is only a letter.
        c->select(part->id);
        const QList<PartId> typed = floorOf({QStringLiteral("(when (zmod clock 4) (play hat))")});
        QTest::qWait(30);
        const Document before = c->document();
        c->select(typed[0]);
        key(Qt::Key_E);
        auto *code = qobject_cast<QPlainTextEdit *>(w->focusWidget());
        QVERIFY(code);
        code->selectAll();
        QTest::keyClick(code, Qt::Key_R);
        QCOMPARE(code->toPlainText(), QStringLiteral("r"));
        c->setDocument(before);
        // Nothing to flip on a totem, and it says so.
        const QList<PartId> t = floorOf({QStringLiteral("(play hat)")});
        c->select(t[0]);
        QString said;
        const auto listen = connect(c, &Canvas::said, this, [&](const QString &s) { said = s; });
        key(Qt::Key_R);
        QVERIFY(said.contains(QStringLiteral("front on")));
        disconnect(listen);
    }
    void aSharedNameChangesAbove() {
        Document d;
        Stack one{makeTotem(QStringLiteral("(share ((root 220)))")), makeTotem(QStringLiteral("(when (zmod clock 4) (play sine :freq root))"))};
        d.renumber(one);
        const PartId low = one[0].id, high = one[1].id;
        d.stand(one, 0, 0, true);
        c->setDocument(d);
        QTest::qWait(30);
        c->select(low);
        for (int i = 0; i < 6 && c->selectedBlock() != QStringLiteral("(root 220)"); ++i) key(Qt::Key_Down);
        QCOMPARE(c->selectedBlock(), QStringLiteral("(root 220)"));
        key(Qt::Key_Return);
        type(QStringLiteral("home"));
        QVERIFY2(on(low).contains(QStringLiteral("(home 220)")), qPrintable(on(low)));
        QVERIFY2(on(high).contains(QStringLiteral(":freq home")), qPrintable(on(high)));
        QCOMPARE(c->fault(high), QString());
        c->undo();                                              // one step
        QVERIFY(on(low).contains(QStringLiteral("root")) && on(high).contains(QStringLiteral("root")));
    }
    void blocksPutByTheKeys() {
        const QList<PartId> t = floorOf({QStringLiteral("(when (zmod clock 4) (play kick) (play hat))"), QStringLiteral("(when (zmod clock 8) (play clap))")});
        QTest::qWait(30);
        const Document was = c->document();
        const auto to = [&](PartId id, const QString &text) { c->select(id); for (int i = 0; i < 40 && c->selectedBlock().simplified() != text; ++i) key(Qt::Key_Down); QCOMPARE(c->selectedBlock().simplified(), text); };
        QString said;
        const auto listen = connect(c, &Canvas::said, this, [&](const QString &s) { if (!s.isEmpty()) said = s; });
        // Up to the block before it, and Tab to the place that is wanted.
        to(t[0], QStringLiteral("(play hat)"));
        key(Qt::Key_X);
        QVERIFY(c->pickedUp());
        QVERIFY(c->document() == was);
        const auto until = [&](const QString &words) { for (int i = 0; i < 6 && !said.contains(words); ++i) key(Qt::Key_Tab); QVERIFY2(said.contains(words), qPrintable(said)); };
        for (int i = 0; i < 12 && !said.contains(QStringLiteral(" play.")); ++i) { key(Qt::Key_Down);  }
        until(QStringLiteral("before play"));
        key(Qt::Key_Return);
        QVERIFY(!c->pickedUp());
        QCOMPARE(on(t[0]), QStringLiteral("(when (zmod clock 4) (play hat) (play kick))"));
        QCOMPARE(c->selectedBlock(), QStringLiteral("(play hat)"));
        c->undo();
        // On another totem, after what is there.
        to(t[0], QStringLiteral("(play kick)"));
        key(Qt::Key_X);
        for (int i = 0; i < 30 && c->pickedUp(); ++i) { key(Qt::Key_Down); if (said.contains(QStringLiteral("play")) && said.contains(QStringLiteral("clap"))) break; }
        while (c->pickedUp() && !said.contains(QStringLiteral(" play"))) key(Qt::Key_Up);
        key(Qt::Key_Left);
        for (int i = 0; i < 4; ++i) key(Qt::Key_Left);           // out to the totem, which it can go inside
        QVERIFY2(said.contains(QStringLiteral("inside the totem")), qPrintable(said));
        key(Qt::Key_Return);
        QVERIFY(!c->pickedUp());
        QVERIFY2(on(t[1]).contains(QStringLiteral("(play kick)")), qPrintable(on(t[1])));
        QVERIFY(!on(t[0]).contains(QStringLiteral("kick")));
        QCOMPARE(c->selected(), t[1]);
        QCOMPARE(c->selectedBlock(), QStringLiteral("(play kick)"));
        c->undo();
        // Where it cannot go it stays in the hand, and Escape puts it back.
        to(t[0], QStringLiteral("(play kick)"));
        key(Qt::Key_X);
        key(Qt::Key_Escape);
        QVERIFY(!c->pickedUp() && c->document() == was);
        QCOMPARE(c->selectedBlock(), QStringLiteral("(play kick)"));
        // On the floor, as a totem by itself.
        key(Qt::Key_X);
        until(QStringLiteral("on the floor beside"));
        key(Qt::Key_Return);
        QCOMPARE(c->document().sculptures.size(), was.sculptures.size() + 1);
        QCOMPARE(QString(c->document().sculptures.back().stack[0].code), QStringLiteral("(play kick)"));
        c->undo();
        // A copy, one set down, and one taken away. Then the next is selected.
        to(t[0], QStringLiteral("(play kick)"));
        key(Qt::Key_D);
        QCOMPARE(on(t[0]), QStringLiteral("(when (zmod clock 4) (play kick) (play kick) (play hat))"));
        c->undo();
        to(t[0], QStringLiteral("(play kick)"));
        key(Qt::Key_D, Qt::ShiftModifier);
        QCOMPARE(c->document().sculptures.size(), was.sculptures.size() + 1);
        c->undo();
        to(t[0], QStringLiteral("(play kick)"));
        key(Qt::Key_Backspace);
        QCOMPARE(on(t[0]), QStringLiteral("(when (zmod clock 4) (play hat))"));
        QCOMPARE(c->selectedBlock(), QStringLiteral("(play hat)"));
        c->undo();
        // A control has only so many places. Where there is none it stays in the hand.
        c->edit([&](Document &d) { return write(*d.part(t[0]), QStringLiteral("(when (zmod clock 4) (play kick :amp 0.5))")); });
        to(t[0], QStringLiteral(":amp 0.5"));
        key(Qt::Key_X);
        key(Qt::Key_Up);
        QVERIFY2(said.contains(QStringLiteral("cannot go inside")), qPrintable(said));
        key(Qt::Key_Return);
        QVERIFY(c->pickedUp());
        for (int i = 0; i < 30 && !said.contains(QStringLiteral("goes inside play")); ++i) key(Qt::Key_Down);
        key(Qt::Key_Return);
        QCOMPARE(on(t[1]), QStringLiteral("(when (zmod clock 8) (play clap :amp 0.5))"));
        QVERIFY2(!c->pickedUp(), qPrintable(said));
        c->undo();
        c->undo();
        // With the whole totem selected, that is what goes.
        c->select(t[0]);
        key(Qt::Key_Backspace);
        QVERIFY(!c->document().part(t[0]));
        disconnect(listen);
    }
    void blocksInCastingsAndOnesThatAreRewritten() {
        // A block put on a totem in a casting is on every one of that mould.
        floorOf({QStringLiteral("(when (zmod clock 4) (play kick))"), QStringLiteral("(play hat)")});
        const PartId one = c->document().sculptures[0].stack[0].id, other = c->document().sculptures[1].stack[0].id;
        pick(one);
        c->castSelected();
        c->duplicateSelected();
        QTest::qWait(20);
        QList<PartId> kicks;
        for (PartId id : c->drums()) if (on(id).contains(QStringLiteral("kick"))) kicks << id;
        QCOMPARE(kicks.size(), 2);
        pick(other);
        drag(at(other, "(play hat)"), at(kicks[0], "(play kick)", 13.3 * c->zoom()), Qt::AltModifier);
        for (PartId id : kicks) QCOMPARE(on(id), QStringLiteral("(when (zmod clock 4) (play kick) (play hat))"));
        // What a totem has rewritten is moved as it is now. When it changes in the hand, it stays.
        QList<PartId> t = floorOf({QStringLiteral("(let ((s (list 1 2 3 4))) (when (zmod clock 4) (rotate s 1)) (when (= (at s 0) 3) (play kick)))"), QStringLiteral("(lift ?)")});
        c->holdAt(5.5 / 16);
        c->update();
        QTest::qWait(60);
        QVERIFY2(c->shown().part(t[0])->code.contains(QStringLiteral("(list 3 4 1 2)")) || c->shown().part(t[0])->code.contains(QStringLiteral("(list 2 3 4 1)")), qPrintable(c->shown().part(t[0])->code));
        pick(t[0]);
        const QPoint list = at(t[0], c->shown().part(t[0])->code.contains(QStringLiteral("(list 3")) ? "(list 3 4 1 2)" : "(list 2 3 4 1)").toPoint();
        QVERIFY(!list.isNull());
        QTest::mousePress(c, Qt::LeftButton, {}, list);
        QTest::mouseMove(c, list + QPoint(20, 0));
        c->holdAt(9.5 / 16);
        QTest::qWait(60);
        const Document before = c->document();
        const QPoint out(c->width() - 60, c->height() - 40);
        QTest::mouseMove(c, out);
        QTest::mouseRelease(c, Qt::LeftButton, {}, out);
        QVERIFY(c->document() == before);
    }
    void totemsRewriteWhileItPlays() {
        // Its own list, a cam's steps and a drum, each changed by one totem, on the floor and on the bench, while the piece as it was made stays the same.
        w->setSimulate(true);
        const QString code = QStringLiteral("(let ((mine (list 5 6 7)))\n  (when (= clock 0) (trade mine (of 1)) (park 2))\n  (rotate mine 1))");
        Document d;
        d.bpm = 300;
        Part lift = makeCam(CamKind::Lift, {0, 12}), hat = makeDrum(QStringLiteral("hat"), 4), chief = makeTotem(code, 4);
        hat.pegs = {8, 0, 0, 0};
        for (Part *p : {&lift, &hat, &chief}) p->id = d.fresh();
        const PartId cam = lift.id, drum = hat.id, me = chief.id;
        QVERIFY(d.stand({lift, hat}, 0, 0, true) && d.stand({chief}, 250, 0, true));
        QVERIFY(d.hear(me, cam) && d.hear(me, drum));
        c->holdAt(std::nullopt);
        c->setDocument(d);
        c->select(me);
        QTest::qWait(30);
        auto *button = w->findChild<QToolButton *>(QStringLiteral("rewriting"));
        QVERIFY(button && button->isVisible());
        auto *editor = w->bench->findChild<QPlainTextEdit *>(QStringLiteral("code"));
        QVERIFY(editor);
        c->setFocus();
        QVERIFY(!c->canKeep());
        w->play();
        QTRY_VERIFY(w->running());
        QTRY_VERIFY(c->shown().part(cam)->steps.size() == 3);
        QVERIFY(c->shown().part(drum)->asleep && !c->document().part(drum)->asleep);
        QVERIFY(c->document() == d);
        QTRY_VERIFY(editor->toPlainText().contains(QStringLiteral("(list 12 0)")));                // the bench goes along with it
        QTRY_VERIFY(editor->toPlainText().contains(QStringLiteral("(list 0 12)")));
        // Held, it stays as it is.
        QTest::mouseClick(button, Qt::LeftButton);
        QVERIFY(c->holding() && button->text().contains(QStringLiteral("held")));
        QTest::qWait(250);
        const QString held = c->shown().part(me)->code;
        QTest::qWait(500);
        QCOMPARE(c->shown().part(me)->code, held);
        QTest::mouseClick(button, Qt::LeftButton);
        QTRY_VERIFY(c->shown().part(me)->code != held);
        // Kept, that is how the piece is written, and one step back undoes it.
        QVERIFY(c->canKeep());
        c->keep();
        QCOMPARE(c->document().part(cam)->steps, QList<int>({5, 6, 7}));
        QVERIFY(c->document().part(drum)->asleep);
        QVERIFY(c->document().part(me)->code != code);
        QVERIFY(w->running());
        c->undo();
        QVERIFY(c->document() == d);
        QCOMPARE(c->shown().part(cam)->steps, QList<int>({0, 12}));                                 // what is heard goes back as well, and on from there
        QTRY_VERIFY(!(c->shown().part(me)->code == code));
        // A change by hand elsewhere leaves it alone. One to something rewritten starts from what is seen.
        QVERIFY(c->edit([&](Document &e) { e.part(cam)->b = 2; return true; }));
        QCOMPARE(c->document().part(me)->code, code);
        editor->setFocus();
        editor->setPlainText(QStringLiteral("(let ((mine (list 1 2 3 4)))\n  (rotate mine 1))"));
        QCOMPARE(c->document().part(me)->code, editor->toPlainText());
        QTRY_VERIFY(c->shown().part(me)->code.contains(QStringLiteral("(list 3 4 1 2)")));
        QCOMPARE(editor->toPlainText(), c->document().part(me)->code);                              // and is not written over while it is being written
        // Stopped, it is as it was made, and what it had become can still be kept.
        c->setFocus();
        w->stop();
        QTRY_VERIFY(!w->running());
        QTRY_VERIFY(c->shown().part(me)->code == c->document().part(me)->code);
        QTRY_VERIFY(editor->toPlainText() == c->document().part(me)->code);
        const QString made = c->document().part(me)->code;
        if (c->canKeep()) { c->keep(); QVERIFY(c->document().part(me)->code != made); c->undo(); }
        QCOMPARE(c->document().part(me)->code, made);
        // Asleep is a box on the bench, for a drum as for a totem.
        c->select(drum);
        QTest::qWait(20);
        auto *box = w->bench->findChild<QCheckBox *>(QStringLiteral("asleep"));
        QVERIFY(box);
        const bool was = c->document().part(drum)->asleep;
        box->click();
        QCOMPARE(c->document().part(drum)->asleep, !was);
        // A ring is dragged to a cam, by a totem that rewrites. The two pieces are drawn all through, with nothing wrong.
        for (const char *piece : {"spare-steps", "changing-hands"}) {
            w->openExample(QString::fromLatin1(piece));
            for (double at : {0.0, 1.98, 3.4, 3.9, 6.1}) { c->holdAt(at); c->grab(); for (PartId id : c->drums()) QVERIFY2(c->fault(id).isEmpty(), qPrintable(c->fault(id))); }
            c->holdAt(std::nullopt);
        }
        w->openExample(QStringLiteral("spare-steps"));
        const PartId chief2 = c->document().sculptures[1].stack[0].id, cam2 = c->document().sculptures[0].stack[0].id;
        c->select(chief2);
        drag(c->earAt(chief2), c->partCentre(cam2));                                               // it has hold of it already, so this lets go
        QVERIFY(c->document().part(chief2)->hears.isEmpty());
        c->holdAt(0.6);
        c->grab();
        drag(c->earAt(chief2), c->partCentre(cam2));
        QCOMPARE(c->document().part(chief2)->hears, QList<PartId>{cam2});
        c->holdAt(std::nullopt);
    }
    // The change is tried on the piece as the totems have made it as well as on the piece as it was made, so it has to stand being made twice.
    void aPartFromTheRackLandsOnAPieceThatHasRewrittenItself() {
        w->openExample(QStringLiteral("spare-steps"));
        c->holdAt(3.4);
        c->grab();
        QVERIFY(!c->became().parts.isEmpty());
        const PartId foot = c->document().sculptures[0].id;
        const int had = c->document().count();
        for (const char *name : {"lean", "kick"}) {
            drag(c->rackTile(QString::fromLatin1(name)), c->seatAt({{foot, 0}, 0}) + QPointF(4, -6));
            const Part &p = c->document().sculptures[0].stack[0];
            QCOMPARE(p.kind == Kind::Cam ? camName(p.cam) : p.sound, QString::fromLatin1(name));
            QCOMPARE(c->selected(), p.id);
        }
        QCOMPARE(c->document().count(), had + 2);
        c->holdAt(std::nullopt);
    }
    void chanceAndOnceOnTheBench() {
        const PartId foot = c->document().sculptures[0].id;
        for (const char *name : {"chance", "dice", "once"}) {
            drag(c->rackTile(QString::fromLatin1(name)), c->seatAt({{foot, 0}, 0}) + QPointF(4, -6));
            const PartId id = c->document().sculptures[0].stack[0].id;
            QCOMPARE(c->selected(), id);
            QTest::qWait(20);
            const Part &p = *c->document().part(id);
            QCOMPARE(p.kind == Kind::Cam ? camName(p.cam) : gearName(p.gear), QString::fromLatin1(name));
            c->grab();
            auto *seed = w->bench->findChild<QSpinBox *>(QStringLiteral("throw"));
            QCOMPARE(seed != nullptr, throws(p));
            if (seed) {
                seed->setValue(5);
                w->bench->findChild<QSpinBox *>(QStringLiteral("again after"))->setValue(4);
                QCOMPARE(c->document().part(id)->seed, 5);
                QCOMPARE(c->document().part(id)->again, 4);
            } else {
                w->bench->findChild<QSpinBox *>(QStringLiteral("waits"))->setValue(64);
                w->bench->findChild<QSpinBox *>(QStringLiteral("goes for"))->setValue(0);
                QCOMPARE(label(*c->document().part(id)), QStringLiteral("after 64"));
            }
        }
        // How a cam goes round, and how many steps a lift has to the octave.
        drag(c->rackTile(QStringLiteral("lift")), c->seatAt({{foot, 0}, 0}) + QPointF(4, -6));
        const PartId id = c->document().sculptures[0].stack[0].id;
        QVERIFY(!w->bench->findChild<QSpinBox *>(QStringLiteral("throw")));
        Q_EMIT w->bench->findChild<QComboBox *>(QStringLiteral("way"))->activated(2);
        QCOMPARE(c->document().part(id)->way, Way::Random);
        QTest::qWait(20);
        QVERIFY(w->bench->findChild<QSpinBox *>(QStringLiteral("throw")));
        w->bench->findChild<QSpinBox *>(QStringLiteral("to the octave"))->setValue(19);
        QCOMPARE(c->document().part(id)->octave, 19);
        QCOMPARE(label(*c->document().part(id)), QStringLiteral("19 to the octave · at random"));
        c->grab();
    }
    void aPegOfAnyLength() {
        const PartId drum = c->document().sculptures[0].stack[0].id;
        c->select(drum);
        QTest::qWait(20);
        Strip *strip = w->bench->strip();
        const QPoint at = strip->cell(0).center().toPoint();
        QTest::mousePress(strip, Qt::LeftButton, {}, at);
        QTest::mouseMove(strip, at + QPoint(0, 5));
        QTest::mouseMove(strip, at + QPoint(0, 7));
        QTest::mouseRelease(strip, Qt::LeftButton, {}, at + QPoint(0, 7));
        QCOMPARE(c->document().part(drum)->pegs[0], quint8(kMedium - 2));
        c->undo();
        QCOMPARE(c->document().part(drum)->pegs[0], quint8(kMedium));
    }
    void aToneCamOnTheBench() {
        drag(c->rackTile(QStringLiteral("tone")), c->seatAt({{c->document().sculptures[0].id, 0}, 0}) + QPointF(4, -6));
        const PartId id = c->document().sculptures[0].stack[0].id;
        QVERIFY(isTone(*c->document().part(id)));
        QTest::qWait(20);
        auto *control = w->bench->findChild<QComboBox *>(QStringLiteral("control"));
        QVERIFY(control);
        QCOMPARE(control->currentData().toString(), QStringLiteral("res"));
        QCOMPARE(control->count(), 9);                                                          // level, length, tune, cutoff, resonance, sweep, wave, width, punch
        const int width = control->findData(QStringLiteral("width"));
        control->setCurrentIndex(width);
        Q_EMIT control->activated(width);
        QCOMPARE(c->document().part(id)->control, QStringLiteral("width"));
        QCOMPARE(label(*c->document().part(id)), QStringLiteral("width"));
        Strip *strip = w->bench->strip();
        const QPoint at = strip->cell(0).center().toPoint();
        QTest::mousePress(strip, Qt::LeftButton, {}, at);
        QTest::mouseMove(strip, at + QPoint(0, 8));
        QTest::mouseMove(strip, at + QPoint(0, 15));
        QTest::mouseRelease(strip, Qt::LeftButton, {}, at + QPoint(0, 15));
        QCOMPARE(c->document().part(id)->steps[0], -3);                                         // down, below the drum's own setting
        c->undo();
        c->undo();
        QCOMPARE(c->document().part(id)->control, QStringLiteral("res"));
    }
    void aLeanCamOnTheBench() {
        drag(c->rackTile(QStringLiteral("lean")), c->seatAt({{c->document().sculptures[0].id, 0}, 0}) + QPointF(4, -6));
        const PartId id = c->document().sculptures[0].stack[0].id;
        QCOMPARE(c->document().part(id)->cam, CamKind::Lean);
        QTest::qWait(20);
        Strip *strip = w->bench->strip();
        const auto pull = [&](int cell, QPoint by) {
            const QPoint at = strip->cell(cell).center().toPoint();
            QTest::mousePress(strip, Qt::LeftButton, {}, at);
            QTest::mouseMove(strip, at + by / 2);
            QTest::mouseMove(strip, at + by);
            QTest::mouseRelease(strip, Qt::LeftButton, {}, at + by);
        };
        pull(1, QPoint(-21, 0));                                                                // to the left
        QCOMPARE(c->document().part(id)->steps[1], -3);
        pull(3, QPoint(0, -28));                                                                // up is to the right
        QCOMPARE(c->document().part(id)->steps[3], 4);
        c->undo();
        c->undo();
        QCOMPARE(c->document().part(id)->steps, (QList<int>{-6, 0, 6, 0}));
    }
    void aGlideCamOnTheBench() {
        QVERIFY(c->rackTile(QStringLiteral("foot")).y() + 18 <= c->height());                  // the whole rack is in sight
        drag(c->rackTile(QStringLiteral("glide")), c->seatAt({{c->document().sculptures[0].id, 0}, 0}) + QPointF(4, -6));
        const PartId id = c->document().sculptures[0].stack[0].id;
        QCOMPARE(c->document().part(id)->cam, CamKind::Glide);
        QTest::qWait(20);
        Strip *strip = w->bench->strip();
        const QPoint at = strip->cell(0).center().toPoint();
        QTest::mousePress(strip, Qt::LeftButton, {}, at);
        QTest::mouseMove(strip, at + QPoint(0, 20));
        QTest::mouseMove(strip, at + QPoint(0, 35));
        QTest::mouseRelease(strip, Qt::LeftButton, {}, at + QPoint(0, 35));
        QCOMPARE(c->document().part(id)->steps[0], -7);                                         // down is from below
        c->undo();
        QCOMPARE(c->document().part(id)->steps[0], 0);
    }
    void storeys() {
        const PartId lead = c->document().sculptures[0].id, drum = c->document().sculptures[0].stack[0].id;
        drag(c->rackTile(QStringLiteral("climb")), c->seatAt({{lead, 0}, 0}) + QPointF(4, -6));
        drag(c->rackTile(QStringLiteral("landing")), c->seatAt({{lead, 0}, 2}) + QPointF(0, -6));
        drag(c->rackTile(QStringLiteral("hat")), c->seatAt({{lead, 0}, 3}) + QPointF(0, -8));
        const auto trunk = [&]() -> const Stack & { return c->document().sculpture(lead)->stack; };
        QCOMPARE(trunk().size(), size_t(4));
        const PartId climber = trunk()[0].id, landing = trunk()[2].id, hat = trunk()[3].id;
        QCOMPARE(trunk()[0].cam, CamKind::Climb);
        QCOMPARE(trunk()[2].kind, Kind::Landing);
        QVERIFY(c->flowAt(drum).open());                        // the climb starts at 1
        QVERIFY(!c->flowAt(hat).open());
        c->select(climber);
        QTest::qWait(20);
        auto *opens = w->bench->findChild<QComboBox *>(QStringLiteral("opens"));
        QVERIFY(opens);
        opens->setCurrentIndex(1);
        Q_EMIT opens->activated(1);
        QCOMPARE(c->document().part(climber)->c, 2);
        c->holdAt(1.5);                                        // step 2: only the second storey
        c->seatAt({{lead, 0}, 0});
        QVERIFY(!c->flowAt(drum).open());
        QVERIFY(c->flowAt(hat).open());
        // The whole storey goes down, and what was under it goes up. One undo puts it back.
        c->select(landing);
        c->shiftSelected(-1);
        QCOMPARE(trunk()[1].id, hat);
        QCOMPARE(trunk()[2].id, landing);
        QCOMPARE(trunk()[3].id, drum);
        QCOMPARE(c->selected(), hat);
        c->undo();
        QCOMPARE(trunk()[1].id, drum);
    }
    void brakeAndKeys() {
        const PartId s = c->document().sculptures[0].id, drum = c->document().sculptures[0].stack[0].id;
        c->select(drum);
        c->toggleBrake();
        QVERIFY(c->document().sculpture(s)->braked);
        c->toggleBrake();
        QTest::keyClick(c, Qt::Key_Backspace);
        QVERIFY(c->document().sculpture(s)->stack.empty());
        QCOMPARE(c->selected(), PartId(0));
    }
    void runsAndStops() {
        c->holdAt(std::nullopt);
        w->play();
        QTRY_VERIFY(w->running());
        QTRY_VERIFY(c->floorTurns() > 0.1);
        // An edit while it turns does not start it again.
        const double t = c->floorTurns();
        const Document d = c->document();
        drag(c->partCentre(d.sculptures[1].stack[0].id), c->seatAt({{d.sculptures[0].id, 0}, 0}) + QPointF(4, -6));
        QCOMPARE(c->document().sculptures[0].stack.size(), size_t(2));
        QVERIFY(c->floorTurns() >= t);
        w->stop();
        QTRY_VERIFY(!w->running());
        QCOMPARE(c->floorTurns(), 0.0);
    }
    // ---- Copies of what is not saved

private:
    std::unique_ptr<Window> windowIn(const QString &data) {
        auto v = std::make_unique<Window>(Paths{QStringLiteral(DEFS_DIR), data});
        v->setSimulate(true);
        return v;
    }
    static void change(Window &v, int tempo) { v.canvas->edit([tempo](Document &d) { d.bpm = tempo; return true; }); }
    // Presses a button of the question that comes up next, and tells what it asked.
    static void answer(const QString &with, QString *asked) {
        auto *t = new QTimer(qApp);
        connect(t, &QTimer::timeout, t, [t, with, asked] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box) return;
            *asked = box->text() + u' ' + box->informativeText();
            for (QAbstractButton *b : box->buttons()) if (QString(b->text()).remove(u'&') == with) { t->deleteLater(); b->click(); return; }
            t->deleteLater();
            box->reject();
        });
        t->start(20);
    }
private Q_SLOTS:
    void remembersTheBackground() {
        QTemporaryDir dir;
        auto v = windowIn(dir.path());
        QVERIFY(!v->canvas->scene().gallery());
        auto *gallery = v->findChild<QAction *>(QStringLiteral("gallery"));
        QVERIFY(gallery);
        gallery->trigger();
        QVERIFY(v->canvas->scene().gallery());
        QVERIFY(!v->canvas->folded());
        QTest::keyClick(v->canvas, Qt::Key_H, Qt::ShiftModifier);
        v.reset();
        v = windowIn(dir.path());
        QVERIFY(v->canvas->scene().gallery() && v->canvas->folded());
        QTest::keyClick(v->canvas, Qt::Key_B);
        v.reset();
        QVERIFY(!windowIn(dir.path())->canvas->scene().gallery());
    }
    // The app was called Turnings before, and kept its things under that name.
    void bringsWhatWasKeptUnderTheOldName() {
        QTemporaryDir dir;
        const QString before = dir.path() + QStringLiteral("/Turnings/Turnings"), now = dir.path() + QStringLiteral("/Totems II/Totems II");
        carryOver(now);
        QVERIFY(!QFileInfo::exists(now));                       // there was nothing to bring
        QVERIFY(QDir().mkpath(before));
        auto v = windowIn(before);
        QTest::keyClick(v->canvas, Qt::Key_H, Qt::ShiftModifier);
        change(*v, 97);
        v->autosave();
        v.reset();
        const auto were = Keeper(before + QStringLiteral("/unsaved")).others();
        QCOMPARE(were.size(), 1);
        // As the app of that name left it.
        QVERIFY(QFile::rename(before + QStringLiteral("/totems.ini"), before + QStringLiteral("/turnings.ini")));
        QVERIFY(QFile::rename(were[0].folder + QStringLiteral("/1.totems"), were[0].folder + QStringLiteral("/1.turnings")));
        carryOver(now);
        QVERIFY(!QFileInfo::exists(dir.path() + QStringLiteral("/Turnings")));
        const auto are = Keeper(now + QStringLiteral("/unsaved")).others();
        QCOMPARE(are.size(), 1);
        QCOMPARE(are[0].when, were[0].when);
        QCOMPARE(are[0].closed, were[0].closed);
        QVERIFY(windowIn(now)->canvas->folded());
        // What is there under the new name is never written over.
        QVERIFY(QDir().mkpath(before + QStringLiteral("/unsaved")));
        carryOver(now);
        QVERIFY(QFileInfo::exists(before + QStringLiteral("/unsaved")));
        QVERIFY(windowIn(now)->canvas->folded());
    }
    // Both kinds of file end in .totems, and one opened as an empty floor would be written over at the next Save.
    void refusesAPieceForTheFirstTotems() {
        QTemporaryDir dir;
        const QString theirs = dir.filePath(QStringLiteral("theirs.totems"));
        QFile f(theirs);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{\"schema\": 1, \"bpm\": 120, \"tpb\": 4, \"roots\": [], \"nodes\": {}}");
        f.close();
        auto v = windowIn(dir.path());
        const int had = v->canvas->document().count();
        QString asked;
        answer(QStringLiteral("OK"), &asked);
        QVERIFY(!v->openFile(theirs));
        QVERIFY2(asked.contains(QStringLiteral("first Totems")), qPrintable(asked));
        QCOMPARE(v->canvas->document().count(), had);
        QVERIFY(v->suggested(false) != theirs);
    }
    void opensPiecesWithTheOldEnding() {
        QTemporaryDir dir;
        const QString old = dir.filePath(QStringLiteral("mine.turnings"));
        auto v = windowIn(dir.path());
        change(*v, 97);
        QVERIFY(v->saveTo(old));
        v = windowIn(dir.path());
        QVERIFY(v->openFile(old));
        QCOMPARE(v->canvas->document().bpm, 97);
        QCOMPARE(v->suggested(false), old);                     // Save keeps the file it has
        QCOMPARE(v->suggested(true), dir.filePath(QStringLiteral("mine.totems")));
    }
    void keepsCopies() {
        QTemporaryDir dir;
        auto v = windowIn(dir.path());
        Keeper other(dir.path() + QStringLiteral("/unsaved"));                       // as another window sees it
        const auto folders = [&] { return QDir(dir.path() + QStringLiteral("/unsaved")).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size(); };
        v->autosave();
        QCOMPARE(folders(), 0);                                 // nothing has changed
        for (int i = 0; i < 5; ++i) { change(*v, 90 + i); v->autosave(); v->autosave(); }
        v->keeper().settle();
        QCOMPARE(folders(), 1);
        const QString mine = dir.path() + QStringLiteral("/unsaved/") + QDir(dir.path() + QStringLiteral("/unsaved")).entryList(QDir::Dirs | QDir::NoDotAndDotDot)[0];
        QCOMPARE(QDir(mine).entryList({QStringLiteral("*.totems")}).size(), 3);
        for (int i = 1; i <= 3; ++i) {                          // the last three, the newest first
            QFile f(mine + QStringLiteral("/%1.totems").arg(i));
            QVERIFY(f.open(QIODevice::ReadOnly));
            QCOMPARE(fromJson(f.readAll(), nullptr)->bpm, 95 - i);
        }
        QVERIFY(other.others().isEmpty());                      // it is open here, so no other window offers it
        // Saving needs no copy any longer, and neither does undoing it all.
        QVERIFY(v->saveTo(dir.filePath(QStringLiteral("mine.totems"))));
        QCOMPARE(folders(), 0);
        QVERIFY(!v->canvas->modified());
        change(*v, 70);
        v->autosave();
        QCOMPARE(folders(), 1);
        v->canvas->undo();
        v->autosave();
        QCOMPARE(folders(), 0);
        // Let go of without saving, it is still there to be got back, from the last moment.
        change(*v, 71);
        const QByteArray last = toJson(v->canvas->document());
        v->openExample(QStringLiteral("phase"));
        QCOMPARE(other.others().size(), 1);
        QVERIFY(other.others()[0].closed);
        QCOMPARE(other.others()[0].title, QStringLiteral("mine"));
        QVERIFY(v->recover(other.others()[0]));
        QCOMPARE(toJson(v->canvas->document()), last);
        QVERIFY(v->canvas->modified());                         // for it is in no file as it is
        QVERIFY(v->needsName());
        QCOMPARE(v->suggested(false), dir.filePath(QStringLiteral("mine.totems")));
        QCOMPARE(folders(), 1);                                 // under its new lock
        QVERIFY(other.others().isEmpty());
        // Of those that were let go of the last ten stay.
        for (int i = 0; i < 13; ++i) { change(*v, 100 + i); v->openExample(QStringLiteral("clockwork")); }
        change(*v, 60);
        v->autosave();
        QCOMPARE(other.others().size(), 10);
        v->canvas->setSaved();
    }
    void dies() {                                               // only when the next test starts it, in a process of its own
        const QString data = qEnvironmentVariable("TOTEMS_DIES_IN");
        if (data.isEmpty()) return;
        auto v = windowIn(data);
        v->begin();
        change(*v, 77);
        v->autosave();
        change(*v, 78);
        v->autosave();
        v->keeper().settle();
        QProcess::execute(QStringLiteral("/bin/kill"), {QStringLiteral("-9"), QString::number(QCoreApplication::applicationPid())});
    }
    void getsBackWhatACrashLeft() {
        QTemporaryDir dir;
        const auto crash = [&] {
            QProcess p;
            QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
            env.insert(QStringLiteral("TOTEMS_DIES_IN"), dir.path());
            env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
            p.setProcessEnvironment(env);
            p.start(QCoreApplication::applicationFilePath(), {QStringLiteral("dies")});
            return p.waitForFinished(20000) && p.exitStatus() == QProcess::CrashExit;
        };
        QVERIFY(crash());
        QString asked;
        {
            auto v = windowIn(dir.path());
            QCOMPARE(v->keeper().others().size(), 1);
            answer(QStringLiteral("Open It"), &asked);
            v->begin();
            QVERIFY2(asked.contains(QStringLiteral("First turn")) && asked.contains(QStringLiteral("today at")), qPrintable(asked));
            QCOMPARE(v->canvas->document().bpm, 78);
            QVERIFY(v->canvas->modified());
            v->openExample(QStringLiteral("phase"));
        }
        Keeper look(dir.path() + QStringLiteral("/unsaved"));
        for (const Keeper::Kept &k : look.others()) Keeper::remove(k);
        // Not now: it is not asked again, but stays in the menu. If the last copy is spoilt, the one before it does.
        QVERIFY(crash());
        for (int i = 0; i < 2; ++i) {
            auto v = windowIn(dir.path());
            asked.clear();
            if (!i) answer(QStringLiteral("Not Now"), &asked);
            v->begin();
            QCOMPARE(asked.isEmpty(), i == 1);
            QCOMPARE(v->canvas->document().sculptures.size(), examples()[0].make().sculptures.size());
            QVERIFY(!v->canvas->modified());
            if (!i) continue;
            QMenu *file = nullptr;
            for (QAction *a : v->menuBar()->actions()) if (a->text() == QStringLiteral("&File")) file = a->menu();
            QVERIFY(file);
            Q_EMIT file->aboutToShow();
            auto *menu = v->findChild<QMenu *>(QStringLiteral("unsaved"));
            QCOMPARE(menu->actions().size(), 1);
            QFile f(look.others()[0].copies[0]);
            QVERIFY(f.open(QIODevice::WriteOnly) && f.write("{ not a pie") > 0);
            f.close();
            menu->actions()[0]->trigger();
            QCOMPARE(v->canvas->document().bpm, 77);
            v->canvas->setSaved();
        }
        // Opened with a file, that is what opens, and nothing is asked.
        QVERIFY(crash());
        const QString path = dir.filePath(QStringLiteral("other.totems"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(toJson(examples()[1].make())) > 0);
        f.close();
        auto v = windowIn(dir.path());
        v->begin(path);
        QVERIFY(!v->needsName());
        QCOMPARE(v->keeper().others().size(), 1);
    }
    void closingKeepsACopy() {
        QTemporaryDir dir;
        Keeper look(dir.path() + QStringLiteral("/unsaved"));
        QString asked;
        auto v = windowIn(dir.path());
        v->show();
        change(*v, 88);
        answer(QStringLiteral("Cancel"), &asked);
        QVERIFY(!v->close());
        QVERIFY(asked.contains(QStringLiteral("Open Unsaved Work")));
        for (const QString &no : {QStringLiteral("Discard"), QStringLiteral("Don't Save")}) if (v->isVisible()) { answer(no, &asked); v->close(); }
        QVERIFY(!v->isVisible());
        v.reset();
        QCOMPARE(look.others().size(), 1);
        QVERIFY(look.others()[0].closed);
    }
    void recordsNothingInTheSimulation() {
        auto *b = w->findChild<QToolButton *>(QStringLiteral("record"));
        QVERIFY(b);
        b->click();
        QCOMPARE(w->tape(), Window::Tape::Off);
        QVERIFY(w->statusBar()->findChild<QLabel *>()->text().contains(QStringLiteral("nothing to record")));
        w->play();
        QTRY_VERIFY(w->running());
        b->click();
        QCOMPARE(w->tape(), Window::Tape::Off);
        QVERIFY(w->running());
        w->stop();
    }
    void mendsASoundFile() {                                    // whose lengths were never written, as when the server dies
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("a.wav"));
        const auto le = [](quint32 v, int n) { QByteArray b; for (int i = 0; i < n; ++i) b += char(v >> (8 * i)); return b; };
        const auto write = [&](quint32 riff, quint32 data, int sound) {
            QFile f(path);
            if (!f.open(QIODevice::WriteOnly)) return;
            f.write("RIFF" + le(riff, 4) + "WAVE" "fmt " + le(16, 4) + le(1, 2) + le(2, 2) + le(48000, 4) + le(288000, 4) + le(6, 2) + le(24, 2) + "data" + le(data, 4) + QByteArray(sound, '\1'));
        };
        write(0, 0, 288000 + 5);                                // a second, and part of a sample
        QVERIFY(mendWav(path));
        QCOMPARE(readWav(path)->seconds(), 1.0);
        QCOMPARE(readWav(path)->start, qint64(44));
        write(36 + 6000, 6000, 6000);
        QVERIFY(mendWav(path));
        QCOMPARE(readWav(path)->bytes, qint64(6000));
        write(0, 0, 0);
        QVERIFY(!mendWav(path));
        QVERIFY(!mendWav(dir.filePath(QStringLiteral("none.wav"))));
    }
    void savesInAGoodPlace() {
        QTemporaryDir dir, docs;
        auto v = windowIn(dir.path());
        const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
        QCOMPARE(v->suggested(false), documents + QStringLiteral("/First turn.totems"));
        // The file of an example is not written over by Save. One's own file is, and so is an example that has been changed there.
        const auto write = [&](const QString &name, const Document &d) { QFile f(docs.filePath(name)); if (f.open(QIODevice::WriteOnly)) f.write(toJson(d)); return f.fileName(); };
        const QString example = write(QStringLiteral("4-clockwork.totems"), examples()[3].make());
        QCOMPARE(QString::fromLatin1(examples()[3].key), QStringLiteral("clockwork"));
        QVERIFY(v->openFile(example));
        QVERIFY(v->needsName());
        QCOMPARE(v->suggested(false), documents + QStringLiteral("/Clockwork.totems"));
        const QString own = write(QStringLiteral("own.totems"), examples()[3].make());
        QVERIFY(v->openFile(own));
        QCOMPARE(v->suggested(false), own);
        QCOMPARE(v->suggested(true), own);
        // The folder that was last saved in is where the next is offered, after a restart too.
        QVERIFY(v->saveTo(own));
        v = windowIn(dir.path());
        QCOMPARE(v->suggested(false), docs.filePath(QStringLiteral("First turn.totems")));
    }
    void savesAndOpens() {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("piece.totems"));
        w->openExample(QStringLiteral("clockwork"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(toJson(c->document()));
        f.close();
        const QByteArray was = toJson(c->document());
        w->openExample(QStringLiteral("phase"));
        QVERIFY(w->openFile(path));
        QCOMPARE(toJson(c->document()), was);
    }
};
QTEST_MAIN(TestUi)
#include "test_ui.moc"
