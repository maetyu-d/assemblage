#include "ui/scene.h"
#include <QPainterPath>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace turnings {

static QColor mix(const QColor &a, const QColor &b, double t) {
    const auto one = [t](int x, int y) { return int(std::lround(x + (y - x) * t)); };
    return {one(a.red(), b.red()), one(a.green(), b.green()), one(a.blue(), b.blue())};
}

Light lightAt(double hour) {
    struct Hour { double at; QColor sky, mesa, turf, bed; double dark; };
    static const Hour hours[] = {
        {0.00, {98, 78, 102}, {76, 61, 82}, {146, 114, 78}, {84, 61, 49}, 0.36},
        {0.35, {92, 130, 152}, {72, 105, 124}, {126, 134, 82}, {98, 75, 55}, 0.32},
        {0.70, {112, 62, 74}, {82, 46, 62}, {136, 88, 60}, {78, 50, 42}, 0.4},
        {1.00, {18, 24, 46}, {11, 15, 31}, {46, 54, 62}, {32, 30, 36}, 0.46},
    };
    const double h = std::clamp(hour, 0.0, 1.0);
    int i = 0;
    while (i < 2 && h > hours[i + 1].at) ++i;
    const Hour &a = hours[i], &b = hours[i + 1];
    const double t = std::clamp((h - a.at) / (b.at - a.at), 0.0, 1.0);
    const QColor sky = mix(a.sky, b.sky, t), mesa = mix(a.mesa, b.mesa, t);
    return {sky, sky, mesa, mesa, mix(a.turf, b.turf, t), mix(a.bed, b.bed, t), a.dark + (b.dark - a.dark) * t, std::clamp((h - 0.72) / 0.28, 0.0, 1.0)};
}

// Always light enough for dark lines to read on it. It warms and dims a little as the music grows.
Light galleryAt(double hour) {
    struct Hour { double at; QColor top, low, room, side, plinth, floor; double dark; };
    static const Hour hours[] = {
        {0.00, {214, 217, 221}, {234, 235, 235}, {222, 225, 229}, {190, 193, 198}, {250, 250, 249}, {168, 170, 173}, 0.13},
        {0.50, {226, 226, 224}, {240, 239, 236}, {232, 231, 227}, {200, 199, 196}, {253, 252, 250}, {178, 177, 174}, 0.15},
        {1.00, {205, 199, 194}, {226, 219, 211}, {214, 205, 196}, {178, 170, 163}, {244, 238, 231}, {152, 147, 143}, 0.19},
    };
    const double h = std::clamp(hour, 0.0, 1.0), t = h < 0.5 ? h * 2 : h * 2 - 1;
    const Hour &a = hours[h < 0.5 ? 0 : 1], &b = hours[h < 0.5 ? 1 : 2];
    return {mix(a.top, b.top, t), mix(a.low, b.low, t), mix(a.room, b.room, t), mix(a.side, b.side, t), mix(a.plinth, b.plinth, t), mix(a.floor, b.floor, t), a.dark + (b.dark - a.dark) * t, 0};
}

// A value over the day, through four of its hours, without a corner.
static double along(double hour, const double (&v)[4]) {
    static const double at[] = {0, 0.35, 0.7, 1};
    const double h = std::clamp(hour, 0.0, 1.0);
    int i = 0;
    while (i < 2 && h > at[i + 1]) ++i;
    const auto slope = [&](int n) { const int a = std::max(0, n - 1), b = std::min(3, n + 1); return (v[b] - v[a]) / (at[b] - at[a]); };
    const double w = at[i + 1] - at[i], t = (h - at[i]) / w, u = t * t, s = u * t;
    return (2 * s - 3 * u + 1) * v[i] + (s - 2 * u + t) * w * slope(i) + (3 * u - 2 * s) * v[i + 1] + (s - u) * w * slope(i + 1);
}

// ---- The hour

void Scene::setHour(double h) { hour_ = goal_ = std::clamp(h, 0.0, 1.0); pace_ = 0; }

void Scene::beat() {
    constexpr double night = 4.5;                           // loudness of a beat at which it is night
    loud_ += (beat_ - loud_) * 0.22;                        // a bar or so to come round
    beat_ = 0;
    const double hour = std::clamp(std::log2(1 + loud_) / std::log2(1 + night), 0.0, 1.0);
    if (std::fabs(hour - goal_) >= 0.04) goal_ = hour;      // not for every small change
}

// Towards the goal at a pace set in beats, so it goes with the tempo: slow to start, slow to stop, and never a jump.
void Scene::sail(double beats) {
    constexpr double most = 0.012, far = 6, turn = 1.5;     // of the way from dawn to night in a beat, and beats to settle and to turn
    for (; beats > 0; beats -= 0.05) {
        const double b = std::min(beats, 0.05);
        pace_ += (std::clamp((goal_ - hour_) / far, -most, most) - pace_) * (1 - std::exp(-b / turn));
        hour_ += pace_ * b;
    }
    if (std::fabs(goal_ - hour_) < 0.00003 && std::fabs(pace_) < 0.00003) { hour_ = goal_; pace_ = 0; }
    hour_ = std::clamp(hour_, 0.0, 1.0);
}

QPointF Scene::slant() const {
    if (gallery_) return {along(hour_, {17, 8, -16, -10}), 9};     // on the wall, where it is the same for everything
    const double reach = along(hour_, {0.34, 0.2, 0.34, 0.26});
    return {along(hour_, {1.15, 0.25, -1.15, -0.5}) * reach, reach};
}

// One arc, and down behind the mesas. The moon comes up where the sun did.
QPointF Scene::sun(const QRectF &r) const { return {r.left() + r.width() * along(hour_, {0.13, 0.42, 0.76, 0.96}), r.top() + r.height() * along(hour_, {0.56, 0.13, 0.42, 0.8})}; }
QPointF Scene::moon(const QRectF &r) const {
    const double n = lightAt(hour_).night;
    return {r.left() + r.width() * (0.12 + 0.16 * n), r.top() + r.height() * (0.72 - 0.54 * std::sin(n * std::numbers::pi / 2))};
}

// ---- The land

std::vector<Ground> groundUnder(std::vector<Base> all, double otherwise) {
    constexpr double far = 1e7;
    if (all.empty()) return {{-far, far, otherwise}};
    std::sort(all.begin(), all.end(), [](const Base &a, const Base &b) { return a.left < b.left; });
    std::vector<Ground> out;
    for (const Base &b : all) {
        const Ground f{b.left, b.right, b.y, true};
        if (!out.empty() && f.from < out.back().to) {       // shoulder to shoulder: the land steps halfway, or goes under both
            Ground &p = out.back();
            if ((f.y == p.y && p.under) || f.to <= p.to || f.from <= p.from) { p.y = std::max(p.y, f.y); p.to = std::max(p.to, f.to); continue; }
            const double mid = (p.to + f.from) / 2;
            p.to = mid;
            out.push_back({mid, f.to, f.y, true});
        } else {
            if (!out.empty()) out.push_back({out.back().to, f.from, std::max(out.back().y, f.y)});      // level with the lower
            out.push_back(f);
        }
    }
    out.insert(out.begin(), Ground{-far, out.front().from, out.front().y + 40});
    out.push_back({out.back().to, far, out.back().y + 40});
    return out;
}

// ---- Drawing it

// The wall grows paler downwards, by so little that many rows together are of one colour. The daylight on it is kept as one opaque picture, with the wall behind
// it. Both stay as they are until the hour moves, or the window changes.
void Scene::lightWall(const View &v, const Light &k) {
    const QRect on = v.on;
    const double s = v.dpr, h = on.height();
    const bool afresh = rows_.empty() || on != litOn_ || s != litDpr_ || k.top != litTop_ || k.low != litLow_;
    if (afresh) {
        litOn_ = on;
        litDpr_ = s;
        litTop_ = k.top;
        litLow_ = k.low;
        QImage one(1, std::max(1, int(std::ceil(h * s))), QImage::Format_RGB32);
        QPainter q(&one);
        QLinearGradient g(0, 0, 0, h * s * 0.9);
        g.setColorAt(0, k.top);
        g.setColorAt(1, k.low);
        q.fillRect(one.rect(), g);
        q.end();
        rows_.clear();
        for (int y = 0; y < one.height(); ++y) {
            const QColor c = one.pixelColor(0, y);
            if (rows_.empty() || rows_.back().colour != c) rows_.push_back({y, y, c});
            rows_.back().to = y + 1;
        }
    }
    const double pane = on.width() * along(hour_, {0.10, 0.30, 0.62, 0.80}), lean = along(hour_, {120, 40, -110, -60});
    if (!afresh && std::fabs(pane - pane_) * s < 0.5 && std::fabs(lean - lean_) * s < 0.5) return;
    pane_ = pane;
    lean_ = lean;
    daylightAt_ = QRectF(on.left() + pane + std::min(0.0, lean), on.top() + h * 0.1, 2 * 92 + 74 + std::fabs(lean), h * 0.42).toAlignedRect().adjusted(-1, -1, 1, 1) & on;
    if (daylightAt_.isEmpty()) { daylight_ = {}; return; }
    const QSize size = (QSizeF(daylightAt_.size()) * s).toSize();
    if (daylight_.size() != size) daylight_ = QImage(size, QImage::Format_RGB32);
    const double x0 = daylightAt_.left() * s, top = (on.top() + h * 0.1) * s, low = (on.top() + h * 0.52) * s;
    const int w = size.width(), down = int(std::lround((daylightAt_.top() - on.top()) * s)), from = int(std::lround(daylightAt_.top() * s));
    size_t row = 0;
    for (int y = 0; y < size.height(); ++y) {
        while (row + 1 < rows_.size() && rows_[row].to <= y + down) ++row;
        const QColor c = rows_[row].colour;
        QRgb *line = reinterpret_cast<QRgb *>(daylight_.scanLine(y));
        std::fill(line, line + w, c.rgb());
        const double a = std::max(top, double(y + from)), b = std::min(low, double(y + from + 1));
        if (b <= a) continue;
        const auto light = [&](double much) { const QColor l = mix(c, Qt::white, 92 / 255.0 * much); return l.rgb(); };
        const QRgb whole = light(b - a);
        const double off = lean_ * s * ((a + b) / 2 - top) / (low - top);              // it leans by less than a pixel in a row
        for (int i = 0; i < 3; ++i) {
            const double l = std::clamp((on.left() + pane_ + i * 92) * s + off - x0, 0.0, double(w)), r = std::clamp((on.left() + pane_ + i * 92 + 74) * s + off - x0, 0.0, double(w));
            const int first = int(std::ceil(l)), last = int(std::floor(r));
            if (last <= first) continue;
            std::fill(line + first, line + last, whole);
            if (first > 0 && first > l) line[first - 1] = light((b - a) * (first - l));
            if (last < w && r > last) line[last] = light((b - a) * (r - last));
        }
    }
}

// One range of mesas, each a block with a shoulder. It is far off, so it follows the view only a little.
static QRegion mesas(const Scene::View &v, int foot, int horizon) {
    const QRect on = v.on, sky(on.left(), on.top(), on.width(), horizon - on.top());
    const double each = 520, x0 = on.left() + v.pan.x() * 0.15;
    QRegion out;
    if (horizon > foot) out += QRect(on.left(), foot, on.width(), horizon - foot);
    for (int i = int(std::floor((on.left() - x0) / each)) - 1; i <= int(std::ceil((on.right() - x0) / each)) + 1; ++i) {
        quint32 r = quint32(i) * 2654435761u + 77;
        r ^= r >> 15; r *= 2246822519u; r ^= r >> 13;
        const double rise = 200 * (0.45 + 0.55 * (r % 97) / 96.0), half = each * (0.2 + 0.14 * ((r >> 8) % 89) / 88.0), mid = x0 + each * (i + 0.5 + 0.3 * (((r >> 16) % 83) / 82.0 - 0.5));
        out += QRect(int(mid - half * 1.35), int(foot - rise * 0.45), int(2 * half * 1.35), int(rise * 0.45) + 1) & sky;
        out += QRect(int(mid - half), int(foot - rise), int(2 * half), int(rise) + 1) & sky;
    }
    return out;
}

// There is so much of it, at every frame, that most of what it costs is the filling. So it is all plain fills, as few and as wide as can be. What is hard to
// paint is kept from one frame to the next, or is small.
void Scene::paint(QPainter &p, const View &v, const std::vector<Ground> &land, const std::vector<Shade> &shades) {
    const Light k = gallery_ ? galleryAt(hour_) : lightAt(hour_);
    const QRect on = v.on;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setPen(Qt::NoPen);
    if (gallery_) { paintGallery(p, v, land, shades, k); p.restore(); return; }
    const auto x = [&](double w) { return int(std::lround(std::clamp(w * v.zoom + v.pan.x(), on.left() - 10.0, on.right() + 11.0))); };
    const auto y = [&](double w) { return int(std::lround(std::clamp(w * v.zoom + v.pan.y(), on.top() - 10.0, on.bottom() + 11.0))); };
    int horizon = on.top();                                 // below this there is only ground
    for (const Ground &g : land) if (x(g.to) > on.left() && x(g.from) <= on.right()) horizon = std::max(horizon, y(g.y));
    horizon = std::min(horizon, on.bottom() + 1);
    if (horizon > on.top()) {
        const double h = on.height();
        const int foot = int(on.top() + std::clamp(h * 0.74 + v.pan.y() * 0.08, h * 0.54, h * 0.86)), low = std::min(foot, horizon);
        p.fillRect(QRect(on.left(), on.top(), on.width(), low - on.top()), k.top);
        p.setRenderHint(QPainter::Antialiasing);
        for (int i = 0; i < 40 && k.night > 0; ++i) {
            const quint32 r = quint32(i + 1) * 2654435761u;
            const QPointF at(on.left() + (r >> 5) % 1999 / 1999.0 * on.width(), on.top() + (r >> 13) % 997 / 997.0 * h * 0.62);
            if (at.y() > low - 2) continue;
            p.setBrush(QColor(255, 255, 255, int(k.night * (70 + r % 150))));
            const double s = 0.6 + (r >> 8) % 10 / 10.0;
            p.drawEllipse(at, s, s);
        }
        if (k.night < 1) {
            p.setOpacity(1 - k.night);
            p.setBrush(QColor(255, 232, 182));
            p.drawEllipse(sun(on), 24, 24);
            p.setOpacity(1);
        }
        if (k.night > 0) {
            QPainterPath whole, bite;
            const QPointF m = moon(on);
            whole.addEllipse(m, 17, 17);
            bite.addEllipse(m + QPointF(8, -5), 15, 15);
            p.setBrush(QColor(226, 230, 240, int(235 * std::min(1.0, k.night * 3))));
            p.drawPath(whole - bite);
        }
        p.setRenderHint(QPainter::Antialiasing, false);
        for (const QRect &r : mesas(v, foot, horizon)) p.fillRect(r, k.far);
    }

    // The ground, all of one colour, with a line of turf along the top.
    const int lip = std::max(2, int(std::lround(4 * v.zoom)));
    QRegion earth;
    for (const Ground &g : land) {
        const QRect all = QRect(QPoint(x(g.from), y(g.y)), QPoint(x(g.to) - 1, on.bottom())) & on;
        if (all.isEmpty()) continue;
        earth += all;
        const QRect turf = QRect(QPoint(x(g.from), y(g.y)), QSize(x(g.to) - x(g.from), lip)) & on;
        if (turf.isEmpty()) { p.fillRect(all, k.bed); continue; }
        p.fillRect(turf, k.turf);
        p.fillRect(all.adjusted(0, turf.height(), 0, 0), k.bed);
    }
    // Shadows lie on the ground and not on the sky.
    if (!earth.isEmpty() && !shades.empty()) {
        cast(v, shades, k.dark);
        layShade(p, v, earth);
    }
    p.restore();
}

// Square on, like everything else. Nothing in it has a side or a top.
void Scene::paintGallery(QPainter &p, const View &v, const std::vector<Ground> &land, const std::vector<Shade> &shades, const Light &k) {
    constexpr double kWallFoot = 34, kPlinthFoot = 58;       // below the lowest thing that stands: where the wall meets the floor, and where the plinths do
    const QRect on = v.on;
    const auto x = [&](double w) { return int(std::lround(std::clamp(w * v.zoom + v.pan.x(), on.left() - 40.0, on.right() + 41.0))); };
    const auto y = [&](double w) { return int(std::lround(std::clamp(w * v.zoom + v.pan.y(), on.top() - 40.0, on.bottom() + 41.0))); };
    double lowest = -1e18;
    bool any = false;
    for (const Ground &g : land) if (g.under) { lowest = std::max(lowest, g.y); any = true; }
    if (!any) lowest = (land.empty() ? 0 : land.front().y) - kWallFoot;       // with no foot anywhere, what is loose lies at the foot of the wall
    const int line = y(lowest + kWallFoot), foot = y(lowest + kPlinthFoot);

    const double s = v.dpr;
    const auto px = [&](int n) { return int(std::lround(n * s)); };          // the same for all, so that they meet
    const auto pixels = [&](const QRect &r) { return QRect(QPoint(px(r.left()), px(r.top())), QPoint(px(r.right() + 1) - 1, px(r.bottom() + 1) - 1)); };
    if (line > on.top()) {
        const QRect wall(on.left(), on.top(), on.width(), std::min(line, on.bottom() + 1) - on.top());
        // Doorways to a further room. They are far behind, so they follow the view only a little.
        const double follow = 0.35, each = 980, x0 = on.left() + v.pan.x() * follow, wide = 132, tall = std::min(330.0, v.height * 0.46);
        const QColor beyond = mix(k.bed, k.far, 0.45), lintel = mix(k.near, Qt::black, 0.10);
        std::vector<QRect> doors;
        for (int i = int(std::floor((on.left() - x0) / each)) - 1; i <= int(std::ceil((on.right() - x0) / each)) + 1; ++i) {
            const double at = x0 + each * (i + 0.86) + (i & 1 ? 120 : 0);
            if (const QRect door(int(at), int(line - tall), int(wide), int(tall)); door.intersects(on)) doors.push_back(door);
        }
        lightWall(v, k);
        const QRect lit = daylightAt_ & wall;
        const QRect all = pixels(wall);
        p.save();
        p.scale(1 / s, 1 / s);
        // Whole rows are filled, and painted over: that takes less time than to go round what comes over them.
        for (const Row &row : rows_) p.fillRect(QRect(all.left(), all.top() + row.from, all.width(), row.to - row.from) & all, row.colour);
        if (!lit.isEmpty()) p.drawImage(pixels(lit).topLeft(), daylight_, QRect(pixels(lit).topLeft() - pixels(daylightAt_).topLeft(), pixels(lit).size()));
        p.restore();
        for (const QRect &door : doors) {
            p.fillRect(door, k.far);
            p.fillRect(QRect(door.x(), door.bottom() - 21, door.width(), 22), beyond);                     // its floor
            p.fillRect(QRect(door.x(), door.y(), 9, door.height()), k.near);
            p.fillRect(QRect(door.x(), door.y(), door.width(), 3), lintel);
            p.fillRect(QRect(door.right(), door.y(), 1, door.height()), k.near);
        }
        castOnWall(v, shades, wall);
        p.save();
        p.scale(1 / s, 1 / s);
        // On the plain wall it is known what colour a shadow comes to, and filling is quicker than blending.
        const QColor shade(4, 4, 14, int(std::lround(255 * k.dark)));
        const QRect light = pixels(lit);
        std::vector<QColor> dim;
        for (const Row &row : rows_) dim.push_back(mix(row.colour, QColor(4, 4, 14), shade.alphaF()));
        size_t first = 0;
        for (const QRect &r : onWall_) {                    // from the top down
            if ((!lit.isEmpty() && r.intersects(light)) || std::any_of(doors.cbegin(), doors.cend(), [&](const QRect &d) { return r.intersects(pixels(d)); })) { p.fillRect(r, shade); continue; }
            while (first + 1 < rows_.size() && all.top() + rows_[first].to <= r.top()) ++first;
            for (size_t i = first; i < rows_.size() && all.top() + rows_[i].from <= r.bottom(); ++i)
                p.fillRect(QRect(r.left(), all.top() + rows_[i].from, r.width(), rows_[i].to - rows_[i].from) & r, dim[i]);
        }
        p.restore();
    }
    if (line <= on.bottom()) {
        const int from = std::max(line, on.top()), gap = std::max(2, int(std::lround(2.4 * v.zoom)));
        p.fillRect(QRect(on.left(), from, on.width(), on.bottom() + 1 - from), k.bed);
        p.fillRect(QRect(on.left(), line, on.width(), gap), mix(k.bed, Qt::black, 0.55));              // the wall stops just short of the floor
    }
    // The plinths, each with its shadow along the floor.
    const QColor under = mix(k.bed, Qt::black, 0.2), edge = mix(k.turf, Qt::black, 0.2), lip = mix(k.turf, Qt::black, 0.07);
    const double away = slant().x() * 2.4 * v.zoom;
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(under);
    for (const Ground &g : land) {
        if (!g.under || x(g.to) < on.left() - 30 || x(g.from) > on.right() + 30 || line > on.bottom()) continue;
        const double l = x(g.from), r = x(g.to), back = line + (foot - line) * 0.3;
        p.drawPolygon(QPolygonF({{l, double(foot)}, {l + away, back}, {r + away, back}, {r, double(foot)}}));
    }
    p.setRenderHint(QPainter::Antialiasing, false);
    for (size_t i = 0; i < land.size(); ++i) {
        const int l = x(land[i].from), r = x(land[i].to), top = y(land[i].y);
        if (!land[i].under || r <= l || r < on.left() || l > on.right()) continue;
        p.fillRect(QRect(l, top, r - l, foot - top), k.turf);
        p.fillRect(QRect(l, top, r - l, std::max(2, int(std::lround(3 * v.zoom)))), lip);
        // A line where it ends, so that it is told from the wall.
        const bool left = i && land[i - 1].under, right = i + 1 < land.size() && land[i + 1].under;
        p.fillRect(QRect(l, top, r - l, 1), edge);
        p.fillRect(QRect(l, top, 1, (left ? std::max(top, y(land[i - 1].y)) : foot) - top), edge);
        p.fillRect(QRect(r - 1, top, 1, (right ? std::max(top, y(land[i + 1].y)) : foot) - top), edge);
        p.fillRect(QRect(l, foot - 1, r - l, 2), mix(k.bed, Qt::black, 0.5));
    }
}

// A picture is copied far faster pixel for pixel than through a scale, even where the scale comes to the same.
void Scene::layShade(QPainter &p, const View &v, const QRegion &on) const {
    if (shade_.isNull()) return;
    const auto px = [&](int n) { return int(std::lround(n * v.dpr)); };
    p.save();
    p.scale(1 / v.dpr, 1 / v.dpr);
    for (const QRect &r : shadeOn_ & on) {
        const QPoint at(px(r.left()), px(r.top()));
        p.drawImage(at, shade_, QRect(at.x() - px(shadeAt_.x()), at.y() - px(shadeAt_.y()), px(r.right() + 1) - at.x(), px(r.bottom() + 1) - at.y()));
    }
    p.restore();
}

// On the wall a shadow is what throws it, moved a little. So it is all squares, and only they are filled. From one edge of any of them down to the next it is
// the same in every row, and where two meet they do not darken twice.
void Scene::castOnWall(const View &v, const std::vector<Shade> &shades, const QRect &wall) {
    std::vector<Box> all;
    all.reserve(shades.size());
    const double s = v.dpr;
    const QPointF way = slant();
    const int first = int(wall.top() * s), last = int((wall.bottom() + 1) * s), from = int(wall.left() * s), to = int((wall.right() + 1) * s);
    const auto put = [&](double top, double low, double left, double right) {
        const Box b{std::clamp(int(std::lround(top)), first, last), std::clamp(int(std::lround(low)), first, last), std::clamp(int(std::lround(left)), from, to), std::clamp(int(std::lround(right)), from, to)};
        if (b.low > b.top && b.right > b.left) all.push_back(b);
    };
    for (const Shade &q : shades) {
        const QPointF a = ((q.box.topLeft() + way) * v.zoom + v.pan) * s, b = ((q.box.bottomRight() + way) * v.zoom + v.pan) * s;
        if (!q.round) { put(a.y(), b.y(), a.x(), b.x()); continue; }
        const double r = (b.x() - a.x()) / 2, x = a.x() + r, y = std::round(a.y() + r);
        for (double d = -std::floor(r); d < r; d += 2) { const double half = std::sqrt(std::max(0.0, r * r - (d + 1) * (d + 1))); put(y + d, y + d + 2, x - half, x + half); }
    }
    if (all == boxes_) return;                              // nothing that throws one has moved
    boxes_ = all;
    onWall_.clear();
    if (all.empty()) return;
    std::sort(all.begin(), all.end(), [](const Box &a, const Box &b) { return a.top < b.top; });
    std::vector<int> edges;
    for (const Box &b : all) { edges.push_back(b.top); edges.push_back(b.low); }
    std::sort(edges.begin(), edges.end());
    edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
    std::vector<std::pair<int, int>> now, before;
    std::vector<size_t> live;
    size_t next = 0;
    int since = edges[0];
    const auto keep = [&](int until) { for (const auto &[l, r] : before) onWall_.push_back(QRect(l, since, r - l, until - since)); };
    for (const int y : edges) {
        for (; next < all.size() && all[next].top <= y; ++next) live.push_back(next);
        std::erase_if(live, [&](size_t i) { return all[i].low <= y; });
        now.clear();
        for (const size_t i : live) now.emplace_back(all[i].left, all[i].right);
        std::sort(now.begin(), now.end());
        size_t n = 0;
        for (const auto &one : now) { if (n && one.first <= now[n - 1].second) now[n - 1].second = std::max(now[n - 1].second, one.second); else now[n++] = one; }
        now.resize(n);
        if (now == before) continue;
        keep(y);
        std::swap(now, before);
        since = y;
    }
}

QRectF Scene::shadowOf(const Shade &s) const {
    const QPointF way = slant();
    if (gallery_) return s.box.translated(way);
    const double top = s.foot - s.box.top(), low = s.foot - s.box.bottom();
    const double a = std::min(top * way.x(), low * way.x()), b = std::max(top * way.x(), low * way.x());
    return QRectF(QPointF(s.box.left() + a, s.foot + low * way.y()), QPointF(s.box.right() + b, s.foot + top * way.y()));
}

// Every row of a shadow is a row of what throws it, moved sideways. So it is worked out row by row, which takes a small part of the time that filling
// the outlines does, and where two meet they do not darken twice. While nothing has moved by as much as can be seen, the last one will do.
void Scene::cast(const View &v, const std::vector<Shade> &shades, double dark) {
    const QPointF way = slant();
    const double s = v.dpr;
    std::vector<Fall> falls;
    falls.reserve(shades.size());
    QRectF all;
    const auto px = [&](double x) { return (x * v.zoom + v.pan.x()) * s; };
    const auto py = [&](double y) { return (y * v.zoom + v.pan.y()) * s; };
    const double lean = way.x() / way.y();                  // sideways for each row down
    for (const Shade &q : shades) {
        const double top = q.foot + (q.foot - q.box.bottom()) * way.y(), low = q.foot + (q.foot - q.box.top()) * way.y();       // the higher it is, the further down
        const double off = (q.foot - q.box.bottom()) * way.x();
        const Fall f{float(py(top)), float(py(low)), float(px(q.box.left() + off)), float(px(q.box.right() + off)), float(lean)};
        if (f.low <= f.top) continue;
        falls.push_back(f);
        all |= shadowOf(q);
    }
    const auto near = [](const Fall &a, const Fall &b) {
        const float reach = b.low - b.top;
        return std::fabs(a.top - b.top) < 0.3f && std::fabs(a.low - b.low) < 0.3f && std::fabs(a.left - b.left) < 0.3f && std::fabs(a.right - b.right) < 0.3f && std::fabs(a.lean - b.lean) * reach < 0.3f;
    };
    if (std::fabs(dark - shadeDark_) < 0.004 && falls.size() == falls_.size() && std::equal(falls.begin(), falls.end(), falls_.begin(), near)) return;
    falls_ = falls;
    shadeDark_ = dark;
    const QRectF seen = QRectF(all.topLeft() * v.zoom + v.pan, all.size() * v.zoom) & QRectF(v.on);
    const QRect on = seen.toAlignedRect().adjusted(-1, -1, 1, 1) & v.on;
    shadeAt_ = on.topLeft();
    shadeOn_ = {};
    if (seen.isEmpty() || on.isEmpty()) { shade_ = {}; return; }
    const QSize size(int(std::ceil(on.width() * s)), int(std::ceil(on.height() * s)));
    if (shade_.size() != size) shade_ = QImage(size, QImage::Format_ARGB32_Premultiplied);
    QRgb tone[256];
    for (int i = 0; i < 256; ++i) tone[i] = qPremultiply(qRgba(4, 4, 14, int(i * dark)));
    constexpr int fine = 3;                                 // looks at each row, for soft edges
    const int w = size.width();
    const float x0 = float(on.left() * s), y0 = float(on.top() * s);
    std::sort(falls.begin(), falls.end(), [](const Fall &a, const Fall &b) { return a.top < b.top; });
    std::vector<float> edge(size_t(w) + 2);
    std::vector<std::pair<float, float>> spans;
    std::vector<size_t> live;
    size_t next = 0;
    std::vector<int> turns;                                 // where the shade changes along a row
    const auto turn = [&](float x, float by) {
        const int n = int(x);
        const float part = x - float(n);
        for (const auto &[at, much] : {std::pair{n, by * (1 - part)}, std::pair{n + 1, by * part}}) { edge[size_t(at)] += much; turns.push_back(at); }
    };
    // And where in each few rows there is any, so that no more than that need be laid on the ground.
    constexpr int few = 8;
    std::vector<std::pair<int, int>> dim;
    const auto note = [&](int row) {
        std::sort(dim.begin(), dim.end());
        const int top = int(std::floor(row / few * few / s)), low = int(std::ceil((row + 1) / s));
        for (size_t i = 0; i < dim.size();) {
            int a = dim[i].first, b = dim[i].second;
            for (++i; i < dim.size() && dim[i].first <= b + 24; ++i) b = std::max(b, dim[i].second);
            const int left = int(std::floor(a / s)), right = int(std::ceil(b / s));
            shadeOn_ += QRect(on.left() + left, on.top() + top, right - left, low - top) & on;
        }
        dim.clear();
    };
    for (int row = 0; row < size.height(); ++row) {
        if (row % few == 0 && row) note(row - 1);
        bool any = false;
        for (int look = 0; look < fine; ++look) {
            const float y = y0 + float(row) + (float(look) + 0.5f) / fine;
            for (; next < falls.size() && falls[next].top <= y; ++next) live.push_back(next);
            std::erase_if(live, [&](size_t i) { return falls[i].low <= y; });
            spans.clear();
            for (size_t i : live) {
                const Fall &f = falls[i];
                const float off = (y - f.top) * f.lean - x0, a = std::clamp(f.left + off, 0.f, float(w)), b = std::clamp(f.right + off, 0.f, float(w));
                if (b > a) spans.push_back({a, b});
            }
            if (spans.empty()) continue;
            any = true;
            std::sort(spans.begin(), spans.end());
            float a = spans[0].first, b = spans[0].second;
            for (const auto &[l, r] : spans) { if (l > b) { turn(a, 1); turn(b, -1); a = l; } b = std::max(b, r); }
            turn(a, 1);
            turn(b, -1);
        }
        QRgb *out = reinterpret_cast<QRgb *>(shade_.scanLine(row));
        if (!any) { std::fill(out, out + w, 0u); continue; }
        // Between two changes it is all one shade.
        std::sort(turns.begin(), turns.end());
        float cover = 0;
        int from = 0;
        for (int at : turns) {
            const int to = std::min(at, w);
            if (to > from) {
                const int much = std::clamp(int(cover * (255.f / fine) + 0.5f), 0, 255);
                std::fill(out + from, out + to, tone[much]);
                if (much) { if (!dim.empty() && dim.back().second == from) dim.back().second = to; else dim.push_back({from, to}); }
                from = to;
            }
            cover += edge[size_t(at)];
            edge[size_t(at)] = 0;
        }
        if (from < w) std::fill(out + from, out + w, tone[std::clamp(int(cover * (255.f / fine) + 0.5f), 0, 255)]);
        turns.clear();
    }
    note(size.height() - 1);
}

}
