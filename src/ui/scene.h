// What lies behind the sculptures, as in Totems: a sky, two ranges of mesas, the ground, and the shadows on it. All of it is flat.
// Or, in its place, a white gallery: a wall, a grey floor, and a plinth under whatever stands. The shadows are on the wall there.
// One light goes with how loud the music is: dawn while it is quiet, then day, dusk, and night when it is loudest.
#pragma once
#include <QColor>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <vector>

namespace turnings {

struct Ground { double from = 0, to = 0, y = 0; bool under = false; };          // a flat stretch of land, on the floor. Under: something stands on it
struct Base { double left = 0, right = 0, y = 0; };         // what stands on it
std::vector<Ground> groundUnder(std::vector<Base>, double otherwise);      // left to right. It rises or falls to meet each. With nothing there, one plain

struct Light { QColor top, low, far, near, turf, bed; double dark = 0, night = 0; };
Light lightAt(double hour);
Light galleryAt(double hour);                               // the wall from top to foot, the room beyond, the side of a doorway, the front of a plinth, and the floor

struct Shade { QRectF box; double foot = 0; bool round = false; };       // something square in the light, and where the ground is under it. Round, for the wall: a circle that fills the box

class Scene {
public:
    bool gallery() const { return gallery_; }
    void setGallery(bool on) { gallery_ = on; sky_ = {}; }
    double hour() const { return hour_; }                   // 0 dawn, 1 night
    double goal() const { return goal_; }                   // where it is making for
    void setHour(double);                                   // at once, for pictures and tests
    bool sailing() const { return hour_ != goal_ || pace_ != 0; }
    void heard(double amp) { beat_ += amp; }
    void beat();                                            // a beat has gone by: how loud was it?
    void rest() { loud_ = beat_ = goal_ = 0; }              // it has stopped, and goes back to dawn
    void sail(double beats);
    QPointF slant() const;                                  // how far a shadow goes sideways, and down, for each unit of height

    struct View { QRect on; double height = 0, zoom = 1; QPointF pan; double dpr = 1; };       // on: what of the window it fills
    void paint(QPainter &, const View &, const std::vector<Ground> &, const std::vector<Shade> &);
    QRectF shadowOf(const Shade &) const;                   // what its shadow lies within, on the floor
private:
    bool gallery_ = false;
    QPointF sun(const QRectF &) const;
    QPointF moon(const QRectF &) const;
    double hour_ = 0, goal_ = 0, pace_ = 0, loud_ = 0, beat_ = 0;
    struct Fall { float top, low, left, right, lean; };     // a shadow in pixels: its two edges move sideways by lean for each row down
    void paintGallery(QPainter &, const View &, const std::vector<Ground> &, const std::vector<Shade> &, const Light &);
    void castOnWall(QPainter &, const View &, const std::vector<Shade> &, const QRect &wall, double dark) const;
    void cast(const View &, const std::vector<Shade> &, double dark);
    QPixmap sky_, halo_;
    std::vector<Fall> falls_;                               // what shade_ is a picture of
    QImage shade_;
    QPoint shadeAt_;
    double shadeDark_ = 0, panes_ = 0;
    Light painted_;
};

}
