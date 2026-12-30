// The real sound server: boots scsynth, loads the instruments, plays, stops. Skips when SuperCollider is not installed.
// TURNINGS_TEST_DEVICE names the output to use, for example "BlackHole 2ch", which keeps it silent.
#include "core/examples.h"
#include "run/player.h"
#include "sc/server.h"
#include "ui/window.h"
#include <QtTest>
using namespace turnings;

class TestSound : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void playsThroughScsynth() {
        if (findScsynth().isEmpty()) QSKIP("scsynth is not installed");
        Registry reg;
        QStringList bad;
        QCOMPARE(reg.loadDirectory(QStringLiteral(DEFS_DIR), &bad, true), 8);
        QString e;
        const QList<DefFile> defs = readDefs(reg, QStringLiteral(DEFS_DIR "/totems_master_v1.scsyndef"), &e);
        QVERIFY2(defs.size() == 9, qPrintable(e));
        Player player(reg);
        Server server(player.backend());
        player.backend()->setSimulate(false);
        player.start(QThread::TimeCriticalPriority);
        ServerConfig config;
        config.device = qEnvironmentVariable("TURNINGS_TEST_DEVICE");
        server.boot(config, defs);
        QTRY_VERIFY2_WITH_TIMEOUT(server.info().state == ServerState::Ready || server.info().state == ServerState::Fault, qPrintable(server.logText()), 20000);
        QVERIFY2(server.info().state == ServerState::Ready, qPrintable(server.info().detail + u'\n' + server.logText()));
        QVERIFY(server.info().sampleRate > 8000);

        // Quiet: everything out of reach but for a quarter.
        auto d = std::make_shared<Document>();
        d->bpm = 240;
        Stack all{cam(CamKind::Reach, {1})};
        for (const Material &m : materials()) all.push_back(drum(QString::fromLatin1(m.sound), QStringLiteral("2000"), 0, 0.1));
        add(*d, 0, std::move(all));
        player.show(d);
        player.play();
        QTRY_VERIFY_WITH_TIMEOUT(player.running(), 3000);
        int heard = 0, most = 0;
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < 2500) {
            QTest::qWait(20);
            heard += int(player.takeCues().size());
            most = std::max(most, player.voices());
        }
        QVERIFY2(heard >= 16, qPrintable(QString::number(heard)));
        QVERIFY(most >= 1);                       // the server said the notes started
        QCOMPARE(player.dropped(), quint64(0));
        QCOMPARE(player.late(), quint64(0));
        player.halt();
        QTRY_VERIFY_WITH_TIMEOUT(player.state() == Player::State::Stopped, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(player.voices(), 0, 3000);
        QCOMPARE(server.info().state, ServerState::Ready);
        QCOMPARE(server.info().leaked, quint64(0));

        // Panic ends the server; nothing is left running.
        player.play();
        QTRY_VERIFY_WITH_TIMEOUT(player.running(), 3000);
        player.panic();
        server.panic();
        QTRY_VERIFY_WITH_TIMEOUT(server.info().state == ServerState::Offline, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(player.state() == Player::State::Stopped, 3000);
    }
    void theWindowPlaysThroughScsynth() {
        if (findScsynth().isEmpty()) QSKIP("scsynth is not installed");
        Window w(Paths{QStringLiteral(DEFS_DIR)});
        w.config.device = qEnvironmentVariable("TURNINGS_TEST_DEVICE");
        w.show();
        QVERIFY(!w.simulating());
        w.openExample(QStringLiteral("clockwork"));
        // Quiet: everything goes under a reach of one in four.
        w.canvas->edit([](Document &d) { d.sculptures[0].stack.insert(d.sculptures[0].stack.begin(), cam(CamKind::Reach, {1})); d.renumber(d.sculptures[0].stack); return true; });
        w.play();
        QTRY_VERIFY2_WITH_TIMEOUT(w.running(), qPrintable(w.server()->info().detail + w.server()->logText()), 20000);
        QCOMPARE(w.server()->info().state, ServerState::Ready);
        int most = 0;
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < 2500) { QTest::qWait(20); most = std::max(most, w.player()->voices()); }
        QVERIFY2(most >= 2, qPrintable(QString::number(most)));          // the server confirmed notes sounding together
        QVERIFY(w.canvas->floorTurns() > 0.5);
        QCOMPARE(w.player()->dropped(), quint64(0));
        w.stop();
        QTRY_VERIFY_WITH_TIMEOUT(!w.running() && w.player()->state() == Player::State::Stopped, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(w.player()->voices(), 0, 3000);
        w.canvas->setSaved();
    }
};
QTEST_MAIN(TestSound)
#include "test_sound.moc"
