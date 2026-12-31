// Two things in the bar along the top: the tempo, and where in the piece it is.
#pragma once
#include <QSpinBox>
#include <QWidget>

namespace turnings {
class Canvas;

// The usual box for a number. Its arrows are drawn here, for a box in colours of its own loses the system's.
class Tempo final : public QSpinBox {
    Q_OBJECT
public:
    explicit Tempo(QWidget *parent = nullptr);
    QRect arrow(bool up) const;
    bool whole() const;                     // there is room for all that it says
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }
protected:
    void paintEvent(QPaintEvent *) override;
};

// The turn it is in, counted from 1, and a lamp for each of the four beats of a turn. Dark while the floor stands still.
class Counter final : public QWidget {
    Q_OBJECT
public:
    explicit Counter(Canvas *, QWidget *parent = nullptr);
    void refresh();                         // is asked at every frame, and draws itself only when the beat has changed
    qint64 turn() const { return beats_ / 4 + 1; }
    int beat() const { return on_ ? int(beats_ % 4) + 1 : 0; }     // 0: it stands still
    QSize sizeHint() const override;
protected:
    void paintEvent(QPaintEvent *) override;
private:
    QFont face() const;
    Canvas *canvas_;
    qint64 beats_ = 0;
    bool on_ = false;
};

}
