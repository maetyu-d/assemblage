// The real sound server: boots scsynth, loads the instruments, plays, stops. Skips when SuperCollider is not installed.
// TURNINGS_TEST_DEVICE names the output to use, for example "BlackHole 2ch", which keeps it silent.
#include "core/examples.h"
#include "run/player.h"
#include "sc/server.h"
#include "sc/wav.h"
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
        QVERIFY2(defs.size() == 10, qPrintable(e));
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
    void records() {
        if (findScsynth().isEmpty()) QSKIP("scsynth is not installed");
        QTemporaryDir dir;
        auto w = std::make_unique<Window>(Paths{QStringLiteral(DEFS_DIR), {}, dir.filePath(QStringLiteral("takes, café"))});
        w->config.device = qEnvironmentVariable("TURNINGS_TEST_DEVICE");
        w->show();
        w->openExample(QStringLiteral("clockwork"));
        w->canvas->setSaved();
        using T = Window::Tape;
        // The loudest sample of each hundredth of a second.
        const auto loud = [](const QString &path) {
            QList<double> out;
            const auto h = readWav(path);
            QFile f(path);
            if (!h || h->bits != 24 || h->channels != 2 || !f.open(QIODevice::ReadOnly)) return out;
            f.seek(h->start);
            const QByteArray b = f.read(h->bytes);
            const int block = h->rate / 100 * 6;
            for (qsizetype i = 0; i + block <= b.size(); i += block) {
                int most = 0;
                for (qsizetype k = i; k < i + block; k += 3) most = std::max(most, std::abs((int(qint8(b[k + 2])) << 16) | (int(quint8(b[k + 1])) << 8) | int(quint8(b[k]))));
                out << most / 8388608.0;
            }
            return out;
        };
        // From Run to Stop. The floor waits until the file is open, so the first note is whole.
        w->record();
        QCOMPARE(w->tape(), T::Waiting);
        const QString keep = qEnvironmentVariable("TURNINGS_TEST_KEEP");       // a folder for pictures of it and the first take, to look at and listen to
        if (!keep.isEmpty()) w->grab().save(keep + QStringLiteral("/waiting.png"));
        w->play();
        QTRY_VERIFY2_WITH_TIMEOUT(w->running(), qPrintable(w->server()->info().detail + w->server()->logText()), 20000);
        QCOMPARE(w->tape(), T::Rolling);
        const QString first = w->recording();
        QVERIFY(QFileInfo(first).fileName().startsWith(QStringLiteral("Clockwork 20")));
        QElapsedTimer t;
        t.start();
        QTest::qWait(3300);
        if (!keep.isEmpty()) w->grab().save(keep + QStringLiteral("/rolling.png"));
        w->stop();
        const double ran = double(t.elapsed()) / 1000;
        QTRY_COMPARE_WITH_TIMEOUT(w->tape(), T::Off, 3000);
        const auto h = readWav(first);
        QVERIFY(h);
        QCOMPARE(h->start + h->bytes, QFileInfo(first).size());
        QVERIFY2(h->seconds() > ran - 0.05 && h->seconds() < ran + 0.6, qPrintable(QStringLiteral("%1 s in the file, %2 s played").arg(h->seconds()).arg(ran)));      // to the last moment
        const QList<double> level = loud(first);
        if (!keep.isEmpty()) QFile::copy(first, keep + QStringLiteral("/take.wav"));
        qsizetype begins = 0;
        while (begins < level.size() && level[begins] < 0.01) ++begins;
        QVERIFY2(begins < 60, qPrintable(QString::number(begins)));
        QVERIFY(*std::max_element(level.cbegin(), level.cend()) <= 0.901);          // what the master lets through
        QVERIFY(*std::max_element(level.cend() - 60, level.cend()) > 0.01);       // and the end of it is there

        // Begun and ended while it plays, which goes on.
        w->play();
        QTRY_VERIFY_WITH_TIMEOUT(w->running(), 5000);
        QCOMPARE(w->tape(), T::Off);
        w->record();
        QTRY_COMPARE_WITH_TIMEOUT(w->tape(), T::Rolling, 3000);
        const QString second = w->recording();
        QVERIFY(second != first);
        QTest::qWait(700);
        w->record();
        QTRY_COMPARE_WITH_TIMEOUT(w->tape(), T::Off, 3000);
        QVERIFY(w->running());
        QCOMPARE(w->player()->dropped(), quint64(0));
        QVERIFY(readWav(second)->seconds() > 0.6);
        // Panic closes the file first.
        w->record();
        QTRY_COMPARE_WITH_TIMEOUT(w->tape(), T::Rolling, 3000);
        const QString third = w->recording();
        QTest::qWait(1200);
        t.start();
        w->panic();
        QTRY_VERIFY_WITH_TIMEOUT(w->server()->info().state == ServerState::Offline, 5000);
        QVERIFY(t.elapsed() < 1000);
        QTRY_COMPARE_WITH_TIMEOUT(w->tape(), T::Off, 3000);
        QVERIFY2(readWav(third)->seconds() > 1.1, qPrintable(QString::number(readWav(third)->seconds())));
        // A folder that cannot be written to: it says so, and plays.
        QTRY_VERIFY_WITH_TIMEOUT(w->player()->state() == Player::State::Stopped, 3000);
        const QString folder = QFileInfo(first).absolutePath();
        QFile::setPermissions(folder, QFileDevice::ReadOwner | QFileDevice::ExeOwner);
        w->record();
        w->play();
        QTRY_VERIFY_WITH_TIMEOUT(w->running(), 20000);
        QFile::setPermissions(folder, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QCOMPARE(w->tape(), T::Off);
        QCOMPARE(w->server()->info().state, ServerState::Ready);
        // The server dies. What was written is still a sound file.
        w->record();
        QTRY_COMPARE_WITH_TIMEOUT(w->tape(), T::Rolling, 3000);
        const QString fourth = w->recording();
        QTest::qWait(2500);
        QProcess::execute(QStringLiteral("/bin/kill"), {QStringLiteral("-9"), QString::number(w->server()->pid())});
        QTRY_COMPARE_WITH_TIMEOUT(w->tape(), T::Off, 5000);
        QVERIFY(readWav(fourth));
        QVERIFY2(readWav(fourth)->seconds() > 1 && readWav(fourth)->start + readWav(fourth)->bytes <= QFileInfo(fourth).size(), qPrintable(QString::number(readWav(fourth)->seconds())));
        // Totems II is closed in the middle of it.
        w->play();
        QTRY_VERIFY_WITH_TIMEOUT(w->running(), 20000);
        w->record();
        QTRY_COMPARE_WITH_TIMEOUT(w->tape(), T::Rolling, 3000);
        const QString fifth = w->recording();
        QTest::qWait(1000);
        w.reset();
        QVERIFY2(readWav(fifth)->seconds() > 0.9, qPrintable(QString::number(readWav(fifth)->seconds())));
        QCOMPARE(readWav(fifth)->start + readWav(fifth)->bytes, QFileInfo(fifth).size());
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
