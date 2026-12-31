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
    struct Hour { double at; QColor top, low, far, near, turf, bed; double dark; };
    static const Hour hours[] = {
        {0.00, {44, 48, 78}, {196, 124, 98}, {104, 80, 94}, {70, 58, 70}, {146, 114, 78}, {92, 66, 50}, 0.42},
        {0.35, {58, 98, 134}, {126, 156, 168}, {88, 116, 132}, {66, 88, 92}, {126, 134, 82}, {100, 76, 54}, 0.36},
        {0.70, {60, 44, 84}, {198, 92, 62}, {98, 56, 76}, {64, 40, 54}, {128, 84, 58}, {82, 52, 42}, 0.45},
        {1.00, {8, 10, 24}, {24, 32, 58}, {16, 21, 38}, {11, 14, 25}, {46, 54, 62}, {32, 30, 36}, 0.5},
    };
    const double h = std::clamp(hour, 0.0, 1.0);
    int i = 0;
    while (i < 2 && h > hours[i + 1].at) ++i;
    const Hour &a = hours[i], &b = hours[i + 1];
    const double t = std::clamp((h - a.at) / (b.at - a.at), 0.0, 1.0);
    return {mix(a.top, b.top, t), mix(a.low, b.low, t), mix(a.far, b.far, t), mix(a.near, b.near, t), mix(a.turf, b.turf, t), mix(a.bed, b.bed, t),
            a.dark + (b.dark - a.dark) * t, std::clamp((h - 0.72) / 0.28, 0.0, 1.0)};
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
        const Ground f{b.left, b.right, b.y};
        if (!out.empty() && f.from < out.back().to) {       // shoulder to shoulder: the land steps halfway, or goes under both
            Ground &p = out.back();
            if (f.y == p.y || f.to <= p.to || f.from <= p.from) { p.y = std::max(p.y, f.y); p.to = std::max(p.to, f.to); continue; }
            const double mid = (p.to + f.from) / 2;
            p.to = mid;
            out.push_back({mid, f.to, f.y});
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

void Scene::paint(QPainter &p, const View &v, const std::vector<Ground> &land, const std::vector<Shade> &shades) {
    const Light k = lightAt(hour_);
    const QRect on = v.on;
    const auto x = [&](double w) { return int(std::lround(std::clamp(w * v.zoom + v.pan.x(), on.left() - 10.0, on.right() + 11.0))); };
    const auto y = [&](double w) { return int(std::lround(std::clamp(w * v.zoom + v.pan.y(), on.top() - 10.0, on.bottom() + 11.0))); };
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setPen(Qt::NoPen);

    // The sky and its stars are kept as a picture, and made again when the colours have moved by the least that can be seen.
    const auto apart = [](const QColor &a, const QColor &b) { return std::max({std::abs(a.red() - b.red()), std::abs(a.green() - b.green()), std::abs(a.blue() - b.blue())}); };
    const QSize size(int(std::ceil(on.width() * v.dpr)), int(std::ceil(on.height() * v.dpr)));
    if (sky_.size() != size || apart(k.top, painted_.top) >= 2 || apart(k.low, painted_.low) >= 2 || std::fabs(k.night - painted_.night) > 0.01) {
        painted_ = k;
        if (sky_.size() != size) sky_ = QPixmap(size);
        sky_.setDevicePixelRatio(v.dpr);
        QPainter q(&sky_);
        const double w = on.width(), h = on.height();
        QLinearGradient g(0, 0, 0, h * 0.9);
        g.setColorAt(0, k.top);
        g.setColorAt(1, k.low);
        q.fillRect(QRectF(0, 0, w + 1, h + 1), g);
        q.setRenderHint(QPainter::Antialiasing);
        q.setPen(Qt::NoPen);
        for (int i = 0; i < 90 && k.night > 0; ++i) {
            const quint32 r = quint32(i + 1) * 2654435761u;
            q.setBrush(QColor(255, 255, 255, int(k.night * (70 + r % 150))));
            const double s = 0.6 + (r >> 8) % 10 / 10.0;
            q.drawEllipse(QPointF((r >> 5) % 1999 / 1999.0 * w, (r >> 13) % 997 / 997.0 * h * 0.62), s, s);
        }
    }
    int horizon = on.top();                                 // below this there is only ground
    for (const Ground &g : land) if (x(g.to) > on.left() && x(g.from) <= on.right()) horizon = std::max(horizon, y(g.y));
    horizon = std::min(horizon, on.bottom() + 1);
    if (horizon > on.top()) {
        p.save();
        p.setClipRect(QRect(on.left(), on.top(), on.width(), horizon - on.top()));
        p.drawPixmap(on.topLeft(), sky_);
        p.setRenderHint(QPainter::Antialiasing);
        constexpr double wide = 150;
        if (k.night < 1) {
            const QPointF s = sun(on);
            if (const int side = int(2 * wide * v.dpr); halo_.width() != side) {      // working the glow out at every frame would cost more than all the rest
                halo_ = QPixmap(side, side);
                halo_.setDevicePixelRatio(v.dpr);
                halo_.fill(Qt::transparent);
                QRadialGradient glow(QPointF(wide, wide), wide);
                glow.setColorAt(0, QColor(255, 226, 170, 110));
                glow.setColorAt(1, QColor(255, 210, 150, 0));
                QPainter q(&halo_);
                q.fillRect(QRectF(0, 0, 2 * wide, 2 * wide), glow);
            }
            p.setOpacity(1 - k.night);
            p.drawPixmap(QPointF(std::round((s.x() - wide) * v.dpr) / v.dpr, std::round((s.y() - wide) * v.dpr) / v.dpr), halo_);
            p.setBrush(QColor(255, 232, 182));
            p.drawEllipse(s, 24, 24);
            p.setOpacity(1);
        }
        if (k.night > 0) {
            QPainterPath disc, bite;
            const QPointF m = moon(on);
            disc.addEllipse(m, 17, 17);
            bite.addEllipse(m + QPointF(8, -5), 15, 15);
            p.setBrush(QColor(226, 230, 240, int(235 * std::min(1.0, k.night * 3))));
            p.drawPath(disc - bite);
        }
        p.setRenderHint(QPainter::Antialiasing, false);
        // Two ranges of mesas, flat on top with stepped shoulders. The further they are, the less they follow the view.
        const double h = on.height();
        const auto range = [&](double follow, double base, double each, double tall, quint32 seed, const QColor &face, const QColor &edge) {
            const double x0 = on.left() + v.pan.x() * follow;
            const int foot = int(on.top() + std::clamp(h * base + v.pan.y() * follow * 0.5, h * (base - 0.2), h * (base + 0.12)));
            p.fillRect(QRect(on.left(), foot, on.width(), std::max(0, on.bottom() + 1 - foot)), face);
            p.fillRect(QRect(on.left(), foot, on.width(), 2), edge);
            for (int i = int(std::floor((on.left() - x0) / each)) - 1; i <= int(std::ceil((on.right() - x0) / each)) + 1; ++i) {
                quint32 r = quint32(i) * 2654435761u + seed;
                r ^= r >> 15; r *= 2246822519u; r ^= r >> 13;
                const double rise = tall * (0.45 + 0.55 * (r % 97) / 96.0), half = each * (0.2 + 0.16 * ((r >> 8) % 89) / 88.0), mid = x0 + each * (i + 0.5 + 0.3 * (((r >> 16) % 83) / 82.0 - 0.5));
                for (int s = 0; s < 4; ++s) {                // from the talus up to the cap
                    const double out = half * (1 + (3 - s) * (3 - s) * 0.11), up = rise * (s == 3 ? 1 : 0.16 + 0.2 * s);
                    const QRect step(int(mid - out), int(foot - up), int(2 * out), int(up) + 1);
                    if (!step.intersects(on)) continue;
                    p.fillRect(step, face);
                    p.fillRect(QRect(step.x(), step.y(), step.width(), 2), edge);
                }
            }
        };
        range(0.12, 0.66, 460, 250, 77, k.far, mix(k.far, k.low, 90 / 255.0));
        range(0.3, 0.86, 620, 200, 4242, k.near, mix(k.near, k.low, 80 / 255.0));
        p.restore();
    }

    // The ground, in beds that grow darker with depth.
    const QColor beds[] = {k.bed, mix(k.bed, Qt::black, 50 / 255.0), mix(k.bed, Qt::black, 95 / 255.0)}, cliff = mix(k.bed, Qt::black, 130 / 255.0);
    const double deep[] = {0, 46, 150};
    const int lip = std::max(2, int(std::lround(4 * v.zoom)));
    QRegion earth;
    for (size_t i = 0; i < land.size(); ++i) {
        const Ground &g = land[i];
        const int left = x(g.from), right = x(g.to), top = y(g.y);
        if (right <= left || left > on.right() || right < on.left()) continue;
        for (int b = 0; b < 3; ++b) {
            const int from = y(g.y + deep[b]), to = b < 2 ? y(g.y + deep[b + 1]) : on.bottom() + 1;
            if (to > from) p.fillRect(QRect(left, from, right - left, to - from), beds[b]);
        }
        if (top <= on.bottom()) {
            earth += QRect(left, top, right - left, on.bottom() + 1 - top);
            p.fillRect(QRect(left, top, right - left, lip), k.turf);
        }
        if (i + 1 < land.size() && land[i + 1].y > g.y) p.fillRect(QRect(right - lip, top + lip, lip, std::max(0, y(land[i + 1].y) - top - lip)), cliff);     // the face of the step down
    }
    // Shadows lie on the ground and not on the sky.
    if (!earth.isEmpty() && !shades.empty()) {
        cast(v, shades, k.dark);
        if (!shade_.isNull()) {
            p.setClipRegion(earth);
            p.drawImage(shadeAt_, shade_);
        }
    }
    p.restore();
}

QRectF Scene::shadowOf(const Shade &s) const {
    const QPointF way = slant();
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
    if (seen.isEmpty() || on.isEmpty()) { shade_ = {}; return; }
    const QSize size(int(std::ceil(on.width() * s)), int(std::ceil(on.height() * s)));
    if (shade_.size() != size) shade_ = QImage(size, QImage::Format_ARGB32_Premultiplied);
    shade_.setDevicePixelRatio(s);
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
    for (int row = 0; row < size.height(); ++row) {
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
            if (to > from) { std::fill(out + from, out + to, tone[std::clamp(int(cover * (255.f / fine) + 0.5f), 0, 255)]); from = to; }
            cover += edge[size_t(at)];
            edge[size_t(at)] = 0;
        }
        if (from < w) std::fill(out + from, out + w, tone[std::clamp(int(cover * (255.f / fine) + 0.5f), 0, 255)]);
        turns.clear();
    }
}

}
