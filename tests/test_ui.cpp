// The gestures, made with real mouse events on a window that is never shown on a screen.
#include "core/examples.h"
#include "ui/window.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QMenu>
#include <QSpinBox>
#include <QtTest>
using namespace turnings;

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
    void savesAndOpens() {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("piece.turnings"));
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
