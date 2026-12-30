#include "ui/window.h"
#include "core/examples.h"
#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QSaveFile>
#include <QStatusBar>
#include <QToolBar>
#include <QVBoxLayout>

namespace turnings {

Paths standardPaths() {
    const QDir app(QCoreApplication::applicationDirPath());
#ifdef Q_OS_MACOS
    return {app.absoluteFilePath(QStringLiteral("../Resources/synthdefs"))};
#else
    return {app.absoluteFilePath(QStringLiteral("synthdefs"))};
#endif
}

Window::Window(const Paths &paths, QWidget *parent) : QMainWindow(parent), paths_(paths) {
    Registry reg;
    QStringList problems;
    reg.loadDirectory(paths.synthdefs, &problems, true);
    player_ = std::make_unique<Player>(std::move(reg));
    server_ = std::make_unique<Server>(player_->backend());

    auto *middle = new QWidget;
    auto *column = new QVBoxLayout(middle);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    canvas = new Canvas(player_.get());
    bench = new Bench(canvas);
    column->addWidget(canvas, 1);
    column->addWidget(bench);
    setCentralWidget(middle);
    resize(1280, 800);

    auto *bar = addToolBar(QStringLiteral("Transport"));
    bar->setMovable(false);
    bar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    run_ = new QToolButton;
    run_->setText(QStringLiteral("▶  Run"));
    run_->setMinimumWidth(84);
    run_->setToolTip(QStringLiteral("Start or stop the floor turning (Space)"));
    connect(run_, &QToolButton::clicked, this, [this] { running() || starting_ ? stop() : play(); });
    bar->addWidget(run_);
    bar->addSeparator();
    bpm_ = new QSpinBox;
    bpm_->setRange(20, 300);
    bpm_->setSuffix(QStringLiteral(" beats a minute"));
    bpm_->setToolTip(QStringLiteral("The floor turns once every four beats"));
    bpm_->setAccessibleName(QStringLiteral("Tempo"));
    connect(bpm_, &QSpinBox::valueChanged, this, [this](int v) {
        canvas->edit([v](Document &d) { d.bpm = v; return true; }, QStringLiteral("bpm"));
    });
    bar->addWidget(bpm_);
    bar->addSeparator();
    sound_ = new QToolButton;
    sound_->setToolTip(QStringLiteral("The sound server. Click for what to do about it"));
    connect(sound_, &QToolButton::clicked, this, [this] {
        const ServerState s = server_->info().state;
        if (simulating()) setSimulate(false);
        else if (s == ServerState::Fault) {
            QMessageBox box(QMessageBox::Warning, QStringLiteral("Sound"), server_->info().detail, QMessageBox::Retry | QMessageBox::Cancel, this);
            box.setDetailedText(server_->logText());
            if (box.exec() == QMessageBox::Retry) bootServer();
        }
    });
    bar->addWidget(sound_);
    auto *spring = new QWidget;
    spring->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    bar->addWidget(spring);
    panic_ = new QToolButton;
    panic_->setText(QStringLiteral("Panic"));
    panic_->setToolTip(QStringLiteral("Silence everything and end the sound server (Escape twice)"));
    panic_->setStyleSheet(QStringLiteral("QToolButton { color: #b3261e; font-weight: 600; }"));
    connect(panic_, &QToolButton::clicked, this, &Window::panic);
    bar->addWidget(panic_);

    said_ = new QLabel;
    statusBar()->addWidget(said_, 1);
    statusBar()->setSizeGripEnabled(false);
    connect(canvas, &Canvas::said, this, [this](const QString &t) { said_->setText(t.isEmpty() ? notice_ : t); });
    connect(canvas, &Canvas::changed, this, [this] {
        const QSignalBlocker b(bpm_);
        bpm_->setValue(canvas->document().bpm);
        retitle();
    });
    connect(player_.get(), &Player::stateChanged, this, [this](const QString &fault) {
        if (!fault.isEmpty()) { starting_ = false; notice_ = fault; said_->setText(fault); }
        if (running()) starting_ = false;
        if (starting_) tryStart();
        showStatus();
        canvas->update();
    });
    connect(server_.get(), &Server::changed, this, [this] {
        if (server_->info().state == ServerState::Fault) { starting_ = false; notice_ = server_->info().detail; said_->setText(notice_); }
        if (starting_) tryStart();
        showStatus();
    });

    buildMenus();
    player_->start(QThread::TimeCriticalPriority);
    if (!problems.isEmpty()) notice_ = QStringLiteral("Some instruments could not be loaded: ") + problems.join(QStringLiteral("; "));
    if (findScsynth().isEmpty()) notice_ = QStringLiteral("SuperCollider was not found, so this is a silent simulation. Install it for sound");
    else player_->backend()->setSimulate(false);
    said_->setText(notice_);
    openExample(QStringLiteral("first-turn"));
    showStatus();
}

Window::~Window() {
    player_.reset();        // says goodbye to the server
    server_.reset();        // and this reaps it
}

void Window::buildMenus() {
    QMenu *file = menuBar()->addMenu(QStringLiteral("&File"));
    file->addAction(QStringLiteral("&New"), QKeySequence::New, this, [this] {
        if (!mayDiscard()) return;
        stop();
        Document d;
        d.stand({}, 0, 0, true);
        canvas->setDocument(d);
        path_.clear();
        title_ = QStringLiteral("Untitled");
        retitle();
    });
    file->addAction(QStringLiteral("&Open…"), QKeySequence::Open, this, [this] {
        if (!mayDiscard()) return;
        const QString f = QFileDialog::getOpenFileName(this, QStringLiteral("Open"), {}, QStringLiteral("Turnings (*.turnings)"));
        if (!f.isEmpty()) openFile(f);
    });
    QMenu *ex = file->addMenu(QStringLiteral("Open &Example"));
    for (const Example &e : examples())
        ex->addAction(QString::fromUtf8(e.title), this, [this, key = QString::fromLatin1(e.key)] { if (mayDiscard()) openExample(key); });
    file->addSeparator();
    file->addAction(QStringLiteral("&Save"), QKeySequence::Save, this, [this] { save(false); });
    file->addAction(QStringLiteral("Save &As…"), QKeySequence::SaveAs, this, [this] { save(true); });

    QMenu *edit = menuBar()->addMenu(QStringLiteral("&Edit"));
    QAction *undo = edit->addAction(QStringLiteral("&Undo"), QKeySequence::Undo, canvas, &Canvas::undo);
    QAction *redo = edit->addAction(QStringLiteral("&Redo"), QKeySequence::Redo, canvas, &Canvas::redo);
    edit->addSeparator();
    QAction *dup = edit->addAction(QStringLiteral("&Duplicate"), QKeySequence(Qt::CTRL | Qt::Key_D), canvas, &Canvas::duplicateSelected);
    QAction *del = edit->addAction(QStringLiteral("Take &Away"), canvas, &Canvas::removeSelected);
    edit->addAction(QStringLiteral("&Cast or Melt"), QKeySequence(Qt::CTRL | Qt::Key_K), canvas, &Canvas::castSelected);
    QAction *up = edit->addAction(QStringLiteral("Move U&p"), QKeySequence(Qt::ALT | Qt::Key_Up), canvas, [this] { canvas->shiftSelected(1); });
    QAction *down = edit->addAction(QStringLiteral("Move Do&wn"), QKeySequence(Qt::ALT | Qt::Key_Down), canvas, [this] { canvas->shiftSelected(-1); });
    QAction *face = edit->addAction(QStringLiteral("&Round or Rolled Out"), QKeySequence(Qt::CTRL | Qt::Key_R), canvas, &Canvas::faceSelected);
    QAction *brake = edit->addAction(QStringLiteral("&Brake On or Off"), QKeySequence(Qt::CTRL | Qt::Key_B), canvas, &Canvas::toggleBrake);
    const auto enable = [=, this] {
        undo->setEnabled(canvas->canUndo());
        redo->setEnabled(canvas->canRedo());
        dup->setEnabled(canvas->selected());
        del->setEnabled(canvas->selected());
        face->setEnabled(canvas->selected());
        up->setEnabled(canvas->selectedPart());
        down->setEnabled(canvas->selectedPart());
        brake->setEnabled(canvas->selected());
    };
    connect(canvas, &Canvas::changed, this, enable);
    connect(canvas, &Canvas::selectionChanged, this, enable);
    enable();

    QMenu *view = menuBar()->addMenu(QStringLiteral("&View"));
    view->addAction(QStringLiteral("&Fit Everything"), QKeySequence(Qt::CTRL | Qt::Key_0), canvas, &Canvas::fit);
    view->addAction(QStringLiteral("Zoom &In"), QKeySequence::ZoomIn, canvas, [this] { canvas->zoomBy(1.25); });
    view->addAction(QStringLiteral("Zoom &Out"), QKeySequence::ZoomOut, canvas, [this] { canvas->zoomBy(0.8); });
    view->addSeparator();
    QAction *labels = view->addAction(QStringLiteral("&Words Beside Parts"));
    labels->setCheckable(true);
    labels->setChecked(true);
    connect(labels, &QAction::toggled, canvas, &Canvas::setLabels);

    QMenu *sound = menuBar()->addMenu(QStringLiteral("&Sound"));
    QAction *run = sound->addAction(QStringLiteral("&Run or Stop"), QKeySequence(Qt::Key_Space), this, [this] { running() || starting_ ? stop() : play(); });
    run->setShortcutContext(Qt::WindowShortcut);
    sound->addAction(QStringLiteral("&Panic"), this, &Window::panic);
    sound->addSeparator();
    QAction *sim = sound->addAction(QStringLiteral("&Silent Simulation"));
    sim->setCheckable(true);
    connect(sim, &QAction::triggered, this, [this](bool on) { setSimulate(on); });
    connect(sound, &QMenu::aboutToShow, this, [this, sim] { sim->setChecked(simulating()); sim->setEnabled(!running()); });
    sound->addAction(QStringLiteral("Restart Sound Ser&ver"), this, [this] { stop(); if (!simulating()) bootServer(); });
    sound->addAction(QStringLiteral("Server &Log…"), this, [this] {
        auto *log = new QPlainTextEdit(server_->logText());
        log->setReadOnly(true);
        log->setAttribute(Qt::WA_DeleteOnClose);
        log->setWindowTitle(QStringLiteral("Server Log"));
        log->resize(640, 420);
        log->show();
    });
}

void Window::retitle() {
    setWindowTitle(QStringLiteral("%1%2 · Turnings").arg(title_, canvas->modified() ? QStringLiteral(" (changed)") : QString()));
}

void Window::showStatus() {
    const ServerInfo &i = server_->info();
    QString s;
    if (simulating()) s = QStringLiteral("○ Simulation, silent");
    else switch (i.state) {
        case ServerState::Offline: s = QStringLiteral("○ Sound starts with Run"); break;
        case ServerState::Starting: case ServerState::Connecting: case ServerState::Loading: s = QStringLiteral("◌ Starting sound…"); break;
        case ServerState::Ready: s = QStringLiteral("● scsynth %1 kHz").arg(i.sampleRate / 1000, 0, 'g', 3); break;
        case ServerState::Fault: s = QStringLiteral("▲ Sound fault"); break;
    }
    sound_->setText(s);
    run_->setText(running() ? QStringLiteral("■  Stop") : starting_ ? QStringLiteral("…  Starting") : QStringLiteral("▶  Run"));
}

void Window::setSimulate(bool on) {
    if (running() || on == simulating()) return;
    if (on) server_->shutDown();
    else if (findScsynth().isEmpty()) {
        notice_ = QStringLiteral("SuperCollider was not found. Install it for sound");
        said_->setText(notice_);
        return;
    }
    player_->backend()->setSimulate(on);
    showStatus();
}

void Window::bootServer() {
    QString e;
    const QList<DefFile> defs = readDefs(player_->registry(), paths_.synthdefs + QStringLiteral("/totems_master_v1.scsyndef"), &e);
    if (defs.isEmpty()) {
        starting_ = false;
        notice_ = QStringLiteral("Cannot start sound: ") + e;
        said_->setText(notice_);
        showStatus();
        return;
    }
    server_->boot(config, defs);
}

void Window::play() {
    if (running() || starting_) return;
    starting_ = true;
    notice_.clear();
    if (!simulating()) {
        const ServerState s = server_->info().state;
        if (s == ServerState::Offline || s == ServerState::Fault) bootServer();
    }
    tryStart();
    showStatus();
}

void Window::tryStart() {
    if (!starting_ || player_->state() != Player::State::Stopped) return;
    if (!simulating() && server_->info().state != ServerState::Ready) return;
    player_->play();
}

void Window::stop() {
    starting_ = false;
    player_->halt();
    showStatus();
}

void Window::panic() {
    starting_ = false;
    player_->panic();
    if (!simulating()) server_->panic();
    showStatus();
}

void Window::openExample(const QString &key) {
    for (const Example &e : examples())
        if (key == QLatin1String(e.key)) {
            stop();
            canvas->setDocument(e.make());
            path_.clear();
            title_ = QString::fromUtf8(e.title);
            retitle();
        }
}

bool Window::openFile(const QString &path) {
    QFile f(path);
    QString why;
    std::optional<Document> d;
    if (!f.open(QIODevice::ReadOnly)) why = f.errorString();
    else d = fromJson(f.read(4 * 1024 * 1024 + 1), &why);
    if (!d) {
        QMessageBox::warning(this, QStringLiteral("Open"), QStringLiteral("%1 could not be opened.\n%2").arg(QFileInfo(path).fileName(), why));
        return false;
    }
    stop();
    canvas->setDocument(std::move(*d));
    path_ = path;
    title_ = QFileInfo(path).completeBaseName();
    retitle();
    return true;
}

bool Window::saveTo(const QString &path) {
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(toJson(canvas->document())) < 0 || !f.commit()) {
        QMessageBox::warning(this, QStringLiteral("Save"), QStringLiteral("Could not save.\n%1").arg(f.errorString()));
        return false;
    }
    path_ = path;
    title_ = QFileInfo(path).completeBaseName();
    canvas->setSaved();
    retitle();
    return true;
}

bool Window::save(bool as) {
    QString path = path_;
    if (as || path.isEmpty()) {
        path = QFileDialog::getSaveFileName(this, QStringLiteral("Save"), title_ + QStringLiteral(".turnings"), QStringLiteral("Turnings (*.turnings)"));
        if (path.isEmpty()) return false;
    }
    return saveTo(path);
}

bool Window::mayDiscard() {
    if (!canvas->modified()) return true;
    const auto answer = QMessageBox::question(this, QStringLiteral("Turnings"), QStringLiteral("Save the changes to %1 first?").arg(title_),
                                              QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    return answer == QMessageBox::Discard || (answer == QMessageBox::Save && save(false));
}

void Window::closeEvent(QCloseEvent *ev) {
    if (!mayDiscard()) { ev->ignore(); return; }
    stop();
    ev->accept();
}

void Window::keyPressEvent(QKeyEvent *ev) {
    if (ev->key() == Qt::Key_Escape) {                       // twice within half a second is Panic
        const qint64 now = realTime().steadyNs();
        if (now - lastEscape_ < 500000000) panic();
        lastEscape_ = now;
    }
    QMainWindow::keyPressEvent(ev);
}

}
