// The scsynth connection. Owned and serviced by the player thread. Taken from Totems, with the same wire contract.
#pragma once
#include "sc/voice.h"
#include "sc/osc.h"
#include <QHash>
#include <QMutex>
#include <QSet>
#include <QStringList>
#include <atomic>
#include <functional>
#include <memory>

class QTcpSocket;

namespace turnings {

enum class ServerState { Offline, Starting, Connecting, Loading, Ready, Fault };
QString serverStateName(ServerState);

struct DefFile { QString name; QByteArray bytes; };

struct ServerInfo {
    ServerState state = ServerState::Offline;
    QString detail;                 // why, for Fault
    double sampleRate = 0;
    double cpu = 0;
    quint64 leaked = 0;             // voices that had to be freed after overrunning
    QStringList overran;            // their definitions
};

// How a recording goes on. Cut: the server ended before it could close the file.
struct Taped { enum What { Rolling, Done, Cut, Failed } what = Failed; QString path, why; };
inline constexpr const char *kTapeDef = "turnings_record_v1";

// Encodes one note. Exposed so tests and the offline renderer use exactly the live encoding.
QByteArray encodeVoice(const PlayEvent &, qint32 node);
QList<QByteArray> sessionSetup();   // group 100, voice group 101, master 102

class ScBackend final : public Backend {
public:
    ScBackend();
    ~ScBackend() override;

    // Any thread. Requests are picked up within a millisecond or two.
    void connectTo(quint16 port, const QList<DefFile> &defs, int session = 0);   // session names the child
    void drop(const QString &why);                 // the child died; empty = deliberate shutdown
    void record(const QString &path);              // what goes out, from now on, into a new file. The server writes it
    void endRecording();
    void setSimulate(bool on) { simulate_ = on; }
    bool simulating() const { return simulate_; }

    // Called on the scheduler thread.
    std::function<void(const ServerInfo &)> onInfo;
    std::function<void(const Taped &)> onTape;
    std::function<void(int session)> onKill;       // that child must be terminated now

    void open() override;
    void close() override;
    void pump(qint64 now) override;
    bool ready() const override;
    bool idle() const override { return !stopping_; }
    QString fault() const override { return simulate_ ? QString() : fault_; }
    std::vector<bool> dispatch(const std::vector<PlayEvent> &, qint64 onset, qint64 offset, qint64 now) override;
    void stop(qint64 now) override;
    void panic(qint64 now) override;
    int voices() const override { return simulate_ ? silent_.voices() : int(voices_.size()); }
    quint64 dropped() const override { return dropped_ + silent_.dropped(); }

private:
    enum class Step { None, Connect, Status, Notify, Def, DefSync, Nodes, NodeSync, Up };
    struct Voice { qint64 onset, dur; QString def; bool active = false, freed = false; };

    void send(const QByteArray &packet);
    void enter(Step, qint64 timeoutNs);
    void receive();
    void message(const osc::Message &);
    void sendDef();
    void failed(const QString &why);
    void reset();
    void finish(ServerState, const QString &detail);
    void reap(qint64 now);
    void info(ServerState, const QString &detail = {});
    enum class Tape { None, Buffer, File, Start, Rolling, Ending, Settling, Closing };       // Settling: its last samples are on their way to the disk
    void tape(Tape, qint64 timeoutNs = 3000000000);
    void taped(Taped::What, const QString &why = {});
    void pumpTape(qint64 now);
    void endTape();

    std::unique_ptr<QTcpSocket> socket_;
    osc::Deframer deframer_;
    SilentBackend silent_;
    std::atomic<bool> simulate_{true};

    QMutex mail_;
    struct Request { bool connect = false, drop = false; quint16 port = 0; QList<DefFile> defs; QString why; int session = 0; } request_;

    std::optional<QString> tapeAsked_;              // guarded by mail_, as is the next
    bool tapeEnd_ = false;
    Tape tape_ = Tape::None;
    QString tapePath_;
    qint64 tapeDeadline_ = 0;
    bool endAfterTape_ = false;                     // panic waits this long for the file to be closed, and no longer than the server is given to live

    Step step_ = Step::None;
    quint16 port_ = 0;
    int session_ = 0;
    QList<DefFile> defs_;
    int def_ = 0;
    qint32 sync_ = 0, stopSync_ = 0, nextNode_ = 1000;
    QSet<qint32> awaitNodes_;
    qint64 now_ = 0, deadline_ = 0, retryAt_ = 0, stopDeadline_ = 0, statusAt_ = 0;
    int missed_ = 0;
    bool stopping_ = false, panicking_ = false;
    QString fault_;
    QHash<qint32, Voice> voices_;
    quint64 dropped_ = 0;
    ServerInfo info_;
};

}
