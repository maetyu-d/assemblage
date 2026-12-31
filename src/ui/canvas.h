// The floor the sculptures stand on, and every gesture made there: stacking, plugging, reshaping.
#pragma once
#include "core/blocks.h"
#include "run/player.h"
#include "ui/chooser.h"
#include "ui/scene.h"
#include "ui/solid.h"
#include <QPixmap>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QWidget>
#include <QWindow>
#include <functional>
#include <optional>
class QLineEdit;
class QMenu;

namespace turnings {

class Canvas final : public QWidget {
    Q_OBJECT
public:
    explicit Canvas(Player *player, QWidget *parent = nullptr);

    const Document &document() const { return doc_; }
    const Document &shown() const { return shown_; }         // as the totems have made it by now. As it was made, when the floor is still
    Player *player() const { return player_; }
    bool rewriting() const { return rewriting_; }            // it has a totem that rewrites
    bool holding() const { return holding_; }
    void holdRewriting(bool);                                // while this is on they change nothing
    bool canKeep() const;
    void keep();                                             // writes what the totems have made of it into the piece. One step back undoes it
    const Became &became() const { return became_; }
    void setDocument(Document);                     // a new piece: nothing to step back to
    // Every change goes through here. A run of changes with the same key counts as one step back.
    bool edit(const std::function<bool(Document &)> &change, const QString &key = {});
    void endGesture() { lastKey_.clear(); }
    bool canUndo() const { return !undo_.isEmpty(); }
    bool canRedo() const { return !redo_.isEmpty(); }
    void undo();
    void redo();
    bool modified() const { return unsaved_ || !(doc_ == saved_); }
    void setSaved(bool yes = true) { saved_ = doc_; unsaved_ = !yes; }     // or not, for one that was got back and is in no file

    PartId selected() const { return selected_; }
    void select(PartId);
    const Part *selectedPart() const { return shown_.part(selected_); }        // as it is now, whatever a totem has made of it
    const Sculpture *selectedSculpture() const { return doc_.sculpture(selected_); }
    void removeSelected();
    void duplicateSelected();
    void toggleBrake();
    void faceSelected();                            // round, or rolled out again: a part, or all that a foot, a yoke or a casting has. Everything, with nothing selected
    void castSelected();                            // frames the selected part and what it holds up, or melts the selected casting
    void unbelt(PartId sculpture);                  // its foot goes back to turning with the floor
    QString driverOf(PartId sculpture) const;       // what a belt turns its foot by, in words. Empty when none does
    void shiftSelected(int by);                     // up or down one place. A landing takes its storey along
    // A block of the selected totem can be selected too. This is in keys.cpp.
    void selectBlock(PartId totem, int node);
    int blockNode() const;                          // which it is, or -1
    QString selectedBlock() const;                  // as it is written
    void step(int dx, int dy);                      // up and down through everything as it is read, left to what it is in, right to what is in it
    void cycle(int by);                             // to the next totem
    void editSelected();                            // changes it where it is, or on the bench
    bool nudge(int by);                             // a number, up or down. False when it is no block that is selected
    bool editing() const { return editing_.from; }

    // The view. What is below here is in view.cpp.
    void fit();
    void zoomBy(double factor);
    void frameSelected();                           // near enough to read it. With nothing selected, everything
    void centreOn(QPointF world);
    double zoom() const { return zoom_; }
    QRectF extent() const;                          // all that there is on the floor
    QRectF inView() const;                          // as much of the floor as is in sight
    void setCovered(int px);                        // so much of the foot of it is under the bench
    int covered() const { return covered_; }
    void setLabels(bool on) { labels_ = on; update(); }
    void setNames(bool on) { names_ = on; update(); }
    bool wordsShown() const;                        // whether it is near enough for the words beside the parts
    int wordsDrawn() const { return wordsDrawn_; }  // for tests: how many were, the last time
    static QString titleOf(const Sculpture &);      // the name it was given, or else what it plays
    QRectF titleAt(PartId sculpture) const { return titles_.value(sculpture); }
    struct Block { QRectF box; QColor colour; float lit = 0; };
    QList<Block> skyline() const;                   // everything as plain blocks, for the map
    void holdAt(std::optional<double> turns) { held_ = turns; heardTo_ = -1; if (!turns) { became_ = {}; reshow(); } update(); Q_EMIT frame(); }   // for pictures and tests
    double floorTurns() const;
    bool turning() const { return held_ || (player_ && player_->running()); }      // or held at a moment of its turning
    void setGallery(bool on) { scene_.setGallery(on); update(); }         // the white gallery behind, or the sky and the land
    QPointF onScreen(QPointF floor) const { return toScreen(floor); }
    Scene &scene() { return scene_; }               // the sky and the hour of it
    std::vector<Ground> ground() const;             // the land under the feet, on the floor
    std::vector<Shade> shades() const;              // what throws a shadow: all that stands on a foot
    Flow flowAt(PartId) const;                      // what reaches a part at this moment

    // For tests: where things are on screen.
    QPointF partCentre(PartId) const;
    QPointF holeAt(PartId drum, int hole) const;    // null when it is round the back
    QPointF seatAt(const Where &) const;
    QPointF pulleyAt(PartId) const;                 // where a belt is pulled from: only on what is selected
    QPointF beltAt(PartId sculpture) const;         // a place on the belt that turns it
    QPointF footAt(PartId sculpture) const;
    QPointF earAt(PartId gate) const;               // the ring that is dragged to a drum, there while the gate or totem is selected
    QPointF numberAt(PartId totem, int nth) const;  // the nth number carved on it
    QPointF blockAt(PartId totem, const QString &text, int nth = 0) const;     // where the nth block that reads like this is taken hold of
    QPointF slotAt(PartId totem, const totem::Slot &) const;
    Chooser *chooser() const { return chooser_; }
    void addBlock();                                // at the bottom of the selected totem, from a list
    // What can be done, in one list. What is below here is in actions.cpp.
    struct Action { QString id, text, key; bool on = true; std::function<void()> run; };        // with no id, a line between two groups
    QList<Action> actions(std::optional<QPointF> pointer = {});     // with what is selected. With nothing selected, at this place on the floor
    bool trigger(const QString &id);
    void newTotemHere();                            // in the middle of what is in sight, from a list
    void newPartHere();
    void pickUp(PartId);                            // into the hand without a button held: the next click puts it down
    bool pickedUp() const { return pickup_; }
    void setDown(PartId);                           // on the floor, with all that it holds up
    void levelGround();
    void setBare(bool on) { bare_ = on; update(); Q_EMIT viewChanged(); }      // without the rack
    bool bare() const { return bare_; }
    int rack() const { return bare_ ? 0 : folded_ ? kStrip : kRack; }
    void setFolded(bool);                           // the rack is only a strip down the side
    bool folded() const { return folded_; }
    QRectF foldAt() const { return folded_ ? QRectF(0, 0, kStrip, height()) : QRectF(kRack - 30, 0, 30, 20); }       // where a click folds it, or brings it back
    QString fault(PartId totem) const;              // what is wrong with it at this moment, if anything
    QList<PartId> drums() const;                    // every one there is
    QList<PartId> rings(PartId from) const;         // all that its ring can be dragged to
    QRectF placeAt(const Place &) const;            // on the floor, not on the screen
    QString drumName(PartId) const;                 // its sound, with a number when there are more of them
    QPointF rackTile(const QString &name) const;
    static constexpr int kRack = 132, kStrip = 22;

Q_SIGNALS:
    void changed();
    void rewritten();                               // by a totem, not by hand
    void selectionChanged();
    void said(const QString &);
    void frame();
    void viewChanged();
    void runAsked();
    void controlsAsked();
    void rackAsked();
    void benchAsked();
    void backgroundAsked();
    void blockChanged();

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override { refit(); }
    void refit();
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void leaveEvent(QEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    bool event(QEvent *) override;

private:
    struct Seen { const Sculpture *s = nullptr; QPointF origin; Standing st; Drive drive; };
    struct Hit {
        enum What { Nothing, Foot, Mark, PartBody, Hole, Width, Height, Tile, Pulley, Belt, Ear, Number, Block, Empty, Fold } what = Nothing;
        PartId sculpture = 0, part = 0;
        int hole = -1, tile = -1;
    };
    struct Tile { QString name, section; Part proto; bool foot = false; QRectF rect; QString said = {}; };
    enum class Grab { None, Pan, Press, Sculpture, Carry, Width, Height, Belt, Ear, Number, Block };
    struct Seat { Where where; QPointF at; };
    struct Anim { QList<qint64> holes; qint64 struck = 0; float strength = 0; };

    void rebuild();
    void publish(bool afresh = false);
    void reshow();
    void takeTurned(qint64 now);
    void forget(PartId);
    Document kept(const Became &) const;
    bool touches(const Document &) const;
    void drawRewriting(QPainter &);
    void commit(Document next, const QString &key);
    QPointF toWorld(QPointF screen) const { return (screen - pan_) / zoom_; }
    QPointF toScreen(QPointF world) const { return world * zoom_ + pan_; }
    Hit hitTest(QPointF screen) const;
    const Placed *placed(PartId, QPointF *origin = nullptr) const;
    void beginCarry(Qt::KeyboardModifiers);
    void aim(QPointF world);
    void drop();
    void cancel();
    void hover(QPointF screen);
    void takeCues(qint64 now);
    void drawSculpture(QPainter &, const Seen &, qint64 now);
    void passTime(qint64 now);
    // Belts.
    const Seen *seen(PartId sculpture) const;
    std::optional<QPointF> pulley() const;          // the handle of what is selected, on the floor
    std::optional<Wheel> driving(PartId) const;     // a part or a foot as the wheel a belt leaves
    static Wheel driven(const Seen &);
    void aimBelt(QPointF screen);
    void dropBelt();
    bool heeded(const Part &tone) const;            // a drum that the cam reaches has the control
    void drawBelts(QPainter &, qint64 now);
    struct Run { PartId sculpture = 0, driver = 0; QPolygonF line; double turns = 0; };       // a belt: from what drives it, down, along under the land, and up
    QList<Run> runs() const;
    double rootsUnder() const;
    PartId beltUnder(QPointF world, double near) const;
    void drawBeltInHand(QPainter &);
    // Gates.
    std::optional<QPointF> ear() const;
    void aimEar(QPointF screen);
    bool openNow(const Part &gate);
    void listenHeld();                              // a moment held still is played up to, silently, to know what was heard
    QString hearsText(const Part &totem) const;
    QString gateText(const Part &gate) const;
    void drawEars(QPainter &, qint64 now);
    void drawEarInHand(QPainter &);
    void drawRack(QPainter &);
    // The blocks of a totem: see blocks.cpp.
    struct Hold { PartId from = 0; QList<int> path; QString text; totem::Tag tag = totem::Tag::Form; bool copy = false; };
    struct Goal { PartId part = 0; totem::Spot spot; QString next, back, left; bool fills = false, swap = false; };     // the two totems afterwards, and what is left over
    struct Fits { bool known = false; QString code, source; QList<Goal> goals; QList<totem::Spot> untried; };
    QString faceOf(PartId) const;
    bool readable(const QString &was, const QString &next) const;
    QStringList strangers(PartId, const QString &was, const QString &next) const;
    void beginBlock(PartId from, int node, bool copy);
    std::optional<Goal> judge(PartId, const Fits &, const totem::Spot &) const;
    const QList<Goal> &goalsOn(PartId, std::optional<QPointF> near);
    PartId totemUnder(QPointF world, QPointF *local) const;
    void aimBlock(QPointF screen);
    bool apply(const Goal &);
    void dropBlock();
    QPointF inHand() const;
    PartId lay(Document &, const QString &text, int ticks, QPointF at) const;
    QList<Choice> choicesAt(PartId, const totem::Slot &, bool around) const;
    void choose(PartId, const totem::Slot &, bool around, QPointF screen);
    void drawBlocks(QPainter &);
    void drawCarried(QPainter &);
    static QString tidied(const QString &code);
    static void clear(Document &, PartId);          // a loose totem with nothing left on it
    void blockMenu(QMenu *, int node, QPointF at);  // of a block of the selected totem, or of the totem
    void layBlock(PartId, int node);
    void throwBlock(PartId, int node);
    // Selecting blocks, and the keys: see keys.cpp.
    struct Stop { PartId id = 0; QList<int> path; bool operator==(const Stop &) const = default; };        // a part, a foot, or a block on a totem
    QList<Stop> stops() const;
    std::optional<Stop> outOf(const Stop &) const;
    void go(const Stop &);
    void show(const Stop &);
    void selectPlaced(PartId, const QList<int> &path);
    QRectF blockRect(PartId, int node) const;       // on the floor. The whole totem for 0
    QPointF besideBlock(PartId, int node) const;
    void editBlock(PartId, int node);
    void openEditor(PartId, int node);
    void placeEditor();
    void closeEditor();
    bool commitEditor();
    bool editorKey(QEvent *);
    QString retype(PartId, int node, const QString &text);
    QString rename(PartId, int node, const QString &name);
    int wholeOf(int node) const;
    bool blockAct(const QString &name);
    bool dropOn(const Stop &, int way, QString *why);
    void aimKeys();
    void tryWays(int from, int by);
    void stepHeld(int dx, int dy);
    void putHeld();
    QList<int> block_;                              // where on the selected totem it is
    Stop keyTo_;                                    // where the block in the hand would go, while it is the keys that say
    int keyWay_ = 0;
    bool keyed_ = false, keyFits_ = false;
    std::optional<QPair<double, QPointF>> flipFrom_, flipTo_;       // the view before a flip that needed more room, and the one it was given
    // Actions: see actions.cpp.
    QPointF clearOf(const Document &, double left, double right, double tall, QPointF at) const;
    QPointF openPlace() const;
    double levelNear(double y) const;
    void placeNew(Stack, bool foot, QPointF at);
    void putBy(PartId, int above, Stack);
    void offerTotems(const QString &title, QPointF screen, std::function<void(Stack)> done);
    void offerParts(const QString &title, QPointF screen, std::function<void(Stack)> done);
    void newTotem(QPointF world);
    void newPart(QPointF world);
    void pickUpBlock(PartId, int node);
    void nextSeat(int by);
    void footOrBrake();
    void fill(QMenu *, const QList<Action> &);
    void openMenu(QPointF at, QPoint global);
    void openMenuHere();
    bool pickup_ = false, bare_ = false, folded_ = false, foldClick_ = false;
    QString nameOf(const Part &) const;
    QString nameAt(const StackRef &, int index) const;

    Player *player_;
    Document doc_, saved_;
    bool unsaved_ = false;
    Document shown_;                                // doc_ with became_ on it: all that is drawn
    Became became_, last_;                          // what the totems have made of it, up to the moment drawn, and in the run before
    Rooms rooms_;
    QList<Turned> turned_;                          // what they will have, a little ahead
    QHash<PartId, int> touched_;                    // when the hand was last on something they had rewritten
    int version_ = 0, freshAt_ = 0;
    bool rewriting_ = false, holding_ = false, ran_ = false;
    QList<Document> undo_, redo_;
    QString lastKey_;
    PartId selected_ = 0;
    QList<Seen> seen_;
    QList<Tile> tiles_;
    static constexpr double kFurthest = 0.1, kNearest = 4.0;        // the furthest out it goes, and in
    static constexpr double kWords = 0.55;                  // further out than this, words beside the parts would only be in the way
    QRectF bounds(const Seen &) const;
    void look(double zoom, QPointF pan);
    void zoomAt(double zoom, QPointF screen);
    void frameOn(const QRectF &what, QPointF at);
    void reveal();
    float litNow(PartId part, qint64 now) const;            // 1 as it sounds, fading to 0
    float litOf(const Seen &, qint64 now) const;
    void drawSounding(QPainter &, qint64 now);
    QString wordsFor(const Placed &);
    void drawWords(QPainter &, qint64 now);
    int covered_ = 0, wordsDrawn_ = 0;
    bool names_ = true;
    QHash<PartId, QRectF> titles_;
    QTimer reveal_;
    double zoom_ = 1;
    QPointF pan_{400, 520};
    bool labels_ = true, fitted_ = false;
    double fitZoom_ = 0;                            // the view as it was last fitted
    QPointF fitPan_;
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
    Scene scene_;
    // Lines on whatever lies behind: light on the land, dark on the wall.
    QColor guide() const { return scene_.gallery() ? QColor(30, 34, 42, 130) : paint::guide; }
    QColor mark() const { return scene_.gallery() ? paint::ink : paint::chalk; }
    QColor thread(bool bright) const { return scene_.gallery() ? bright ? paint::accent : QColor(112, 116, 24) : bright ? paint::bright : paint::thread; }
    qint64 passedAt_ = 0, beatAt_ = -1;
    QPixmap rack_;                                  // the rack as it was last drawn
    QString rackKey_;
    QList<Cue> pending_;
    QHash<PartId, Anim> anims_;
    Ears heard_;                                    // when each drum last sounded, in turns of the floor
    Document heldFor_;
    double heardTo_ = -1;
    // What a totem says of itself at the tick it is at: what is wrong, and where its lists are being read. Asked once a tick, not once a frame.
    struct Told { totem::CarvedPtr carved; qint64 tick = 0; QString fault; QHash<int, int> read; };
    const Told &told(const Placed &) const;
    mutable QHash<PartId, Told> told_;
    QString startCode_;                             // of a totem whose number is being dragged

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
    Hold hold_;
    QHash<PartId, Fits> fits_;
    std::optional<Goal> goal_;
    PartId over_ = 0;
    bool blocked_ = false;
    QPointer<Chooser> chooser_;
    QPointer<QLineEdit> editor_;
    Hold editing_;                                  // the word that is being typed over, and where
};

}
