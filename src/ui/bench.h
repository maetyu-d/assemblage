// The bench under the floor: the selected part's rim rolled out flat, and its numbers.
#pragma once
#include "ui/canvas.h"
#include <QHBoxLayout>
#include <QLabel>

namespace turnings {

// A drum's holes or a cam's steps in a row. The one at the front is marked while it turns.
class Strip final : public QWidget {
    Q_OBJECT
public:
    explicit Strip(Canvas *);
    QRectF cell(int i) const;
    int count() const;
protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
private:
    int cellAt(QPointF) const;
    void set(int cell, int value, const QString &key);
    Canvas *canvas_;
    int pressed_ = -1, startValue_ = 0;
    QPointF pressAt_;
    bool moved_ = false;
};

class Bench final : public QWidget {
    Q_OBJECT
public:
    explicit Bench(Canvas *);
    void refresh();
    Strip *strip() const { return strip_; }
    void take();                                 // the keyboard, to its first field, or the code of a totem
    bool isOpen() const { return open_; }        // while something is selected
Q_SIGNALS:
    void opened(bool);
private:
    void build();
    Canvas *canvas_;
    QLabel *title_;
    QWidget *fields_ = nullptr;
    QHBoxLayout *row_;
    Strip *strip_;
    bool open_ = false;
    QString shape_;                 // what the fields were built for
    QList<std::function<void()>> sync_;
};

}
