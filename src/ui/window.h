// The window: the floor, the bench, the transport, and the sound server behind them.
#pragma once
#include "sc/server.h"
#include "ui/bench.h"
#include "ui/keep.h"
#include "ui/navigator.h"
#include "ui/transport.h"
#include <QElapsedTimer>
#include <QLabel>
#include <QMainWindow>
#include <QSpinBox>
#include <QTimer>
#include <QToolButton>

namespace turnings {

// Where the compiled instruments and their manifests are, where copies of unsaved pieces are kept, and where recordings go. No copies are kept if that is empty.
struct Paths { QString synthdefs, data = {}, recordings = {}; };
Paths standardPaths();
void carryOver(const QString &data);                 // what was kept while this was called Turnings, if there is nothing under the new name yet

class Window final : public QMainWindow {
    Q_OBJECT
public:
    explicit Window(const Paths &, QWidget *parent = nullptr);
    ~Window() override;
    Canvas *canvas;
    Bench *bench;
    Navigator *navigator;
    Counter *counter;
    ServerConfig config;            // which scsynth, and which output; empty for the usual ones
    Player *player() { return player_.get(); }
    Server *server() { return server_.get(); }
    void begin(const QString &file = {});           // opens it, or offers what was unsaved when Totems II last stopped short
    bool openFile(const QString &path);
    bool saveTo(const QString &path);
    QString suggested(bool as) const;               // the file that Save would ask about, or write to
    bool needsName() const { return path_.isEmpty(); }
    void autosave();                                // every 15 seconds, if anything has changed
    bool recover(const Keeper::Kept &);
    Keeper &keeper() { return keeper_; }
    void openExample(const QString &key);
    void setSimulate(bool on);
    bool simulating() const { return player_->backend()->simulating(); }
    void play();
    void stop();
    void panic();
    bool running() const { return player_->running(); }
    // Off, waiting for Run, being set up, going on, and being closed.
    enum class Tape { Off, Waiting, Opening, Rolling, Ending };
    void record();                                  // begins or ends it
    Tape tape() const { return tape_; }
    QString recording() const { return tapePath_; } // the file of the last one
protected:
    void closeEvent(QCloseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;
private:
    void arrange();
    void setBackground(bool gallery);
    void foldRack(bool);
    void toggleControls();                          // the bars, the rack, the bench and the map
    QString idle() const;
    void buildMenus();
    void tryStart();
    void bootServer();
    void showStatus();
    bool save(bool as);
    void leavePiece();                              // before another takes its place
    bool mayDiscard();
    void retitle();
    void openTape();
    void endTape();
    void taped(const Taped &);
    void showTape();
    QString recordings() const;

    Paths paths_;
    std::unique_ptr<Player> player_;
    std::unique_ptr<Server> server_;
    QToolButton *run_, *record_, *panic_, *sound_, *rewriting_;
    Tape tape_ = Tape::Off;
    QString tapePath_;
    QElapsedTimer tapeSince_;
    QTimer tapeLook_;
    qint64 tapeSize_ = 0, tapeGrew_ = 0;            // how big the file was, and when it last grew
    QAction *rewritingAction_;
    Tempo *bpm_;
    QLabel *said_ = nullptr;
    Keeper keeper_;
    QTimer keepEvery_;
    std::optional<Document> kept_;                  // as it was when it was last copied
    QString near_;                                  // the file that a piece which was got back came from
    QString path_, title_ = QStringLiteral("Untitled"), notice_;
    bool starting_ = false;
    qint64 lastEscape_ = 0;
};

}
