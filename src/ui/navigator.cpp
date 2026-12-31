#include "ui/navigator.h"
#include "ui/canvas.h"
#include <QMouseEvent>
#include <QPainter>
#include <QToolButton>
#include <QVBoxLayout>

namespace turnings {

Overview::Overview(Canvas *c, QWidget *parent) : QWidget(parent), canvas_(c) {
    setFixedSize(190, 110);
    setCursor(Qt::OpenHandCursor);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setToolTip(QStringLiteral("Drag to move around"));
    setAccessibleName(QStringLiteral("Map of the floor"));
    connect(c, &Canvas::frame, this, qOverload<>(&QWidget::update));
}

QTransform Overview::map() const {
    if (dragging_) return held_;
    const QRectF all = canvas_->extent() | canvas_->inView();
    const double k = std::min((width() - 8) / all.width(), (height() - 8) / all.height());
    return QTransform(k, 0, 0, k, width() / 2.0 - all.center().x() * k, height() / 2.0 - all.center().y() * k);
}

void Overview::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), paint::slate);
    const QTransform t = map();
    for (const Ground &g : canvas_->ground()) {              // a skyline, on the same ground
        const double x = std::max(0.0, t.m11() * g.from + t.dx()), right = std::min(double(width()), t.m11() * g.to + t.dx()), y = std::max(0.0, t.m22() * g.y + t.dy());
        if (right > x && y < height()) p.fillRect(QRectF(x, y, right - x, height() - y), QColor(62, 46, 33));
    }
    for (const Canvas::Block &b : canvas_->skyline()) {
        QRectF r = t.mapRect(b.box);
        r.setWidth(std::max(2.0, r.width()));
        r.setHeight(std::max(2.0, r.height()));
        p.fillRect(r, mixed(b.colour, paint::chalk, b.lit));
    }
    p.setPen(QColor(0x66, 0x66, 0x66));
    p.drawRect(rect().adjusted(0, 0, -1, -1));
    p.setPen(QPen(Qt::white, 1.5));
    p.drawRect(t.mapRect(canvas_->inView()).intersected(QRectF(rect()).adjusted(1, 1, -2, -2)));
}

void Overview::go(QPointF at) { canvas_->centreOn(held_.inverted().map(at - grip_)); }

void Overview::mousePressEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton) return;
    held_ = map();
    dragging_ = true;
    const QRectF v = held_.mapRect(canvas_->inView());
    grip_ = v.contains(e->position()) ? e->position() - v.center() : QPointF();       // take hold of the frame, or bring it here
    setCursor(Qt::ClosedHandCursor);
    go(e->position());
}
void Overview::mouseMoveEvent(QMouseEvent *e) { if (dragging_) go(e->position()); }
void Overview::mouseReleaseEvent(QMouseEvent *) {
    dragging_ = false;
    setCursor(Qt::OpenHandCursor);
    update();
    Q_EMIT letGo();
}

Navigator::Navigator(Canvas *c, QWidget *parent) : QWidget(parent), canvas_(c), map_(new Overview(c, this)) {
    setCursor(Qt::ArrowCursor);
    setStyleSheet(QStringLiteral("QToolButton{color:#fff;background:#2a2a2a;border:none;font-size:13px;font-weight:600;padding:0 9px;min-height:26px}QToolButton:hover{background:#fff;color:#000}"));
    auto *column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(4);
    column->setSizeConstraint(QLayout::SetFixedSize);
    column->addWidget(map_, 0, Qt::AlignRight);
    auto *row = new QHBoxLayout;
    row->setSpacing(2);
    row->addStretch(1);
    const auto button = [&](const char *name, const QString &text, const QString &tip, auto act) {
        auto *b = new QToolButton(this);
        b->setObjectName(QString::fromLatin1(name));
        b->setText(text);
        b->setToolTip(tip);
        b->setAccessibleName(tip);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QToolButton::clicked, c, act);
        row->addWidget(b);
        return b;
    };
    button("zoomout", QStringLiteral("−"), QStringLiteral("Zoom out"), [c] { c->zoomBy(0.8); });
    scale_ = button("scale", QStringLiteral("100%"), QStringLiteral("Zoom to 100%"), [c] { c->zoomBy(1 / c->zoom()); });
    scale_->setMinimumWidth(56);
    button("zoomin", QStringLiteral("+"), QStringLiteral("Zoom in"), [c] { c->zoomBy(1.25); });
    button("fit", QStringLiteral("Fit"), QStringLiteral("Everything in sight"), [c] { c->fit(); });
    column->addLayout(row);
    connect(c, &Canvas::viewChanged, this, &Navigator::refresh);
    connect(c, &Canvas::changed, this, &Navigator::refresh);
    connect(map_, &Overview::letGo, this, &Navigator::refresh);
}

void Navigator::refresh() {
    // Runs on every pan, zoom and edit, so it touches only what has changed.
    if (map_->isVisibleTo(this)) map_->update();
    if (const QString s = QStringLiteral("%1%").arg(qRound(canvas_->zoom() * 100)); s != scale_->text()) scale_->setText(s);
    const QRectF all = canvas_->extent().adjusted(19, 29, -19, -29);          // less the bare edge that it has all round
    const bool want = map_->held() || (!all.isEmpty() && !canvas_->inView().adjusted(-1, -1, 1, 1).contains(all));
    if (want == map_->isVisibleTo(this)) return;
    map_->setVisible(want);
    adjustSize();
    Q_EMIT resized();
}

}
