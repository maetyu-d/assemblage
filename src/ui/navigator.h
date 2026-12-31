// The corner of the floor that moves the view: nearer, further, everything, and a map to drag when not all of it is in sight. As in Totems.
#pragma once
#include <QTransform>
#include <QWidget>
class QToolButton;

namespace turnings {
class Canvas;

class Overview final : public QWidget {
    Q_OBJECT
public:
    Overview(Canvas *, QWidget *parent);
    QTransform map() const;                 // from the floor to this
    bool held() const { return dragging_; }
Q_SIGNALS:
    void letGo();
protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
private:
    void go(QPointF);
    Canvas *canvas_;
    QTransform held_;                       // it does not change its scale in the hand
    QPointF grip_;
    bool dragging_ = false;
};

class Navigator final : public QWidget {
    Q_OBJECT
public:
    Navigator(Canvas *, QWidget *parent);
    void refresh();
    Overview *overview() const { return map_; }
Q_SIGNALS:
    void resized();
private:
    Canvas *canvas_;
    Overview *map_;
    QToolButton *scale_;
};

}
