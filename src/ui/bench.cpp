#include "ui/bench.h"
#include <QLineEdit>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QMenu>
#include <QSpinBox>
#include <cmath>

namespace turnings {

static int lowest(const Part &p) { return p.kind == Kind::Drum ? 0 : lowestStep(p); }
static int highest(const Part &p) { return p.kind == Kind::Drum ? int(kLong) : highestStep(p); }

Strip::Strip(Canvas *c) : canvas_(c) {
    setMinimumHeight(96);
    setMinimumWidth(200);
    setMouseTracking(true);
    setAccessibleName(QStringLiteral("Rim, rolled out"));
}

int Strip::count() const {
    const Part *p = canvas_->selectedPart();
    return !p ? 0 : p->kind == Kind::Drum ? int(p->pegs.size()) : p->kind == Kind::Cam || isClutch(*p) ? int(p->steps.size()) : 0;
}

QRectF Strip::cell(int i) const {
    const int n = std::max(1, count());
    const double w = std::min(34.0, (width() - 8.0) / n);
    return QRectF(4 + i * w, 6, w, height() - 12);
}

int Strip::cellAt(QPointF at) const {
    for (int i = 0; i < count(); ++i) if (cell(i).contains(at)) return i;
    return -1;
}

void Strip::set(int i, int value, const QString &key) {
    const PartId id = canvas_->selected();
    canvas_->edit([&](Document &d) {
        Part *p = d.part(id);
        if (!p) return false;
        value = std::clamp(value, lowest(*p), highest(*p));
        if (p->kind == Kind::Drum && i < p->pegs.size()) p->pegs[i] = quint8(value);
        else if ((p->kind == Kind::Cam || isClutch(*p)) && i < p->steps.size()) p->steps[i] = value;
        else return false;
        return true;
    }, key);
}

void Strip::mousePressEvent(QMouseEvent *ev) {
    const Part *p = canvas_->selectedPart();
    pressed_ = cellAt(ev->position());
    if (!p || pressed_ < 0) return;
    pressAt_ = ev->position();
    moved_ = false;
    canvas_->endGesture();
    startValue_ = p->kind == Kind::Drum ? p->pegs[pressed_] : p->steps[pressed_];
}

void Strip::mouseMoveEvent(QMouseEvent *ev) {
    const Part *p = canvas_->selectedPart();
    if (!p || pressed_ < 0 || !(ev->buttons() & Qt::LeftButton)) return;
    const double dy = pressAt_.y() - ev->position().y();
    if (p->kind == Kind::Cam && p->cam == CamKind::Lean) {               // sideways is what it does, but up for right does as well
        const double dx = ev->position().x() - pressAt_.x(), pull = std::fabs(dx) >= std::fabs(dy) ? dx : dy;
        if (!moved_ && std::fabs(pull) < 4) return;
        moved_ = true;
        set(pressed_, startValue_ + int(std::lround(pull / 7)), QStringLiteral("strip"));
        return;
    }
    if (!moved_ && std::fabs(dy) < 4) return;
    moved_ = true;
    // Drag up for longer or higher. A drum's pegs have few lengths, so they need a longer pull each.
    set(pressed_, startValue_ + int(std::lround(dy / (p->kind == Kind::Drum ? 3.5 : p->kind != Kind::Cam ? 14 : p->cam == CamKind::Lift || p->cam == CamKind::Glide || p->cam == CamKind::Tone ? 5 : 10))), QStringLiteral("strip"));
}

void Strip::mouseReleaseEvent(QMouseEvent *) {
    const Part *p = canvas_->selectedPart();
    if (p && pressed_ >= 0 && !moved_ && p->kind == Kind::Drum) {
        set(pressed_, nextPeg(p->pegs[pressed_]), {});           // the same as clicking the drum
    } else if (p && pressed_ >= 0 && !moved_ && isClutch(*p)) set(pressed_, p->steps[pressed_] ? 0 : 1, {});      // in, out
    pressed_ = -1;
    canvas_->endGesture();
}

void Strip::paintEvent(QPaintEvent *) {
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    const Part *p = canvas_->selectedPart();
    const int n = count();
    if (!p || !n) return;
    const Flow flow = canvas_->flowAt(p->id);
    const double own = ownTurns(*p, flow);
    const int front = int(std::floor((own - std::floor(own)) * n + 1e-9)) % n;
    const QColor colour = stepsOf(*p);
    QFont f = font();
    f.setPixelSize(10);
    g.setFont(f);
    for (int i = 0; i < n; ++i) {
        const QRectF c = cell(i).adjusted(1, 0, -1, 0);
        g.setPen(Qt::NoPen);
        g.setBrush(i == front ? paint::chalk : (i / 4) % 2 ? QColor(255, 255, 255, 34) : QColor(255, 255, 255, 58));
        g.drawRoundedRect(c, 3, 3);
        if (p->kind == Kind::Drum) {
            const double mid = c.center().x(), foot = c.bottom() - 10;
            g.setBrush(QColor(0, 0, 0, 80));
            g.drawEllipse(QPointF(mid, foot), 2.6, 2.6);
            if (const int len = p->pegs[i]) {
                const double tall = len <= kShort ? 6 + 10.0 * len / kShort : len <= kMedium ? 16 + 18.0 * (len - kShort) / 4 : 34 + 22.0 * (len - kMedium) / 4;
                g.setPen(QPen(QColor(0, 0, 0, 150), std::min(8.0, c.width() * 0.5) + 1.4, Qt::SolidLine, Qt::RoundCap));
                g.drawLine(QPointF(mid, foot), QPointF(mid, foot - tall));
                g.setPen(QPen(paint::peg, std::min(8.0, c.width() * 0.5), Qt::SolidLine, Qt::RoundCap));
                g.drawLine(QPointF(mid, foot), QPointF(mid, foot - tall));
            }
        } else {
            const int lo = *std::min_element(p->steps.cbegin(), p->steps.cend()), hi = *std::max_element(p->steps.cbegin(), p->steps.cend());
            const bool lift = p->kind == Kind::Cam && p->cam == CamKind::Lift;
            const int base = lift ? std::min(lo, 0) : 0, top = lift ? std::max({hi, base + p->octave}) : highest(*p);
            const double room = c.height() - 22, tall = 4 + room * (p->steps[i] - base) / std::max(1, top - base);
            g.setPen(Qt::NoPen);
            g.setBrush(colour);
            const bool lean = p->kind == Kind::Cam && p->cam == CamKind::Lean;
            if (lean) leanArrow(g, QPointF(c.center().x(), c.top() + 4 + room / 2), p->steps[i], c.width(), std::min(room, 46.0), 0, colour);
            else if (p->kind == Kind::Cam && (p->cam == CamKind::Glide || p->cam == CamKind::Tone)) {                 // above or below the line that is the note
                const double mid = c.top() + 4 + room / 2, off = room / 2 * p->steps[i] / (isTone(*p) ? 8 : std::max({12, hi, -lo}));
                g.drawRoundedRect(QRectF(QPointF(c.left() + 2, mid - off), QPointF(c.right() - 2, mid)).normalized(), 2, 2);
                g.fillRect(QRectF(c.left(), mid - 0.5, c.width(), isTone(*p) ? 2 : 1), isTone(*p) ? paint::control : i == front ? paint::ink : paint::chalk);
            } else g.drawRoundedRect(QRectF(c.left() + 2, c.bottom() - 16 - tall, c.width() - 4, tall), 2, 2);
            g.setPen(i == front ? paint::ink : paint::chalk);
            g.drawText(QRectF(c.left(), c.bottom() - 14, c.width(), 13), Qt::AlignCenter, isClutch(*p) ? (p->steps[i] ? QStringLiteral("in") : QStringLiteral("out")) : lean && p->steps[i] ? (p->steps[i] < 0 ? QStringLiteral("L%1") : QStringLiteral("R%1")).arg(std::abs(p->steps[i])) : isChance(*p) ? QStringLiteral("%1%").arg(int(std::lround(p->steps[i] * 12.5))) : (isTone(*p) && p->steps[i] > 0 ? QStringLiteral("+") : QString()) + QString::number(p->steps[i]));
        }
    }
    // The front, where the wire is.
    const QRectF c = cell(front);
    g.setPen(QPen(paint::accent, 2));
    g.drawLine(QPointF(c.center().x(), 1), QPointF(c.center().x(), 6));
}

Bench::Bench(Canvas *c) : canvas_(c) {
    setFixedHeight(128);
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, paint::slate);
    pal.setColor(QPalette::WindowText, paint::chalk);
    setPalette(pal);
    row_ = new QHBoxLayout(this);
    row_->setContentsMargins(12, 8, 12, 8);
    row_->setSpacing(14);
    title_ = new QLabel;
    title_->setWordWrap(true);
    title_->setFixedWidth(150);
    title_->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    row_->addWidget(title_);
    strip_ = new Strip(c);
    row_->addWidget(strip_, 1);
    connect(c, &Canvas::selectionChanged, this, &Bench::refresh);
    connect(c, &Canvas::changed, this, &Bench::refresh);
    connect(c, &Canvas::rewritten, this, &Bench::refresh);
    connect(c, &Canvas::frame, strip_, qOverload<>(&QWidget::update));
    refresh();
}

void Bench::take() {
    if (QWidget *code = findChild<QPlainTextEdit *>()) { code->setFocus(Qt::TabFocusReason); return; }
    for (QWidget *w = nextInFocusChain(); w && w != this; w = w->nextInFocusChain())
        if (isAncestorOf(w) && w->isVisible() && w->isEnabled() && (w->focusPolicy() & Qt::TabFocus)) { w->setFocus(Qt::TabFocusReason); return; }
}

void Bench::refresh() {
    const Part *p = canvas_->selectedPart();
    const Sculpture *s = canvas_->selectedSculpture();
    const QString shape = p ? QStringLiteral("%1/%2/%3/%4/%5/").arg(p->id).arg(int(p->kind)).arg(int(p->cam)).arg(int(p->gear)).arg(int(p->way)) + p->sound : s ? QStringLiteral("s%1").arg(s->id) : QString();
    if (shape != shape_ || !fields_) {
        shape_ = shape;
        build();
    }
    for (const auto &f : std::as_const(sync_)) f();
    const bool rim = p && (p->kind == Kind::Drum || p->kind == Kind::Cam || isClutch(*p));
    strip_->setVisible(rim);
    strip_->update();
    if (p) {
        switch (p->kind) {
        case Kind::Drum: title_->setText(QStringLiteral("<b>%1 drum</b><br>Its rim, rolled out. Click a hole to plug a peg in, or drag a peg up and down.").arg(QLatin1String(material(p->sound).name))); break;
        case Kind::Cam: title_->setText(QStringLiteral("<b>%1 cam</b><br>Its steps, rolled out. %2").arg(camName(p->cam), p->cam == CamKind::Climb ? QStringLiteral("Drag a step to choose a storey. 0 is none.") : p->cam == CamKind::Glide ? QStringLiteral("Drag a step to slide in from above or below. Only acid drums glide.") : p->cam == CamKind::Lean ? QStringLiteral("Drag a step left or right. 0 is where the drum stands.") : p->cam == CamKind::Tone ? QStringLiteral("Drag a step up or down. The yellow line is the drum's own setting.") : p->cam == CamKind::Chance ? QStringLiteral("Drag a step up or down: how often notes sound while it is at the wire.") : QStringLiteral("Drag a step up or down."))); break;
        case Kind::Gear:
            if (isClutch(*p)) { title_->setText(QStringLiteral("<b>clutch</b><br>Its steps, rolled out. Click one to put it in or out. Out holds everything above still.")); break; }
            title_->setText(QStringLiteral("<b>%1</b><br>%2.").arg(p->gear == GearKind::Ratio ? QStringLiteral("gear") : gearName(p->gear), describe(*p).section(QStringLiteral(". "), 1))); break;
        case Kind::Yoke: title_->setText(QStringLiteral("<b>yoke</b><br>Drop parts on either cup. What an arm does stays on that arm.")); break;
        case Kind::Gate: title_->setText(p->hears.isEmpty() ? QStringLiteral("<b>gate</b><br>Drag from the ring at its right to a drum, anywhere on the floor, and it will let notes through by what that drum does.")
                                                            : QStringLiteral("<b>gate</b><br>%1. Drag from the ring at its right to another drum to hear that too, or to one it hears to stop.").arg(describe(*p).section(QStringLiteral(". "), 1))); break;
        case Kind::Totem: title_->setText(QStringLiteral("<b>totem</b><br>Code, carved. Sixteen ticks of its clock are one turn of what holds it up. Drag its blocks to move them, and its numbers up or down.")); break;
        case Kind::Landing: title_->setText(QStringLiteral("<b>landing</b><br>Starts a new storey. What stands on it is free of the gears and cams on the storey below. "
                                                           "Alt with the up and down arrows moves the whole storey.")); break;
        case Kind::Cast: title_->setText(QStringLiteral("<b>casting %1</b><br>There %2 of this one. Change anything inside any of them and they all change. What it stands on is its own.")
                                             .arg(mouldName(p->mould), canvas_->document().poured(p->mould) == 1 ? QStringLiteral("is one") : QStringLiteral("are %1").arg(canvas_->document().poured(p->mould)))); break;
        }
        title_->setFixedWidth(rim || p->kind == Kind::Totem ? 150 : 330);
    } else if (s) {
        title_->setFixedWidth(330);
        const QString by = canvas_->driverOf(s->id);
        title_->setText(by.isEmpty() ? QStringLiteral("<b>foot</b><br>Turns once every four beats. Where it stands, left to right, is where the sculpture sounds. "
                                                      "Drag the ring at its left to another foot to belt them together.")
                                     : QStringLiteral("<b>foot</b><br>Turned by a belt from %1 of another sculpture, as if it stood there: time, pitch, loudness and tone all come along the belt.")
                                           .arg(by == QStringLiteral("another foot") ? QStringLiteral("the foot") : by));
    }
    // With nothing selected there is nothing to say, and the floor has the room.
    if (const bool open = p || s; open != open_) {
        open_ = open;
        Q_EMIT opened(open);
    }
}

void Bench::build() {
    sync_.clear();
    if (fields_) {
        row_->removeWidget(fields_);
        fields_->deleteLater();
    }
    fields_ = new QWidget;
    auto *rows = new QVBoxLayout(fields_);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(6);
    rows->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    auto *line = new QHBoxLayout;
    rows->addLayout(line);
    line->setContentsMargins(0, 0, 0, 0);
    line->setSpacing(6);
    line->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    row_->insertWidget(1, fields_);
    const PartId id = canvas_->selected();
    Canvas *c = canvas_;

    const auto text = [&](const QString &t) { auto *l = new QLabel(t); line->addWidget(l); return l; };
    // A whole number of the part, read and written through the two functions.
    const auto number = [&](const QString &name, int lo, int hi, std::function<int(const Part &)> get, std::function<void(Part &, int)> put) {
        auto *box = new QSpinBox;
        box->setRange(lo, hi);
        box->setAccessibleName(name);
        box->setObjectName(name);
        line->addWidget(box);
        connect(box, &QSpinBox::valueChanged, c, [c, id, put, name](int v) {
            c->edit([&](Document &d) {
                Part *p = d.part(id);
                if (!p) return false;
                put(*p, v);
                tidy(*p);
                return true;
            }, name);
        });
        sync_ << [box, c, id, get] {
            if (const Part *p = c->document().part(id)) { const QSignalBlocker b(box); box->setValue(get(*p)); }
        };
        return box;
    };

    auto *const top = line;
    const auto below = [&] {                        // another row
        line = new QHBoxLayout;
        rows->addLayout(line);
        line->setSpacing(6);
        line->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    };
    // Which throws, for whatever goes by chance.
    const auto throwing = [&] {
        text(QStringLiteral("throw"));
        number(QStringLiteral("throw"), 1, limits::seed, [](const Part &q) { return q.seed; }, [](Part &q, int v) { q.seed = v; })->setToolTip(QStringLiteral("Another number is another run of chances. The same number is the same run, every time"));
        text(QStringLiteral("again after"));
        auto *again = number(QStringLiteral("again after"), 0, 64, [](const Part &q) { return q.again; }, [](Part &q, int v) { q.again = v; });
        again->setSpecialValueText(QStringLiteral("never"));
        again->setToolTip(QStringLiteral("After this many turns the same chances come round again, so that what they made becomes a pattern"));
        again->setSuffix(QStringLiteral(" turns"));
    };

    const auto asleep = [&] {
        auto *box = new QCheckBox(QStringLiteral("asleep"));
        box->setObjectName(QStringLiteral("asleep"));
        box->setToolTip(QStringLiteral("Silent until a totem wakes it with (wake). It still turns, and holds up what stands on it"));
        line->addWidget(box);
        connect(box, &QCheckBox::clicked, c, [c, id](bool on) { c->edit([&](Document &d) { Part *q = d.part(id); if (!q || q->asleep == on) return false; q->asleep = on; return true; }); });
        sync_ << [box, c, id] { if (const Part *q = c->shown().part(id)) { const QSignalBlocker b(box); box->setChecked(q->asleep); } };
    };
    if (const Part *p = canvas_->selectedPart()) {
        switch (p->kind) {
        case Kind::Drum: {
            auto *sound = new QComboBox;
            sound->setAccessibleName(QStringLiteral("sound"));
            sound->setObjectName(QStringLiteral("sound"));
            for (const QString &k : c->player() ? c->player()->registry().keys() : QStringList()) sound->addItem(QStringLiteral("%1 · %2").arg(k, QLatin1String(material(k).name)), k);
            line->addWidget(sound);
            connect(sound, &QComboBox::activated, c, [c, id, sound](int i) {
                c->edit([&](Document &d) { Part *q = d.part(id); if (!q) return false;
                    const QString now = sound->itemData(i).toString();
                    if (now != q->sound) q->tone.removeIf([](auto it) { return it.key() != u"level" && it.key() != u"tune"; });       // the others belong to the instrument
                    q->sound = now;
                    return true;
                });
            });
            sync_ << [sound, c, id] { if (const Part *q = c->document().part(id)) { const QSignalBlocker b(sound); sound->setCurrentIndex(sound->findData(q->sound)); } };
            text(QStringLiteral("holes"));
            number(QStringLiteral("holes"), 1, limits::holes, [](const Part &q) { return int(q.pegs.size()); }, [](Part &q, int v) { q.pegs.resize(v); });
            text(QStringLiteral("pitch"));
            number(QStringLiteral("pitch"), -36, 36, [](const Part &q) { return q.pitch; }, [](Part &q, int v) { q.pitch = v; })->setToolTip(QStringLiteral("Semitones from the sound's home note. This is the drum's width"));
            text(QStringLiteral("rings"));
            auto *ring = new QDoubleSpinBox;
            ring->setRange(0.02, 6);
            ring->setSingleStep(0.05);
            ring->setDecimals(2);
            ring->setSuffix(QStringLiteral(" s"));
            ring->setAccessibleName(QStringLiteral("rings"));
            ring->setToolTip(QStringLiteral("How long each note lasts. This is the drum's height"));
            line->addWidget(ring);
            connect(ring, &QDoubleSpinBox::valueChanged, c, [c, id](double v) {
                c->edit([&](Document &d) { Part *q = d.part(id); if (!q) return false; q->ring = v; tidy(*q); return true; }, QStringLiteral("rings"));
            });
            sync_ << [ring, c, id] { if (const Part *q = c->document().part(id)) { const QSignalBlocker b(ring); ring->setValue(q->ring); } };
            asleep();
            // The rest of the instrument, three to a row.
            const InstrumentPtr def = c->player() ? c->player()->registry().find(p->sound) : nullptr;
            if (!def) break;
            auto *grid = new QGridLayout;
            grid->setHorizontalSpacing(6);
            grid->setVerticalSpacing(4);
            rows->addLayout(grid);
            int n = 0;
            for (const Tone &t : tones(*def)) {
                auto *box = new QDoubleSpinBox;
                box->setDecimals(t.decimals);
                box->setRange(t.lo, t.hi);
                box->setSingleStep(t.step);
                box->setSuffix(t.unit);
                box->setAccessibleName(t.name);
                box->setObjectName(t.name);
                box->setToolTip(t.tip);
                grid->addWidget(new QLabel(t.name), n / 3, n % 3 * 2);
                grid->addWidget(box, n / 3, n % 3 * 2 + 1);
                ++n;
                connect(box, &QDoubleSpinBox::valueChanged, c, [c, id, t](double v) {
                    c->edit([&](Document &d) {
                        Part *q = d.part(id);
                        if (!q) return false;
                        if (std::fabs(v - t.def) < 1e-9) q->tone.remove(t.key);          // as it comes: nothing to say about it
                        else q->tone.insert(t.key, v);
                        return true;
                    }, t.key);
                });
                sync_ << [box, c, id, t] { if (const Part *q = c->document().part(id)) { const QSignalBlocker b(box); box->setValue(q->tone.value(t.key, t.def)); } };
            }
            grid->setColumnStretch(6, 1);
            break;
        }
        case Kind::Cam: {
            auto *kind = new QComboBox;
            kind->setAccessibleName(QStringLiteral("shapes"));
            for (CamKind k : {CamKind::Lift, CamKind::Reach, CamKind::Shine, CamKind::Climb, CamKind::Glide, CamKind::Lean, CamKind::Tone, CamKind::Chance}) kind->addItem(camName(k));
            line->addWidget(kind);
            connect(kind, &QComboBox::activated, c, [c, id](int i) {
                c->edit([&](Document &d) { Part *q = d.part(id); if (!q) return false; q->cam = CamKind(i); q->c = 1; tidy(*q); return true; });
            });
            sync_ << [kind, c, id] { if (const Part *q = c->document().part(id)) { const QSignalBlocker b(kind); kind->setCurrentIndex(int(q->cam)); } };
            if (p->cam == CamKind::Tone) {
                auto *control = new QComboBox;
                control->setAccessibleName(QStringLiteral("control"));
                control->setObjectName(QStringLiteral("control"));
                control->setToolTip(QStringLiteral("What it moves, and which sounds have that"));
                if (c->player())
                    for (const auto &[key, sounds] : movable(c->player()->registry()))
                        if (!sounds.isEmpty()) control->addItem(QStringLiteral("%1 · %2").arg(toneName(key), key == u"level" ? QStringLiteral("all") : sounds.join(QStringLiteral(", "))), key);
                if (control->findData(p->control) < 0) control->addItem(toneName(p->control), p->control);
                line->addWidget(control);
                connect(control, &QComboBox::activated, c, [c, id, control](int i) {
                    c->edit([&](Document &d) { Part *q = d.part(id); if (!q) return false; q->control = control->itemData(i).toString(); return true; });
                });
                sync_ << [control, c, id] { if (const Part *q = c->document().part(id)) { const QSignalBlocker b(control); control->setCurrentIndex(control->findData(q->control)); } };
            }
            if (p->cam == CamKind::Climb) {
                auto *open = new QComboBox;
                open->setAccessibleName(QStringLiteral("opens"));
                open->setObjectName(QStringLiteral("opens"));
                open->addItems({QStringLiteral("every storey up to it"), QStringLiteral("only that storey")});
                line->addWidget(open);
                connect(open, &QComboBox::activated, c, [c, id](int i) {
                    c->edit([&](Document &d) { Part *q = d.part(id); if (!q) return false; q->c = i + 1; return true; });
                });
                sync_ << [open, c, id] { if (const Part *q = c->document().part(id)) { const QSignalBlocker b(open); open->setCurrentIndex(q->c - 1); } };
            }
            text(QStringLiteral("steps"));
            number(QStringLiteral("steps"), 1, limits::steps, [](const Part &q) { return int(q.steps.size()); }, [](Part &q, int v) {
                const int last = q.steps.isEmpty() ? 0 : q.steps.last();
                while (q.steps.size() < v) q.steps << last;
                q.steps.resize(v);
            });
            text(QStringLiteral("turns"));
            number(QStringLiteral("turns"), 1, 64, [](const Part &q) { return q.a; }, [](Part &q, int v) { q.a = v; });
            text(QStringLiteral("for every"));
            number(QStringLiteral("for every"), 1, 64, [](const Part &q) { return q.b; }, [](Part &q, int v) { q.b = v; });
            text(QStringLiteral("below"));
            below();
            auto *way = new QComboBox;
            way->setAccessibleName(QStringLiteral("goes round"));
            way->setObjectName(QStringLiteral("way"));
            way->addItems({QStringLiteral("over and over"), QStringLiteral("once, then stays"), QStringLiteral("at random")});
            way->setToolTip(QStringLiteral("How it goes through its steps. Once: it stops on the last for good. At random: it picks each one"));
            line->addWidget(way);
            connect(way, &QComboBox::activated, c, [c, id](int i) {
                c->edit([&](Document &d) { Part *q = d.part(id); if (!q) return false; q->way = Way(i); tidy(*q); return true; });
            });
            sync_ << [way, c, id] { if (const Part *q = c->document().part(id)) { const QSignalBlocker b(way); way->setCurrentIndex(int(q->way)); } };
            if (throws(*p)) throwing();
            if (p->cam == CamKind::Lift) {
                number(QStringLiteral("to the octave"), 1, limits::octave, [](const Part &q) { return q.octave; }, [](Part &q, int v) { q.octave = v; })->setToolTip(QStringLiteral("How many of its steps make an octave. 12 are semitones"));
                text(QStringLiteral("steps to the octave"));
            }
            break;
        }
        case Kind::Gear: {
            const auto a = [&](const QString &n, int lo, int hi) { return number(n, lo, hi, [](const Part &q) { return q.a; }, [](Part &q, int v) { q.a = v; }); };
            const auto b = [&](const QString &n) { return number(n, 1, 64, [](const Part &q) { return q.b; }, [](Part &q, int v) { q.b = v; }); };
            switch (p->gear) {
            case GearKind::Ratio: a(QStringLiteral("turns above"), 1, 64); text(QStringLiteral("turns above for every")); b(QStringLiteral("turns below")); text(QStringLiteral("below")); break;
            case GearKind::Back: break;
            case GearKind::Turn: a(QStringLiteral("parts"), -64, 64); text(QStringLiteral("of")); b(QStringLiteral("of")); text(QStringLiteral("parts of a turn ahead")); break;
            case GearKind::Slip:
                text(QStringLiteral("gains"));
                a(QStringLiteral("gains"), -64, 64);
                text(QStringLiteral("of"));
                b(QStringLiteral("of"));
                text(QStringLiteral("parts of a turn every"));
                number(QStringLiteral("every"), 1, 64, [](const Part &q) { return q.c; }, [](Part &q, int v) { q.c = v; });
                text(QStringLiteral("turns"));
                break;
            case GearKind::Swing: b(QStringLiteral("pairs")); text(QStringLiteral("pairs a turn, the second at")); a(QStringLiteral("lateness"), 50, 80); text(QStringLiteral("in 100")); break;
            case GearKind::Ratchet: a(QStringLiteral("clicks"), 1, 64); text(QStringLiteral("clicks a turn")); break;
            case GearKind::Clutch:
                text(QStringLiteral("steps"));
                number(QStringLiteral("steps"), 1, limits::steps, [](const Part &q) { return int(q.steps.size()); }, [](Part &q, int v) {
                    while (q.steps.size() < v) q.steps << 1;
                    q.steps.resize(v);
                });
                text(QStringLiteral("turns"));
                a(QStringLiteral("turns"), 1, 64);
                text(QStringLiteral("for every"));
                b(QStringLiteral("for every"));
                text(QStringLiteral("below"));
                break;
            case GearKind::Dice: a(QStringLiteral("places"), 1, 64); text(QStringLiteral("places,")); b(QStringLiteral("throws")); text(QStringLiteral("throws a turn")); below(); throwing(); break;
            case GearKind::Once: {
                text(QStringLiteral("waits"));
                a(QStringLiteral("waits"), 0, limits::wait);
                text(QStringLiteral("turns, then goes for"));
                number(QStringLiteral("goes for"), 0, limits::wait, [](const Part &q) { return q.b; }, [](Part &q, int v) { q.b = v; })->setSpecialValueText(QStringLiteral("good"));
                break;
            }
            case GearKind::Strike: a(QStringLiteral("knocks"), 1, 64); text(QStringLiteral("knocks a turn")); break;
            case GearKind::Index: text(QStringLiteral("one click of 1 /")); a(QStringLiteral("clicks"), 1, 64); text(QStringLiteral("for each turn below")); break;
            }
            break;
        }
        case Kind::Gate: {
            auto *opens = new QComboBox;
            opens->setAccessibleName(QStringLiteral("opens"));
            opens->setObjectName(QStringLiteral("gateOpens"));
            opens->addItems({QStringLiteral("when"), QStringLiteral("unless")});
            line->addWidget(opens);
            connect(opens, &QComboBox::activated, c, [c, id](int i) { c->edit([&](Document &d) { Part *q = d.part(id); if (!q) return false; q->unless = i == 1; return true; }); });
            // The drums there are, each to be heard or not. The same as dragging the ring to one.
            auto *hears = new QPushButton;
            hears->setAccessibleName(QStringLiteral("hears"));
            hears->setObjectName(QStringLiteral("hears"));
            auto *menu = new QMenu(hears);
            hears->setMenu(menu);
            line->addWidget(hears);
            connect(menu, &QMenu::aboutToShow, c, [c, id, menu] {
                menu->clear();
                const Part *g = c->document().part(id);
                for (PartId drum : c->drums()) {
                    QAction *one = menu->addAction(c->drumName(drum));
                    one->setCheckable(true);
                    one->setChecked(g && g->hears.contains(drum));
                    QObject::connect(one, &QAction::triggered, c, [c, id, drum] { c->edit([&](Document &d) { return d.hear(id, drum); }); });
                }
            });
            text(QStringLiteral("sounds"));
            below();
            auto *timing = new QComboBox;
            timing->setAccessibleName(QStringLiteral("timing"));
            timing->setObjectName(QStringLiteral("timing"));
            timing->addItems({QStringLiteral("at the same moment"), QStringLiteral("in the last")});
            line->addWidget(timing);
            connect(timing, &QComboBox::activated, c, [c, id](int i) { c->edit([&](Document &d) { Part *q = d.part(id); if (!q) return false; q->a = i ? std::max(1, q->a) : 0; return true; }); });
            const QList<QWidget *> ago = {number(QStringLiteral("parts"), 1, 64, [](const Part &q) { return std::max(1, q.a); }, [](Part &q, int v) { q.a = v; }), text(QStringLiteral("of")),
                                          number(QStringLiteral("of"), 1, 64, [](const Part &q) { return q.b; }, [](Part &q, int v) { q.b = v; }), text(QStringLiteral("parts of a turn"))};
            sync_ << [=] {
                const Part *q = c->document().part(id);
                if (!q) return;
                const QSignalBlocker b(opens), b2(timing);
                opens->setCurrentIndex(q->unless);
                timing->setCurrentIndex(q->a > 0);
                for (QWidget *w : ago) w->setVisible(q->a > 0);
                QStringList names;
                for (PartId drum : q->hears) names << c->drumName(drum);
                hears->setText(names.isEmpty() ? QStringLiteral("choose a drum") : names.join(QStringLiteral(" or ")));
            };
            break;
        }
        case Kind::Totem: {
            // What is written on it. It is carved again as soon as it can be read; until then the totem goes on as it was.
            auto *code = new QPlainTextEdit;
            code->setObjectName(QStringLiteral("code"));
            code->setAccessibleName(QStringLiteral("code"));
            QFont mono(QStringLiteral("Menlo"));
            mono.setStyleHint(QFont::Monospace);
            mono.setPixelSize(11);
            code->setFont(mono);
            code->setLineWrapMode(QPlainTextEdit::NoWrap);
            code->setTabChangesFocus(true);
            code->setFixedSize(400, 110);
            line->addWidget(code);
            auto *side = new QVBoxLayout;
            side->setSpacing(6);
            side->setAlignment(Qt::AlignTop | Qt::AlignLeft);
            line->addLayout(side);
            const auto beside = [&] { line = new QHBoxLayout; line->setSpacing(6); line->setAlignment(Qt::AlignLeft); side->addLayout(line); };
            beside();
            number(QStringLiteral("ticks"), 1, 64, [](const Part &q) { return q.a; }, [](Part &q, int v) { q.a = v; })->setToolTip(QStringLiteral("How many ticks of its clock make one turn of what holds it up. Sixteen is four to the beat"));
            text(QStringLiteral("ticks a turn"));
            asleep();
            text(QStringLiteral("  throw"));
            number(QStringLiteral("throw"), 1, limits::seed, [](const Part &q) { return q.seed; }, [](Part &q, int v) { q.seed = v; })->setToolTip(QStringLiteral("Which run of chances rand gives. The same number is the same run, every time"));
            beside();
            auto *hears = new QPushButton;
            hears->setAccessibleName(QStringLiteral("hears"));
            hears->setObjectName(QStringLiteral("hears"));
            auto *menu = new QMenu(hears);
            hears->setMenu(menu);
            line->addWidget(hears);
            connect(menu, &QMenu::aboutToShow, c, [c, id, menu] {
                menu->clear();
                const Part *g = c->document().part(id);
                for (PartId drum : c->rings(id)) {
                    const int nth = g ? int(g->hears.indexOf(drum)) + 1 : 0;        // as the code counts them
                    QAction *one = menu->addAction(nth ? QStringLiteral("%1  %2").arg(nth).arg(c->drumName(drum)) : c->drumName(drum));
                    one->setCheckable(true);
                    one->setChecked(nth);
                    QObject::connect(one, &QAction::triggered, c, [c, id, drum] { c->edit([&](Document &d) { return d.hear(id, drum); }); });
                }
            });
            beside();
            auto *problem = new QLabel;
            problem->setObjectName(QStringLiteral("problem"));
            problem->setWordWrap(true);
            problem->setFixedWidth(300);
            problem->setAlignment(Qt::AlignTop | Qt::AlignLeft);
            line->addWidget(problem);
            const auto seen = std::make_shared<QString>();          // the code of the part as last known here
            const auto made = std::make_shared<QString>();          // and as it was made, when a totem has rewritten it since
            const auto tell = [c, id, code, problem, seen] {
                const QString written = code->toPlainText();
                const totem::CarvedPtr made = totem::carve(written);
                QString wrong = made->ok() ? (c->player() ? soundProblem(*made, c->player()->registry()) : QString()) : made->error;
                if (made->holes) wrong += QStringLiteral(". Until that is filled, it plays what it had");
                else if (!wrong.isEmpty() && written != *seen) wrong = QStringLiteral("Not carved yet. ") + wrong;
                else if (wrong.isEmpty()) wrong = c->fault(id);
                if (problem->text() != wrong) problem->setText(wrong);
            };
            connect(code, &QPlainTextEdit::textChanged, c, [c, id, code, seen, tell] {
                const QString written = code->toPlainText();
                const totem::CarvedPtr made = totem::carve(written);
                if (made->readable() && (!c->player() || soundProblem(*made, c->player()->registry()).isEmpty())) {
                    *seen = written;
                    c->edit([&](Document &d) { Part *q = d.part(id); return q && q->face() != written && write(*q, written); }, QStringLiteral("code"));
                }
                tell();
            });
            connect(c, &Canvas::frame, problem, tell);
            sync_ << [c, id, code, hears, seen, made, tell] {
                const Part *q = c->shown().part(id), *written = c->document().part(id);
                if (!q || !written) return;
                // Changed from elsewhere: stepped back, a number dragged on the floor, or rewritten by a totem. That last waits while
                // the code is being written here. What is written then has the last word.
                if (q->face() != *seen && (written->face() != *made || !code->hasFocus())) {
                    *seen = q->face();
                    const QSignalBlocker b(code);
                    const int at = code->textCursor().position();
                    code->setPlainText(q->face());
                    QTextCursor cur = code->textCursor();
                    cur.setPosition(std::min(at, int(q->face().size())));
                    code->setTextCursor(cur);
                }
                *made = written->face();
                const totem::CarvedPtr carved = totem::carve(q->face());
                const bool listening = !q->hears.isEmpty() || carved->rings, hold = carved->rings && !carved->listens;
                hears->setVisible(listening);
                QStringList names;
                for (PartId drum : q->hears) names << c->drumName(drum);
                hears->setText(names.isEmpty() ? (hold ? QStringLiteral("choose what it has hold of") : QStringLiteral("choose what it hears")) : (hold ? QStringLiteral("has hold of ") : QStringLiteral("hears ")) + names.join(QStringLiteral(", ")));
                tell();
            };
            break;
        }
        case Kind::Yoke:
        case Kind::Landing: break;
        case Kind::Cast: {
            auto *more = new QPushButton(QStringLiteral("Pour Another")), *melt = new QPushButton(QStringLiteral("Melt"));
            more->setObjectName(QStringLiteral("pour"));
            melt->setObjectName(QStringLiteral("melt"));
            melt->setToolTip(QStringLiteral("Takes the frame off this one, so that it can change by itself"));
            line->addWidget(more);
            line->addWidget(melt);
            connect(more, &QPushButton::clicked, c, &Canvas::duplicateSelected);
            connect(melt, &QPushButton::clicked, c, &Canvas::castSelected);
            break;
        }
        }
    } else if (canvas_->selectedSculpture()) {
        auto *name = new QLineEdit;
        name->setObjectName(QStringLiteral("name"));
        name->setMaxLength(limits::name);
        name->setFixedWidth(150);
        name->setAccessibleName(QStringLiteral("Name"));
        name->setToolTip(QStringLiteral("What is written under its foot. Left empty, it goes by what it plays"));
        line->addWidget(name);
        connect(name, &QLineEdit::textEdited, c, [c, id](const QString &t) {
            c->edit([&](Document &d) { Sculpture *s = d.sculpture(id); if (!s || s->name == t.simplified()) return false; s->name = t.simplified(); return true; }, QStringLiteral("name/%1").arg(id));
        });
        connect(name, &QLineEdit::editingFinished, c, &Canvas::endGesture);
        sync_ << [name, c, id] {
            const Sculpture *s = c->document().sculpture(id);
            if (!s) return;
            if (name->text().simplified() != s->name) name->setText(s->name);
            Sculpture plain = *s;
            plain.name.clear();
            name->setPlaceholderText(Canvas::titleOf(plain));
        };
        auto *brake = new QCheckBox(QStringLiteral("Brake"));
        line->addWidget(brake);
        connect(brake, &QCheckBox::clicked, c, [c] { c->toggleBrake(); });
        auto *all = new QPushButton(QStringLiteral("All Round"));
        all->setObjectName(QStringLiteral("allRound"));
        line->addWidget(all);
        connect(all, &QPushButton::clicked, c, &Canvas::faceSelected);
        sync_ << [all, c, id] {
            bool any = false, flat = false;
            const std::function<void(const Stack &)> look = [&](const Stack &s) { for (const Part &q : s) { if (canRound(q)) { any = true; flat |= !q.round; } look(q.left); look(q.right); } };
            if (const Sculpture *s = c->document().sculpture(id)) look(s->stack);
            all->setText(any && !flat ? QStringLiteral("All Rolled Out") : QStringLiteral("All Round"));
            all->setEnabled(any);
        };
        auto *off = new QPushButton(QStringLiteral("Take Belt Off"));
        off->setObjectName(QStringLiteral("unbelt"));
        line->addWidget(off);
        connect(off, &QPushButton::clicked, c, [c, id] { c->unbelt(id); });
        sync_ << [off, c, id] { const Sculpture *s = c->document().sculpture(id); off->setVisible(s && s->belt); };
        sync_ << [brake, c, id] { if (const Sculpture *s = c->document().sculpture(id)) { const QSignalBlocker b(brake); brake->setChecked(s->braked); } };
    }
    if (const Part *p = canvas_->selectedPart(); p && canRound(*p)) {
        line = top;
        auto *round = new QCheckBox(QStringLiteral("round"));
        round->setObjectName(QStringLiteral("round"));
        round->setToolTip(QStringLiteral("Draws it as a circle turning face on, instead of with its rim rolled out. It sounds the same (R)"));
        line->addWidget(round);
        connect(round, &QCheckBox::clicked, c, &Canvas::faceSelected);
        sync_ << [round, c, id] { if (const Part *q = c->document().part(id)) { const QSignalBlocker b(round); round->setChecked(q->round); } };
    }
    for (QLabel *l : fields_->findChildren<QLabel *>()) l->setAlignment(Qt::AlignVCenter);
}

}
