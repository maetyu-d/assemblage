// Measures what lies behind the sculptures by itself, without the parts: backdrop PIECE [DIR]
// Prints the milliseconds that one frame of it takes, on a screen of 1440 by 778 points at two pixels each, with the land and in the gallery: while the piece
// plays, while the hour moves as well, and while the view does. With DIR, it leaves pictures there to compare with those of another build.
#include "ui/window.h"
#include <QApplication>
#include <QDir>
#include <QtTest>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <pthread.h>
#include <pthread/qos.h>
using namespace turnings;
static double spent() { return double(clock_gettime_nsec_np(CLOCK_THREAD_CPUTIME_ID)) / 1e6; }        // of this thread alone, so that it does not hang on what else the computer is doing
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);        // as the window of an app has, or it may be put on a slow core
    if (argc < 2) return 2;
    Window w({QStringLiteral(DEFS_DIR)});
    w.setSimulate(true);
    w.resize(1440, 802);
    w.show();
    w.openExample(QString::fromLocal8Bit(argv[1]));
    QTest::qWait(50);
    Canvas *c = w.canvas;
    c->fit();
    constexpr int frames = 60;
    std::vector<std::vector<Shade>> shades;
    for (int i = 0; i < frames; ++i) { c->holdAt(0.4 + i * 0.009); shades.push_back(c->shades()); }     // two beats a second, at 60 frames
    const std::vector<Ground> land = c->ground();
    {
        std::vector<double> took;
        for (int i = 0; i < 4 * frames; ++i) { const double before = spent(); if (c->shades().empty() || c->ground().empty()) return 1; took.push_back(spent() - before); }
        std::sort(took.begin(), took.end());
        printf("what throws a shadow, and the land: %.3f ms\n", took[took.size() / 2]);
    }
    QImage image(c->size() * 2, QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(2);
    for (const bool gallery : {false, true}) {
        c->setGallery(gallery);
        Scene &s = c->scene();
        const Scene::View v{QRect(c->rack(), 0, c->width() - c->rack(), c->height()), double(c->height()), c->zoom(), c->onScreen({}), 2};
        const auto run = [&](const char *what, bool sails, bool pans) {
            std::vector<double> took;
            for (int i = 0; i < 2 * frames; ++i) {
                if (sails) s.setHour(0.3 + i * 0.0002);              // as fast as it ever goes
                Scene::View at = v;
                if (pans) at.pan += QPointF(3 * i, i);
                QPainter p(&image);
                p.setRenderHint(QPainter::Antialiasing);
                const double before = spent();
                s.paint(p, at, land, shades[size_t(i) % frames]);
                p.end();
                took.push_back(spent() - before);
            }
            std::sort(took.begin(), took.end());
            printf("%s %-8s median %.2f ms, least %.2f ms, most %.2f ms\n", gallery ? "gallery" : "land   ", what, took[took.size() / 2], took[took.size() / 20], took[took.size() * 98 / 100]);
        };
        s.setHour(0.3);
        run("playing", false, false);
        run("sailing", true, false);
        run("moving", false, true);
        if (argc < 3) continue;
        QDir().mkpath(QString::fromLocal8Bit(argv[2]));
        for (const double hour : {0.0, 0.3, 0.55, 0.8, 1.0})
            for (const int i : {0, 17, 40}) {
                s.setHour(hour);
                Scene::View at = v;
                if (i == 17) { at.zoom *= 1.37; at.pan += QPointF(-211.4, 63.3); }
                if (i == 40) { at.zoom *= 0.41; at.pan += QPointF(340.7, 210.2); }
                image.fill(Qt::magenta);
                { QPainter p(&image); p.setRenderHint(QPainter::Antialiasing); s.paint(p, at, land, shades[size_t(i)]); }
                image.save(QStringLiteral("%1/%2-%3-%4.png").arg(QString::fromLocal8Bit(argv[2]), gallery ? QStringLiteral("gallery") : QStringLiteral("land")).arg(hour).arg(i));
            }
    }
    w.canvas->setSaved();
    return 0;
}
