// The mechanism by itself: no window, no sound server.
#include "core/blocks.h"
#include "core/examples.h"
#include "core/ported.h"
#include "core/sound.h"
#include "run/player.h"
#include <QJsonDocument>
#include <QtTest>
using namespace turnings;

// Where the floor was, in turns, at each pluck of a stack as the floor goes from `from` up to, but not as far as, `turns`.
struct Heard { double at; PartId drum; int hole; Flow flow; };
static QList<Heard> run(const Stack &s, double turns, double from = 0, int perTurn = 1024) {
    QList<Heard> out;
    std::vector<Pluck> found;
    const double step = 1.0 / perTurn;
    for (double t = from; t < turns - 1e-12; t += step) {
        found.clear();
        plucks(s, t, t + step, t == 0, &found);
        for (const Pluck &p : found) if (t + p.when * step < turns - 1e-9) out << Heard{t + p.when * step, p.drum, p.hole, p.flow};
    }
    return out;
}
static QList<double> times(const QList<Heard> &h, PartId drum = 0) {
    QList<double> out;
    for (const Heard &x : h) if (!drum || x.drum == drum) out << x.at;
    return out;
}
static bool near(const QList<double> &got, const QList<double> &want, double tol = 1e-6) {
    if (got.size() != want.size()) { qWarning() << "got" << got << "want" << want; return false; }
    for (int i = 0; i < got.size(); ++i) if (std::fabs(got[i] - want[i]) > tol) { qWarning() << "got" << got << "want" << want; return false; }
    return true;
}
static Stack numbered(Stack s) { Document d; d.renumber(s); return s; }
static Part four() { return drum(QStringLiteral("pulse"), QStringLiteral("2000200020002000")); }

// Every note of a document as it runs: when, what, and how.
struct Sung { double at; QString sound; double freq, amp, pan; PlayEvent event; };
static QList<Sung> sing(const Document &d, double turns, int per = 1024, Became *became = nullptr) {
    Registry reg;
    reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true);
    QList<Sung> out;
    std::vector<Note> found;
    Ears ears;
    Rewriter r;
    r.follow(std::make_shared<const Document>(d));
    for (int i = 0; i < turns * per; ++i) {
        found.clear();
        perform(r, i / double(per), (i + 1) / double(per), i == 0, reg, &found, &ears);
        if (became) *became = r.became();
        for (const Note &n : found) if (const double at = (i + n.when) / per; at < turns - 1e-9) out << Sung{at, n.event.instrument->key, n.event.control(QStringLiteral("freq")), n.event.control(QStringLiteral("amp")), n.event.control(QStringLiteral("pan")), n.event};
    }
    return out;
}
static QList<double> when(const QList<Sung> &all, const char *sound = nullptr) { QList<double> out; for (const Sung &s : all) if (!sound || s.sound == QLatin1String(sound)) out << s.at; return out; }
static QList<double> freqs(const QList<Sung> &all, const char *sound = nullptr) { QList<double> out; for (const Sung &s : all) if (!sound || s.sound == QLatin1String(sound)) out << s.freq; return out; }
static Document on(Stack s) { Document d; add(d, 0, std::move(s)); return d; }
static Part pulse4() { return carved(QStringLiteral("(when (zmod clock 4) (play sine :freq 220 :amp 0.1))")); }

class TestMechanism : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void aDrumPlaysItsPegsAsTheyPassTheFront() {
        QVERIFY(near(times(run(numbered({four()}), 2)), {0, 0.25, 0.5, 0.75, 1, 1.25, 1.5, 1.75}));
        // A peg is heard once, however finely or coarsely the moments are cut.
        QCOMPARE(run(numbered({four()}), 2, 0, 16).size(), 8);
        QCOMPARE(run(numbered({four()}), 2, 0, 7).size(), 8);
        QCOMPARE(run(numbered({four()}), 2, 0, 5000).size(), 8);
    }
    void aGearBendsTimeForWhatItHoldsUp() {
        const Stack s = numbered({four(), gear(GearKind::Ratio, 3, 2), four()});
        const auto h = run(s, 1);
        QVERIFY(near(times(h, s[0].id), {0, 0.25, 0.5, 0.75}));                     // below the gear: untouched
        QVERIFY(near(times(h, s[2].id), {0, 1 / 6.0, 2 / 6.0, 0.5, 4 / 6.0, 5 / 6.0}));
    }
    void droppingAGearInDoesNotStartAgain() {
        // The first gesture: a gear goes under a turning drum at 1 turn. Nothing bursts, nothing resets.
        const Stack before = numbered({four()});
        Stack after = before;
        after.insert(after.begin(), gear(GearKind::Ratio, 3, 2));
        QList<double> got = times(run(before, 1));
        got << times(run(after, 2, 1));
        QVERIFY(near(got, {0, 0.25, 0.5, 0.75, 1 + 1 / 6.0, 1 + 2 / 6.0, 1.5, 1 + 4 / 6.0, 1 + 5 / 6.0}));
    }
    void gearsStackUp() {
        QVERIFY(near(times(run(numbered({gear(GearKind::Ratio, 1, 2), gear(GearKind::Ratio, 2, 1), four()}), 1)), {0, 0.25, 0.5, 0.75}));
        QVERIFY(near(times(run(numbered({gear(GearKind::Ratio, 2, 1), gear(GearKind::Ratio, 2, 1), drum(QStringLiteral("hat"), QStringLiteral("2"))}), 1)), {0, 0.25, 0.5, 0.75}));
    }
    void turnSetsAhead() {
        // A quarter turn ahead: the peg in hole 4 is at the front when the floor starts.
        const auto h = run(numbered({gear(GearKind::Turn, 1, 4), drum(QStringLiteral("hat"), QStringLiteral("0000200000000000"))}), 2);
        QVERIFY(near(times(h), {0, 1}));
    }
    void backRunsTheOtherWay() {
        const auto h = run(numbered({gear(GearKind::Back), drum(QStringLiteral("hat"), QStringLiteral("2100000000000000"))}), 1);
        QVERIFY(near(times(h), {0, 15 / 16.0}));
        QCOMPARE(h[1].hole, 1);
    }
    void slipCreepsSmoothly() {
        // Gains a twelfth of a turn every 4 turns: after 48 turns it has gone round once more than the floor.
        const auto h = run(numbered({gear(GearKind::Slip, 1, 12, 4), drum(QStringLiteral("sine"), QStringLiteral("2"))}), 48, 0, 256);
        QList<double> want;
        for (int m = 0; m < 49; ++m) want << m * 48.0 / 49;
        QVERIFY(near(times(h), want));
    }
    void swingMakesTheSecondOfEachPairLate() {
        const auto h = run(numbered({gear(GearKind::Swing, 66, 8), drum(QStringLiteral("hat"), QStringLiteral("2200000000000000"))}), 1);
        QVERIFY(near(times(h), {0, 0.66 / 8}, 5e-4));          // the bend falls inside one moment, so it is found to within that moment
    }
    void ratchetMovesInClicks() {
        const auto h = run(numbered({gear(GearKind::Ratchet, 4), drum(QStringLiteral("hat"), QStringLiteral("22222222"))}), 0.99);
        QVERIFY(near(times(h), {0, 0.25, 0.25, 0.5, 0.5, 0.75, 0.75}, 1e-3));          // two pegs a click; the eighth goes by with the click that ends the turn
    }
    void indexClicksOncePerTurn() {
        const auto h = run(numbered({gear(GearKind::Index, 4), drum(QStringLiteral("noise"), QStringLiteral("2020"))}), 8.5);
        QVERIFY(near(times(h), {0, 2, 4, 6, 8}, 1e-3));
    }
    void aStrikerMovesANotchForEachPeg() {
        const Part rhythm = drum(QStringLiteral("hat"), QStringLiteral("2010010200100100")), all = drum(QStringLiteral("pulse"), QStringLiteral("2222"));
        const auto holes = [](const QList<Heard> &h, PartId id) { QList<int> out; for (const Heard &x : h) if (x.drum == id) out << x.hole; return out; };
        const Stack s = numbered({rhythm, gear(GearKind::Strike, 4), all});
        // The knocked drum sounds at the very instant of the peg that knocked it, however coarsely the moments are cut, one hole after another.
        for (const int fine : {1024, 100, 4099}) {
            const auto h = run(s, 3, 0, fine);
            QCOMPARE(times(h, s[0].id).size(), 18);
            QVERIFY(near(times(h, s[2].id), times(h, s[0].id), 1e-7));
            QCOMPARE(holes(h, s[2].id).mid(0, 9), (QList<int>{0, 1, 2, 3, 0, 1, 2, 3, 0}));
        }
        // It is worked out, not counted, so it is the same when the floor is joined half way.
        QCOMPARE(holes(run(s, 3, 1.99), s[2].id), holes(run(s, 3), s[2].id).mid(12));
        // A cam on it steps once for each note: a tune with a rhythm of another length.
        const Stack tune = numbered({rhythm, gear(GearKind::Strike, 5), cam(CamKind::Lift, {0, 3, 5, 7, 10}), drum(QStringLiteral("pulse"), QStringLiteral("22222"))});
        QList<double> lifts;
        for (const Heard &x : run(tune, 2)) if (x.drum == tune[3].id) lifts << x.flow.lift;
        QCOMPARE(lifts, (QList<double>{0, 3, 5, 7, 10, 0, 3, 5, 7, 10, 0, 3}));
    }
    void aStrikerWaitsForTheFirstPeg() {
        const Part late = drum(QStringLiteral("hat"), QStringLiteral("0010")), all = drum(QStringLiteral("pulse"), QStringLiteral("2222"));
        const Stack s = numbered({late, gear(GearKind::Strike, 4), all});
        const auto h = run(s, 2);
        QVERIFY(near(times(h, s[2].id), {0.5, 1.5}));                                               // nothing at the start
        for (const Heard &x : h) if (x.drum == s[2].id) QCOMPARE(x.hole, x.at < 1 ? 0 : 1);
        // Nor through more gears, nor for a second striker on a drum that has not been knocked yet.
        for (const Part &g : {gear(GearKind::Index, 4), gear(GearKind::Ratchet, 4), gear(GearKind::Ratio, 1, 3), gear(GearKind::Strike, 4)}) {
            const Stack more = numbered({late, gear(GearKind::Strike, 4), all, g, all});
            const auto m = times(run(more, 1), more[4].id);
            QVERIFY(near(m, {0.5}));
        }
        // With no drum below, or one with no pegs, it is never struck: still, and silent.
        QCOMPARE(run(numbered({gear(GearKind::Strike, 4), all}), 3).size(), 0);
        QCOMPARE(run(numbered({drum(QStringLiteral("hat"), QStringLiteral("0000")), gear(GearKind::Strike, 4), all}), 3).size(), 0);
    }
    void whichDrumStrikes() {
        const Part two = drum(QStringLiteral("hat"), QStringLiteral("20002000")), all = drum(QStringLiteral("pulse"), QStringLiteral("2222")), hit = gear(GearKind::Strike, 4);
        const auto heard = [](const Stack &s, PartId id) { return times(run(s, 1), id); };
        const Stack nearest = numbered({four(), two, gear(GearKind::Ratio, 3, 1), hit, all});         // the nearest, by its pegs alone
        QVERIFY(near(heard(nearest, nearest[4].id), {0, 0.5}));
        const Stack chain = numbered({two, hit, all, gear(GearKind::Strike, 4), all});                // each knocks the next
        QVERIFY(near(heard(chain, chain[4].id), {0, 0.5}));
        const Stack arm = numbered({two, yoke({hit, all}, {}), hit, all});                            // up an arm, and past it
        QVERIFY(near(heard(arm, arm[1].left[1].id), {0, 0.5}));
        QVERIFY(near(heard(arm, arm[3].id), {0, 0.5}));
        const Stack framed = numbered({four(), casting(1, {two}), hit, all});                         // out of a casting
        QVERIFY(near(heard(framed, framed[3].id), {0, 0.5}));
        const Stack storey = numbered({two, makeLanding(), hit, all});                                // but not from the storey below
        QCOMPARE(heard(storey, storey[3].id).size(), 0);
        const Stack hidden = numbered({cam(CamKind::Reach, {0}), two, hit, cam(CamKind::Reach, {4}), all, makeLanding(), all});
        Flow f;
        QCOMPARE(run(hidden, 1).size(), 4);                                                           // only what stands on the landing is heard
        const Part mute = drum(QStringLiteral("hat"), QStringLiteral("20002000"));
        f.reach = 0;
        f.turns = 0.6;
        QCOMPARE(through(mute, f).knock.at, 1.0);                                                     // pegs drawn in still knock
    }
    void aStrikerGoesBackWithItsDrum() {
        const Part uneven = drum(QStringLiteral("hat"), QStringLiteral("20100100")), all = drum(QStringLiteral("pulse"), QStringLiteral("22222"));
        const Stack s = numbered({gear(GearKind::Back), uneven, gear(GearKind::Strike, 5), all});
        const auto h = run(s, 2);
        QVERIFY(near(times(h, s[3].id), times(h, s[1].id), 1e-7));
        QList<int> holes;
        for (const Heard &x : h) if (x.drum == s[3].id) holes << x.hole;
        QCOMPARE(holes, (QList<int>{0, 4, 3, 2, 1, 0}));
        const Stack late = numbered({gear(GearKind::Back), drum(QStringLiteral("hat"), QStringLiteral("0100")), gear(GearKind::Strike, 5), all});
        const auto l = run(late, 2);
        QVERIFY(near(times(l, late[3].id), {0.75, 1.75}));
    }
    void aStrikerAtTheOtherEndOfABelt() {
        Document d;
        const PartId from = add(d, 0, {drum(QStringLiteral("hat"), QStringLiteral("0010010000100100")), four()});
        const PartId to = add(d, 300, {gear(GearKind::Strike, 4), drum(QStringLiteral("pulse"), QStringLiteral("2222"))});
        const PartId hat = d.sculpture(from)->stack[0].id, knocked = d.sculpture(to)->stack[1].id;
        QVERIFY(d.belt(hat, to));
        Registry reg;
        reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true);
        QList<double> a, b;
        std::vector<Note> found;
        for (int i = 0; i < 1500; ++i) {
            found.clear();
            notes(d, i / 700.0, (i + 1) / 700.0, i == 0, reg, &found);
            for (const Note &n : found) if (n.cue.drum == hat || n.cue.drum == knocked) (n.cue.drum == hat ? a : b) << (i + n.when) / 700;
        }
        QCOMPARE(a.size(), 9);
        QVERIFY(near(b, a, 1e-7));
        const auto back = fromJson(toJson(d), nullptr);
        QVERIFY(back.has_value());
        QCOMPARE(toJson(*back), toJson(d));
        QCOMPARE(back->sculptures[1].stack[0].gear, GearKind::Strike);
        QCOMPARE(gear(GearKind::Strike, 900).a, 64);
        // Only turning comes of it: nothing in the stack goes up or down.
        const Sculpture &s = *d.sculpture(to);
        for (const double t : {0.1, 0.2, 0.7, 1.9}) QCOMPARE(stand(s, drives(d, t)[1].flow).parts[1].at, stand(s, drives(d, 0)[1].flow).parts[1].at);
    }
    void aClutchHoldsAndGoesOnFromWhereItStopped() {
        // In for one turn, out for the next. The peg that arrives as it lets go sounds; then nothing until it takes up again.
        const Stack s = numbered({four(), clutch({1, 0}, 1, 2), four()});
        const auto h = run(s, 4);
        QVERIFY(near(times(h, s[0].id), {0, 0.25, 0.5, 0.75, 1, 1.25, 1.5, 1.75, 2, 2.25, 2.5, 2.75, 3, 3.25, 3.5, 3.75}));   // below it: untouched
        QVERIFY(near(times(h, s[2].id), {0, 0.25, 0.5, 0.75, 1, 2.25, 2.5, 2.75, 3}, 1e-3));
        // While it is in it turns one for one, and while it is out not at all.
        const Part c = clutch({1, 1, 0, 1}, 1, 4);
        const auto out = [&](double t) { Flow f; f.turns = t; return through(c, f).turns; };
        QCOMPARE(out(1.5), 1.5);
        QCOMPARE(out(2.0), 2.0);
        QCOMPARE(out(2.7), 2.0);
        QCOMPARE(out(3.0), 2.0);
        QCOMPARE(out(3.5), 2.5);
        QCOMPARE(out(4.0), 3.0);
        QCOMPARE(out(8.0), 6.0);
        QCOMPARE(out(-1.0), -1.0);                              // backwards, under a back gear, it lets go in the same places
        // Never in: nothing above it ever sounds after the start.
        QCOMPARE(run(numbered({clutch({0}), four()}), 4).size(), 1);
        // And it survives saving.
        Document d;
        add(d, 0, {clutch({1, 0, 0}, 2, 3), four()});
        const auto back = fromJson(toJson(d), nullptr);
        QVERIFY(back && back->sculptures[0].stack[0].steps == (QList<int>{1, 0, 0}) && back->sculptures[0].stack[0].a == 2);
    }
    void aCastingSoundsAsItsPartsWould() {
        const Stack in = {gear(GearKind::Ratio, 3, 2), cam(CamKind::Lift, {0, 5, 7}), four()};
        Stack plain = in, framed = {casting(1, in)};
        for (Stack *s : {&plain, &framed}) s->push_back(drum(QStringLiteral("hat"), QStringLiteral("20202020")));       // stands on it, so is moved by it
        const auto a = run(numbered(plain), 3), b = run(numbered(framed), 3);
        QVERIFY(a.size() > 20);
        QCOMPARE(b.size(), a.size());
        for (int i = 0; i < a.size(); ++i) { QCOMPARE(b[i].at, a[i].at); QCOMPARE(b[i].hole, a[i].hole); QCOMPARE(b[i].flow.lift, a[i].flow.lift); }
    }
    void changingOneCastingChangesThemAll() {
        Document d;
        const PartId a = add(d, 0, {casting(1, {gear(GearKind::Back), four()})}), b = add(d, 0, {gear(GearKind::Ratio, 2, 1), casting(1, {gear(GearKind::Back), four()})});
        const PartId rider = add(d, 0, {four()});
        const auto inA = [&]() -> Stack & { return d.sculpture(a)->stack[0].left; };
        const auto inB = [&]() -> Stack & { return d.sculpture(b)->stack[1].left; };
        const PartId drumA = inA()[1].id, drumB = inB()[1].id;
        QVERIFY(d.belt(drumB, rider));
        // A change in the second reaches the first, and every part keeps its own id.
        Document was = d;
        inB()[1].pitch = 7;
        QVERIFY(d.pour(was));
        QCOMPARE(inA()[1].pitch, 7);
        QCOMPARE(inA()[1].id, drumA);
        // A part slipped in at the bottom of one: the rest are still who they were.
        was = d;
        Stack cam1{cam(CamKind::Lift, {3})};
        d.renumber(cam1);
        QVERIFY(d.insert({{d.sculpture(a)->stack[0].id, 1}, 0}, cam1));
        QVERIFY(d.pour(was));
        QCOMPARE(inB().size(), size_t(3));
        QCOMPARE(inB()[2].id, drumB);
        QVERIFY(inB()[0].id != inA()[0].id);
        d.sweep();
        QCOMPARE(d.sculpture(rider)->belt, drumB);
        // Melted, one goes its own way.
        was = d;
        QVERIFY(d.melt(d.sculpture(a)->stack[0].id) && d.pour(was));
        QCOMPARE(d.sculpture(a)->stack.size(), size_t(3));
        was = d;
        d.sculpture(a)->stack[2].pitch = -5;
        QVERIFY(d.pour(was));
        QCOMPARE(inB()[2].pitch, 7);
        // Emptied, there is nothing left of it.
        was = d;
        inB().clear();
        QVERIFY(d.pour(was));
        d.sweep();
        QCOMPARE(d.sculpture(b)->stack.size(), size_t(1));
    }
    void castingsInsideCastings() {
        Document d;
        const auto small = [] { return casting(1, {four()}); };
        const auto big = [&] { return casting(2, {gear(GearKind::Back), small()}); };
        add(d, 0, {big()});
        add(d, 0, {big(), small()});
        Document was = d;
        d.sculptures[1].stack[1].left[0].pitch = 4;                  // the one on its own
        QVERIFY(d.pour(was));
        for (const Sculpture &s : d.sculptures) QCOMPARE(s.stack[0].left[1].left[0].pitch, 4);
        // Nothing goes inside itself, directly or through another.
        Stack copy{d.sculptures[0].stack[0]}, little{d.sculptures[1].stack[1]};
        d.renumber(copy);
        d.renumber(little);
        const PartId outerId = d.sculptures[0].stack[0].id, innerId = d.sculptures[0].stack[0].left[1].id;
        QVERIFY(!d.insert({{outerId, 1}, 0}, copy));
        QVERIFY(!d.insert({{innerId, 1}, 0}, copy));
        QVERIFY(!d.insert({{innerId, 1}, 0}, little));
        QVERIFY(d.insert({{outerId, 1}, 0}, little));
        // Too much, once every casting had it, is refused.
        Document full;
        for (int i = 0; i < 60; ++i) add(full, 0, {casting(1, {four()})});
        was = full;
        Stack ten;
        for (int i = 0; i < 10; ++i) ten.push_back(four());
        full.renumber(ten);
        QVERIFY(full.insert({{full.sculptures[0].stack[0].id, 1}, 0}, ten));
        QVERIFY(!full.pour(was));
        // Files that contradict themselves are refused.
        QString why;
        QVERIFY(!fromJson("{\"schema\":1,\"sculptures\":[{\"stack\":[{\"kind\":\"cast\",\"mould\":1,\"parts\":[{\"kind\":\"cast\",\"mould\":1,\"parts\":[{\"kind\":\"yoke\"}]}]}]}]}", &why));
        QVERIFY(why.contains(QStringLiteral("inside itself")));
        QVERIFY(!fromJson("{\"schema\":1,\"sculptures\":[{\"stack\":[{\"kind\":\"cast\",\"mould\":1,\"parts\":[{\"kind\":\"yoke\"}]},{\"kind\":\"cast\",\"mould\":1,\"parts\":[{\"kind\":\"gear\",\"does\":\"back\"}]}]}]}", &why));
        QVERIFY(why.contains(QStringLiteral("not the same")));
    }
    void aCamShapesWhatItHoldsUp() {
        const Stack s = numbered({four(), cam(CamKind::Lift, {0, 3, 7, 12}), four()});
        const auto h = run(s, 1);
        QList<double> lifts, below;
        for (const Heard &x : h) (x.drum == s[2].id ? lifts : below) << x.flow.lift;
        QCOMPARE(lifts, (QList<double>{0, 3, 7, 12}));
        QCOMPARE(below, (QList<double>{0, 0, 0, 0}));
    }
    void aCamHasItsOwnReduction() {
        // One turn of its own for every four below: one step a turn.
        const Stack s = numbered({cam(CamKind::Lift, {0, 5, 7, -2}, 1, 4), drum(QStringLiteral("pad"), QStringLiteral("2"))});
        QList<double> lifts;
        for (const Heard &x : run(s, 6)) lifts << x.flow.lift;
        QCOMPARE(lifts, (QList<double>{0, 5, 7, -2, 0, 5}));
    }
    void liftsAddReachesMultiplyShineReplaces() {
        const Stack s = numbered({cam(CamKind::Lift, {5}), cam(CamKind::Reach, {2}), cam(CamKind::Shine, {8}),
                                  cam(CamKind::Lift, {7}), cam(CamKind::Reach, {2}), cam(CamKind::Shine, {2}), four()});
        const auto h = run(s, 0.1);
        QCOMPARE(h.size(), 1);
        QCOMPARE(h[0].flow.lift, 12.0);
        QCOMPARE(h[0].flow.reach, 0.25);
        QCOMPARE(h[0].flow.shine, 0.25);
    }
    void outOfReachIsSilent() {
        const Stack s = numbered({cam(CamKind::Reach, {4, 0}, 1, 2), four()});
        QVERIFY(near(times(run(s, 4)), {0, 0.25, 0.5, 0.75, 2, 2.25, 2.5, 2.75}));
    }
    void anArmKeepsWhatItDoesToItself() {
        const Stack s = numbered({yoke({gear(GearKind::Ratio, 2, 1), cam(CamKind::Lift, {12}), four()}, {four()}), four()});
        const auto h = run(s, 1);
        const PartId fast = s[0].left[2].id, plain = s[0].right[0].id, trunk = s[1].id;
        QCOMPARE(times(h, fast).size(), 8);
        QCOMPARE(times(h, plain).size(), 4);
        QCOMPARE(times(h, trunk).size(), 4);
        for (const Heard &x : h) QCOMPARE(x.flow.lift, x.drum == fast ? 12.0 : 0.0);
    }
    void whatIsBelowAYokeReachesBothArms() {
        const Stack s = numbered({cam(CamKind::Lift, {4}), gear(GearKind::Ratio, 2, 1), yoke({four()}, {four()})});
        const auto h = run(s, 1);
        QCOMPARE(h.size(), 16);
        for (const Heard &x : h) QCOMPARE(x.flow.lift, 4.0);
    }
    void fiveAgainstEight() {
        const Stack s = numbered({cam(CamKind::Lift, {0, 1, 2, 3, 4}, 8, 5), drum(QStringLiteral("pulse"), QStringLiteral("22222222"))});
        QList<double> lifts;
        for (const Heard &x : run(s, 2)) lifts << x.flow.lift;
        QCOMPARE(lifts, (QList<double>{0, 1, 2, 3, 4, 0, 1, 2, 3, 4, 0, 1, 2, 3, 4, 0}));
    }

    void shapeIsSound() {
        Registry reg;
        QStringList bad;
        QCOMPARE(reg.loadDirectory(QStringLiteral(DEFS_DIR), &bad, true), 8);
        QVERIFY2(bad.isEmpty(), qPrintable(bad.join(u';')));
        Part d = drum(QStringLiteral("pulse"), QStringLiteral("2"));
        const PlayEvent base = voice(d, kMedium, Flow{}, 0, reg);
        QCOMPARE(base.control(QStringLiteral("freq")), 220.0);
        QCOMPARE(base.control(QStringLiteral("cutoff")), 1800.0);
        Part wide = d;
        wide.pitch = -12;
        QVERIFY(form::radius(wide) > form::radius(d));                                              // wider is lower
        QCOMPARE(voice(wide, kMedium, Flow{}, 0, reg).control(QStringLiteral("freq")), 110.0);
        Part tall = d;
        tall.ring = 1.5;
        QVERIFY(form::height(tall) > form::height(d));                                              // taller rings longer
        QCOMPARE(voice(tall, kMedium, Flow{}, 0, reg).control(QStringLiteral("dur")), 1.5);
        QVERIFY(voice(d, kLong, Flow{}, 0, reg).control(QStringLiteral("amp")) > base.control(QStringLiteral("amp")));   // a longer peg is louder
        QVERIFY(voice(d, kShort, Flow{}, 0, reg).control(QStringLiteral("amp")) < base.control(QStringLiteral("amp")));
        QVERIFY(voice(d, kMedium, Flow{}, -300, reg).control(QStringLiteral("pan")) < 0);                 // left on the floor is left in the sound
        QVERIFY(voice(d, kMedium, Flow{}, 300, reg).control(QStringLiteral("pan")) > 0);
        Flow f;
        f.lift = 12;
        f.shine = 1;
        f.reach = 0.5;
        const PlayEvent e = voice(d, kMedium, f, 0, reg);
        QCOMPARE(e.control(QStringLiteral("freq")), 440.0);
        QVERIFY(e.control(QStringLiteral("cutoff")) > 8000);
        QCOMPARE(e.control(QStringLiteral("amp")), base.control(QStringLiteral("amp")) / 2);
        // Reshaping by hand reads back as the same numbers.
        QCOMPARE(form::pitchAt(form::radius(wide)), -12);
        QVERIFY(std::fabs(form::ringAt(form::height(tall)) - 1.5) < 1e-9);
        // Every value stays inside what the instrument allows.
        for (const Material &m : materials()) {
            Part x = drum(QString::fromLatin1(m.sound), QStringLiteral("3"), 36, 6);
            const PlayEvent v = voice(x, kLong, f, 5000, reg);
            QVERIFY(v.instrument);
            for (int i = 0; i < v.instrument->controls.size(); ++i) {
                QVERIFY(v.controls[size_t(i)] >= v.instrument->controls[i].min);
                QVERIFY(v.controls[size_t(i)] <= v.instrument->controls[i].max);
            }
        }
    }
    void aDrumSetsTheRestOfItsInstrument() {
        Registry reg;
        QCOMPARE(reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true), 8);
        QStringList acid;
        for (const Tone &t : tones(*reg.find(QStringLiteral("acid")))) acid << t.key;
        QCOMPARE(acid.first(), QStringLiteral("level"));
        QCOMPARE(QSet<QString>(acid.begin(), acid.end()), (QSet<QString>{"level", "tune", "cutoff", "res", "env", "wave", "glide"}));
        // Every instrument offers every control its shape does not already set, each with words of its own.
        for (const Material &m : materials()) {
            const InstrumentPtr def = reg.find(QString::fromLatin1(m.sound));
            const auto all = tones(*def);
            QCOMPARE(all.size(), def->controls.size() - 2);
            for (const Tone &t : all) { QVERIFY(!t.tip.isEmpty()); QVERIFY(t.def >= t.lo && t.def <= t.hi); }
            // Untouched, a drum plays every one of them just as the instrument comes.
            const PlayEvent e = voice(drum(QString::fromLatin1(m.sound), QStringLiteral("2")), kMedium, Flow{}, 0, reg);
            for (const Tone &t : all) if (t.key != u"level" && t.key != u"tune") QVERIFY(std::fabs(e.control(t.key) - t.def) < 1e-9);
        }
        const Part plain = drum(QStringLiteral("acid"), QStringLiteral("2"));
        const Part d = toned(plain, {{"res", 0.9}, {"glide", 12}, {"wave", 1}, {"env", 5}, {"cutoff", 800}, {"level", 0.5}});
        const PlayEvent a = voice(plain, kMedium, Flow{}, 0, reg), b = voice(d, kMedium, Flow{}, 0, reg);
        QCOMPARE(b.control(QStringLiteral("res")), 0.9);
        QCOMPARE(b.control(QStringLiteral("glide")), 12.0);
        QCOMPARE(b.control(QStringLiteral("wave")), 1.0);
        QCOMPARE(b.control(QStringLiteral("env")), 5.0);
        QCOMPARE(b.control(QStringLiteral("cutoff")), 800.0);
        QCOMPARE(b.control(QStringLiteral("amp")), a.control(QStringLiteral("amp")) / 2);
        // A shine cam moves the filter from wherever the drum has put it.
        Flow bright;
        bright.shine = 1;
        QCOMPARE(voice(d, kMedium, bright, 0, reg).control(QStringLiteral("cutoff")), 2 * voice(plain, kMedium, bright, 0, reg).control(QStringLiteral("cutoff")));
        // Out of range is brought in, and what makes no sense is dropped.
        QCOMPARE(voice(toned(plain, {{"res", 7}}), kMedium, Flow{}, 0, reg).control(QStringLiteral("res")), 1.0);
        QVERIFY(toned(plain, {{"res", qQNaN()}}).tone.isEmpty());
        QVERIFY(!fromJson(R"({"schema":3,"sculptures":[{"stack":[{"kind":"drum","sound":"acid","pegs":"2","tone":{"res":"high"}}]}]})", nullptr));
        // Files only say 3 when an earlier version could not play them.
        Document doc;
        add(doc, 0, {plain});
        QVERIFY(toJson(doc).contains("\"schema\": 1"));
        doc.sculptures[0].stack[0].tone = d.tone;
        QVERIFY(toJson(doc).contains("\"schema\": 3"));
        QCOMPARE(fromJson(toJson(doc), nullptr)->sculptures[0].stack[0].tone, d.tone);
    }
    void aGlideCamSlidesEachNoteItsOwnWay() {
        Registry reg;
        reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true);
        // Four notes, four steps: each note has its own slide, on top of the drum's own.
        const auto glides = [&](Stack s, const char *control = "glide") {
            Document d;
            add(d, 0, std::move(s));
            QList<double> out;
            std::vector<Note> found;
            for (int i = 0; i < 1024; ++i) { found.clear(); notes(d, i / 1024.0, (i + 1) / 1024.0, i == 0, reg, &found); for (const Note &n : found) if (n.when < 1 || i < 1023) out << n.event.control(QString::fromLatin1(control)); }
            return out.mid(0, 4);
        };
        const Part acid = drum(QStringLiteral("acid"), QStringLiteral("2222"));
        const Part slide = cam(CamKind::Glide, {0, 12, -5, 24});
        QCOMPARE(glides({slide, acid}), (QList<double>{0, 12, -5, 24}));
        QCOMPARE(glides({slide, toned(acid, {{"glide", 2}})}), (QList<double>{2, 14, -3, 24}));       // no further than the instrument goes
        QCOMPARE(glides({slide, cam(CamKind::Glide, {1}), acid}), (QList<double>{1, 13, -4, 24}));    // they add up
        QCOMPARE(glides({acid, slide}), (QList<double>{0, 0, 0, 0}));                                 // only what it holds up
        QCOMPARE(glides({slide, makeLanding(), acid}), (QList<double>{0, 0, 0, 0}));
        QCOMPARE(glides({slide, acid}, "freq"), glides({acid}, "freq"));                              // where the note lands is not moved
        QCOMPARE(cam(CamKind::Glide, {-40, 40}).steps, (QList<int>{-24, 24}));
        Document d;
        add(d, 0, {slide, acid});
        const auto back = fromJson(toJson(d), nullptr);
        QVERIFY(back && back->sculptures[0].stack[0].cam == CamKind::Glide);
        QCOMPARE(toJson(*back), toJson(d));
    }
    void aToneCamMovesOneControl() {
        Registry reg;
        reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true);
        const auto played = [&](Stack s, const char *control) {
            Document d;
            add(d, 0, std::move(s));
            QList<double> out;
            std::vector<Note> found;
            for (int i = 0; i < 1024; ++i) { found.clear(); notes(d, i / 1024.0, (i + 1) / 1024.0, i == 0, reg, &found); for (const Note &n : found) out << n.event.control(QString::fromLatin1(control)); }
            return out.mid(0, 4);
        };
        const auto close = [](const QList<double> &a, const QList<double> &b) { return near(a, b, 1e-6); };
        const Part acid = drum(QStringLiteral("acid"), QStringLiteral("2222"));
        const auto res = [](QList<int> steps) { return tone(QStringLiteral("res"), std::move(steps)); };
        // 0 is the drum's own setting. 8 and -8 are as far as the instrument goes, wherever that starts from.
        QVERIFY(close(played({res({0, 8, -8, 4}), acid}, "res"), {0.75, 1, 0, 0.875}));
        QVERIFY(close(played({res({0, 8, -8, 4}), toned(acid, {{"res", 0.2}})}, "res"), {0.2, 1, 0, 0.6}));
        // Hertz go in even steps to the ear, and a shine cam moves the filter on from there.
        QVERIFY(close(played({tone(QStringLiteral("cutoff"), {0, 8, -8, 4}), acid}, "cutoff"), {400, 8000, 40, 400 * std::sqrt(20.0)}));
        QVERIFY(close(played({tone(QStringLiteral("cutoff"), {-4}), cam(CamKind::Shine, {5}), acid}, "cutoff").mid(0, 1), {400 / std::sqrt(10.0) * std::pow(2.0, 0.125 * 5.5)}));
        // They add up, control by control, and stop at the end.
        QVERIFY(close(played({res({4}), res({-4, 0, 2, 8}), acid}, "res"), {0.75, 0.875, 0.9375, 1}));
        QVERIFY(close(played({tone(QStringLiteral("wave"), {8}), res({8}), acid}, "wave"), {1, 1, 1, 1}));
        // Only what it holds up, only that control, and only drums that have it.
        QVERIFY(close(played({acid, res({8})}, "res"), {0.75, 0.75, 0.75, 0.75}));
        QVERIFY(close(played({res({8}), makeLanding(), acid}, "res"), {0.75, 0.75, 0.75, 0.75}));
        for (const char *other : {"cutoff", "env", "wave", "glide", "freq", "amp", "pan", "dur"}) QCOMPARE(played({res({8}), acid}, other), played({acid}, other));
        const Part hat = drum(QStringLiteral("hat"), QStringLiteral("2222"));
        QCOMPARE(played({res({8}), hat}, "amp"), played({hat}, "amp"));
        QCOMPARE(played({tone(QStringLiteral("level"), {-8}), hat}, "amp"), (QList<double>{0, 0, 0, 0}));
        // Every control of every instrument but the glide can be moved from one end to the other.
        int moved = 0;
        for (const auto &[key, sounds] : movable(reg)) {
            QVERIFY(key != u"glide");
            for (const QString &s : sounds) {
                if (key == u"level" || key == u"tune") continue;
                const ControlSpec spec = reg.find(s)->controls[reg.find(s)->controlIndex(key)];
                const auto v = played({tone(key, {-8, 8}), drum(s, QStringLiteral("22"))}, key.toLatin1().constData());
                if (key == u"dur") QVERIFY(close(v.mid(0, 2), {std::max(spec.min, 0.02), std::min(spec.max, 6.0)}));
                else QVERIFY(close(v.mid(0, 2), {spec.min, spec.max}));
                ++moved;
            }
        }
        QCOMPARE(moved, 8 + int(reg.keys().size()));                      // and the length of every one
        // Saved with the name of its control, which no other cam has.
        Document d;
        add(d, 0, {tone(QStringLiteral("width"), {-20, 20}, 1, 4), drum(QStringLiteral("pulse"), QStringLiteral("2222"))});
        const auto back = fromJson(toJson(d), nullptr);
        QVERIFY(back.has_value());
        QCOMPARE(toJson(*back), toJson(d));
        QCOMPARE(back->sculptures[0].stack[0].control, QStringLiteral("width"));
        QCOMPARE(back->sculptures[0].stack[0].steps, (QList<int>{-8, 8}));
        Part lift = back->sculptures[0].stack[0];
        lift.cam = CamKind::Lift;
        tidy(lift);
        QVERIFY(lift.control.isEmpty());
    }
    void aCamGoesRoundOnceOrPicks() {
        const auto lifts = [](Part cam, double turns, double from = 0) {
            QList<double> out;
            for (const Heard &h : run(numbered({std::move(cam), drum(QStringLiteral("pulse"), QStringLiteral("2222"))}), turns, from)) out << h.flow.lift;
            return out;
        };
        const Part up = cam(CamKind::Lift, {0, 2, 5, 9});
        QCOMPARE(lifts(up, 2), (QList<double>{0, 2, 5, 9, 0, 2, 5, 9}));
        QCOMPARE(lifts(once(up), 3), (QList<double>{0, 2, 5, 9, 9, 9, 9, 9, 9, 9, 9, 9}));                // and stays on the last
        QCOMPARE(lifts(once(up), 501, 500), (QList<double>{9, 9, 9}));
        // Picking: any step, as long on each as ever, always the same picks, and other picks from another run of throws.
        const auto a = lifts(random(up), 64), again = lifts(random(up), 64), b = lifts(random(up, 2), 64);
        QCOMPARE(a, again);
        QVERIFY(a != b);
        for (double v : {0.0, 2.0, 5.0, 9.0}) QVERIFY2(a.count(v) > 40 && a.count(v) < 90, qPrintable(QString::number(a.count(v))));      // of 256
        QCOMPARE(lifts(random(up), 64, 32), a.mid(129));                                               // wherever it is started from
        const auto loop = lifts(random(up, 1, 2), 8);
        QCOMPARE(loop.mid(8, 8), loop.mid(0, 8));
        QCOMPARE(loop.mid(24, 8), loop.mid(0, 8));
        QVERIFY(loop.mid(4, 4) != loop.mid(0, 4));
        // What stands on a lift eases to the step that comes next, whichever that is.
        for (const Part &c : {up, once(up), random(up)}) {
            const Stack s = numbered({c, four()});
            Flow f, g;
            for (int k = 1; k < 32; ++k) {
                f.turns = k / 4.0 - 1e-7;
                g.turns = k / 4.0 + 1e-7;
                QVERIFY(std::fabs(form::ride(s[0], f) - form::ride(s[0], g)) < 1e-2);
            }
        }
    }
    void chanceThinsTheNotes() {
        const auto count = [](Stack below, double turns = 128) { below.push_back(drum(QStringLiteral("hat"), QStringLiteral("22222222"))); return times(run(numbered(std::move(below)), turns, 0, 64)); };
        const auto odds = [](int v, int seed = 1, int again = 0) { Part p = cam(CamKind::Chance, {v}); p.seed = seed; p.again = again; return p; };
        QCOMPARE(count({odds(8)}).size(), 1024);
        QCOMPARE(count({odds(0)}).size(), 0);
        const auto half = count({odds(4)});
        QVERIFY2(half.size() > 450 && half.size() < 575, qPrintable(QString::number(half.size())));
        QCOMPARE(count({odds(4)}), half);                                                                  // the same every time
        QVERIFY(count({odds(4, 2)}) != half);
        const auto quarter = count({odds(4), odds(4)});                                                    // each throws for itself
        QVERIFY2(quarter.size() > 200 && quarter.size() < 312, qPrintable(QString::number(quarter.size())));
        QCOMPARE(count({odds(0), makeLanding()}).size(), 1024);                                            // and a landing is clear of it
        // The step at the wire is the one that counts.
        const auto turn = count({cam(CamKind::Chance, {8, 0})}, 2);
        QVERIFY(near(turn, {0, 0.125, 0.25, 0.375, 1, 1.125, 1.25, 1.375}));
        // After so many turns the same ones come round: a pattern.
        const auto loop = count({odds(4, 1, 2)}, 8);
        QList<double> first, last;
        for (double t : loop) { if (t < 2) first << t; if (t >= 6) last << t - 6; }
        QVERIFY(first.size() > 2 && first.size() < 14 && near(first, last));
        // A voice a turn behind another drops the same notes: a round is still a round.
        QList<double> late;
        for (double t : count({odds(4), gear(GearKind::Turn, -1, 1)}, 9)) if (t >= 1) late << t - 1;
        QVERIFY(near(late, count({odds(4)}, 8)));
        // However the moments are cut.
        QCOMPARE(run(numbered({odds(4), four()}), 32, 0, 1000).size(), run(numbered({odds(4), four()}), 32, 0, 48).size());
    }
    void diceThrowWhatTheyHoldUp() {
        Part dice = gear(GearKind::Dice, 8, 4);
        const auto all = run(numbered({dice, drum(QStringLiteral("sine"), QStringLiteral("22222222"))}), 64);
        QCOMPARE(all.size(), 256);                                                                         // every throw sounds one peg, even the same one twice running
        QList<int> holes;
        for (int i = 0; i < all.size(); ++i) { QVERIFY(std::fabs(all[i].at - i / 4.0) < 1e-9); holes << all[i].hole; }
        for (int i = 0; i < 8; ++i) QVERIFY2(holes.count(i) > 16 && holes.count(i) < 52, qPrintable(QString::number(holes.count(i))));
        // An empty hole is a rest, and a cam on the dice shows the step it was thrown to.
        const auto some = run(numbered({dice, cam(CamKind::Lift, {0, 1, 2, 3, 4, 5, 6, 7}), drum(QStringLiteral("sine"), QStringLiteral("20202020"))}), 64);
        QVERIFY(some.size() > 90 && some.size() < 166);
        for (const Heard &h : some) { QCOMPARE(h.hole % 2, 0); QCOMPARE(h.flow.lift, double(h.hole)); }
        dice.again = 2;
        const auto loop = run(numbered({dice, drum(QStringLiteral("sine"), QStringLiteral("22222222"))}), 8);
        for (int i = 8; i < loop.size(); ++i) QCOMPARE(loop[i].hole, loop[i - 8].hole);
        dice.again = 0;
        // On a striker, each knock can be a throw: the rhythm of one drum, and the notes of the dice.
        const auto struck = times(run(numbered({drum(QStringLiteral("hat"), QStringLiteral("20020020")), gear(GearKind::Strike, 4), gear(GearKind::Dice, 8, 4), drum(QStringLiteral("sine"), QStringLiteral("22222222"))}), 4));
        QCOMPARE(struck.size(), 24);                                                                       // twelve, and one with each
        // And a striker above them is knocked at each throw.
        const Stack bells = numbered({dice, drum(QStringLiteral("sine"), QStringLiteral("2222")), gear(GearKind::Strike, 2), drum(QStringLiteral("hat"), QStringLiteral("20"))});
        QVERIFY(near(times(run(bells, 2), bells[3].id), {0, 0.5, 1, 1.5}));
        // Steady time comes back at a landing.
        const Stack storeys = numbered({dice, makeLanding(), four()});
        QVERIFY(near(times(run(storeys, 1)), {0, 0.25, 0.5, 0.75}));
    }
    void onceIsNeverAgain() {
        const auto at = [](Part g, double turns) { return times(run(numbered({std::move(g), drum(QStringLiteral("pulse"), QStringLiteral("22"))}), turns)); };
        QVERIFY(near(at(gear(GearKind::Once, 2, 1), 40), {2, 2.5}));                                       // waits, goes round, and that is all
        QVERIFY(near(at(gear(GearKind::Once, 0, 2), 40), {0, 0.5, 1, 1.5}));
        QVERIFY(near(at(gear(GearKind::Once, 3, 0), 5), {3, 3.5, 4, 4.5}));                                // or goes on for good
        QCOMPARE(at(gear(GearKind::Once, 0, 0), 5).size(), 10);
        for (int per : {16, 100, 999}) QCOMPARE(run(numbered({gear(GearKind::Once, 2, 1), drum(QStringLiteral("pulse"), QStringLiteral("22"))}), 9, 0, per).size(), 2);
        QVERIFY(near(times(run(numbered({gear(GearKind::Back), gear(GearKind::Once, 1, 1), four()}), 6)), {1, 1.25, 1.5, 1.75}));
        // Set ahead, it begins where it stands. On a faster gear it begins with it.
        QVERIFY(near(times(run(numbered({gear(GearKind::Once, 1, 1), gear(GearKind::Ratio, 2, 1), drum(QStringLiteral("pulse"), QStringLiteral("2"))}), 6)), {1, 1.5}));
        QCOMPARE(times(run(numbered({gear(GearKind::Once, 1, 1), gear(GearKind::Dice, 4, 4), drum(QStringLiteral("pulse"), QStringLiteral("2222"))}), 6)).size(), 4);
        // A cam waits on its first step and ends on its last.
        const Stack s = numbered({gear(GearKind::Once, 2, 1), cam(CamKind::Lift, {3, 5, 8})});
        Flow f;
        for (const auto &[turns, lift] : {std::pair(0.0, 3.0), {1.9, 3.0}, {2.4, 5.0}, {2.9, 8.0}, {77.0, 8.0}}) { f.turns = turns; QCOMPARE(through(s[1], through(s[0], f)).lift, lift); }
    }
    void gatesListen() {
        Registry reg;
        QVERIFY(reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true) > 0);
        // When each drum of a document sounds. Sounds tell them apart.
        const auto heard = [&](const Document &d, const char *sound, double turns = 2, int per = 1024) {
            QList<double> out;
            std::vector<Note> found;
            Ears ears;
            for (int i = 0; i < turns * per; ++i) {
                found.clear();
                notes(d, i / double(per), (i + 1) / double(per), i == 0, reg, &found, &ears);
                for (const Note &n : found) if (d.part(n.cue.drum)->sound == QLatin1String(sound)) if (const double at = (i + n.when) / per; at < turns - 1e-9) out << at;
            }
            return out;
        };
        // A kick on each beat of the first half, and hats on eight, with a gate under them.
        const auto pair = [](Part g, bool flip = false) {
            Document d;
            const auto kick = [&] { return add(d, 0, {drum(QStringLiteral("kick"), QStringLiteral("2200"))}); };
            PartId k = 0;
            if (!flip) k = kick();
            const PartId h = add(d, 90, {std::move(g), drum(QStringLiteral("hat"), QStringLiteral("22222222"))});
            if (flip) k = kick();
            d.hear(d.sculpture(h)->stack[0].id, d.sculpture(k)->stack[0].id);
            return d;
        };
        for (bool flip : {false, true})                                                                   // the order they were made in makes no difference
            for (int per : {64, 1000, 1024}) {
                QVERIFY(near(heard(pair(gate(false, 0, 1), flip), "hat", 1, per), {0, 0.25}));             // at the same moment
                QVERIFY(near(heard(pair(gate(true, 0, 1), flip), "hat", 1, per), {0.125, 0.375, 0.5, 0.625, 0.75, 0.875}));
                QVERIFY(near(heard(pair(gate(false, 1, 8), flip), "hat", 1, per), {0.125, 0.375}));        // just after
                QVERIFY(near(heard(pair(gate(false, 1, 4), flip), "hat", 1, per), {0.125, 0.25, 0.375, 0.5}));
            }
        // After a silence: nothing has been heard at the start, and later only the end of each turn is quiet enough.
        QVERIFY(near(heard(pair(gate(true, 1, 2)), "hat"), {0, 0.875, 1, 1.875}));
        // One that hears nothing is open. Two gates are both to be got through. One gate hears either of two drums.
        Document d = pair(gate(false, 1, 8));
        d.sculptures[1].stack[0].hears.clear();
        QCOMPARE(heard(d, "hat", 1).size(), 8);
        d = pair(gate(false, 1, 4));
        const PartId kick = d.sculptures[0].stack[0].id;
        d.insert({{d.sculptures[1].id, 0}, 1}, {gate(true, 0, 1, {kick})});
        d.sculptures[1].stack[1].id = d.fresh();
        QVERIFY(near(heard(d, "hat", 1), {0.125, 0.375, 0.5}));
        const PartId clap = add(d, 300, {drum(QStringLiteral("clap"), QStringLiteral("0002"))});
        QVERIFY(d.hear(d.sculptures[1].stack[0].id, d.sculpture(clap)->stack[0].id));
        QVERIFY(near(heard(d, "hat", 1), {0.125, 0.375, 0.5, 0.875}));
        QVERIFY(!d.hear(kick, kick));                                                                     // only gates hear, and only drums are heard
        QVERIFY(!d.hear(d.sculptures[1].stack[0].id, d.sculptures[1].stack[0].id));
        // What is silent is not heard: brake the kick, and only the clap is left.
        d.sculptures[0].braked = true;
        QVERIFY(near(heard(d, "hat", 1), {0.875}));
        // Two that answer each other. The first sings when the other has been quiet, the other when it has just been sung to.
        Document talk;
        const PartId q = add(talk, -200, {gate(true, 1, 2), drum(QStringLiteral("pulse"), QStringLiteral("22222222"))});
        const PartId a = add(talk, 200, {gate(false, 1, 8), gear(GearKind::Turn, -1, 16), drum(QStringLiteral("sine"), QStringLiteral("22222222"))});
        talk.hear(talk.sculpture(q)->stack[0].id, talk.sculpture(a)->stack[2].id);
        talk.hear(talk.sculpture(a)->stack[0].id, talk.sculpture(q)->stack[1].id);
        QVERIFY(near(heard(talk, "pulse"), {0, 0.625, 1.25, 1.875}));
        QVERIFY(near(heard(talk, "sine"), {0.0625, 0.6875, 1.3125, 1.9375}));
        // A ring at one moment: none of those in it hears the others, whichever comes first, but one outside hears them.
        Document ring;
        const PartId x = add(ring, 0, {gate(true, 0, 1), drum(QStringLiteral("kick"), QStringLiteral("2"))}), y = add(ring, 90, {gate(false, 0, 1), drum(QStringLiteral("clap"), QStringLiteral("2"))}),
                     z = add(ring, 180, {gate(false, 0, 1), drum(QStringLiteral("hat"), QStringLiteral("2"))});
        ring.hear(ring.sculpture(x)->stack[0].id, ring.sculpture(y)->stack[1].id);
        ring.hear(ring.sculpture(y)->stack[0].id, ring.sculpture(x)->stack[1].id);
        ring.hear(ring.sculpture(z)->stack[0].id, ring.sculpture(x)->stack[1].id);
        QCOMPARE(heard(ring, "kick").size(), 2);
        QCOMPARE(heard(ring, "clap").size(), 0);
        QCOMPARE(heard(ring, "hat").size(), 2);
        std::reverse(ring.sculptures.begin(), ring.sculptures.end());
        QCOMPARE(heard(ring, "kick").size(), 2);
        QCOMPARE(heard(ring, "clap").size(), 0);
        QCOMPARE(heard(ring, "hat").size(), 2);
        // Saved with what they hear, across sculptures and however it goes round.
        QString why;
        const auto back = fromJson(toJson(talk), &why);
        QVERIFY2(back, qPrintable(why));
        QCOMPARE(toJson(*back), toJson(talk));
        QCOMPARE(back->sculptures[0].stack[0].hears, QList<PartId>{back->sculptures[1].stack[2].id});
        QCOMPARE(heard(*back, "sine"), heard(talk, "sine"));
        QVERIFY(!fromJson(R"({"schema":4,"sculptures":[{"stack":[{"kind":"gate","opens":"when","hears":[3]}]}]})", nullptr));
        QVERIFY(!fromJson(R"({"schema":4,"sculptures":[{"stack":[{"kind":"gate","opens":"maybe","hears":[]}]}]})", nullptr));
        // Take the drum away and it is no longer heard.
        Stack gone;
        talk.take(talk.sculpture(a)->stack[2].id, true, &gone);
        talk.sweep();
        QVERIFY(talk.sculpture(q)->stack[0].hears.isEmpty());
        QCOMPARE(talk.sculpture(a)->stack[0].hears.size(), 1);
    }
    void aCopyOfAGateHearsWhatWasCopiedWithIt() {
        Document d;
        const PartId out = add(d, 0, {drum(QStringLiteral("clap"), QStringLiteral("2"))});
        const PartId s = add(d, 100, {drum(QStringLiteral("kick"), QStringLiteral("2000")), makeGate(), drum(QStringLiteral("hat"), QStringLiteral("2222"))});
        const PartId clap = d.sculpture(out)->stack[0].id, kick = d.sculpture(s)->stack[0].id, g = d.sculpture(s)->stack[1].id;
        QVERIFY(d.hear(g, kick) && d.hear(g, clap));
        QCOMPARE(d.earsOn(kick), QList<PartId>{g});
        Stack copy = d.sculpture(s)->stack;
        d.renumber(copy);
        QCOMPARE(copy[1].hears, (QList<PartId>{copy[0].id, clap}));                                        // its own kick, and the one clap there is
        QVERIFY(alike(copy, d.sculpture(s)->stack));
        // The same for castings, when one is poured from another and when one is changed.
        const PartId first = d.cast({{s, 0}, 0});
        QVERIFY(first);
        Stack again{*d.part(first)};
        d.renumber(again);
        const PartId second = again[0].id;
        QVERIFY(d.stand(std::move(again), 300, 0, true));
        QCOMPARE(d.part(second)->left[1].hears, (QList<PartId>{d.part(second)->left[0].id, clap}));
        const Document before = d;
        QVERIFY(d.hear(d.part(second)->left[1].id, d.part(second)->left[2].id));                            // now it hears its own hat too
        QVERIFY(d.pour(before));
        QCOMPARE(d.part(first)->left[1].hears, (QList<PartId>{kick, clap, d.part(first)->left[2].id}));
        QString why;
        const auto back = fromJson(toJson(d), &why);
        QVERIFY2(back, qPrintable(why));
        QCOMPARE(toJson(*back), toJson(d));
    }
    void valuesBetweenTheUsualOnes() {
        Registry reg;
        QVERIFY(reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true) > 0);
        const Part d = drum(QStringLiteral("pulse"), QStringLiteral("2"), 0, 0.3);
        const auto value = [&](const Part &p, const Flow &f, const char *key, quint8 peg = kMedium) { return voice(p, peg, f, 0, reg).control(QString::fromLatin1(key)); };
        // Twelve lengths of peg, each louder and longer than the last.
        const Part hat = drum(QStringLiteral("hat"), QStringLiteral("2"));
        for (int k = 1; k <= kLong; ++k) { QVERIFY(value(hat, {}, "amp", quint8(k)) > (k > 1 ? value(hat, {}, "amp", quint8(k - 1)) : 0)); QVERIFY(form::pegLength(k) > form::pegLength(k - 1)); }
        QCOMPARE(value(d, {}, "amp", kShort), value(d, {}, "amp") / 2);
        QCOMPARE(QList<int>({nextPeg(0), nextPeg(8), nextPeg(12), nextPeg(4)}), (QList<int>{8, 12, 4, 0}));
        for (int k = 0; k <= kLong; ++k) QVERIFY(nextPeg(quint8(k)) % 4 == 0 && nextPeg(quint8(k)) != k);
        // Nineteen steps to the octave.
        Part lift = cam(CamKind::Lift, {19});
        lift.octave = 19;
        QCOMPARE(value(d, through(lift, Flow{}), "freq"), 440.0);
        lift.steps = {11};
        QVERIFY(std::fabs(value(d, through(lift, Flow{}), "freq") - 220 * std::pow(2, 11 / 19.0)) < 1e-9);
        lift.steps = {-500, 500};
        tidy(lift);
        QCOMPARE(lift.steps, (QList<int>{-57, 57}));
        // Hundredths of a semitone, on the drum and from note to note.
        QVERIFY(std::fabs(value(toned(d, {{"tune", 50}}), {}, "freq") - 220 * std::pow(2, 0.5 / 12)) < 1e-9);
        QVERIFY(std::fabs(value(d, through(tone(QStringLiteral("tune"), {-8}), Flow{}), "freq") - 220 * std::pow(2, -1 / 12.0)) < 1e-9);
        // How long each note lasts.
        QCOMPARE(value(d, {}, "dur"), 0.3);
        QCOMPARE(value(d, through(tone(QStringLiteral("dur"), {8}), Flow{}), "dur"), 6.0);
        QVERIFY(std::fabs(value(d, through(tone(QStringLiteral("dur"), {-4}), Flow{}), "dur") - std::sqrt(0.3 * 0.02)) < 1e-9);
        // Saved, in a file that says it needs a newer version only when it does.
        Part fine = drum(QStringLiteral("pulse"), QStringLiteral("0123"));
        const auto schema = [](Stack s) { Document doc; add(doc, 0, std::move(s)); const auto back = fromJson(toJson(doc), nullptr); return back && toJson(*back) == toJson(doc) ? QJsonDocument::fromJson(toJson(doc))[u"schema"].toInt() : 0; };
        QCOMPARE(schema({fine}), 1);
        for (int k = 0; k <= kLong; ++k) { fine.pegs = {quint8(k), kMedium}; QCOMPARE(schema({fine}), k % 4 ? 4 : 1); Document doc; add(doc, 0, {fine}); QCOMPARE(fromJson(toJson(doc), nullptr)->sculptures[0].stack[0].pegs, fine.pegs); }
        lift.steps = {0, 11};
        for (const Part &p : {lift, once(cam(CamKind::Reach, {1, 4})), random(cam(CamKind::Shine, {1, 4}), 7, 4), cam(CamKind::Chance, {4}), gear(GearKind::Dice, 6, 3), gear(GearKind::Once, 64, 0), tone(QStringLiteral("dur"), {3}), makeGate()}) QCOMPARE(schema({p, four()}), 4);
        Part tidied = random(cam(CamKind::Lift, {0}), 9, 4);
        tidied.way = Way::Round;
        tidy(tidied);
        QVERIFY(tidied.seed == 1 && tidied.again == 0);
    }
    void aLeanCamMovesEachNoteAcross() {
        Registry reg;
        reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true);
        const auto pans = [&](Stack s, double x = 0) {
            Document d;
            add(d, x, std::move(s));
            QList<double> out;
            std::vector<Note> found;
            for (int i = 0; i < 1024; ++i) { found.clear(); notes(d, i / 1024.0, (i + 1) / 1024.0, i == 0, reg, &found); for (const Note &n : found) out << n.event.control(QStringLiteral("pan")); }
            return out.mid(0, 4);
        };
        const Part lean = cam(CamKind::Lean, {-8, 0, 4, 8});
        // Every instrument can be panned.
        for (const Material &m : materials()) QCOMPARE(pans({lean, drum(QString::fromLatin1(m.sound), QStringLiteral("2222"))}), (QList<double>{-1, 0, 0.5, 1}));
        QCOMPARE(pans({lean, cam(CamKind::Lean, {2}), four()}), (QList<double>{-0.75, 0.25, 0.75, 1}));   // they add up, no further than the edge
        QCOMPARE(pans({lean, four()}, 225), (QList<double>{-0.75, 0.25, 0.75, 1}));                       // from where it stands
        QCOMPARE(pans({four(), lean}), (QList<double>{0, 0, 0, 0}));                                      // only what it holds up
        QCOMPARE(pans({lean, makeLanding(), four()}), (QList<double>{0, 0, 0, 0}));
        QCOMPARE(cam(CamKind::Lean, {-20, 20}).steps, (QList<int>{-8, 8}));
        // Its bead goes across smoothly and is there when the note is. Nothing in the stack moves with it.
        Flow f;
        QCOMPARE(form::bead(lean, f), -1.0);
        f.turns = 0.75;
        QCOMPARE(form::bead(lean, f), 1.0);
        double most = 0;
        for (int i = 0; i < 1000; ++i) { Flow a, b; a.turns = i / 1000.0; b.turns = (i + 1) / 1000.0; most = std::max(most, std::fabs(form::bead(lean, b) - form::bead(lean, a))); }
        QVERIFY(most < 0.08);
        Document d;
        add(d, 0, {lean, four()});
        QCOMPARE(stand(d.sculptures[0], 0.1).parts[1].at, stand(d.sculptures[0], 0.6).parts[1].at);
        QCOMPARE(toJson(*fromJson(toJson(d), nullptr)), toJson(d));
    }
    void aLandingStartsAfresh() {
        const Stack s = numbered({gear(GearKind::Ratio, 3, 2), cam(CamKind::Lift, {7}), cam(CamKind::Reach, {2}), cam(CamKind::Shine, {8}), four(), makeLanding(), four()});
        const auto h = run(s, 1);
        QCOMPARE(times(h, s[4].id).size(), 6);
        QVERIFY(near(times(h, s[6].id), {0, 0.25, 0.5, 0.75}));
        for (const Heard &x : h) {
            const bool up = x.drum == s[6].id;
            QCOMPARE(x.flow.lift, up ? 0.0 : 7.0);
            QCOMPARE(x.flow.reach, up ? 1.0 : 0.5);
            QCOMPARE(x.flow.shine, up ? 0.5 : 1.0);
        }
        // On an arm, it goes back to what reached the arm, and in a casting, to what it would without the frame.
        const Stack arm = numbered({cam(CamKind::Lift, {5}), yoke({cam(CamKind::Lift, {12}), makeLanding(), four()}, {})});
        for (const Heard &x : run(arm, 1)) QCOMPARE(x.flow.lift, 5.0);
        QVERIFY(near(times(run(numbered({gear(GearKind::Ratio, 2, 1), casting(1, {gear(GearKind::Ratio, 2, 1), makeLanding(), four()})}), 1)), {0, 0.25, 0.5, 0.75}));
        // On a belted sculpture, to what the belt brings.
        Document d;
        const PartId lead = add(d, 0, {cam(CamKind::Lift, {4}), four()}), other = add(d, 300, {cam(CamKind::Lift, {12}), makeLanding(), four()});
        QVERIFY(d.belt(d.sculpture(lead)->stack[0].id, other));
        std::vector<Pluck> p;
        plucks(d.sculptures[1].stack, drives(d, 0)[1].flow, drives(d, 0.01)[1].flow, true, &p);
        QCOMPARE(p.size(), size_t(1));
        QCOMPARE(p[0].flow.lift, 4.0);
    }
    void aClimbChoosesTheStoreysThatSound() {
        const auto tower = [](Part climber) { return numbered({four(), cam(CamKind::Lift, {3}), climber, cam(CamKind::Lift, {12}), four(), makeLanding(), four(), makeLanding(), yoke({four()}, {})}); };
        const auto heard = [](const Stack &s, double from) {                       // which drums sound in the turn from there
            QSet<PartId> on;
            for (const Heard &x : run(s, from + 1, from)) if (x.at > from + 0.01) on << x.drum;
            QString out;
            for (PartId id : {s[0].id, s[4].id, s[6].id, s[8].left[0].id}) out += on.contains(id) ? u'x' : u'-';
            return out;
        };
        const Stack up = tower(climb({1, 2, 3, 0}, 1, 4)), only = tower(climb({1, 2, 3, 0}, 1, 4, true));
        QCOMPARE(heard(up, 0), QStringLiteral("xx--"));
        QCOMPARE(heard(up, 1), QStringLiteral("xxx-"));
        QCOMPARE(heard(up, 2), QStringLiteral("xxxx"));
        QCOMPARE(heard(up, 3), QStringLiteral("x---"));
        QCOMPARE(heard(only, 0), QStringLiteral("xx--"));
        QCOMPARE(heard(only, 1), QStringLiteral("x-x-"));
        QCOMPARE(heard(only, 2), QStringLiteral("x--x"));
        QCOMPARE(heard(only, 3), QStringLiteral("x---"));
        // A landing comes back to the climb, not to the foot, so what is under the climb is shared.
        for (const Heard &x : run(up, 3, 2)) QCOMPARE(x.flow.lift, x.drum == up[0].id ? 0.0 : x.drum == up[4].id ? 15.0 : 3.0);
        // A second climb, on an arm of a storey that is not open, opens nothing.
        const Stack nested = numbered({climb({1}, 1, 1), four(), makeLanding(), yoke({climb({8}, 1, 1), four(), makeLanding(), four()}, {})});
        for (const Heard &x : run(nested, 1)) QCOMPARE(x.drum, nested[1].id);
        // Neither does a belt from there.
        Document d;
        const PartId lead = add(d, 0, {climb({1}, 1, 1), makeLanding(), four()}), other = add(d, 300, {four()});
        d.belt(d.sculpture(lead)->stack[2].id, other);
        Registry reg;
        reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true);
        std::vector<Note> notesFound;
        notes(d, 0, 0.01, true, reg, &notesFound);
        QVERIFY(notesFound.empty());
        // Saved and opened.
        Document t;
        add(t, 0, only);
        QCOMPARE(toJson(*fromJson(toJson(t), nullptr)), toJson(t));
        QCOMPARE(fromJson(toJson(t), nullptr)->sculptures[0].stack[2].c, 2);
    }
    void partsAndStoreysMoveUpAndDown() {
        Document d;
        const auto k = [](const char *s) { return drum(QString::fromLatin1(s), QStringLiteral("2")); };
        const auto reads = [&] {
            QString out;
            for (const Part &p : d.sculptures[0].stack) out += p.kind == Kind::Landing ? u'|' : p.kind == Kind::Cam ? u'^' : p.sound[0];
            return out;
        };
        add(d, 0, {climb({1}, 1, 1), k("acid"), makeLanding(), k("hat"), k("pad"), makeLanding(), k("sine")});
        const Stack s = d.sculptures[0].stack;
        QCOMPARE(reads(), QStringLiteral("^a|hp|s"));
        QCOMPARE(d.shift(s[3].id, 1), s[3].id);
        QCOMPARE(reads(), QStringLiteral("^a|ph|s"));
        d.shift(s[3].id, -1);
        // A landing takes its storey along.
        QCOMPARE(d.shift(s[2].id, 1), s[2].id);
        QCOMPARE(reads(), QStringLiteral("^a|s|hp"));
        QCOMPARE(d.shift(s[2].id, 1), PartId(0));
        QCOMPARE(d.shift(s[2].id, -1), s[2].id);
        QCOMPARE(reads(), QStringLiteral("^a|hp|s"));
        // To the lowest storey, which has no landing: its first part is what is held then.
        QCOMPARE(d.shift(s[2].id, -1), s[3].id);
        QCOMPARE(reads(), QStringLiteral("^hp|a|s"));
        QCOMPARE(d.shift(s[0].id, -1), PartId(0));
        QCOMPARE(d.shift(s[6].id, 1), PartId(0));
        QCOMPARE(d.count(), 7);
    }
    void roundIsOnlyAWayOfLooking() {
        Registry reg;
        reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true);
        Document flat;
        const PartId foot = add(flat, 120, {four(), gear(GearKind::Ratio, 3, 2), cam(CamKind::Lift, {0, 12, 5}), four(), makeLanding(), four()});
        Document round = flat;
        QVERIFY(round.turnFace(foot));                                                              // all that can be
        for (const Part &p : round.sculptures[0].stack) QCOMPARE(p.round, p.kind != Kind::Landing);
        const auto played = [&](const Document &d) {
            QList<double> out;
            std::vector<Note> found;
            for (int i = 0; i < 512; ++i) {
                found.clear();
                notes(d, i / 256.0, (i + 1) / 256.0, i == 0, reg, &found);
                for (const Note &n : found) { out << (i + n.when) / 256; for (double v : n.event.controls) out << v; }
            }
            return out;
        };
        QVERIFY(!played(flat).isEmpty());
        QCOMPARE(played(round), played(flat));
        // A circle is as tall as it is wide, and still only what stands on the lift moves.
        const Sculpture &s = round.sculptures[0];
        QCOMPARE(form::height(s.stack[0]), 2 * form::radius(s.stack[0]));
        const Standing low = stand(s, 0.05);
        for (const double t : {0.25, 0.4, 0.6}) {
            const Standing now = stand(s, t);
            for (int i = 0; i < now.parts.size(); ++i) if (i != 3) QCOMPARE(now.parts[i].at, low.parts[i].at);
        }
        QVERIFY(stand(s, 0.3).parts[3].at.y() < low.parts[3].at.y() - 10);
        // Wider is still lower, and a deeper band rings longer. Reshaping by hand reads back as the same number.
        Part a = faced(four()), b = a;
        b.ring = 1.5;
        QVERIFY(form::hub(b) < form::hub(a));
        QVERIFY(std::fabs(form::ringAtHub(form::hub(b), form::radius(b)) - 1.5) < 1e-9);
        // Turned again, all are as they were. A mixed stack goes all round first.
        QVERIFY(round.turnFace(foot));
        QVERIFY(round == flat);
        round.turnFace(round.sculptures[0].stack[1].id);
        QVERIFY(round.sculptures[0].stack[1].round && !round.sculptures[0].stack[0].round);
        round.turnFace(foot);
        QVERIFY(round.sculptures[0].stack[0].round && round.sculptures[0].stack[1].round);
        QVERIFY(!round.turnFace(round.sculptures[0].stack[4].id));                                  // a landing does not go round
        // It is saved, and a part that cannot be round is not.
        QCOMPARE(toJson(*fromJson(toJson(round), nullptr)), toJson(round));
        QVERIFY(fromJson(toJson(round), nullptr)->sculptures[0].stack[0].round);
        QVERIFY(!faced(makeYoke()).round);
    }
    void aLiftMovesOnlyThePartThatStandsOnIt() {
        Document d;
        add(d, 0, {cam(CamKind::Lift, {0, 12, 5}), four(), four(), cam(CamKind::Lift, {7, 0}), yoke({four()}, {}), four()});
        const Sculpture &s = d.sculptures[0];
        const Part &lift = s.stack[0];
        const Standing low = stand(s, 0.1);
        QCOMPARE(low.parts[1].ride, 0.0);
        QCOMPARE(low.parts[1].travel, form::travel(lift));
        QVERIFY(form::travel(lift) > 10);
        for (const double t : {0.4, 0.7, 0.95, 3.41}) {
            const Standing now = stand(s, t);
            for (int i = 0; i < now.parts.size(); ++i) {
                // The drum on the first lift rides its pole, between its lowest place and its highest. Nothing else stirs:
                // not the drum above it, and not the yoke on the second lift, which would take its arm along.
                if (i != 1) { QCOMPARE(now.parts[i].at, low.parts[i].at); continue; }
                QCOMPARE(now.parts[i].at.x(), low.parts[i].at.x());
                QCOMPARE(low.parts[i].at.y() - now.parts[i].at.y(), now.parts[i].ride);
                QVERIFY(now.parts[i].ride >= 0 && now.parts[i].ride <= form::travel(lift));
            }
            QCOMPARE(now.top, low.top);
        }
        QCOMPARE(stand(s, 0.4).parts[1].ride, form::travel(lift));                    // the highest step is at the wire
        QVERIFY(stand(s, 0.7).parts[1].ride > 0 && stand(s, 0.7).parts[1].ride < form::travel(lift));
        // It is in place when its step comes to the wire, and gets there smoothly rather than all at once.
        QVERIFY(std::fabs(stand(s, 1 / 3.0 - 1e-7).parts[1].ride - form::travel(lift)) < 0.01);
        QCOMPARE(stand(s, 1 / 3.0).parts[1].ride, form::travel(lift));
        double most = 0;
        for (int i = 0; i < 2000; ++i) most = std::max(most, std::fabs(stand(s, (i + 1) / 1000.0).parts[1].ride - stand(s, i / 1000.0).parts[1].ride));
        QVERIFY(most < form::travel(lift) * 0.05);
        // The part above sits exactly on it at its highest.
        QCOMPARE(low.parts[2].at.y(), low.parts[1].at.y() - form::travel(lift) - form::height(s.stack[1]));
        // A part on a lift inside a casting rides too, and the frame does not change size.
        Document c;
        add(c, 0, {casting(1, {cam(CamKind::Lift, {0, 12}), four()}), four()});
        const Standing a = stand(c.sculptures[0], 0.1), b = stand(c.sculptures[0], 0.6);
        QVERIFY(b.parts[2].at.y() < a.parts[2].at.y() - 10);
        QCOMPARE(b.parts[0].h, a.parts[0].h);
        QCOMPARE(b.parts[3].at, a.parts[3].at);
        // The pitch still goes up, of course.
        QList<double> lifts;
        for (const Heard &x : run(s.stack, 1)) if (x.drum == s.stack[1].id) lifts << x.flow.lift;
        QCOMPARE(lifts, (QList<double>{0, 0, 12, 5}));
        Q_UNUSED(lift);
    }
    void lowerArmsReachFurther() {
        Document d;
        add(d, 0, {yoke({four()}, {four()}), yoke({four()}, {four()}), four()});
        const Standing st = stand(d.sculptures[0], 0);
        QVERIFY(st.parts[0].armLeft > st.parts[3].armLeft + 2 * form::radius(four()));
        double xs[3] = {0, 0, 0};
        // Arms to the left sound to the left.
        std::vector<Note> found;
        Registry reg;
        reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true);
        notes(d, 0, 0.01, true, reg, &found);
        QCOMPARE(found.size(), size_t(5));
        int l = 0, r = 0, c = 0;
        for (const Note &n : found) { const double p = n.event.control(QStringLiteral("pan")); (p < -0.01 ? l : p > 0.01 ? r : c)++; }
        QCOMPARE(l, 2); QCOMPARE(r, 2); QCOMPARE(c, 1);
        Q_UNUSED(xs);
    }
    void aBrakedFootIsSilent() {
        Document d;
        add(d, 0, {four()});
        Registry reg;
        reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true);
        std::vector<Note> found;
        d.sculptures[0].braked = true;
        notes(d, 0, 1, true, reg, &found);
        QVERIFY(found.empty());
        d.sculptures[0].braked = false;
        d.sculptures[0].foot = false;
        notes(d, 0, 1, true, reg, &found);
        QVERIFY(found.empty());
    }

    void liftingAPartLiftsWhatItHoldsUp() {
        Document d;
        const PartId a = add(d, 0, {four(), gear(GearKind::Back), four(), yoke({four()}, {})});
        const PartId g = d.sculptures[0].stack[1].id;
        Stack out;
        Document one = d;
        QVERIFY(one.take(g, false, &out));
        QCOMPARE(out.size(), size_t(3));
        QCOMPARE(one.sculpture(a)->stack.size(), size_t(1));
        out.clear();
        one = d;
        QVERIFY(one.take(g, true, &out));
        QCOMPARE(out.size(), size_t(1));
        QCOMPARE(one.sculpture(a)->stack.size(), size_t(3));
        // Into an arm.
        const PartId y = one.sculpture(a)->stack[2].id;
        QVERIFY(one.insert({{y, 2}, 0}, std::move(out)));
        QCOMPARE(one.part(y)->right.size(), size_t(1));
        QCOMPARE(one.find(g)->in, (StackRef{y, 2}));
        QCOMPARE(one.sculptureOf(g), a);
        QVERIFY(!one.insert({{999, 0}, 0}, {four()}));
    }
    void aBeltedSculptureTurnsAsIfItStoodThere() {
        Registry reg;
        reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true);
        const Stack below = {gear(GearKind::Ratio, 3, 2), cam(CamKind::Lift, {0, 5}), cam(CamKind::Reach, {2}), cam(CamKind::Shine, {8})};
        const Stack above = {gear(GearKind::Slip, 1, 8, 2), cam(CamKind::Lift, {0, 3, 7}), four()};
        Document one, two;
        Stack whole = below;
        whole.insert(whole.end(), above.begin(), above.end());
        add(one, 0, whole);
        // The belted one comes first in the document, so what drives it has to be worked out before its turn.
        const PartId rider = add(two, 0, above), driver = add(two, 0, below);
        QVERIFY(two.belt(two.sculpture(driver)->stack.back().id, rider));
        const auto play = [&](const Document &d) {
            QList<QPair<double, std::vector<double>>> out;
            std::vector<Note> found;
            for (int i = 0; i < 4096; ++i) {
                found.clear();
                notes(d, i / 1024.0, (i + 1) / 1024.0, i == 0, reg, &found);
                for (const Note &n : found) out << qMakePair(i + n.when, std::vector<double>(n.event.controls.begin(), n.event.controls.end()));
            }
            return out;
        };
        const auto want = play(one);
        QVERIFY(want.size() > 20);
        QCOMPARE(play(two), want);
    }
    void beltsRunInChainsButNeverInRings() {
        Document d;
        const PartId a = add(d, 0, {gear(GearKind::Ratio, 2, 1)}), b = add(d, 0, {gear(GearKind::Ratio, 3, 1)}), c = add(d, 0, {four()});
        const PartId ga = d.sculpture(a)->stack[0].id, gb = d.sculpture(b)->stack[0].id, drum = d.sculpture(c)->stack[0].id;
        QVERIFY(d.belt(gb, c));
        QVERIFY(d.belt(ga, b));
        QCOMPARE(drives(d, 1)[2].flow.turns, 6.0);
        // Nowhere it would come back round to itself, and the refusal changes nothing.
        const Document was = d;
        QVERIFY(!d.belt(drum, a));
        QVERIFY(!d.belt(ga, a));
        QVERIFY(!d.belt(a, a));
        QVERIFY(!d.belt(9999, a));
        QVERIFY(d == was);
        // A foot drives as well as a part does.
        QVERIFY(d.belt(a, c));
        QCOMPARE(drives(d, 1)[2].flow.turns, 1.0);
        // A brake stops everything down the line.
        d = was;
        d.sculpture(a)->braked = true;
        for (const Drive &x : drives(d, 1)) QVERIFY(!x.turning);
        // Loose parts turn nothing and cannot be turned.
        d = was;
        const PartId loose = add(d, 0, {gear(GearKind::Back)}, false);
        QVERIFY(!d.belt(ga, loose));
        QVERIFY(!d.belt(d.sculpture(loose)->stack[0].id, a));
    }
    void aBeltFollowsItsPartAndComesOffWithIt() {
        Document d;
        const PartId a = add(d, 0, {gear(GearKind::Ratio, 2, 1)}), b = add(d, 0, {four()}), c = add(d, 0, {gear(GearKind::Back)});
        const PartId g = d.sculpture(a)->stack[0].id;
        QVERIFY(d.belt(g, b));
        Stack held;
        Document moved = d;
        QVERIFY(moved.take(g, true, &held) && moved.insert({{c, 0}, 1}, std::move(held)));
        moved.sweep();
        QCOMPARE(moved.sculpture(b)->belt, g);
        QCOMPARE(drives(moved, 1)[1].flow.turns, -2.0);
        // Onto the very sculpture it drives: it would be turning itself, so the belt comes off.
        Document self = d;
        held.clear();
        QVERIFY(self.take(g, true, &held) && self.insert({{b, 0}, 0}, std::move(held)));
        self.sweep();
        QCOMPARE(self.sculpture(b)->belt, PartId(0));
        // Taken away altogether.
        held.clear();
        QVERIFY(d.take(g, true, &held));
        d.sweep();
        QCOMPARE(d.sculpture(b)->belt, PartId(0));
        QVERIFY(drives(d, 1)[1].turning);
    }
    void beltsSurviveSaving() {
        Document d;
        const PartId a = add(d, 0, {yoke({gear(GearKind::Back)}, {})}), b = add(d, 0, {four()}), c = add(d, 0, {four()});
        QCOMPARE(QByteArray(toJson(d)).contains("\"schema\": 1"), true);     // without belts, still a file any version can read
        QVERIFY(d.belt(d.sculpture(a)->stack[0].left[0].id, b) && d.belt(b, c));
        QString why;
        const auto back = fromJson(toJson(d), &why);
        QVERIFY2(back.has_value(), qPrintable(why));
        QCOMPARE(back->sculptures[1].belt, back->sculptures[0].stack[0].left[0].id);
        QCOMPARE(back->sculptures[2].belt, back->sculptures[1].id);
        QVERIFY(!fromJson("{\"schema\":2,\"sculptures\":[{\"belt\":1,\"stack\":[]}]}", &why));
        QVERIFY(!fromJson("{\"schema\":2,\"sculptures\":[{\"belt\":1,\"pulley\":2,\"stack\":[]},{\"belt\":2,\"pulley\":1,\"stack\":[]}]}", &why));
        QVERIFY(!fromJson("{\"schema\":2,\"sculptures\":[{\"pulley\":1,\"stack\":[]},{\"pulley\":1,\"stack\":[]}]}", &why));
    }
    void piecesSurviveSaving() {
        for (const Example &e : examples()) {
            const Document d = e.make();
            QString why;
            const auto back = fromJson(toJson(d), &why);
            QVERIFY2(back.has_value(), qPrintable(why));
            QCOMPARE(toJson(*back), toJson(d));
            QCOMPARE(back->count(), d.count());
        }
        QString why;
        QVERIFY(!fromJson("{\"schema\":6}", &why));
        QVERIFY(!fromJson("{\"schema\":1,\"sculptures\":[{\"stack\":[{\"kind\":\"wheel\"}]}]}", &why));
        QVERIFY(why.contains(QStringLiteral("wheel")));
        QVERIFY(!fromJson("not json", &why));
    }
    // Totems.
    void aTotemIsReadAndChecked() {
        using namespace totem;
        const CarvedPtr c = carve(QStringLiteral("(when (zmod clock 4) (play sine :freq 220 :amp 0.1))"));
        QVERIFY2(c->ok(), qPrintable(c->error));
        QCOMPARE(c->sounds, QStringList{QStringLiteral("sine")});
        QVERIFY(c->alone && !c->bends && !c->listens && c->wants.isEmpty());
        QCOMPARE(carve(c->code).get(), c.get());                                    // kept, not carved twice
        // What Totems writes is wrapped in a run, which comes off here. Comments and lines are nothing.
        const CarvedPtr run = carve(QStringLiteral("(run\n  ; the pulse\n  (when (zmod clock 4) (play sine)))"));
        QVERIFY(run->ok());
        QCOMPARE(run->nodes[0].kids.size(), size_t(1));
        // What is wrong is said, with where.
        const auto wrong = [](const char *code, const char *says, int at = -1) {
            const CarvedPtr c = carve(QString::fromLatin1(code));
            if (c->ok() || !c->error.contains(QLatin1String(says)) || (at >= 0 && c->errorAt != at)) { qWarning() << code << "gave" << c->error << c->errorAt; return false; }
            return true;
        };
        QVERIFY(wrong("(when (zmod clock 4) (play sine)", "missing"));
        QVERIFY(wrong("(wen true)", "not a word", 1));
        QVERIFY(wrong("(let ((x 3)) (rotate x 1))", "not a list written out"));
        QVERIFY(wrong("(let ((x (map (lambda (a) a) (list 1 2)))) (rotate x 1))", "not a list written out"));
        QVERIFY(wrong("(let ((x (list 1))) (swap x x))", "not a number written out"));
        QVERIFY(wrong("(rotate (list 1 2) 1)", "has to have a name"));
        QVERIFY(wrong("(call (lambda (x) (rotate x 1)) (list 1 2))", "input of a function"));
        QVERIFY(wrong("(let ((x (list 1 2)) (y (if true (do (rotate x 1) 1) 2))) (play kick))", ""));
        QVERIFY(wrong("(wake 0)", "from 1"));
        QVERIFY(wrong("(park (list 1))", "belongs here"));
        QVERIFY(wrong("(of 1)", "of can only say"));
        QVERIFY(wrong("(when (below (target a)) (play sine))", "Too much"));
        // What Totems names as heard is, here, the first, second and so on of what the ring is dragged to.
        const CarvedPtr named = carve(QStringLiteral("(when (or (heard (target ab-1)) (> (since (target cd-2)) 4) (heard (target ab-1))) (play sine))"));
        QVERIFY(!named->ok());                                                      // or takes two
        const CarvedPtr named2 = carve(QStringLiteral("(when (or (heard (target ab-1)) (or (> (since (target cd-2)) 4) (heard (target ab-1)))) (play sine))"));
        QVERIFY2(named2->ok(), qPrintable(named2->error));
        QCOMPARE(named2->ears, 2);
        QVERIFY(wrong("(+ 1 (play sine))", "calculation"));
        QVERIFY(wrong("(when 3 (play sine))", "test"));
        QVERIFY(wrong("(play sine :freq)", "needs a value"));
        QVERIFY(wrong("(play sine :freq 1 :freq 2)", "twice"));
        QVERIFY(wrong("(zmod clock 0)", "above 0"));
        QVERIFY(wrong("(when true (share ((a 1))))", "top"));
        QVERIFY(wrong("(let ((clock 1)) clock)", "word of the language"));
        QVERIFY(wrong("(lift)", "needs"));
        QVERIFY(wrong("(+ 1 (lift 2))", "calculation"));
        QVERIFY(wrong("(play sine :freq ?)", "empty place"));
        // What it does to others, and needs from them.
        const CarvedPtr b = carve(QStringLiteral("(share ((root 7) (kind (list 1 2)))) (lift root) (when (heard 2) (play kick)) (play sine :freq (* base 2))"));
        QVERIFY2(b->ok(), qPrintable(b->error));
        QCOMPARE(b->shares, (QStringList{QStringLiteral("root"), QStringLiteral("kind")}));
        QCOMPARE(b->wants, QStringList{QStringLiteral("base")});
        QVERIFY(b->bends && b->listens && !b->alone);
        QCOMPARE(b->ears, 2);
        // The language itself, worked out for one tick.
        const auto plays = [](const char *code, qint64 tick, int seed = 1) {
            World w;
            w.tick = tick;
            w.seed = seed;
            const Outcome o = reckon(*carve(QString::fromLatin1(code)), w, Ask::Notes);
            QList<double> out;
            if (!o.ok) { qWarning() << code << o.error; out << -1; }
            for (const Sounding &s : o.plays) out << (s.controls.empty() ? 0 : s.controls[0].second);
            return out;
        };
        QCOMPARE(plays("(when (zmod clock 4) (play sine :freq 220))", 8), QList<double>{220});
        QCOMPARE(plays("(when (zmod clock 4) (play sine :freq 220))", 9), QList<double>{});
        QCOMPARE(plays("(play sine :freq (cycle (list 110 165 220)))", 4), QList<double>{165});
        QCOMPARE(plays("(play sine :freq (at (list 110 165 220) -1))", 0), QList<double>{220});
        QCOMPARE(plays("(let ((f (lambda (x) (* x 2)))) (play sine :freq (call f 50)) (play sine :freq (+ 1 (len (map f (list 1 2 3))))))", 0), (QList<double>{100, 4}));
        QCOMPARE(plays("(if (> (mod clock 8) 3) (play sine :freq 1) (play sine :freq 2))", 5), QList<double>{1});
        QCOMPARE(plays("(play sine :freq (pow 2 (/ 12 12)))", 0), QList<double>{2});
        QCOMPARE(plays("(play sine :freq (/ 1 0))", 0), QList<double>{-1});                          // and nothing is played
        QCOMPARE(plays("(play sine :freq (rand 0 1))", 3), plays("(play sine :freq (rand 0 1))", 3));  // chance is the same every time
        QVERIFY(plays("(play sine :freq (rand 0 1))", 3) != plays("(play sine :freq (rand 0 1))", 4));
        QVERIFY(plays("(play sine :freq (rand 0 1))", 3) != plays("(play sine :freq (rand 0 1))", 3, 2));
        const QList<double> two = plays("(play sine :freq (rand 5 6)) (play sine :freq (rand 5 6))", 1);
        QVERIFY(two[0] != two[1] && two[0] >= 5 && two[0] < 6);
        // The face has a box for everything written, and a list of numbers is ridges that stand out by their size.
        const CarvedPtr f = carve(QStringLiteral("(when (zmod clock 4) (play sine :freq (cycle (list 110 165 220))))"));
        int ridges = 0, cells = 0;
        double widest = 0;
        for (const Box &x : f->boxes) { ridges += x.style == Box::Ridge; cells += x.cells; if (x.style == Box::Ridge) widest = std::max(widest, x.rect.width()); QVERIFY(x.rect.height() > 0 && x.rect.bottom() <= f->height); }
        QCOMPARE(ridges, 3);
        QCOMPARE(cells, 4 + 3);
        QVERIFY(widest > f->width && f->overhang > 10);
        QVERIFY(f->height > 60 && f->width >= 64);
        QCOMPARE(carve(pretty(f->code))->nodes.size(), f->nodes.size());
        QCOMPARE(withNumber(*f, f->nodes[f->nodes[f->nodes[0].kids[0]].kids[0]].kids[1], 3), QStringLiteral("(when (zmod clock 3) (play sine :freq (cycle (list 110 165 220))))"));
    }
    void aTotemsClockIsWhatHoldsItUp() {
        // Sixteen ticks to the turn, so every fourth is a beat. However finely the moments are cut, a tick is once.
        for (int per : {64, 1000, 1024, 5000}) QVERIFY(near(when(sing(on({pulse4()}), 2, per)), {0, 0.25, 0.5, 0.75, 1, 1.25, 1.5, 1.75}));
        QVERIFY(near(when(sing(on({carved(QStringLiteral("(when (zmod clock 4) (play sine))"), 8)}), 1)), {0, 0.5}));        // eight to the turn
        // A gear under it turns its clock faster. Nothing was written again.
        QVERIFY(near(when(sing(on({gear(GearKind::Ratio, 3, 2), pulse4()}), 1)), {0, 1 / 6.0, 2 / 6.0, 0.5, 4 / 6.0, 5 / 6.0}));
        QVERIFY(near(when(sing(on({gear(GearKind::Turn, 1, 8), pulse4()}), 1)), {0.125, 0.375, 0.625, 0.875}));
        QVERIFY(near(when(sing(on({gear(GearKind::Swing, 75, 4), carved(QStringLiteral("(when (zmod clock 2) (play sine))"))}), 0.5)), {0, 0.1875, 0.25, 0.4375}));
        // Backwards, the clock counts down, and the tune is read the other way.
        const Part tune = carved(QStringLiteral("(when (zmod clock 4) (play sine :freq (at (list 100 200 300 400) (/ clock 4))))"));
        QVERIFY(near(freqs(sing(on({tune}), 1)), {100, 200, 300, 400}));
        QVERIFY(near(freqs(sing(on({gear(GearKind::Back), tune}), 1)), {100, 400, 300, 200}));
        // A clutch stops the clock, and it goes on from where it was.
        QVERIFY(near(freqs(sing(on({clutch({1, 0}, 1, 2), tune}), 3)), {100, 200, 300, 400, 100, 200, 300, 400}));
        QVERIFY(near(when(sing(on({clutch({1, 0}, 1, 2), tune}), 3)), {0, 0.25, 0.5, 0.75, 1, 2.25, 2.5, 2.75}, 1e-3));
        // On a striker, each knock of the drum below is a tick.
        const Document struck = on({drum(QStringLiteral("kick"), QStringLiteral("20020020")), gear(GearKind::Strike, 16), carved(QStringLiteral("(play sine :freq (cycle (list 100 200 300)))"))});
        QVERIFY(near(when(sing(struck, 1), "sine"), {0, 0.375, 0.75}));
        QVERIFY(near(freqs(sing(struck, 2), "sine"), {100, 200, 300, 100, 200, 300}));
        // A once gear lets it come in late, and a landing gives it the foot's time again.
        QVERIFY(near(when(sing(on({gear(GearKind::Once, 1, 1), pulse4()}), 3)), {1, 1.25, 1.5, 1.75}));
        QVERIFY(near(when(sing(on({gear(GearKind::Ratio, 2, 1), pulse4(), makeLanding(), pulse4()}), 0.5)), {0, 0, 0.125, 0.25, 0.25, 0.375}));
        // A belt brings another sculpture's time to it.
        Document d;
        const PartId lead = add(d, 0, {gear(GearKind::Ratio, 2, 1)}), led = add(d, 200, {pulse4()});
        QVERIFY(d.belt(d.sculpture(lead)->stack[0].id, led));
        QVERIFY(near(when(sing(d, 0.5)), {0, 0.125, 0.25, 0.375}));
    }
    void whatHoldsATotemUpBendsItsNotes() {
        // The same cams that move a drum move what a totem plays.
        const auto one = [](Stack s) { const QList<Sung> all = sing(on(std::move(s)), 0.2); return all.value(0); };
        QCOMPARE(one({pulse4()}).freq, 220.0);
        QCOMPARE(one({pulse4()}).amp, 0.1);                                                     // as written, as in Totems
        QVERIFY(std::fabs(one({cam(CamKind::Lift, {12}), pulse4()}).freq - 440) < 1e-9);
        QVERIFY(std::fabs(one({cam(CamKind::Lift, {7}), cam(CamKind::Lift, {5}), pulse4()}).freq - 440) < 1e-9);
        QVERIFY(std::fabs(one({cam(CamKind::Reach, {2}), pulse4()}).amp - 0.05) < 1e-12);
        QVERIFY(std::fabs(one({cam(CamKind::Lean, {-8}), pulse4()}).pan + 1) < 1e-12);
        QVERIFY(std::fabs(one({tone(QStringLiteral("level"), {-8}), pulse4()}).amp) < 1e-12);
        const Part acid = carved(QStringLiteral("(when (zmod clock 4) (play acid :cutoff 400 :res 0.5 :dur 0.2))"));
        QVERIFY(one({cam(CamKind::Shine, {8}), acid}).event.control(QStringLiteral("cutoff")) > 2000);
        QVERIFY(one({tone(QStringLiteral("res"), {8}), acid}).event.control(QStringLiteral("res")) > 0.99);
        QVERIFY(one({tone(QStringLiteral("dur"), {8}), acid}).event.control(QStringLiteral("dur")) > 5);
        QCOMPARE(one({cam(CamKind::Glide, {-7}), acid}).event.control(QStringLiteral("glide")), -7.0);
        // What is out of the instrument's range is held at its end, and a control it has not is left out.
        QCOMPARE(one({carved(QStringLiteral("(play sine :freq 99999 :width 0.3)"))}).freq, 18000.0);
        // Out of reach is silent, and so is a storey the climb has shut.
        QVERIFY(sing(on({cam(CamKind::Reach, {0}), pulse4()}), 1).isEmpty());
        QCOMPARE(sing(on({climb({1}, 1, 1), pulse4(), makeLanding(), pulse4()}), 1).size(), 4);
        // Chance cams throw for each note, and a gate lets a totem through or not, just as it does a drum.
        QVERIFY(sing(on({cam(CamKind::Chance, {0}), pulse4()}), 1).isEmpty());
        const int some = int(sing(on({cam(CamKind::Chance, {4}), carved(QStringLiteral("(play hat)"))}), 8).size());
        QVERIFY(some > 40 && some < 88);
        QCOMPARE(sing(on({cam(CamKind::Chance, {4}), carved(QStringLiteral("(play hat)"))}), 8).size(), some);
        Document d;
        const PartId kick = add(d, 0, {drum(QStringLiteral("kick"), QStringLiteral("2000"))}), top = add(d, 100, {gate(true, 0, 1), carved(QStringLiteral("(when (zmod clock 4) (play hat))"))});
        QVERIFY(d.hear(d.sculpture(top)->stack[0].id, d.sculpture(kick)->stack[0].id));
        QVERIFY(near(when(sing(d, 1), "hat"), {0.25, 0.5, 0.75}));
        // Where the sculpture stands is where it sounds, and the code's own pan is from there.
        Document far;
        add(far, 450, {carved(QStringLiteral("(play sine :pan -0.25)"))});
        QVERIFY(std::fabs(sing(far, 0.05)[0].pan - 0.25) < 1e-9);
    }
    void aTotemBendsWhatItHoldsUp() {
        // lift, reach, shine and lean are what a cam does, worked out by code. A drum stood on the totem follows.
        const Part bell = drum(QStringLiteral("sine"), QStringLiteral("2222"));
        const double home = sing(on({bell}), 0.1)[0].freq;
        const QList<Sung> lifted = sing(on({carved(QStringLiteral("(lift (cycle (list 0 12 7 -12)))"), 4), bell}), 1);
        QVERIFY(near(freqs(lifted), {home, home * 2, home * std::pow(2, 7 / 12.0), home / 2}, 1e-6));
        // It adds to what is below it, like any lift, and another totem above is moved as well.
        QVERIFY(std::fabs(sing(on({cam(CamKind::Lift, {12}), carved(QStringLiteral("(lift 12)")), pulse4()}), 0.1)[0].freq - 880) < 1e-6);
        const QList<Sung> quiet = sing(on({carved(QStringLiteral("(reach (if (zmod clock 8) 1 0.5))")), bell}), 1);
        QVERIFY(std::fabs(quiet[1].amp / quiet[0].amp - 0.5) < 1e-9 && std::fabs(quiet[2].amp / quiet[0].amp - 1) < 1e-9);
        QVERIFY(near(when(sing(on({carved(QStringLiteral("(when (> (mod clock 16) 7) (reach 0))")), bell}), 2)), {0, 0.25, 1, 1.25}));
        QVERIFY(std::fabs(sing(on({carved(QStringLiteral("(lean -0.5)")), bell}), 0.1)[0].pan + 0.5) < 1e-9);
        const Part acid = drum(QStringLiteral("acid"), QStringLiteral("2"));
        QVERIFY(sing(on({carved(QStringLiteral("(shine 1)")), acid}), 0.1)[0].event.control(QStringLiteral("cutoff")) > sing(on({carved(QStringLiteral("(shine 0)")), acid}), 0.1)[0].event.control(QStringLiteral("cutoff")) * 20);
        // What is under the totem is not touched, nor what is out on an arm below it. A landing above starts afresh.
        const QList<Sung> split = sing(on({bell, carved(QStringLiteral("(lift 12)")), bell, makeLanding(), bell}), 0.1);
        QVERIFY(near(freqs(split), {home, home * 2, home}, 1e-6));
        // It can play and hand on at once, and is not moved by what it hands on.
        const QList<Sung> both = sing(on({carved(QStringLiteral("(lift 12) (when (zmod clock 16) (play sine :freq 100))")), bell}), 0.1);
        QVERIFY(near(freqs(both), {100, home * 2}, 1e-6));
        // Names go up the stack: a totem below shares, and those it holds up use them.
        const Part conductor = carved(QStringLiteral("(share ((root (at (list 100 150) (/ (- clock (mod clock 8)) 8))) (scale (list 1 2))))"));
        const Part player = carved(QStringLiteral("(when (zmod clock 4) (play sine :freq (* root (at scale (/ clock 4)))))"));
        QVERIFY(near(freqs(sing(on({conductor, player}), 1)), {100, 200, 150, 300}));
        QVERIFY(near(freqs(sing(on({conductor, gear(GearKind::Ratio, 2, 1), player}), 0.5)), {100, 200, 100, 200}));       // each by its own clock
        QVERIFY(sing(on({player, conductor}), 1).isEmpty());                                                                 // only up
        QVERIFY(sing(on({conductor, makeLanding(), player}), 1).isEmpty());                                                  // and not past a landing
        QCOMPARE(sing(on({conductor, yoke({player}, {player})}), 1).size(), 8);                                              // but out along arms
        Document d;
        const PartId lead = add(d, 0, {conductor}), led = add(d, 100, {player});
        QVERIFY(d.belt(d.sculpture(lead)->stack[0].id, led));
        QVERIFY(near(freqs(sing(d, 1)), {100, 200, 150, 300}));                                                             // and along a belt
        // The nearest of two with the same name is the one that is meant.
        QVERIFY(near(freqs(sing(on({carved(QStringLiteral("(share ((n 1)))")), carved(QStringLiteral("(share ((n 2)))")), carved(QStringLiteral("(when (zmod clock 16) (play sine :freq (* 100 n)))"))}), 1)), {200}));
    }
    void totemsAndDrumsHearEachOther() {
        // A totem hears a drum, in the tick before, as it would another totem in Totems.
        Document d;
        const PartId kick = add(d, 0, {drum(QStringLiteral("kick"), QStringLiteral("2020000000000000"))});
        const PartId echo = add(d, 100, {carved(QStringLiteral("(when (heard) (play clap))"))});
        const PartId k = d.sculpture(kick)->stack[0].id, e = d.sculpture(echo)->stack[0].id;
        QVERIFY(d.hear(e, k));
        QVERIFY(!d.hear(e, e) && !d.hear(k, e));
        for (int per : {64, 1000, 1024}) QVERIFY(near(when(sing(d, 1, per), "clap"), {1 / 16.0, 3 / 16.0}));
        d.part(e)->code = QStringLiteral("(when (= (since) 3) (play clap))");
        QVERIFY(near(when(sing(d, 1), "clap"), {5 / 16.0}));                                                                // three after the last of them
        d.part(e)->code = QStringLiteral("(when (and (zmod clock 4) (> (since 1) 100)) (play clap))");                     // never yet
        QVERIFY(near(when(sing(d, 1), "clap"), {0}));
        // And a gate hears a totem, and one totem another, both ways round.
        Document two;
        const PartId a = add(two, 0, {carved(QStringLiteral("(when (or (= clock 0) (= (since) 2)) (play sine))"))}), b = add(two, 100, {carved(QStringLiteral("(when (= (since) 2) (play clap))"))});
        QVERIFY(two.hear(two.sculpture(a)->stack[0].id, two.sculpture(b)->stack[0].id) && two.hear(two.sculpture(b)->stack[0].id, two.sculpture(a)->stack[0].id));
        QVERIFY(near(when(sing(two, 0.5), "sine"), {0, 4 / 16.0}));
        QVERIFY(near(when(sing(two, 0.5), "clap"), {2 / 16.0, 6 / 16.0}));
        Document gated;
        const PartId t = add(gated, 0, {carved(QStringLiteral("(when (zmod clock 8) (play sine))"))}), g = add(gated, 100, {gate(false, 0, 1), drum(QStringLiteral("hat"), QStringLiteral("22222222"))});
        QVERIFY(gated.hear(gated.sculpture(g)->stack[0].id, gated.sculpture(t)->stack[0].id));
        QVERIFY(near(when(sing(gated, 1), "hat"), {0, 0.5}));
        // Taking away what is heard takes the ear away too, and a copy of both hears its own.
        QCOMPARE(gated.earsOn(gated.sculpture(t)->stack[0].id).size(), 1);
        Stack lifted;
        QVERIFY(gated.take(gated.sculpture(t)->stack[0].id, false, &lifted));
        gated.sweep();
        QVERIFY(gated.sculptures.back().stack[0].hears.isEmpty());
        // below: the drum, or the totem, right beneath it sounds at this very moment.
        QVERIFY(near(when(sing(on({drum(QStringLiteral("kick"), QStringLiteral("2002000000000000")), carved(QStringLiteral("(when (below) (play hat))"))}), 1), "hat"), {0, 3 / 16.0}));
        QVERIFY(near(when(sing(on({pulse4(), carved(QStringLiteral("(when (below) (play hat))"))}), 0.5), "hat"), {0, 0.25}));
        QVERIFY(sing(on({carved(QStringLiteral("(when (below) (play hat))"))}), 1).isEmpty());
        // So does one whose notes hang on a name it is given, on what it hears or on what is below it. A drum further down is not mistaken for it.
        const Part names = carved(QStringLiteral("(share ((hit 3)))"), 4), uses = carved(QStringLiteral("(when (= (mod clock 4) hit) (play kick))"), 4), over = carved(QStringLiteral("(when (below) (play hat))"), 4);
        QVERIFY(near(when(sing(on({pulse4(), names, uses, over}), 2), "hat"), {0.75, 1.75}));
        QVERIFY(near(when(sing(on({pulse4(), names, uses, over, carved(QStringLiteral("(when (below) (play clap))"), 4)}), 2), "clap"), {0.75, 1.75}));
        QVERIFY(sing(on({pulse4(), names, carved(QStringLiteral("(when (= hit 0) (play kick))"), 4), over}), 2).size() == 8);       // only the four pegs a turn of the drum
        Part sleeper = uses;
        sleeper.asleep = true;
        QVERIFY(when(sing(on({pulse4(), names, sleeper, over}), 2), "hat").isEmpty());
        QVERIFY(when(sing(on({names, uses, makeLanding(), over}), 2), "hat").isEmpty());
        // And along a belt, from a sculpture that comes later in the piece.
        Document belted;
        const PartId top = add(belted, 0, {over}), base = add(belted, 300, {names, uses});
        QVERIFY(belted.belt(belted.sculpture(base)->stack[1].id, top));
        QVERIFY(near(when(sing(belted, 2), "hat"), {0.75, 1.75}));
    }
    void aTotemKnocksAStriker() {
        // What a totem plays knocks a striker above it, as a drum's pegs do: code says when, and a cam says which note.
        const Part rhythm = carved(QStringLiteral("(when (< (mod (* clock 3) 8) 3) (play kick))"), 8);                      // three in eight, spread out
        const Document d = on({rhythm, gear(GearKind::Strike, 4), cam(CamKind::Lift, {0, 12, 7, 5}), drum(QStringLiteral("sine"), QStringLiteral("2222"))});
        const QList<Sung> all = sing(d, 2);
        QVERIFY(near(when(all, "kick"), {0, 0.375, 0.75, 1, 1.375, 1.75}));
        QVERIFY(near(when(all, "sine"), when(all, "kick")));
        const double home = freqs(all, "sine")[0];
        QVERIFY(near(freqs(all, "sine"), {home, home * 2, home * std::pow(2, 7 / 12.0), home * std::pow(2, 5 / 12.0), home, home * 2}, 1e-6));
        // Its notes are counted from how far it has turned, so the same moment is found again from nothing.
        const Sculpture &s = d.sculptures[0];
        Flow f;
        f.turns = f.now = 1.5;
        Flow at = f;
        for (int i = 0; i < 2; ++i) at = through(s.stack[size_t(i)], at);
        QCOMPARE(at.turns, 4 / 4.0);                                                                                        // five knocks so far: on the fifth notch
        f.turns = f.now = 0.74;
        at = f;
        for (int i = 0; i < 2; ++i) at = through(s.stack[size_t(i)], at);
        QCOMPARE(at.turns, 1 / 4.0);
        // One that listens, or uses a name from below, cannot be counted, and lets the drum under it knock instead.
        const Document through2 = on({drum(QStringLiteral("kick"), QStringLiteral("2000")), carved(QStringLiteral("(when (below) (play hat))")), gear(GearKind::Strike, 4), drum(QStringLiteral("sine"), QStringLiteral("2222"))});
        QVERIFY(near(when(sing(through2, 2), "sine"), {0, 1}));
    }
    void aTotemRewritesItself() {
        // As Totems has it: what is asked for on one tick is there on the next, whichever order it is written in.
        const QString play = QStringLiteral("(play sine :freq (at steps 0))"), turn = QStringLiteral("(rotate steps 1)"), let = QStringLiteral("(let ((steps (list 100 200 300))) %1 %2)");
        for (const QString &code : {let.arg(play, turn), let.arg(turn, play)})
            for (int per : {100, 1000, 1024, 5000}) QVERIFY(near(freqs(sing(on({carved(code, 4)}), 1, per)), {100, 200, 300, 100}));
        QVERIFY(near(freqs(sing(on({carved(QStringLiteral("(let ((steps (list 100 200 300))) (play sine :freq (at steps 0)) (rotate (target steps) -1))"), 4)}), 1)), {100, 300, 200, 100}));
        // Two numbers change places. The code is as it was written but for them.
        Became b;
        const QString swap = QStringLiteral("(let ((low 110) ; the root\n      (high 440.5))\n  (play sine :freq low)\n  (when (= clock 1) (swap low high)))");
        QVERIFY(near(freqs(sing(on({carved(swap, 4)}), 1, 1024, &b)), {110, 110, 440.5, 440.5}));
        QCOMPARE(b.parts.size(), 1);
        QCOMPARE(b.parts.begin()->now.code, QString(swap).replace(QStringLiteral("440.5"), QStringLiteral("x")).replace(QStringLiteral("110"), QStringLiteral("440.5")).replace(u'x', QStringLiteral("110")));
        // Two lists in one totem.
        const QString trade = QStringLiteral("(let ((a (list 100 200)) (b (list 300))) (play sine :freq (cycle a)) (when (zmod (+ clock 1) 2) (trade a b)))");
        QVERIFY(near(freqs(sing(on({carved(trade, 4)}), 1.5)), {100, 200, 300, 300, 100, 200}));
        // Its clock is what holds it up, so a gear under it makes it change faster, and a clutch makes it wait.
        const QString step = let.arg(play, turn);
        QVERIFY(near(freqs(sing(on({gear(GearKind::Ratio, 2, 1), carved(step, 4)}), 1)), {100, 200, 300, 100, 200, 300, 100, 200}));
        QVERIFY(near(freqs(sing(on({clutch({1, 0}), carved(step, 4)}), 2)), {100, 200, 300, 100, 200}));
        // A list that names something outside itself cannot leave its place, and nothing that would not fit is done.
        const Document no = on({carved(QStringLiteral("(let ((r 2)) (let ((a (list r 1)) (b (list 5))) (play sine :freq (* 100 (at a 0))) (trade a b)))"), 4)});
        QVERIFY(near(freqs(sing(no, 1, 1024, &b)), {200, 200, 200, 200}));
        QVERIFY(b.skipped.value(no.sculptures[0].stack[0].id).contains(QStringLiteral("cannot leave its place")));
        QVERIFY(b.parts.isEmpty());
    }
    void totemsRewriteOthers() {
        // Up the stack: a name that is shared by the one below is rewritten there, for all who use it.
        const QString shares = QStringLiteral("(share ((steps (list 100 200 300))))"), uses = QStringLiteral("(play sine :freq (at steps 0))");
        QVERIFY(near(freqs(sing(on({carved(shares), carved(uses, 4), carved(QStringLiteral("(rotate steps 1)"), 4)}), 1)), {100, 200, 300, 100}));
        // Through the ring: a list in another totem, a cam's steps and a drum's pegs.
        Document d;
        const Part tune = carved(QStringLiteral("(let ((line (list 100 200))) (play sine :freq (cycle line)))"), 4);
        const PartId a = add(d, 0, {tune, cam(CamKind::Lift, {0, 12}), drum(QStringLiteral("hat"), QStringLiteral("2020"))});
        const PartId c = add(d, 200, {carved(QStringLiteral("(let ((mine (list 7 5))) (when (= clock 1) (trade (of 1 line) mine) (rotate (of 3) 1)) (when (= clock 3) (trade mine (of 2))))"), 4)});
        Stack &s = d.sculpture(a)->stack;
        const PartId line = s[0].id, lift = s[1].id, hat = s[2].id, chief = d.sculpture(c)->stack[0].id;
        for (PartId id : {line, lift, hat}) QVERIFY(d.hear(chief, id));
        Became b;
        const QList<Sung> all = sing(d, 2, 1024, &b);
        QVERIFY(near(freqs(all, "sine").mid(0, 4), {100, 200, 20, 20}));                                                  // 7 and 5 are too low to be heard as such: the instrument's least
        QVERIFY(near(when(all, "hat"), {0, 0.75, 1.25, 1.75}));
        QVERIFY(b.skipped.value(chief).contains(QStringLiteral("whole numbers from")));                                      // 100 and 200 are no steps of a cam
        QCOMPARE(become(d, b).part(lift)->steps, QList<int>({0, 12}));
        // Neither the piece as it was made nor the next run knows anything of it.
        QCOMPARE(d.part(line)->code, tune.code);
        QVERIFY(near(freqs(sing(d, 0.5), "sine"), {100, 200}));
        // A list on a cam, and the cam's in the totem.
        Document e = on({cam(CamKind::Lift, {0, 12}), drum(QStringLiteral("sine"), QStringLiteral("2222")), carved(QStringLiteral("(let ((mine (list 0 7 12 7))) (when (= clock 0) (trade mine (of 1))))"), 1)});
        Stack &t = e.sculptures[0].stack;
        QVERIFY(e.hear(t[2].id, t[0].id));
        sing(e, 0.5, 1024, &b);
        QCOMPARE(become(e, b).part(t[0].id)->steps, QList<int>({0, 7, 12, 7}));
        QVERIFY(become(e, b).part(t[2].id)->code.contains(QStringLiteral("(list 0 12)")));
        // A gate cannot have hold of a cam, and nothing has hold of itself.
        Document g = on({makeGate(), cam(CamKind::Lift, {0})});
        QVERIFY(!g.hear(g.sculptures[0].stack[0].id, g.sculptures[0].stack[1].id));
        QVERIFY(!e.hear(t[2].id, t[2].id));
    }
    void aHandoverLandsOnItsTick() {
        Document d;
        const PartId a = add(d, 0, {carved(QStringLiteral("(let ((line (list 100))) (play sine :freq (cycle line)))"), 8)});
        const PartId b = add(d, 200, {carved(QStringLiteral("(let ((line (list 300))) (when (= clock 2) (handover line (of 1 line) 4)))"), 8)});
        QVERIFY(d.hear(d.sculpture(b)->stack[0].id, d.sculpture(a)->stack[0].id));
        for (int per : {100, 1000, 1024, 5000}) QVERIFY(near(freqs(sing(d, 1, per)), {100, 100, 100, 100, 100, 100, 300, 300}));      // called on tick 2, there on tick 6
        Became b2;
        sing(d, 0.5, 1024, &b2);
        QCOMPARE(b2.coming.size(), size_t(1));
        QCOMPARE(b2.coming[0].total, 4);
        QCOMPARE(b2.coming[0].left, 2);
        // It is the clock of the one that calls it that counts.
        d.sculpture(b)->stack.insert(d.sculpture(b)->stack.begin(), gear(GearKind::Ratio, 1, 2));
        QVERIFY(near(freqs(sing(d, 2)), {100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 300, 300, 300, 300}));
        // One that is on its way is not called again, and one whose caller goes to sleep is called off.
        Document e = on({carved(QStringLiteral("(let ((x (list 100)) (y (list 300))) (play sine :freq (cycle x)) (handover x y 3))"), 8)});
        QVERIFY(near(freqs(sing(e, 1)), {100, 100, 100, 300, 300, 300, 100, 100}));
        e = on({carved(QStringLiteral("(let ((x (list 100)) (y (list 300))) (play sine :freq (cycle x)) (handover x y 3) (when (= clock 1) (park self)))"), 8)});
        sing(e, 1, 1024, &b2);
        QVERIFY(b2.coming.empty());
    }
    void totemsWakeAndPark() {
        // A drum and a totem, asleep and awake, by what another totem says.
        Document d;
        Part hat = drum(QStringLiteral("hat"), QStringLiteral("2222"));
        hat.asleep = true;
        const PartId a = add(d, 0, {hat, pulse4()});
        const PartId c = add(d, 200, {carved(QStringLiteral("(when (= clock 1) (wake 1) (park 2)) (when (= clock 5) (wake) (park 1))"), 4)});
        const Stack &s = d.sculpture(a)->stack;
        const PartId chief = d.sculpture(c)->stack[0].id;
        QVERIFY(near(when(sing(d, 1)), {0, 0.25, 0.5, 0.75}));                                                            // no ring, so only the pulse is heard
        for (int i : {0, 1}) QVERIFY(d.hear(chief, s[size_t(i)].id));
        const QList<Sung> all = sing(d, 2);
        QVERIFY(near(when(all, "hat"), {0.5, 0.75, 1, 1.25}));
        QVERIFY(near(when(all, "sine"), {0, 0.25, 1.5, 1.75}));
        // It is kept in the file, and an earlier build is told that it cannot read it.
        QString e;
        const auto back = fromJson(toJson(d), &e);
        QVERIFY2(back.has_value(), qPrintable(e));
        QVERIFY(back->sculptures[0].stack[0].asleep && !back->sculptures[0].stack[1].asleep);
        QCOMPARE(toJson(*back), toJson(d));
        QCOMPARE(QJsonDocument::fromJson(toJson(on({hat}))).object()[u"schema"].toInt(), 5);
        // One that sleeps bends nothing, but still shares its names, and can be rewritten.
        Part low = carved(QStringLiteral("(share ((f 220))) (lift 12)"));
        low.asleep = true;
        QVERIFY(near(freqs(sing(on({low, carved(QStringLiteral("(play sine :freq f)"), 1)}), 1)), {220}));
    }
    void aStrikerDoesNotJump() {
        // What knocks a striker is counted from the beginning. When the drum below is rewritten, parked or woken, the count goes on from where it was.
        Document d;
        const PartId a = add(d, 0, {drum(QStringLiteral("kick"), QStringLiteral("2020")), gear(GearKind::Strike, 8), carved(QStringLiteral("(play sine :freq (+ 100 clock))"), 8)});
        const PartId c = add(d, 200, {carved(QStringLiteral("(when (= clock 5) (rotate (of 1) 1)) (when (= clock 9) (park 1)) (when (= clock 14) (wake 1))"), 4)});
        QVERIFY(d.hear(d.sculpture(c)->stack[0].id, d.sculpture(a)->stack[0].id));
        const QList<Sung> all = sing(d, 5);
        QVERIFY(near(when(all, "kick"), {0, 0.5, 1, 1.75, 2.25, 3.75, 4.25, 4.75}));
        QVERIFY(near(when(all, "sine"), when(all, "kick")));
        QVERIFY(near(freqs(all, "sine"), {100, 101, 102, 103, 104, 105, 106, 107}));
        // The same for a totem whose rhythm is a list that is rotated or handed over.
        const QString beat = QStringLiteral("(let ((on (list 1 0 0 1 0 0 1 0)) (off (list 0 1 1 0))) (when (= (cycle on) 1) (play kick)) (when (= (mod clock 5) 4) (%1)))");
        for (const char *how : {"rotate on 1", "trade on off", "handover on off 3"}) {
            const QList<Sung> t = sing(on({carved(beat.arg(QLatin1String(how)), 8), gear(GearKind::Strike, 64), carved(QStringLiteral("(play sine :freq (+ 100 clock))"), 64)}), 4);
            QVERIFY(when(t, "kick").size() > 8);
            QVERIFY2(near(when(t, "sine"), when(t, "kick")), how);
            QList<double> up;
            for (int i = 0; i < when(t, "kick").size(); ++i) up << 100 + i;
            QVERIFY2(near(freqs(t, "sine"), up), how);
        }
    }
    void rewritingMovesNothing() {
        // Lists of other lengths come and go, and steps of other heights, but every part stays where it stands: there is room for the largest from the start.
        QList<Document> all;
        for (const char *key : {"spare-steps", "changing-hands"}) for (const Example &x : examples()) if (QLatin1String(x.key) == QLatin1String(key)) all << x.make();
        QCOMPARE(all.size(), 2);
        // The same with a long list and a short one on the arms of a yoke, one of them inside a casting, and more on top.
        Document d;
        const Part brief = carved(QStringLiteral("(let ((a (list 1 2))) (play sine :freq (cycle a)))")), big = carved(QStringLiteral("(let ((a (list 100 200 300 40000.25 500 600 700 800))) (play sine :freq (cycle a)))"));
        const PartId s = add(d, 0, {cam(CamKind::Lift, {0, 1}), yoke({brief, drum(QStringLiteral("hat"), QStringLiteral("2"))}, {big, drum(QStringLiteral("hat"), QStringLiteral("2"))}), pulse4()});
        const PartId t = add(d, 400, {carved(QStringLiteral("(when (= (mod clock 16) 3) (trade (of 1 a) (of 2 a))) (when (= (mod clock 16) 9) (trade (of 2 a) (of 3)))"))});
        const Stack &k = d.sculpture(s)->stack;
        for (PartId id : {k[1].left[0].id, k[1].right[0].id, k[0].id}) QVERIFY(d.hear(d.sculpture(t)->stack[0].id, id));
        QVERIFY(d.cast({{k[1].id, 1}, 0}));
        all << d;
        // A drum and a totem on an arm, parked and woken, and a totem in the trunk that parks itself: the arms stay as long as they are.
        Document e;
        const PartId u = add(e, 0, {yoke({drum(QStringLiteral("hat"), QStringLiteral("2222"))}, {carved(QStringLiteral("(play sine)"))}), carved(QStringLiteral("(when (= (mod clock 16) 7) (park self))"))});
        const PartId w = add(e, 400, {carved(QStringLiteral("(when (= (mod clock 16) 2) (park)) (when (= (mod clock 32) 21) (wake 2))"))});
        const Stack &m = e.sculpture(u)->stack;
        for (PartId id : {m[0].left[0].id, m[0].right[0].id, m[1].id}) QVERIFY(e.hear(e.sculpture(w)->stack[0].id, id));
        all << e;
        for (const Document &doc : std::as_const(all)) {
            const Rooms rooms = roomsFor(doc);
            const auto where = [&](const Document &now, double turns) {
                QHash<PartId, QPointF> at;
                for (const Sculpture &q : now.sculptures) for (const Placed &pl : stand(q, turns).parts) at.insert(pl.part->id, pl.at + QPointF(0, pl.ride));
                return at;
            };
            const auto first = where(become(doc, {}, rooms), 0);
            int changes = 0;
            Became b, last;
            for (double turns : {0.3, 0.7, 1.4, 2.1, 3.3, 4.2, 5.1, 7.9}) {
                sing(doc, turns, 128, &b);
                changes += !b.parts.isEmpty();
                const Document now = become(doc, b, rooms);
                const auto here = where(now, turns);
                for (auto it = first.cbegin(); it != first.cend(); ++it) QVERIFY2((here.value(it.key()) - *it).manhattanLength() < 1e-9, qPrintable(QStringLiteral("part %1 at %2").arg(it.key()).arg(turns)));
                for (const Sculpture &q : now.sculptures) for (const Placed &pl : stand(q, turns).parts) if (pl.part->tall > 0 && pl.part->kind == Kind::Totem) QVERIFY(pl.h <= pl.part->tall + 1e-9);
            }
            QVERIFY(changes > 3);
        }
    }
    void anEmptyPlaceIsCarvedButNotPlayed() {
        const totem::CarvedPtr c = totem::carve(QStringLiteral("(when ? (play kick :amp ?))"));
        QVERIFY(!c->ok() && c->readable());
        QCOMPARE(c->holes, 2);
        QVERIFY2(c->error.contains(QStringLiteral("empty place")) && c->error.contains(QStringLiteral("test")), qPrintable(c->error));
        QVERIFY(c->boxes.size() > 4);
        for (const char *bad : {"(when ?", "(play ?)", "(let ((? 1)) 2)", "(? 1 2)"}) QVERIFY2(!totem::carve(QString::fromLatin1(bad))->readable(), bad);
        for (const char *fine : {"(rotate ? 1)", "(swap ? ?)", "(handover ? ? 16)", "(+ 1 ?)", "(let ((a ?)) (rotate a 1))", "(share ((a ?)))", "(list 1 ? 2)", "(heard ?)", "?"}) QCOMPARE(totem::carve(QString::fromLatin1(fine))->holes > 0, true);
        // It goes on playing the last that was whole, and what is on it is saved.
        Part p = carved(QStringLiteral("(when (zmod clock 4) (play kick))"));
        const QString whole = p.code;
        QVERIFY(write(p, QStringLiteral("(when ? (play kick))")));
        QCOMPARE(p.code, whole);
        QCOMPARE(p.face(), QStringLiteral("(when ? (play kick))"));
        QVERIFY(!write(p, QStringLiteral("(when")));
        const Document d = on({p, pulse4()});
        QCOMPARE(when(sing(d, 1), "kick").size(), 4);
        QString err;
        const auto back = fromJson(toJson(d), &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(back->sculptures[0].stack[0].face(), p.face());
        QCOMPARE(back->sculptures[0].stack[0].code, whole);
        QVERIFY(write(p, QStringLiteral("(when (zmod clock 8) (play kick))")));
        QVERIFY(p.draft.isEmpty() && p.code.contains(u'8'));
    }
    void blocksAreMoved() {
        using namespace totem;
        const auto find = [](const Carved &c, const char *text) { for (int i = 1; i < int(c.nodes.size()); ++i) if (movable(c, i) && textOf(c, i) == QLatin1String(text)) return i; return -1; };
        const auto parent = [&](const Carved &c, const char *text) { return c.nodes[size_t(find(c, text))].parent; };
        const CarvedPtr c = carve(QStringLiteral("(when (zmod clock 4) (play kick :amp 0.5) (play hat))\n(lift (cycle (list 0 3 7)))"));
        QVERIFY(c->ok());
        // Among others, before one and after the last.
        QCOMPARE(moved(*c, find(*c, "(play hat)"), {-1, 0, 0}), QStringLiteral("(play hat)\n(when (zmod clock 4) (play kick :amp 0.5))\n(lift (cycle (list 0 3 7)))"));
        QCOMPARE(moved(*c, find(*c, "7"), {-1, parent(*c, "7"), 0}), QStringLiteral("(when (zmod clock 4) (play kick :amp 0.5) (play hat))\n(lift (cycle (list 7 0 3)))"));
        QCOMPARE(moved(*c, find(*c, ":amp 0.5"), {-1, find(*c, "(play hat)"), 1}), QStringLiteral("(when (zmod clock 4) (play kick) (play hat :amp 0.5))\n(lift (cycle (list 0 3 7)))"));
        // Over another, they change places.
        QCOMPARE(moved(*c, find(*c, "(zmod clock 4)"), {find(*c, "(play hat)")}), QStringLiteral("(when (play hat) (play kick :amp 0.5) (zmod clock 4))\n(lift (cycle (list 0 3 7)))"));
        // Where something has to be, an empty place is left, and it can be filled again.
        const QString gone = without(*c, find(*c, "(list 0 3 7)"));
        QVERIFY(gone.endsWith(QStringLiteral("(lift (cycle ?))")));
        const CarvedPtr g = carve(gone);
        for (int i = 1; i < int(g->nodes.size()); ++i) if (g->nodes[size_t(i)].tag == Tag::Hole) QCOMPARE(put(*g, {i}, QStringLiteral("(list 0 3 7)")), c->code);
        // Out of what is round it, which goes.
        QCOMPARE(moved(*c, find(*c, "(play hat)"), {find(*c, "(when (zmod clock 4) (play kick :amp 0.5) (play hat))")}), QStringLiteral("(play hat)\n(lift (cycle (list 0 3 7)))"));
        // To where it is already, or into itself, is no move.
        const int hat = find(*c, "(play hat)"), when = c->nodes[size_t(hat)].parent;
        QVERIFY(moved(*c, hat, {-1, when, 2}).isNull() && moved(*c, hat, {-1, when, 3}).isNull() && moved(*c, hat, {hat}).isNull() && moved(*c, when, {hat}).isNull() && moved(*c, when, {-1, when, 1}).isNull());
        // Moving along inside a sum of two leaves no hole.
        const CarvedPtr sum = carve(QStringLiteral("(lift (+ 1 2))"));
        QCOMPARE(moved(*sum, find(*sum, "1"), {-1, parent(*sum, "1"), 2}), QStringLiteral("(lift (+ 2 1))"));
        QCOMPARE(without(*sum, find(*sum, "1")), QStringLiteral("(lift (+ ? 2))"));
        QCOMPARE(put(*carve(QString()), {-1, 0, 0}, QStringLiteral("(play kick)")), QStringLiteral("(play kick)"));
        QCOMPARE(put(*carve(QStringLiteral("(do)")), {-1, find(*carve(QStringLiteral("(do)")), "(do)"), 0}, QStringLiteral("(play kick)")), QStringLiteral("(do (play kick))"));
        QCOMPARE(nodeAtPath(*c, pathOf(*c, hat)), hat);
        // Moves of the blocks of every totem that comes with Totems II: whatever can be read afterwards has lost nothing and gained nothing.
        const auto words = [](const Carved &c) {
            QStringList out;
            for (int i = 1; i < int(c.nodes.size()); ++i) if (const Node &n = c.nodes[size_t(i)]; n.parent >= 0 && n.tag != Tag::Hole && !n.value.isEmpty()) out << n.value;
            out.sort();
            return out;
        };
        int tried = 0, read = 0;
        for (const Example &e : examples()) {
            const Document d = e.make();
            for (const Sculpture &s : d.sculptures) climb(s.stack, {}, {s.id, 0}, [&](const Part &p, const Flow &, const StackRef &, int) {
                if (p.kind != turnings::Kind::Totem) return;
                const CarvedPtr k = carve(p.code);
                const QStringList all = words(*k);
                const QList<Slot> places = slotsOf(*k);
                QCOMPARE(spotsOf(*k).size(), places.size());                                        // each can be aimed at
                // All of them on a short totem, and some hundreds spread evenly over a long one, which has a hundred thousand.
                const qint64 ways = qint64(k->nodes.size()) * places.size(), stride = ways > 8000 ? ways / 400 | 1 : 1;
                qint64 way = 0;
                for (int n = 1; n < int(k->nodes.size()); ++n) {
                    if (k->nodes[size_t(n)].parent < 0 || !movable(*k, n)) continue;
                    for (const Slot &to : places) {
                        if (way++ % stride) continue;
                        const QString next = moved(*k, n, to);
                        if (next.isNull()) continue;
                        ++tried;
                        const CarvedPtr m = carve(next);
                        if (!m->readable()) continue;
                        ++read;
                        if (to.over < 0 || !holds(*k, to.over, n)) QVERIFY2(words(*m) == all, qPrintable(textOf(*k, n) + QStringLiteral(" -> ") + next));
                    }
                }
            });
        }
        QVERIFY2(tried > 2000 && read > 500 && read < tried, qPrintable(QStringLiteral("%1 tried, %2 can be read").arg(tried).arg(read)));
        // What can be chosen can be read as it comes, and goes round another where it says it does.
        for (const Make &m : makes()) {
            QVERIFY2(carve(QString::fromLatin1(m.fresh))->readable(), m.fresh);
            if (*m.around) QCOMPARE(carve(QString::fromLatin1(m.around))->holes > 0, true);
        }
    }
    void theHandWins() {
        const QString code = QStringLiteral("(let ((steps (list 100 200 300))) (play sine :freq (at steps 0)) (rotate steps 1))");
        auto made = std::make_shared<Document>(on({carved(code, 4), carved(code, 4), drum(QStringLiteral("hat"), QStringLiteral("2000"))}));
        const PartId one = made->sculptures[0].stack[0].id, two = made->sculptures[0].stack[1].id;
        Registry reg;
        reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true);
        Rewriter r;
        Ears ears;
        std::vector<Note> found;
        int tick = 0;
        const auto go = [&](int ticks) {                                                                                     // each a quarter of a turn, note first
            QList<double> out;
            for (int end = tick + ticks; tick < end; ++tick) {
                found.clear();
                for (int i = 0; i < 64; ++i) perform(r, (tick + i / 64.0) / 4, (tick + (i + 1) / 64.0) / 4, tick == 0 && i == 0, reg, &found, &ears);
                for (const Note &n : found) if (n.cue.drum == one || n.cue.drum == two) out << n.event.control(QStringLiteral("freq"));
            }
            return out;
        };
        const auto now = [&](PartId id) { return r.now().part(id)->code; };
        r.follow(made);
        go(4);
        QCOMPARE(now(one), QStringLiteral("(let ((steps (list 300 100 200))) (play sine :freq (at steps 0)) (rotate steps 1))"));          // five ticks: the one at the end of a moment is in it
        QVERIFY(now(one) != code && now(one) == now(two));
        // A change elsewhere leaves it as it is. A change to one of them starts that one from there.
        auto next = std::make_shared<Document>(*made);
        next->sculptures[0].stack[2].pegs = {8, 8, 8, 8};
        const QString was = now(one);
        r.follow(next);
        QCOMPARE(now(one), was);
        auto hand = std::make_shared<Document>(*next);
        hand->part(one)->code = QString(code).replace(QStringLiteral("300"), QStringLiteral("400"));
        r.follow(hand);
        QCOMPARE(now(one), hand->part(one)->code);
        QCOMPARE(now(two), was);
        // One that is kept as it has been goes on without a step lost, though it has moved on since.
        const Shape seen = r.became().parts[two].now;
        go(1);
        auto kept = std::make_shared<Document>(*hand);
        kept->part(two)->code = seen.code;
        const QString on = now(two);
        r.follow(kept);
        QCOMPARE(now(two), on);
        // Held, nothing more changes. Started again, all is as it was made.
        r.hold(true);
        go(3);
        QCOMPARE(now(two), on);
        r.start();
        r.follow(kept);
        QCOMPARE(now(one), kept->part(one)->code);
        QCOMPARE(now(two), kept->part(two)->code);
    }
    void totemsAreSavedAndCast() {
        Document d;
        const PartId kick = add(d, 0, {drum(QStringLiteral("kick"), QStringLiteral("2000")), carved(QStringLiteral("(when (heard) (play clap :amp 0.2))\n(lift 7)"), 8)});
        d.sculpture(kick)->stack[1].seed = 7;
        QVERIFY(d.hear(d.sculpture(kick)->stack[1].id, d.sculpture(kick)->stack[0].id));
        const QByteArray json = toJson(d);
        QCOMPARE(QJsonDocument::fromJson(json).object()[u"schema"].toInt(), 5);
        QString why;
        const auto back = fromJson(json, &why);
        QVERIFY2(back, qPrintable(why));
        const Part &t = back->sculptures[0].stack[1];
        QCOMPARE(t.kind, Kind::Totem);
        QCOMPARE(t.code, d.sculpture(kick)->stack[1].code);
        QCOMPARE(t.a, 8);
        QCOMPARE(t.seed, 7);
        QCOMPARE(t.hears, QList<PartId>{back->sculptures[0].stack[0].id});
        QCOMPARE(toJson(*back), json);
        QByteArray newer = json;
        newer.replace("\"schema\": 5", "\"schema\": 6");
        QVERIFY(!fromJson(newer, &why));
        // One that cannot be read is kept as it is written, plays nothing, and stops nothing else.
        Document bad = on({carved(QStringLiteral("(when (zmod clock")), drum(QStringLiteral("hat"), QStringLiteral("2"))});
        QCOMPARE(sing(bad, 1).size(), 1);
        QCOMPARE(fromJson(toJson(bad), &why)->sculptures[0].stack[0].code, QStringLiteral("(when (zmod clock"));
        // In a casting, the code is cast: change it in one and the others follow.
        Document c;
        const PartId s = add(c, 0, {pulse4(), pulse4()});
        const PartId first = c.cast({{s, 0}, 1});
        QVERIFY(first);
        Stack copy{*c.part(first)};
        c.renumber(copy);
        QVERIFY(c.insert({{s, 0}, 1}, copy));
        QCOMPARE(c.poured(c.part(first)->mould), 2);
        const Document before = c;
        c.part(first)->left[0].code = QStringLiteral("(play hat)");
        QVERIFY(c.pour(before));
        QCOMPARE(c.sculpture(s)->stack[1].left[0].code, QStringLiteral("(play hat)"));
        QCOMPARE(c.sculpture(s)->stack[2].left[0].code, QStringLiteral("(play hat)"));
    }
    void everyDrumOfEveryPieceIsHeard() {
        Registry reg;
        reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true);
        for (const Example &e : examples()) {
            const Document d = e.make();
            QSet<PartId> silent;
            const bool wakes = toJson(d).contains("(wake");         // a spare one sleeps on, with nothing there to wake it
            for (const Sculpture &s : d.sculptures) if (s.foot) climb(s.stack, {}, {s.id, 0}, [&](const Part &p, const Flow &, const StackRef &, int) { if (p.asleep && !wakes) return; if (p.kind == Kind::Drum || (p.kind == Kind::Totem && !totem::carve(p.code)->sounds.isEmpty())) silent.insert(p.id); });
            Ears ears;
            Rewriter r;                                                 // some sleep until they are woken
            r.follow(std::make_shared<const Document>(d));
            std::vector<Note> found;
            for (int i = 0; i < 100 * 64 && !silent.isEmpty(); ++i) {
                found.clear();
                perform(r, i / 64.0, (i + 1) / 64.0, i == 0, reg, &found, &ears);
                for (const Note &n : found) silent.remove(n.cue.drum);
            }
            QVERIFY2(silent.isEmpty(), e.key);
        }
    }
    void piecesFromTotemsPlayAsTheyDidThere() {
        Registry reg;
        reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true);
        // How many notes Totems itself plays in the first so many ticks of each.
        const struct { const char *key; int ticks, notes; } known[] = {{"first-gesture", 399, 100}, {"computed-controls", 399, 200}, {"rotating-list", 399, 399}, {"acid", 1999, 4980}, {"electropop", 2399, 11592}, {"arpeggios-in-phase", 2099, 15190}};
        QCOMPARE(portedPieces().size(), 6);
        for (const auto &k : known) {
            const auto e = std::find_if(examples().cbegin(), examples().cend(), [&](const Example &x) { return QLatin1String(x.key) == QLatin1String(k.key); });
            QVERIFY(e != examples().cend());
            const Document d = e->make();
            for (const Sculpture &q : d.sculptures) for (const Part &p : q.stack) if (p.kind == Kind::Totem) QVERIFY2(totem::carve(p.code)->ok(), k.key);
            for (const Sculpture &q : d.sculptures) {                    // it sounds from where it did, wherever it stands
                bool plays = false;
                for (const Part &p : q.stack) plays |= p.kind == Kind::Totem && !totem::carve(p.code)->sounds.isEmpty();
                const Part &under = q.stack[0];
                if (q.foot && plays) QVERIFY2(std::fabs(panAt(q.x) + (under.kind == Kind::Cam && under.cam == CamKind::Lean ? under.steps[0] / 8.0 : 0)) < 0.03, k.key);
            }
            Rewriter r;
            r.follow(std::make_shared<const Document>(d));
            Ears ears;
            std::vector<Note> found;
            int notes = 0;
            for (int i = 0; i < k.ticks; ++i) {
                found.clear();
                perform(r, i ? (i - 0.5) / 16 : 0, (i + 0.5) / 16, i == 0, reg, &found, &ears);
                notes += int(found.size());
            }
            QVERIFY2(notes == k.notes, qPrintable(QStringLiteral("%1: %2").arg(QLatin1String(k.key)).arg(notes)));
        }
    }
    void everyPieceUsesSoundsThatExist() {
        Registry reg;
        reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true);
        for (const Example &e : examples()) {
            const Document d = e.make();
            std::vector<Note> found;
            int plucked = 0;
            const auto from = drives(d, 0), to = drives(d, 0.001);
            for (size_t i = 0; i < d.sculptures.size(); ++i) {
                std::vector<Pluck> p;
                plucks(d.sculptures[i].stack, from[i].flow, to[i].flow, true, &p);
                if (to[i].turning) plucked += int(p.size());
            }
            notes(d, 0, 0.001, true, reg, &found);
            if (toJson(d).contains("\"totem\"")) {                     // a tick is not a note: what each one plays is looked at instead
                for (const Sculpture &s : d.sculptures) climb(s.stack, {}, {s.id, 0}, [&](const Part &p, const Flow &, const StackRef &, int) {
                    if (p.kind != Kind::Totem) return;
                    const totem::CarvedPtr c = totem::carve(p.code);
                    QVERIFY2(c->ok(), qPrintable(c->error));
                    QVERIFY2(soundProblem(*c, reg).isEmpty(), qPrintable(soundProblem(*c, reg)));
                });
                // And nothing goes wrong in any of them as they play.
                for (int i = 0; i < 8 * 64; ++i) {
                    const std::vector<Drive> turning = drives(d, i / 64.0);
                    for (size_t k = 0; k < d.sculptures.size(); ++k) climb(d.sculptures[k].stack, turning[k].flow, {d.sculptures[k].id, 0}, [&](const Part &p, const Flow &f, const StackRef &, int) {
                        if (p.kind != Kind::Totem) return;
                        const totem::Outcome o = totem::reckon(*totem::carve(p.code), worldOf(p, f, tickOf(p, f), false), totem::Ask::Notes);
                        QVERIFY2(o.ok, qPrintable(QLatin1String(e.key) + u' ' + o.error));
                    });
                }
            } else if (toJson(d).contains("\"gate\"")) QVERIFY(!found.empty() && int(found.size()) <= plucked);
            else QCOMPARE(int(found.size()), plucked);
            QVERIFY2(plucked > 0, e.key);
        }
    }
    void gatesListenWhileItPlays() {
        // Silent, in real time, twice: what the gate has heard is kept from one moment to the next, and forgotten at the next start.
        Registry reg;
        reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true);
        Player player(reg);
        player.backend()->setSimulate(true);
        Document d;
        d.bpm = 240;                                                         // a turn a second
        const PartId call = add(d, -90, {drum(QStringLiteral("kick"), QStringLiteral("20000000"))}), answer = add(d, 90, {gate(false, 1, 4), drum(QStringLiteral("hat"), QStringLiteral("22222222"))});
        const PartId kick = d.sculpture(call)->stack[0].id, hat = d.sculpture(answer)->stack[1].id;
        QVERIFY(d.hear(d.sculpture(answer)->stack[0].id, kick));
        player.show(std::make_shared<const Document>(d));
        player.start();
        for (int go = 0; go < 2; ++go) {
            QTRY_COMPARE(player.state(), Player::State::Stopped);
            player.takeCues();
            player.play();
            QTRY_VERIFY(player.running());
            QTest::qWait(900);
            QList<int> holes;
            for (const Cue &c : player.takeCues()) if (c.drum == hat) holes << c.hole;
            player.halt();
            QCOMPARE(holes, (QList<int>{1, 2}));
        }
    }
    void thePlayerKeepsTime() {
        // Silent, in real time: a drum with eight pegs at 240 beats a minute is eight plucks a second.
        Registry reg;
        reg.loadDirectory(QStringLiteral(DEFS_DIR), nullptr, true);
        Player player(reg);
        auto d = std::make_shared<Document>();
        d->bpm = 240;
        add(*d, 0, {drum(QStringLiteral("hat"), QStringLiteral("22222222"))});
        player.show(d);
        player.start();
        player.play();
        QTRY_VERIFY(player.running());
        QList<Cue> cues;
        QTRY_VERIFY_WITH_TIMEOUT((cues << player.takeCues()).size() >= 6, 3000);
        for (int i = 1; i < cues.size(); ++i) QVERIFY(std::llabs(cues[i].onsetNs - cues[i - 1].onsetNs - 125000000) < 1000);
        const qint64 now = realTime().steadyNs();
        const double turns = player.turnsAt(now);
        QVERIFY(turns > 0 && turns < 3);
        // An edit takes over without starting again.
        auto e = std::make_shared<Document>(*d);
        e->sculptures[0].stack.insert(e->sculptures[0].stack.begin(), gear(GearKind::Ratio, 2, 1));
        player.show(e);
        QTRY_VERIFY(player.turnsAt(realTime().steadyNs()) > turns + 0.25);
        player.halt();
        QTRY_VERIFY(player.state() == Player::State::Stopped);
        QCOMPARE(player.turnsAt(realTime().steadyNs()), 0.0);
        QCOMPARE(player.late(), quint64(0));
    }
};
QTEST_GUILESS_MAIN(TestMechanism)
#include "test_mechanism.moc"
