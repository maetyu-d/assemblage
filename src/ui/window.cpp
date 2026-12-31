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
#include <QStyleHints>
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

    // The floor has all the room there is. The bench opens over the foot of it, and the map lies in the corner.
    auto *middle = new QWidget;
    canvas = new Canvas(player_.get());
    canvas->setParent(middle);
    bench = new Bench(canvas);
    bench->setParent(middle);
    bench->hide();
    navigator = new Navigator(canvas, middle);
    middle->setMinimumSize(canvas->minimumSize());
    middle->installEventFilter(this);
    connect(bench, &Bench::opened, this, &Window::arrange);
    connect(navigator, &Navigator::resized, this, &Window::arrange);
    setCentralWidget(middle);
    resize(1280, 800);

    // Dark all round, as Totems is, so that the sculptures are the brightest thing there.
    QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Dark);
    auto *bar = addToolBar(QStringLiteral("Transport"));
    bar->setStyleSheet(QStringLiteral(
        "QToolBar{background:#1a1a1a;border:none;spacing:8px;padding:0}QToolBar::separator{width:0}"
        "QToolButton{color:#eee;background:transparent;border:none;padding:7px 12px;font-size:13px}QToolButton:hover{background:#333}QToolButton:focus{border:1px solid #fff}"
        "QToolButton#run{background:#FF9000;color:#000;font-weight:600}QToolButton#panic{color:#ff6a5e;font-weight:600}"));
    bar->setMovable(false);
    bar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    run_ = new QToolButton;
    run_->setObjectName(QStringLiteral("run"));
    run_->setText(QStringLiteral("▶  Run"));
    run_->setMinimumWidth(84);
    run_->setToolTip(QStringLiteral("Start or stop the floor turning (Space)"));
    connect(run_, &QToolButton::clicked, this, [this] { running() || starting_ ? stop() : play(); });
    bar->addWidget(run_);
    bar->addSeparator();
    bpm_ = new Tempo;
    bpm_->setRange(20, 300);
    bpm_->setSuffix(QStringLiteral(" beats a minute"));
    bpm_->setToolTip(QStringLiteral("The floor turns once every four beats"));
    bpm_->setAccessibleName(QStringLiteral("Tempo"));
    connect(bpm_, &QSpinBox::valueChanged, this, [this](int v) {
        canvas->edit([v](Document &d) { d.bpm = v; return true; }, QStringLiteral("bpm"));
    });
    bar->addWidget(bpm_);
    counter = new Counter(canvas);
    bar->addWidget(counter);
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
    // There while the piece has a totem that rewrites.
    rewriting_ = new QToolButton;
    rewriting_->setObjectName(QStringLiteral("rewriting"));
    connect(rewriting_, &QToolButton::clicked, this, [this] { canvas->holdRewriting(!canvas->holding()); showStatus(); });
    rewritingAction_ = bar->addWidget(rewriting_);
    auto *spring = new QWidget;
    spring->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    bar->addWidget(spring);
    panic_ = new QToolButton;
    panic_->setText(QStringLiteral("Panic"));
    panic_->setToolTip(QStringLiteral("Silence everything and end the sound server (Escape twice)"));
    panic_->setObjectName(QStringLiteral("panic"));
    connect(panic_, &QToolButton::clicked, this, &Window::panic);
    bar->addWidget(panic_);

    said_ = new QLabel;
    said_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);        // long words do not widen the window
    statusBar()->addWidget(said_, 1);
    statusBar()->setSizeGripEnabled(false);
    statusBar()->setStyleSheet(QStringLiteral("QStatusBar{background:#1a1a1a}QStatusBar::item{border:none}QLabel{color:#eee}"));
    connect(canvas, &Canvas::runAsked, this, [this] { running() || starting_ ? stop() : play(); });
    connect(canvas, &Canvas::blockChanged, this, [this] { said_->setText(idle()); });
    connect(canvas, &Canvas::benchAsked, this, [this] { if (canvas->bare()) toggleControls(); bench->take(); });
    connect(canvas, &Canvas::controlsAsked, this, &Window::toggleControls);
    connect(canvas, &Canvas::said, this, [this](const QString &t) { said_->setText(t.isEmpty() ? idle() : t); });
    connect(canvas, &Canvas::changed, this, [this] {
        const QSignalBlocker b(bpm_);
        bpm_->setValue(canvas->document().bpm);
        retitle();
        showStatus();
    });
    connect(player_.get(), &Player::stateChanged, this, [this](const QString &fault) {
        if (!fault.isEmpty()) { starting_ = false; notice_ = fault; said_->setText(fault); }
        if (running()) starting_ = false;
        if (starting_) tryStart();
        showStatus();
        counter->refresh();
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
    openExample(QStringLiteral("first-turn"));
    showStatus();
    arrange();
}

void Window::arrange() {
    const QRect all = centralWidget()->rect();
    canvas->setGeometry(all);
    const bool open = bench->isOpen() && !canvas->bare();
    const int tall = open ? bench->height() : 0;
    bench->setGeometry(canvas->rack(), all.height() - bench->height(), all.width() - canvas->rack(), bench->height());
    bench->setVisible(open);
    canvas->setCovered(tall);
    navigator->adjustSize();
    navigator->move(all.width() - navigator->width() - 10, all.height() - tall - navigator->height() - 10);
    if (said_) said_->setText(idle());
}

bool Window::eventFilter(QObject *o, QEvent *e) {
    if (o == centralWidget() && e->type() == QEvent::Resize) arrange();
    return QMainWindow::eventFilter(o, e);
}

// The floor by itself, or with everything round it again.
void Window::toggleControls() {
    const bool bare = !canvas->bare();
    canvas->setBare(bare);
    findChild<QToolBar *>()->setVisible(!bare);
    statusBar()->setVisible(!bare);
    navigator->setVisible(!bare);
    arrange();
    canvas->setFocus();
}

// What the line along the bottom says when nothing is pointed at.
QString Window::idle() const {
    if (!notice_.isEmpty()) return notice_;
    if (canvas->blockNode() > 0) return QStringLiteral("Enter changes this. Arrows go to the next, and Tab to the next totem. X picks it up, N adds to it, and Backspace takes it away");
    return bench->isOpen() ? QStringLiteral("Right-click for what can be done with it. Double-click a stack, or press F, to come near. Escape lets go")
                           : QStringLiteral("Right-click the floor, or double-click it, for a new totem. Drag parts from the rack onto a stack. What holds a part up moves it");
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
    edit->addAction(QStringLiteral("New &Totem…"), canvas, &Canvas::newTotemHere);
    edit->addAction(QStringLiteral("New &Part…"), canvas, &Canvas::newPartHere);
    QAction *add = edit->addAction(QStringLiteral("Add &Block…"), canvas, &Canvas::addBlock);
    QAction *dup = edit->addAction(QStringLiteral("&Duplicate"), QKeySequence(Qt::CTRL | Qt::Key_D), canvas, [this] { canvas->trigger(QStringLiteral("duplicate")); });
    QAction *del = edit->addAction(QStringLiteral("Take &Away"), canvas, [this] { canvas->trigger(QStringLiteral("delete")); });
    edit->addAction(QStringLiteral("&Cast or Melt"), QKeySequence(Qt::CTRL | Qt::Key_K), canvas, &Canvas::castSelected);
    QAction *up = edit->addAction(QStringLiteral("Move U&p"), QKeySequence(Qt::ALT | Qt::Key_Up), canvas, [this] { if (!canvas->nudge(1)) canvas->shiftSelected(1); });
    QAction *down = edit->addAction(QStringLiteral("Move Do&wn"), QKeySequence(Qt::ALT | Qt::Key_Down), canvas, [this] { if (!canvas->nudge(-1)) canvas->shiftSelected(-1); });
    QAction *face = edit->addAction(QStringLiteral("&Flip Front On or Side On"), QKeySequence(Qt::CTRL | Qt::Key_R), canvas, &Canvas::faceSelected);       // R by itself on the floor
    face->setAutoRepeat(false);                                 // held down, it flips once
    face->setObjectName(QStringLiteral("flip"));
    QAction *brake = edit->addAction(QStringLiteral("&Brake On or Off"), QKeySequence(Qt::CTRL | Qt::Key_B), canvas, &Canvas::toggleBrake);
    edit->addAction(QStringLiteral("Set T&empo"), QKeySequence(Qt::CTRL | Qt::Key_T), this, [this] { if (canvas->bare()) toggleControls(); bpm_->setFocus(); bpm_->selectAll(); });
    edit->addSeparator();
    QAction *hold = edit->addAction(QStringLiteral("&Hold Rewriting"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_H), this, [this] { canvas->holdRewriting(!canvas->holding()); showStatus(); });
    hold->setCheckable(true);
    QAction *keep = edit->addAction(QStringLiteral("&Keep What It Has Become"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_K), canvas, &Canvas::keep);
    connect(edit, &QMenu::aboutToShow, this, [=, this] { hold->setChecked(canvas->holding()); keep->setText(canvas->canKeep() ? QStringLiteral("&Keep What It Has Become") : QStringLiteral("&Keep What It Has Become (nothing yet)")); });
    const auto enable = [=, this] {
        undo->setEnabled(canvas->canUndo());
        redo->setEnabled(canvas->canRedo());
        add->setEnabled(canvas->selectedPart() && canvas->selectedPart()->kind == Kind::Totem);
        dup->setEnabled(canvas->selected());
        del->setEnabled(canvas->selected());
        up->setEnabled(canvas->selectedPart());
        down->setEnabled(canvas->selectedPart());
        brake->setEnabled(canvas->selected());
    };
    connect(canvas, &Canvas::changed, this, enable);
    connect(canvas, &Canvas::selectionChanged, this, enable);
    enable();

    QMenu *view = menuBar()->addMenu(QStringLiteral("&View"));
    view->addAction(QStringLiteral("&Fit Everything"), QKeySequence(Qt::CTRL | Qt::Key_0), canvas, &Canvas::fit);
    view->addAction(QStringLiteral("&Come Near What Is Selected"), QKeySequence(Qt::Key_F), canvas, &Canvas::frameSelected);
    view->addAction(QStringLiteral("Zoom &In"), QKeySequence::ZoomIn, canvas, [this] { canvas->zoomBy(1.25); });
    view->addAction(QStringLiteral("Zoom &Out"), QKeySequence::ZoomOut, canvas, [this] { canvas->zoomBy(0.8); });
    view->addAction(QStringLiteral("Stand on &Level Ground"), canvas, &Canvas::levelGround);
    view->addAction(QStringLiteral("Show or &Hide Controls"), this, &Window::toggleControls);
    view->addSeparator();
    QAction *labels = view->addAction(QStringLiteral("&Words Beside Parts"));
    labels->setCheckable(true);
    labels->setChecked(true);
    connect(labels, &QAction::toggled, canvas, &Canvas::setLabels);
    QAction *names = view->addAction(QStringLiteral("&Names Under Feet"));
    names->setCheckable(true);
    names->setChecked(true);
    connect(names, &QAction::toggled, canvas, &Canvas::setNames);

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
    rewritingAction_->setVisible(canvas->rewriting());
    rewriting_->setText(canvas->holding() ? QStringLiteral("‖  Rewriting held") : QStringLiteral("⇄  Rewriting"));
    rewriting_->setToolTip(canvas->holding() ? QStringLiteral("The totems change nothing. Click to let them go on") : QStringLiteral("The totems may rewrite themselves and each other. Click to hold everything as it is now"));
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
    if (ev->key() == Qt::Key_Escape && focusWidget() && bench->isAncestorOf(focusWidget())) { canvas->setFocus(); return; }        // from the bench to the floor
    if (ev->key() == Qt::Key_Escape) {                       // twice within half a second is Panic
        const qint64 now = realTime().steadyNs();
        if (now - lastEscape_ < 500000000) panic();
        lastEscape_ = now;
    }
    QMainWindow::keyPressEvent(ev);
}

}
