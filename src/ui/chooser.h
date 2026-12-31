// What can go in a place on a totem: a list to pick from, or to type into. It lies on the window it belongs to and is no window of its own, so that
// what is typed is plainly for it, and it goes when something else is clicked.
#pragma once
#include <QColor>
#include <QFrame>
#include <QPointer>
#include <functional>
class QLineEdit;

namespace turnings {

class ChoiceRows;

struct Choice { QString label, detail, text; QColor colour; };

class Chooser final : public QFrame {
    Q_OBJECT
public:
    explicit Chooser(QWidget *parent);
    // typed: whether what has been written can go there though it is not on the list. Sure comes first in the list, and Perhaps, a name that nothing has yet, last.
    enum Typed { No, Perhaps, Sure };
    void open(QPoint at, const QString &title, QList<Choice> choices, std::function<Typed(const QString &)> typed, std::function<void(const QString &)> done);
    void setQuery(const QString &);
    void accept();
    QStringList labels() const;
protected:
    bool eventFilter(QObject *, QEvent *) override;
private:
    void refill();
    void shut();
    void speak();
    QPointer<QWidget> before_;                      // what had the keyboard
    QLineEdit *edit_;
    ChoiceRows *list_;
    QList<Choice> all_, shown_;
    std::function<Typed(const QString &)> typed_;
    std::function<void(const QString &)> done_;
};

}
