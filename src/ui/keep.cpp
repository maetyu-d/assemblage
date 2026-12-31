#include "ui/keep.h"
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QUuid>
#include <algorithm>

namespace turnings {

static constexpr int kCopies = 3, kClosed = 10;         // of each piece, and how many pieces that were closed without saving
static const QString kAbout = QStringLiteral("about.json"), kLock = QStringLiteral("lock"), kDone = QStringLiteral("closed"), kNext = QStringLiteral("next.turnings");

static QString copy(const QString &folder, int i) { return QStringLiteral("%1/%2.turnings").arg(folder).arg(i); }

// Only what is written here, and then the folder if that has emptied it.
static void clearOut(const QString &folder) {
    for (const QString &f : {kAbout, kDone, kNext}) QFile::remove(folder + u'/' + f);
    for (int i = 1; i <= kCopies; ++i) QFile::remove(copy(folder, i));
    QDir().rmdir(folder);
}

static void mark(const QString &folder) { QFile f(folder + u'/' + kDone); (void)f.open(QIODevice::WriteOnly); }

void Keeper::keep(const QByteArray &json, const QString &title, const QString &path, std::function<void(QString)> done) {
    if (!on()) return;
    if (!has()) {
        mine_ = folder_ + u'/' + QUuid::createUuid().toString(QUuid::WithoutBraces);
        if (!QDir().mkpath(mine_)) { mine_.clear(); done(QStringLiteral("the folder %1 cannot be made").arg(folder_)); return; }
        lock_ = std::make_unique<QLockFile>(mine_ + u'/' + kLock);
        lock_->setStaleLockTime(0);
        lock_->tryLock();
        prune();
    }
    const QByteArray about = QJsonDocument(QJsonObject{{QStringLiteral("title"), title}, {QStringLiteral("path"), path}}).toJson();
    writer_.start([folder = mine_, json, about, done = std::move(done)] {
        const auto write = [&](const QString &name, const QByteArray &what) {
            QSaveFile f(folder + u'/' + name);
            return f.open(QIODevice::WriteOnly) && f.write(what) == what.size() && f.commit() ? QString() : f.errorString();
        };
        QString why = write(kAbout, about);
        if (why.isEmpty()) why = write(kNext, json);
        if (why.isEmpty()) {                            // it is whole before any older one is touched
            QFile::remove(copy(folder, kCopies));
            for (int i = kCopies - 1; i >= 1; --i) QFile::rename(copy(folder, i), copy(folder, i + 1));
            if (!QFile::rename(folder + u'/' + kNext, copy(folder, 1))) why = QStringLiteral("the copy could not be named");
        }
        done(why);
    });
}

void Keeper::drop() {
    if (!has()) return;
    settle();
    lock_.reset();
    clearOut(mine_);
    mine_.clear();
}

void Keeper::letGo() {
    if (!has()) return;
    settle();
    mark(mine_);
    lock_.reset();
    mine_.clear();
}

QList<Keeper::Kept> Keeper::others() const {
    QList<Kept> all;
    if (!on()) return all;
    for (const QFileInfo &d : QDir(folder_).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        Kept k;
        k.folder = d.absoluteFilePath();
        for (const QString &f : {k.folder + u'/' + kNext, copy(k.folder, 1), copy(k.folder, 2), copy(k.folder, 3)}) if (QFile::exists(f)) k.copies << f;
        if (k.copies.isEmpty()) continue;
        QLockFile lock(k.folder + u'/' + kLock);
        lock.setStaleLockTime(0);
        if (!lock.tryLock(0)) continue;                 // a window has it open
        QFile about(k.folder + u'/' + kAbout);
        const QJsonObject o = about.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(about.readAll()).object() : QJsonObject();
        k.title = o[QStringLiteral("title")].toString(QStringLiteral("Untitled"));
        k.path = o[QStringLiteral("path")].toString();
        k.when = QFileInfo(k.copies[0]).lastModified();
        k.closed = QFile::exists(k.folder + u'/' + kDone);
        all << k;
    }
    std::stable_sort(all.begin(), all.end(), [](const Kept &a, const Kept &b) { return a.when > b.when; });
    return all;
}

void Keeper::close(const Kept &k) { mark(k.folder); }
void Keeper::remove(const Kept &k) { clearOut(k.folder); }

void Keeper::prune() const {
    int n = 0;
    for (const Kept &k : others()) if (k.closed && ++n > kClosed) remove(k);
}

}
