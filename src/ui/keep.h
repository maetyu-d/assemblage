// Copies of pieces that have not been saved, kept without being asked. Each piece has a folder of its own with its last three copies, and the window
// that has it open holds a lock there. So several windows can be open at once, and a folder with no lock and no word that it was closed was left by a crash.
#pragma once
#include <QDateTime>
#include <QLockFile>
#include <QStringList>
#include <QThreadPool>
#include <functional>
#include <memory>

namespace turnings {

class Keeper {
public:
    explicit Keeper(QString folder = {}) : folder_(std::move(folder)) { writer_.setMaxThreadCount(1); }
    ~Keeper() { settle(); }
    bool on() const { return !folder_.isEmpty(); }
    // Writes a copy of the piece that is open, away from the thread that draws and plays. `done` is called on the writing thread, with what went wrong if anything did.
    void keep(const QByteArray &json, const QString &title, const QString &path, std::function<void(QString)> done);
    void settle() { writer_.waitForDone(); }        // until what was given to it is written
    void drop();                                    // it is saved now, so no copy is needed
    void letGo();                                   // it was closed without saving. The copies stay for a while, in case that was a mistake
    bool has() const { return !mine_.isEmpty(); }

    struct Kept { QString folder, title, path; QDateTime when; bool closed = false; QStringList copies; };     // copies newest first
    QList<Kept> others() const;                     // the newest first, without those that are open in a window
    static void close(const Kept &);                // it has been asked about once
    static void remove(const Kept &);
private:
    void prune() const;
    QString folder_, mine_;
    std::unique_ptr<QLockFile> lock_;
    QThreadPool writer_;
};

}
