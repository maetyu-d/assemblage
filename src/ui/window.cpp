#include "ui/window.h"
#include "core/examples.h"
#include "sc/wav.h"
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyle>
#include <QStyleHints>
#include <QUrl>
#include <QToolBar>
#include <QVBoxLayout>

namespace totems {

// Today by the time, and before that by the day as well.
static QString whenOf(const QDateTime &t) {
    const QLocale l;
    return t.date() == QDate::currentDate() ? QStringLiteral("today at ") + l.toString(t.time(), QLocale::ShortFormat)
                                            : QStringLiteral("on %1 at %2").arg(l.toString(t.date(), QStringLiteral("d MMMM")), l.toString(t.time(), QLocale::ShortFormat));
}

static QSettings settings(const Paths &p) { return QSettings(p.data + QStringLiteral("/totems.ini"), QSettings::IniFormat); }

Paths standardPaths() {
    const QDir app(QCoreApplication::applicationDirPath());
    const QString data = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation), music = QStandardPaths::writableLocation(QStandardPaths::MusicLocation) + QStringLiteral("/Totems II");
#ifdef Q_OS_MACOS
    return {app.absoluteFilePath(QStringLiteral("../Resources/synthdefs")), data, music};
#else
    return {app.absoluteFilePath(QStringLiteral("synthdefs")), data, music};
#endif
}

// Pieces were .turnings files before. They open as they did, and are saved again under the name they have, but a new name ends in .totems.
static QString underNewName(QString path) {
    if (path.endsWith(QStringLiteral(".turnings"), Qt::CaseInsensitive)) path = path.chopped(9) + QStringLiteral(".totems");
    return path;
}

void carryOver(const QString &data) {
    const QString before = QDir::cleanPath(data + QStringLiteral("/../../Turnings/Turnings"));
    if (!QFileInfo::exists(data) && QFileInfo::exists(before)) {
        QDir().mkpath(QFileInfo(data).path());
        if (QDir().rename(before, data)) QDir().rmdir(QFileInfo(before).path());   // goes only if that has emptied it
    }
    // The files in it ended in the old name too. None is written over.
    QFile::rename(data + QStringLiteral("/turnings.ini"), data + QStringLiteral("/totems.ini"));
    QDirIterator kept(data + QStringLiteral("/unsaved"), {QStringLiteral("*.turnings")}, QDir::Files, QDirIterator::Subdirectories);
    QStringList old;
    while (kept.hasNext()) old << kept.next();
    for (const QString &f : old) QFile::rename(f, underNewName(f));
}

Window::Window(const Paths &paths, QWidget *parent) : QMainWindow(parent), paths_(paths), keeper_(paths.data.isEmpty() ? QString() : paths.data + QStringLiteral("/unsaved")) {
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
        "QToolButton#run{background:#FF9000;color:#000;font-weight:600}QToolButton#panic{color:#ff6a5e;font-weight:600}"
        "QToolButton#record[on=\"true\"]{background:#c62828;color:#fff;font-weight:600}QToolButton#record[on=\"soon\"]{color:#ff6a5e;font-weight:600}"));
    bar->setMovable(false);
    bar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    run_ = new QToolButton;
    run_->setObjectName(QStringLiteral("run"));
    run_->setText(QStringLiteral("▶  Run"));
    run_->setMinimumWidth(84);
    run_->setToolTip(QStringLiteral("Start or stop the floor turning (Space)"));
    connect(run_, &QToolButton::clicked, this, [this] { running() || starting_ ? stop() : play(); });
    bar->addWidget(run_);
    record_ = new QToolButton;
    record_->setObjectName(QStringLiteral("record"));
    record_->setMinimumWidth(130);                  // for the longest of what it says, so that nothing beside it moves
    record_->setToolTip(QStringLiteral("Record what is heard to a sound file (Shift+Cmd+R)"));
    connect(record_, &QToolButton::clicked, this, &Window::record);
    bar->addWidget(record_);
    connect(&tapeLook_, &QTimer::timeout, this, &Window::showTape);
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
    connect(canvas, &Canvas::rackAsked, this, [this] { foldRack(!canvas->folded()); });
    if (keeper_.on()) canvas->setFolded(settings(paths_).value(QStringLiteral("rack")).toString() == QStringLiteral("folded"));
    connect(canvas, &Canvas::backgroundAsked, this, [this] { setBackground(!canvas->scene().gallery()); });
    if (keeper_.on()) canvas->setGallery(settings(paths_).value(QStringLiteral("background")).toString() == QStringLiteral("gallery"));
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
        else if (!running()) endTape();                 // a recording ends with the floor
        showStatus();
        counter->refresh();
        canvas->update();
    });
    connect(server_.get(), &Server::changed, this, [this] {
        if (server_->info().state == ServerState::Fault) { starting_ = false; notice_ = server_->info().detail; said_->setText(notice_); }
        if (starting_) tryStart();
        showStatus();
    });

    connect(server_.get(), &Server::taped, this, &Window::taped);

    buildMenus();
    showTape();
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

void Window::foldRack(bool on) {
    canvas->setFolded(on);
    arrange();
    if (keeper_.on()) settings(paths_).setValue(QStringLiteral("rack"), on ? QStringLiteral("folded") : QStringLiteral("open"));
}

void Window::setBackground(bool gallery) {
    canvas->setGallery(gallery);
    if (keeper_.on()) settings(paths_).setValue(QStringLiteral("background"), gallery ? QStringLiteral("gallery") : QStringLiteral("land"));
}

// What the line along the bottom says when nothing is pointed at.
QString Window::idle() const {
    if (!notice_.isEmpty()) return notice_;
    if (canvas->blockNode() > 0) return QStringLiteral("Enter changes this. Arrows go to the next, and Tab to the next totem. X picks it up, N adds to it, and Backspace takes it away");
    return bench->isOpen() ? QStringLiteral("Right-click for what can be done with it. Double-click a stack, or press F, to come near. Escape lets go")
                           : QStringLiteral("Right-click the floor, or double-click it, for a new totem. Drag parts from the rack onto a stack. What holds a part up moves it");
}

Window::~Window() {
    if (keeper_.on()) autosave();        // when it was told to end without being closed
    player_.reset();        // says goodbye to the server
    server_.reset();        // and this reaps it
    if (tape_ >= Tape::Opening && QFile::exists(tapePath_)) mendWav(tapePath_);
}

void Window::buildMenus() {
    QMenu *file = menuBar()->addMenu(QStringLiteral("&File"));
    file->addAction(QStringLiteral("&New"), QKeySequence::New, this, [this] {
        if (!mayDiscard()) return;
        stop();
        leavePiece();
        Document d;
        d.stand({}, 0, 0, true);
        canvas->setDocument(d);
        path_.clear();
        title_ = QStringLiteral("Untitled");
        retitle();
    });
    file->addAction(QStringLiteral("&Open…"), QKeySequence::Open, this, [this] {
        if (!mayDiscard()) return;
        const QString f = QFileDialog::getOpenFileName(this, QStringLiteral("Open"), QFileInfo(suggested(false)).absolutePath(), QStringLiteral("Totems II (*.totems *.turnings)"));
        if (!f.isEmpty()) openFile(f);
    });
    QMenu *ex = file->addMenu(QStringLiteral("Open &Example"));
    for (const Example &e : examples())
        ex->addAction(QString::fromUtf8(e.title), this, [this, key = QString::fromLatin1(e.key)] { if (mayDiscard()) openExample(key); });
    if (keeper_.on()) {
        QMenu *kept = file->addMenu(QStringLiteral("Open &Unsaved Work"));
        kept->setObjectName(QStringLiteral("unsaved"));
        connect(file, &QMenu::aboutToShow, kept, [this, kept] {
            kept->clear();
            for (const Keeper::Kept &k : keeper_.others())
                kept->addAction(QStringLiteral("%1, %2").arg(QString(k.title).replace(u'&', QStringLiteral("&&")), whenOf(k.when)), this, [this, k] { if (mayDiscard()) recover(k); });
            kept->setEnabled(!kept->isEmpty());
        });
    }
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
    view->addAction(QStringLiteral("Show or Hide the &Rack"), this, [this] { if (canvas->bare()) toggleControls(); else foldRack(!canvas->folded()); });
    view->addAction(QStringLiteral("Show or &Hide Controls"), this, &Window::toggleControls);
    QMenu *behind = view->addMenu(QStringLiteral("&Background"));
    auto *either = new QActionGroup(behind);
    QAction *land = behind->addAction(QStringLiteral("&Sky and Land"), this, [this] { setBackground(false); }), *gallery = behind->addAction(QStringLiteral("White &Gallery"), this, [this] { setBackground(true); });
    gallery->setObjectName(QStringLiteral("gallery"));
    for (QAction *a : {land, gallery}) { a->setCheckable(true); either->addAction(a); }
    connect(view, &QMenu::aboutToShow, this, [this, land, gallery] { (canvas->scene().gallery() ? gallery : land)->setChecked(true); });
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
    QAction *rec = sound->addAction(QStringLiteral("Re&cord"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_R), this, &Window::record);
    rec->setObjectName(QStringLiteral("recording"));
    connect(sound, &QMenu::aboutToShow, rec, [this, rec] { rec->setText(tape_ == Tape::Off || tape_ == Tape::Ending ? QStringLiteral("Re&cord") : tape_ == Tape::Waiting ? QStringLiteral("Do Not Re&cord") : QStringLiteral("End the Re&cording")); });
    sound->addAction(QStringLiteral("Show Recor&dings"), this, [this] { QDir().mkpath(recordings()); QDesktopServices::openUrl(QUrl::fromLocalFile(recordings())); });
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
    setWindowTitle(QStringLiteral("%1%2 · Totems II").arg(title_, canvas->modified() ? QStringLiteral(" (changed)") : QString()));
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
    if (tape_ == Tape::Waiting) openTape();                 // that runs before the first note is played
    if (tape_ == Tape::Opening) return;
    player_->play();
}

// ---- Recording

QString Window::recordings() const { return paths_.recordings.isEmpty() ? standardPaths().recordings : paths_.recordings; }

void Window::record() {
    if (tape_ == Tape::Ending) return;
    if (tape_ == Tape::Waiting) { tape_ = Tape::Off; said_->setText(idle()); }
    else if (tape_ != Tape::Off) endTape();
    else if (simulating()) said_->setText(QStringLiteral("The silent simulation makes no sound, so there is nothing to record"));
    else {
        tape_ = Tape::Waiting;
        if (running()) openTape();
        else if (!starting_) said_->setText(QStringLiteral("The recording begins with Run, and ends with Stop"));
    }
    showTape();
}

void Window::openTape() {
    QString name = title_;
    name.replace(u'/', u'-').replace(u':', u'-');
    const QString stem = QDir(recordings()).filePath(name.left(100) + QDateTime::currentDateTime().toString(QStringLiteral(" yyyy-MM-dd HH.mm.ss")));
    tapePath_ = stem + QStringLiteral(".wav");
    for (int i = 2; QFile::exists(tapePath_); ++i) tapePath_ = QStringLiteral("%1 %2.wav").arg(stem).arg(i);
    if (simulating() || !QDir().mkpath(recordings())) {
        taped({Taped::Failed, tapePath_, simulating() ? QStringLiteral("the simulation is silent") : QStringLiteral("the folder %1 cannot be made").arg(recordings())});
        return;
    }
    tape_ = Tape::Opening;
    server_->record(tapePath_);
    showTape();
}

void Window::endTape() {
    if (tape_ != Tape::Opening && tape_ != Tape::Rolling) return;
    tape_ = Tape::Ending;
    server_->endRecording();
    showTape();
}

static QString clock(double seconds) { return QStringLiteral("%1:%2").arg(int(seconds) / 60).arg(int(seconds) % 60, 2, 10, QLatin1Char('0')); }

void Window::taped(const Taped &t) {
    const bool wanted = tape_ == Tape::Opening;
    switch (t.what) {
    case Taped::Rolling:
        if (wanted) tape_ = Tape::Rolling;
        tapeSince_.start();
        tapeSize_ = tapeGrew_ = 0;
        break;
    case Taped::Failed:
        tape_ = Tape::Off;
        notice_ = QStringLiteral("It could not be recorded: %1").arg(t.why);
        said_->setText(notice_);
        break;
    case Taped::Done:
    case Taped::Cut: {
        tape_ = Tape::Off;
        const bool good = mendWav(t.path);
        const auto w = readWav(t.path);
        said_->setText(good && w ? QStringLiteral("Recorded %1 to %2. Sound, Show Recordings opens the folder").arg(clock(w->seconds()), QFileInfo(t.path).fileName())
                                 : QStringLiteral("The recording ended before anything was written"));
        break;
    }
    }
    showTape();
    if (wanted && starting_) tryStart();                    // the floor has waited for it, and goes on without it if it failed
}

void Window::showTape() {
    const bool on = tape_ == Tape::Rolling || tape_ == Tape::Opening;
    if (tape_ == Tape::Rolling) {
        const qint64 size = QFileInfo(tapePath_).size(), t = tapeSince_.elapsed();
        if (size != tapeSize_) { tapeSize_ = size; tapeGrew_ = t; }
        else if (t - tapeGrew_ > 5000) said_->setText(QStringLiteral("Nothing more is being written to the recording. Is the disk full?"));
    }
    record_->setText(tape_ == Tape::Waiting ? QStringLiteral("●  Waits for Run") : tape_ == Tape::Rolling ? QStringLiteral("■  ") + clock(double(tapeSince_.elapsed()) / 1000) : on ? QStringLiteral("●  0:00") : QStringLiteral("●  Record"));
    record_->setEnabled(tape_ != Tape::Ending);
    if (const QString look = on ? QStringLiteral("true") : tape_ == Tape::Waiting ? QStringLiteral("soon") : QString(); record_->property("on").toString() != look) {
        record_->setProperty("on", look);
        record_->style()->unpolish(record_);
        record_->style()->polish(record_);
    }
    if (tape_ == Tape::Rolling) tapeLook_.start(250); else tapeLook_.stop();
}

void Window::stop() {
    starting_ = false;
    endTape();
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
            leavePiece();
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
    leavePiece();
    path_ = path;
    title_ = QFileInfo(path).completeBaseName();
    // The files of the examples are opened as the menu opens them, so that Save asks for a name and does not write over them.
    for (const Example &e : examples())
        if (title_.endsWith(u'-' + QString::fromLatin1(e.key)) && title_.at(0).isDigit() && toJson(*d) == toJson(e.make())) { path_.clear(); title_ = QString::fromUtf8(e.title); break; }
    canvas->setDocument(std::move(*d));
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
    near_.clear();
    canvas->setSaved();
    keeper_.drop();
    kept_.reset();
    if (keeper_.on()) settings(paths_).setValue(QStringLiteral("folder"), QFileInfo(path).absolutePath());
    retitle();
    said_->setText(QStringLiteral("Saved %1").arg(QFileInfo(path).fileName()));
    return true;
}

// Beside where the piece came from, or in the folder that was last saved in, or in Documents.
QString Window::suggested(bool as) const {
    if (!path_.isEmpty() && !as) return path_;
    if (const QString from = path_.isEmpty() ? near_ : path_; !from.isEmpty() && QFileInfo(from).dir().exists()) return underNewName(from);
    QString folder = keeper_.on() ? settings(paths_).value(QStringLiteral("folder")).toString() : QString();
    if (folder.isEmpty() || !QDir(folder).exists()) folder = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    QString name = title_;
    name.replace(u'/', u'-').replace(u':', u'-');
    return QDir(folder).filePath(name + QStringLiteral(".totems"));
}

// ---- Copies of what is not saved

void Window::autosave() {
    if (!keeper_.on()) return;
    if (!canvas->modified()) { keeper_.drop(); kept_.reset(); return; }          // undone, or saved
    if (kept_ && *kept_ == canvas->document()) return;
    kept_ = canvas->document();
    keeper_.keep(toJson(*kept_), title_, path_.isEmpty() ? near_ : path_, [this](const QString &why) {
        if (!why.isEmpty()) QMetaObject::invokeMethod(this, [this, why] {
            kept_.reset();                              // it is tried again
            said_->setText(QStringLiteral("No copy could be kept of this piece, so save it: %1").arg(why));
        });
    });
}

void Window::leavePiece() {
    if (canvas->modified()) { autosave(); keeper_.letGo(); }
    else keeper_.drop();
    kept_.reset();
    near_.clear();
}

bool Window::recover(const Keeper::Kept &k) {
    for (const QString &copy : k.copies) {
        QFile f(copy);
        if (!f.open(QIODevice::ReadOnly)) continue;
        std::optional<Document> d = fromJson(f.read(4 * 1024 * 1024 + 1), nullptr);
        if (!d) continue;                               // the one before it, then
        stop();
        leavePiece();
        canvas->setDocument(std::move(*d));
        canvas->setSaved(false);
        path_.clear();
        near_ = k.path;
        title_ = k.title;
        retitle();
        // It has a copy of its own before the old ones go.
        autosave();
        keeper_.settle();
        QCoreApplication::sendPostedEvents(this, QEvent::MetaCall);
        if (kept_) Keeper::remove(k);
        if (kept_) said_->setText(QStringLiteral("This is %1 as it was %2. It is not saved yet").arg(title_, whenOf(k.when)));
        return true;
    }
    QMessageBox::warning(this, QStringLiteral("Open"), QStringLiteral("The copy of %1 cannot be read.").arg(k.title));
    return false;
}

void Window::begin(const QString &file) {
    connect(&keepEvery_, &QTimer::timeout, this, &Window::autosave);
    keepEvery_.start(15000);
    QList<Keeper::Kept> lost = keeper_.others();
    lost.removeIf([](const Keeper::Kept &k) { return k.closed; });
    const bool opened = !file.isEmpty() && openFile(file);
    if (lost.isEmpty()) return;
    if (opened) {                                       // that was asked for, so this only says where the other is
        said_->setText(QStringLiteral("Totems II stopped short last time. What was not saved is in File, Open Unsaved Work"));
        return;
    }
    QMessageBox box(QMessageBox::Question, QStringLiteral("Totems II"), QStringLiteral("Open the piece that was not saved?"), QMessageBox::NoButton, this);
    box.setInformativeText(QStringLiteral("Totems II stopped short last time. It has %1 as it was %2.%3 If not now, it stays in File, Open Unsaved Work.")
        .arg(lost[0].title, whenOf(lost[0].when), lost.size() > 1 ? QStringLiteral(" There are %1 more.").arg(lost.size() - 1) : QString()));
    QPushButton *yes = box.addButton(QStringLiteral("Open It"), QMessageBox::AcceptRole);
    box.addButton(QStringLiteral("Not Now"), QMessageBox::RejectRole);
    box.setDefaultButton(yes);
    box.exec();
    for (const Keeper::Kept &k : std::as_const(lost)) Keeper::close(k);          // it asks once
    if (box.clickedButton() == yes) recover(lost[0]);
}

bool Window::save(bool as) {
    QString path = path_;
    if (as || path.isEmpty()) {
        QFileDialog ask(this, QStringLiteral("Save"), QFileInfo(suggested(as)).absolutePath(), QStringLiteral("Totems II (*.totems)"));
        ask.setAcceptMode(QFileDialog::AcceptSave);
        ask.setDefaultSuffix(QStringLiteral("totems"));       // put on before it looks whether there is such a file already
        ask.selectFile(QFileInfo(suggested(as)).fileName());
        if (!ask.exec() || ask.selectedFiles().isEmpty()) return false;
        path = ask.selectedFiles().constFirst();
    }
    return saveTo(path);
}

bool Window::mayDiscard() {
    if (!canvas->modified()) return true;
    QMessageBox box(QMessageBox::Question, QStringLiteral("Totems II"), QStringLiteral("Save the changes to %1 first?").arg(title_), QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
    if (keeper_.on()) box.setInformativeText(QStringLiteral("If you do not, a copy stays for a while in File, Open Unsaved Work."));
    box.setDefaultButton(QMessageBox::Save);
    const int answer = box.exec();
    return answer == QMessageBox::Discard || (answer == QMessageBox::Save && save(false));
}

void Window::closeEvent(QCloseEvent *ev) {
    if (!mayDiscard()) { ev->ignore(); return; }
    stop();
    leavePiece();
    canvas->setSaved();                                 // there is nothing more to keep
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
