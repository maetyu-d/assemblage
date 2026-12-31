#include "ui/chooser.h"
#include <QKeyEvent>
#include <QLineEdit>
#include <QAbstractScrollArea>
#include <QMouseEvent>
#include <QScrollBar>
#include <QPainter>
#include <QVBoxLayout>
#include <algorithm>

namespace turnings {

// Each choice on a line: its colour, its name, and what it does in fainter words after it. Drawn here and not with a list from Qt, whose rows
// have brought the program down when it was cleared while a screen reader had hold of them. The box above says which one is chosen instead.
class ChoiceRows final : public QAbstractScrollArea {
public:
    std::function<void()> picked;
    explicit ChoiceRows(QWidget *parent) : QAbstractScrollArea(parent) {
        setFocusPolicy(Qt::NoFocus);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        viewport()->setBackgroundRole(QPalette::Base);
    }
    int current() const { return current_; }
    void show(QList<Choice> rows) { rows_ = std::move(rows); current_ = rows_.isEmpty() ? -1 : 0; fitBar(); verticalScrollBar()->setValue(0); viewport()->update(); }
    void step(int by) {
        if (rows_.isEmpty()) return;
        current_ = std::clamp(current_ + by, 0, int(rows_.size()) - 1);
        QScrollBar *bar = verticalScrollBar();
        bar->setValue(std::clamp(bar->value(), (current_ + 1) * tall() - viewport()->height(), current_ * tall()));
        viewport()->update();
    }
protected:
    void resizeEvent(QResizeEvent *) override { fitBar(); }
    void mousePressEvent(QMouseEvent *ev) override {
        const int row = (int(ev->position().y()) + verticalScrollBar()->value()) / tall();
        if (ev->button() != Qt::LeftButton || row < 0 || row >= rows_.size()) return;
        current_ = row;
        viewport()->update();
    }
    void mouseReleaseEvent(QMouseEvent *ev) override {
        const int row = (int(ev->position().y()) + verticalScrollBar()->value()) / tall();
        if (ev->button() == Qt::LeftButton && row == current_ && row < rows_.size() && viewport()->rect().contains(ev->position().toPoint()) && picked) picked();
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(viewport());
        const QPalette &pal = palette();
        const int h = tall(), wide = viewport()->width();
        if (rows_.isEmpty()) { p.setPen(pal.color(QPalette::PlaceholderText)); p.drawText(QRect(6, 0, wide - 12, h), Qt::AlignVCenter, QStringLiteral("Nothing called that fits here")); }
        for (int i = verticalScrollBar()->value() / h; i < rows_.size(); ++i) {
            const QRect r(0, i * h - verticalScrollBar()->value(), wide, h);
            if (r.top() > viewport()->height()) break;
            const bool on = i == current_;
            if (on) p.fillRect(r, pal.highlight());
            p.fillRect(QRect(6, r.center().y() - 5, 12, 12), rows_[i].colour);
            const int left = 27, from = left + std::max(84, fontMetrics().horizontalAdvance(rows_[i].label) + 12);
            QColor ink = pal.color(on ? QPalette::HighlightedText : QPalette::Text);
            p.setPen(ink);
            p.drawText(QRect(left, r.top(), wide - left, h), Qt::AlignVCenter, rows_[i].label);
            ink.setAlphaF(on ? 0.85f : 0.6f);
            p.setPen(ink);
            p.drawText(QRect(from, r.top(), wide - from - 6, h), Qt::AlignVCenter, fontMetrics().elidedText(rows_[i].detail, Qt::ElideRight, wide - from - 6));
        }
    }
private:
    int tall() const { return fontMetrics().height() + 6; }
    void fitBar() {
        verticalScrollBar()->setRange(0, std::max(0, int(rows_.size()) * tall() - viewport()->height()));
        verticalScrollBar()->setPageStep(viewport()->height());
        verticalScrollBar()->setSingleStep(tall());
    }
    QList<Choice> rows_;
    int current_ = -1;
};

Chooser::Chooser(QWidget *parent) : QFrame(parent), edit_(new QLineEdit), list_(new ChoiceRows(this)) {
    setObjectName(QStringLiteral("chooser"));
    setFrameShape(QFrame::Box);
    setAutoFillBackground(true);
    hide();
    setFixedSize(380, 320);
    auto *all = new QVBoxLayout(this);
    all->setContentsMargins(8, 8, 8, 8);
    all->setSpacing(6);
    all->addWidget(edit_);
    all->addWidget(list_);
    edit_->setAccessibleName(QStringLiteral("Find a block"));
    edit_->installEventFilter(this);
    connect(edit_, &QLineEdit::textChanged, this, &Chooser::refill);
    list_->picked = [this] { accept(); };
}

void Chooser::open(QPoint at, const QString &title, QList<Choice> choices, std::function<Typed(const QString &)> typed, std::function<void(const QString &)> done) {
    all_ = std::move(choices);
    typed_ = std::move(typed);
    done_ = std::move(done);
    edit_->clear();
    edit_->setPlaceholderText(title);
    refill();
    const QPoint in = parentWidget()->mapFromGlobal(at);
    move(std::clamp(in.x(), 0, std::max(0, parentWidget()->width() - width())), std::clamp(in.y(), 0, std::max(0, parentWidget()->height() - height())));
    if (QWidget *now = window()->focusWidget(); now && !isAncestorOf(now)) before_ = now;
    show();
    raise();
    edit_->setFocus(Qt::PopupFocusReason);
}

void Chooser::shut() {
    if (before_ && edit_->hasFocus()) before_->setFocus();
    hide();
}

void Chooser::refill() {
    const QString q = edit_->text().trimmed();
    shown_.clear();
    for (const Choice &c : all_) if (q.isEmpty() || c.label.contains(q, Qt::CaseInsensitive)) shown_ << c;
    std::stable_sort(shown_.begin(), shown_.end(), [&](const Choice &a, const Choice &b) { return a.label.startsWith(q, Qt::CaseInsensitive) > b.label.startsWith(q, Qt::CaseInsensitive); });
    const Typed typed = q.isEmpty() || !typed_ || std::any_of(shown_.cbegin(), shown_.cend(), [&](const Choice &c) { return c.text == q; }) ? No : typed_(q);
    if (typed == Sure) shown_.prepend({q, QStringLiteral("As written"), q, QColor(214, 36, 36)});
    if (!q.isEmpty()) for (const Choice &c : all_) if (!c.label.contains(q, Qt::CaseInsensitive) && c.detail.contains(q, Qt::CaseInsensitive)) shown_ << c;
    if (typed == Perhaps) shown_ << Choice{q, QStringLiteral("As written. Nothing here is called that yet"), q, QColor(104, 40, 184)};
    list_->show(shown_);
    speak();
}

void Chooser::speak() {
    const int row = list_->current();
    edit_->setAccessibleDescription(row < 0 ? QStringLiteral("Nothing called that fits here") : shown_[row].label + QStringLiteral(". ") + shown_[row].detail);
}

void Chooser::accept() {
    const int row = list_->current();
    if (row < 0 || row >= shown_.size()) return;
    const QString text = shown_[row].text;
    const auto done = done_;
    shut();
    if (done) done(text);
}

void Chooser::setQuery(const QString &q) { edit_->setText(q); }
QStringList Chooser::labels() const { QStringList out; for (const Choice &c : shown_) out << c.label; return out; }

bool Chooser::eventFilter(QObject *o, QEvent *ev) {
    if (o == edit_ && ev->type() == QEvent::KeyPress) {
        const int k = static_cast<QKeyEvent *>(ev)->key(), n = int(shown_.size());
        if (k == Qt::Key_Return || k == Qt::Key_Enter) { accept(); return true; }
        if (k == Qt::Key_Escape) { shut(); return true; }
        if ((k == Qt::Key_Down || k == Qt::Key_Up) && n) { list_->step(k == Qt::Key_Down ? 1 : -1); speak(); return true; }
    }
    // Something else was clicked. Going to another program and back leaves it open.
    if (o == edit_ && ev->type() == QEvent::FocusOut && static_cast<QFocusEvent *>(ev)->reason() != Qt::ActiveWindowFocusReason && static_cast<QFocusEvent *>(ev)->reason() != Qt::PopupFocusReason) hide();
    return QFrame::eventFilter(o, ev);
}

}
