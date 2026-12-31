// Plays a piece offline through scsynth, with the same notes and the same encoding as the live player, and measures the result.
// render PIECE TURNS OUT.wav      PIECE is a .turnings file or the key of one of the pieces that come with Totems II
#include "core/examples.h"
#include "run/player.h"
#include "sc/server.h"
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryDir>
#include <cmath>
using namespace turnings;
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    if (argc < 4) { printf("render PIECE TURNS OUT.wav\n"); return 2; }
    Registry reg;
    QStringList bad;
    reg.loadDirectory(QStringLiteral(DEFS_DIR), &bad, true);
    QString e;
    std::optional<Document> doc;
    for (const Example &x : examples()) if (QLatin1String(x.key) == QLatin1String(argv[1])) doc = x.make();
    if (!doc) {
        QFile f(QString::fromLocal8Bit(argv[1]));
        if (f.open(QIODevice::ReadOnly)) doc = fromJson(f.readAll(), &e);
    }
    if (!doc || !bad.isEmpty()) { printf("%s %s\n", qPrintable(e), qPrintable(bad.join(QStringLiteral("; ")))); return 1; }
    const auto at = [](double s) { return quint64(std::llround(s * 4294967296.0)); };
    QByteArray score;
    const auto add = [&](double t, const QList<QByteArray> &m) { score += osc::frame(osc::bundle(at(t), m)); };
    QList<QByteArray> defs;
    for (const DefFile &d : readDefs(reg, QStringLiteral(DEFS_DIR "/totems_master_v1.scsyndef"), &e)) defs << osc::encode({QStringLiteral("/d_recv"), {d.bytes}});
    if (defs.isEmpty()) { printf("%s\n", qPrintable(e)); return 1; }
    add(0, defs);
    add(0, sessionSetup());
    const double turns = atof(argv[2]), perTurn = 240.0 / doc->bpm, step = 1.0 / 2048;
    int node = 1000, count = 0;
    std::vector<Note> found;
    Ears ears;
    Rewriter rewriter;
    rewriter.follow(std::make_shared<const Document>(*doc));
    for (double t = 0; t < turns; t += step) {
        found.clear();
        perform(rewriter, t, t + step, t == 0, reg, &found, &ears);
        for (const Note &n : found) { add(0.1 + (t + n.when * step) * perTurn, {encodeVoice(n.event, node++)}); ++count; }
    }
    add(0.1 + turns * perTurn + 1.5, {osc::encode({QStringLiteral("/n_free"), {100}})});     // scsynth 3.14.1 crashes on exit with live synths
    QTemporaryDir dir;
    QFile s(dir.filePath(QStringLiteral("score.osc")));
    if (!s.open(QIODevice::WriteOnly) || s.write(score) != score.size()) return 1;
    s.close();
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(findScsynth(), {QStringLiteral("-N"), s.fileName(), QStringLiteral("_"), QFileInfo(QString::fromLocal8Bit(argv[3])).absoluteFilePath(), QStringLiteral("48000"), QStringLiteral("WAV"), QStringLiteral("int16"),
                            QStringLiteral("-o"), QStringLiteral("2"), QStringLiteral("-i"), QStringLiteral("0"), QStringLiteral("-a"), QStringLiteral("128"), QStringLiteral("-D"), QStringLiteral("0")});
    if (!p.waitForFinished(120000) || p.exitCode()) { printf("%s\n", p.readAll().constData()); return 1; }
    const QByteArray log = p.readAll();
    if (log.contains("FAILURE")) { printf("%s\n", log.constData()); return 1; }
    QFile w(QString::fromLocal8Bit(argv[3]));
    if (!w.open(QIODevice::ReadOnly)) return 1;
    const QByteArray b = w.readAll();
    const qsizetype data = b.indexOf("data") + 8;
    const qint16 *v = reinterpret_cast<const qint16 *>(b.constData() + data);
    const qsizetype n = (b.size() - data) / 2;
    double peak = 0, sq = 0, left = 0, right = 0;
    int hot = 0;
    for (qsizetype i = 0; i < n; ++i) {
        const double x = v[i] / 32768.0;
        peak = std::max(peak, std::fabs(x));
        sq += x * x;
        (i % 2 ? right : left) += x * x;
        hot += std::fabs(x) > 0.89;
    }
    printf("%d notes, %.1f s, peak %.3f, rms %.1f dB, left %.1f dB, right %.1f dB, samples at the limiter %.3f%%\n", count, double(n) / 96000, peak,
           10 * std::log10(sq / double(n) + 1e-12), 10 * std::log10(2 * left / double(n) + 1e-12), 10 * std::log10(2 * right / double(n) + 1e-12), 100.0 * hot / double(n));
    return count > 0 && peak > 0.01 && peak < 0.95 ? 0 : 1;
}
