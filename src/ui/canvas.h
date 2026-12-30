// The floor the sculptures stand on, and every gesture made there: stacking, plugging, reshaping.
#pragma once
#include "run/player.h"
#include "ui/solid.h"
#include <QPixmap>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QWidget>
#include <QWindow>
#include <functional>
#include <optional>

namespace turnings {

class Canvas final : public QWidget {
    Q_OBJECT
public:
    explicit Canvas(Player *player, QWidget *parent = nullptr);

    const Document &document() const { return doc_; }
    Player *player() const { return player_; }
    void setDocument(Document);                     // a new piece: nothing to step back to
    // Every change goes through here. A run of changes with the same key counts as one step back.
    bool edit(const std::function<bool(Document &)> &change, const QString &key = {});
    void endGesture() { lastKey_.clear(); }
    bool canUndo() const { return !undo_.isEmpty(); }
    bool canRedo() const { return !redo_.isEmpty(); }
    void undo();
    void redo();
    bool modified() const { return !(doc_ == saved_); }
    void setSaved() { saved_ = doc_; }

    PartId selected() const { return selected_; }
    void select(PartId);
    const Part *selectedPart() const { return doc_.part(selected_); }
    const Sculpture *selectedSculpture() const { return doc_.sculpture(selected_); }
    void removeSelected();
    void duplicateSelected();
    void toggleBrake();
    void faceSelected();                            // round, or rolled out again: a part, or all that a foot, a yoke or a casting has
    void castSelected();                            // frames the selected part and what it holds up, or melts the selected casting
    void unbelt(PartId sculpture);                  // its foot goes back to turning with the floor
    QString driverOf(PartId sculpture) const;       // what a belt turns its foot by, in words. Empty when none does
    void shiftSelected(int by);                     // up or down one place. A landing takes its storey along
    void step(int by);                              // to the part above or below

    void fit();
    void zoomBy(double factor);
    void setLabels(bool on) { labels_ = on; update(); }
    void holdAt(std::optional<double> turns) { held_ = turns; update(); }   // for pictures and tests
    double floorTurns() const;
    Flow flowAt(PartId) const;                      // what reaches a part at this moment

    // For tests: where things are on screen.
    QPointF partCentre(PartId) const;
    QPointF holeAt(PartId drum, int hole) const;    // null when it is round the back
    QPointF seatAt(const Where &) const;
    QPointF pulleyAt(PartId) const;                 // where a belt is pulled from: only on what is selected
    QPointF beltAt(PartId sculpture) const;         // a place on the belt that turns it
    QPointF footAt(PartId sculpture) const;
    QPointF earAt(PartId gate) const;               // the ring that is dragged to a drum, there while the gate is selected
    QList<PartId> drums() const;                    // every one there is
    QString drumName(PartId) const;                 // its sound, with a number when there are more of them
    QPointF rackTile(const QString &name) const;
    static constexpr int kRack = 132;

Q_SIGNALS:
    void changed();
    void selectionChanged();
    void said(const QString &);
    void frame();

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void leaveEvent(QEvent *) override;
    bool event(QEvent *) override;

private:
    struct Seen { const Sculpture *s = nullptr; QPointF origin; Standing st; Drive drive; };
    struct Hit {
        enum What { Nothing, Foot, Mark, PartBody, Hole, Width, Height, Tile, Pulley, Belt, Ear } what = Nothing;
        PartId sculpture = 0, part = 0;
        int hole = -1, tile = -1;
    };
    struct Tile { QString name, section; Part proto; bool foot = false; QRectF rect; };
    enum class Grab { None, Pan, Press, Sculpture, Carry, Width, Height, Belt, Ear };
    struct Seat { Where where; QPointF at; };
    struct Anim { QList<qint64> holes; qint64 struck = 0; float strength = 0; };

    void rebuild();
    void publish();
    void commit(Document next, const QString &key);
    QPointF toWorld(QPointF screen) const { return (screen - pan_) / zoom_; }
    QPointF toScreen(QPointF world) const { return world * zoom_ + pan_; }
    Hit hitTest(QPointF screen) const;
    const Placed *placed(PartId, QPointF *origin = nullptr) const;
    void beginCarry(QMouseEvent *);
    void aim(QPointF world);
    void drop();
    void cancel();
    void hover(QPointF screen);
    void takeCues(qint64 now);
    void drawSculpture(QPainter &, const Seen &, qint64 now);
    // Belts.
    const Seen *seen(PartId sculpture) const;
    std::optional<QPointF> pulley() const;          // the handle of what is selected, on the floor
    std::optional<Wheel> driving(PartId) const;     // a part or a foot as the wheel a belt leaves
    static Wheel driven(const Seen &);
    void aimBelt(QPointF screen);
    void dropBelt();
    bool heeded(const Part &tone) const;            // a drum that the cam reaches has the control
    void drawBelts(QPainter &);
    void drawBeltInHand(QPainter &);
    // Gates.
    std::optional<QPointF> ear() const;
    void aimEar(QPointF screen);
    bool openNow(const Part &gate);
    QString gateText(const Part &gate) const;
    void drawEars(QPainter &, qint64 now);
    void drawEarInHand(QPainter &);
    void drawRack(QPainter &);
    void drawCarried(QPainter &);
    QString nameOf(const Part &) const;
    QString nameAt(const StackRef &, int index) const;

    Player *player_;
    Document doc_, saved_;
    QList<Document> undo_, redo_;
    QString lastKey_;
    PartId selected_ = 0;
    QList<Seen> seen_;
    QList<Tile> tiles_;
    double zoom_ = 1;
    QPointF pan_{400, 520};
    bool labels_ = true, fitted_ = false;
    std::optional<double> held_;
    // Drawing keeps step with the display: each refresh asks for the next while anything moves.
    bool moving() const;
    void askForFrame();
    void frameNow();
    bool eventFilter(QObject *, QEvent *) override;
    QTimer timer_;                                  // starts it off, and carries on if the display stops asking
    QPointer<QWindow> screenWindow_;
    bool asked_ = false, drawing_ = false;
    qint64 lastFrame_ = 0, drawAt_ = 0;             // when the last was, and the moment being drawn, spaced as evenly as the display
    QPixmap rack_;                                  // the rack as it was last drawn
    QString rackKey_;
    QList<Cue> pending_;
    QHash<PartId, Anim> anims_;
    Ears heard_;                                    // when each drum last sounded, in turns of the floor
    Document heldFor_;
    double heardTo_ = -1;

    // The gesture in hand.
    Grab grab_ = Grab::None;
    Hit pressed_, hover_;
    QPointF pressAt_, lastAt_, grabOffset_, carryAt_, startPos_;
    double startValue_ = 0;
    Qt::KeyboardModifiers pressMods_;
    bool moved_ = false, alone_ = false, copy_ = false, fromRack_ = false, newFoot_ = false, toRack_ = false;
    Sculpture carried_;                              // what is in the hand, as loose parts
    QSet<PartId> ghosts_;
    std::optional<Seat> target_;
    PartId beltFrom_ = 0, beltOf_ = 0, beltTo_ = 0;   // a belt in the hand: what drives it, the foot it was on, the foot it would go on
    PartId earTo_ = 0;
    QList<Seat> seats_;
};

}
