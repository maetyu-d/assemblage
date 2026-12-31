// The window: the floor, the bench, the transport, and the sound server behind them.
#pragma once
#include "sc/server.h"
#include "ui/bench.h"
#include "ui/navigator.h"
#include "ui/transport.h"
#include <QLabel>
#include <QMainWindow>
#include <QSpinBox>
#include <QToolButton>

namespace turnings {

struct Paths { QString synthdefs; };      // where the compiled instruments and their manifests are
Paths standardPaths();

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
    bool openFile(const QString &path);
    void openExample(const QString &key);
    void setSimulate(bool on);
    bool simulating() const { return player_->backend()->simulating(); }
    void play();
    void stop();
    void panic();
    bool running() const { return player_->running(); }
protected:
    void closeEvent(QCloseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;
private:
    void arrange();
    void toggleControls();                          // the bars, the rack, the bench and the map
    QString idle() const;
    void buildMenus();
    void tryStart();
    void bootServer();
    void showStatus();
    bool saveTo(const QString &path);
    bool save(bool as);
    bool mayDiscard();
    void retitle();

    Paths paths_;
    std::unique_ptr<Player> player_;
    std::unique_ptr<Server> server_;
    QToolButton *run_, *panic_, *sound_, *rewriting_;
    QAction *rewritingAction_;
    Tempo *bpm_;
    QLabel *said_ = nullptr;
    QString path_, title_ = QStringLiteral("Untitled"), notice_;
    bool starting_ = false;
    qint64 lastEscape_ = 0;
};

}
