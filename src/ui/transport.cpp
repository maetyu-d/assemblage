#include "ui/transport.h"
#include "ui/canvas.h"
#include <QLineEdit>
#include <QPainter>
#include <QStyleOptionSpinBox>
#include <cmath>

namespace turnings {

Tempo::Tempo(QWidget *parent) : QSpinBox(parent) {
    setStyleSheet(QStringLiteral(
        "QSpinBox{color:#fff;background:#000;border:1px solid #444;padding:4px 4px 4px 6px;font-size:13px;font-weight:600}QSpinBox:focus{border:1px solid #fff}"
        "QSpinBox::up-button,QSpinBox::down-button{subcontrol-origin:border;width:20px;background:#2a2a2a;border:none;margin:1px}"
        "QSpinBox::up-button{subcontrol-position:top right;margin-bottom:0}QSpinBox::down-button{subcontrol-position:bottom right;margin-top:0}"
        "QSpinBox::up-button:hover,QSpinBox::down-button:hover{background:#555}QSpinBox::up-arrow,QSpinBox::down-arrow{image:none;width:0;height:0}"));
}

QSize Tempo::sizeHint() const {            // the style forgets the arrows, and cuts the words short
    ensurePolished();
    return {fontMetrics().horizontalAdvance(QString::number(maximum()) + suffix()) + 46, QSpinBox::sizeHint().height()};
}

bool Tempo::whole() const { return fontMetrics().horizontalAdvance(lineEdit()->text()) + 4 <= lineEdit()->width(); }

QRect Tempo::arrow(bool up) const {
    QStyleOptionSpinBox o;
    initStyleOption(&o);
    return style()->subControlRect(QStyle::CC_SpinBox, &o, up ? QStyle::SC_SpinBoxUp : QStyle::SC_SpinBoxDown, this);
}

void Tempo::paintEvent(QPaintEvent *e) {
    QSpinBox::paintEvent(e);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    for (const bool up : {true, false}) {
        const QPointF c = QRectF(arrow(up)).center();
        const double way = up ? -1 : 1;
        p.setBrush((up ? value() < maximum() : value() > minimum()) ? QColor(0xee, 0xee, 0xee) : QColor(0x77, 0x77, 0x77));
        p.drawPolygon(QPolygonF{c + QPointF(-3.6, -2 * way), c + QPointF(3.6, -2 * way), c + QPointF(0, 2.2 * way)});
    }
}

static constexpr int kLamp = 9, kApart = 4;

Counter::Counter(Canvas *c, QWidget *parent) : QWidget(parent), canvas_(c) {
    setObjectName(QStringLiteral("counter"));
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    setToolTip(QStringLiteral("Which turn of the floor it is in, and which of the four beats"));
    setAccessibleName(QStringLiteral("Turn and beat"));
    connect(c, &Canvas::frame, this, &Counter::refresh);
}

QFont Counter::face() const {
    QFont f = font();
    f.setPixelSize(13);
    f.setWeight(QFont::DemiBold);
    f.setFeature("tnum", 1);                // figures all of one width, so that the count does not shake
    return f;
}

QSize Counter::sizeHint() const { return {QFontMetrics(face()).horizontalAdvance(QStringLiteral("turn 0000")) + 14 + 4 * kLamp + 3 * kApart + 8, 28}; }

void Counter::refresh() {
    const bool on = canvas_->turning();
    const qint64 beats = on ? std::max<qint64>(0, qint64(std::floor(canvas_->floorTurns() * 4 + 1e-9))) : 0;
    if (on == on_ && beats == beats_) return;
    on_ = on;
    beats_ = beats;
    update();
}

void Counter::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setFont(face());
    p.setPen(on_ ? paint::chalk : QColor(0x99, 0x99, 0x99));
    const int words = p.fontMetrics().horizontalAdvance(QStringLiteral("turn 0000"));
    p.drawText(QRect(4 + 4 * kLamp + 3 * kApart + 10, 0, words, height()), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("turn %1").arg(turn()));
    for (int i = 0; i < 4; ++i)             // the first of the turn in orange, as Run is
        p.fillRect(QRect(4 + i * (kLamp + kApart), (height() - kLamp) / 2, kLamp, kLamp),
                   i + 1 != beat() ? QColor(0x44, 0x44, 0x46) : i == 0 ? QColor(0xff, 0x90, 0x00) : paint::chalk);
}

}
