#include "core/sound.h"
#include <algorithm>
#include <cmath>

namespace turnings {

// The same materials as Totems, so a sound looks the same in both.
const QList<Material> &materials() {
    static const QList<Material> all = {
        {"kick", "basalt", 0x565660, 48},
        {"clap", "limestone", 0xcebe9e, 1300},
        {"hat", "copper", 0xc4724a, 8000},
        {"acid", "brass", 0xd0a43e, 55},
        {"sine", "ash", 0xdebe90, 440},
        {"pulse", "cedar", 0xa65234, 220},
        {"pad", "jade", 0x60927e, 220},
        {"noise", "flint", 0x706c82, 1760},
    };
    return all;
}

const Material &material(const QString &sound) {
    static const Material other{"", "oak", 0x9c7448, 220};
    for (const Material &m : materials())
        if (sound == QLatin1String(m.sound)) return m;
    return other;
}

static const struct Named { const char *key, *name, *unit, *tip; double step; int decimals; } kNamed[] = {
    {"level", "level", "", "How loud the whole drum is. 1 is as the instrument comes", 0.05, 2},
    {"dur", "length", " s", "How long each note lasts", 0.05, 2},
    {"tune", "tune", " ct", "Fine tuning, in hundredths of a semitone", 1, 0},
    {"cutoff", "cutoff", " Hz", "Where the filter sits. Lower is darker. A shine cam below moves it from here", 50, 0},
    {"res", "resonance", "", "How much the filter rings. High squelches", 0.05, 2},
    {"env", "sweep", " oct", "How far the filter opens on each note, in octaves", 0.5, 1},
    {"wave", "wave", "", "0 is a saw, 1 is a square, and between is a mix", 0.1, 2},
    {"glide", "glide", " st", "Where each note slides in from, in semitones above it, or below it. A glide cam below adds to it", 1, 0},
    {"width", "width", "", "Of the pulse. 0.5 is hollow; towards either end is thin and nasal", 0.05, 2},
    {"punch", "punch", "", "How hard the kick drops and clicks. A shine cam below moves it from here", 0.05, 2},
};

static const Named *named(const QString &key) {
    for (const Named &n : kNamed) if (key == QLatin1String(n.key)) return &n;
    return nullptr;
}

QList<Tone> tones(const InstrumentDef &def) {
    QList<Tone> out;
    const auto put = [&](const QString &key, double d, double lo, double hi, const QString &unit) {
        Tone t{key, key, unit.isEmpty() ? QString() : u' ' + unit, {}, d, lo, hi, (hi - lo) / 50, 2};
        if (const Named *n = named(key)) {
            t.name = QLatin1String(n->name);
            t.unit = QLatin1String(n->unit);
            t.tip = QLatin1String(n->tip);
            t.step = n->step;
            t.decimals = n->decimals;
        }
        out << t;
    };
    put(QStringLiteral("level"), 1, 0, 1.5, {});
    put(QStringLiteral("tune"), 0, -100, 100, {});
    for (const ControlSpec &c : def.controls)                    // the first four are the drum's width, pegs, height and place
        if (c.key != u"freq" && c.key != u"amp" && c.key != u"dur" && c.key != u"pan") put(c.key, c.def, c.min, c.max, c.unit);
    return out;
}

bool hasTone(const InstrumentDef &def, const QString &key) {
    const QList<Tone> all = tones(def);
    return key == u"dur" || std::any_of(all.begin(), all.end(), [&](const Tone &t) { return t.key == key; });
}

QString toneName(const QString &key) {
    const Named *n = named(key);
    return n ? QString::fromLatin1(n->name) : key;
}

QList<QPair<QString, QStringList>> movable(const Registry &reg) {
    QList<QPair<QString, QStringList>> out;
    for (const Named &n : kNamed) if (qstrcmp(n.key, "glide")) out << qMakePair(QString::fromLatin1(n.key), QStringList());
    for (const QString &sound : reg.keys()) {
        const InstrumentPtr def = reg.find(sound);
        if (!def) continue;
        QList<Tone> all = tones(*def);
        all.insert(1, Tone{QStringLiteral("dur"), {}, {}, {}});              // a drum has this as its height
        for (const Tone &t : std::as_const(all)) {
            if (t.key == u"glide") continue;
            auto at = std::find_if(out.begin(), out.end(), [&](const auto &x) { return x.first == t.key; });
            if (at == out.end()) at = out.insert(out.end(), qMakePair(t.key, QStringList()));
            at->second << sound;
        }
    }
    return out;
}

// A control as the drum has it, moved by the tone cams below. All of them together go no further than the instrument does.
static double nudged(double own, const QString &key, const Flow &f, double lo, double hi, bool hertz) {
    double by = 0;
    for (const Nudge &n : f.nudges) if (n.control == key) by += n.by;
    if (by == 0) return own;
    by = std::clamp(by, -1.0, 1.0);
    const double end = by > 0 ? hi : lo, far = std::fabs(by);
    return hertz && own > 0 && end > 0 ? own * std::pow(end / own, far) : own + (end - own) * far;       // even steps to the ear
}

QString toneText(const Part &d) {
    QString out;
    int n = 0;
    for (auto it = d.tone.cbegin(); it != d.tone.cend(); ++it) {
        const Named *k = named(it.key());
        if (n) out += n % 2 ? QStringLiteral(" · ") : QStringLiteral("\n");
        out += QStringLiteral("%1 %2%3").arg(k ? QLatin1String(k->name) : it.key(), QString::number(it.value(), 'g', 4), k ? QLatin1String(k->unit) : QString());
        ++n;
    }
    return out;
}

double panAt(double x) { return std::clamp(x / 900.0, -0.9, 0.9); }

PlayEvent voice(const Part &drum, quint8 peg, const Flow &f, double x, const Registry &reg) {
    PlayEvent e;
    e.instrument = reg.find(drum.sound);
    if (!e.instrument) return e;
    const Material &m = material(drum.sound);
    const double strike = (peg <= kMedium ? peg / double(kMedium) : 1 + 0.6 * (peg - kMedium) / (kLong - kMedium)) * std::clamp(f.reach, 0.0, 1.0);
    const double shine = std::clamp(f.shine, 0.0, 1.0);
    const double cents = nudged(drum.tone.value(QStringLiteral("tune"), 0), QStringLiteral("tune"), f, -100, 100, false);
    for (const ControlSpec &c : e.instrument->controls) {
        const double own = nudged(drum.tone.value(c.key, c.def), c.key, f, c.min, c.max, c.unit == u"Hz");
        double v = own;
        if (c.key == u"freq") v = (m.sound[0] ? m.home : c.def) * std::pow(2.0, (drum.pitch + f.lift + cents / 100) / 12.0);
        else if (c.key == u"amp") v = c.def * (c.def < 0.1 ? 3.0 : 1.0) * strike * nudged(drum.tone.value(QStringLiteral("level"), 1.0), QStringLiteral("level"), f, 0, 1.5, false);      // the plain voices are quiet as they come
        else if (c.key == u"dur") v = nudged(drum.ring, c.key, f, std::max(c.min, 0.02), std::min(c.max, 6.0), true);
        else if (c.key == u"pan") v = panAt(x) + f.lean;
        else if (c.key == u"cutoff") v = own * std::pow(2.0, (shine - 0.5) * 5.5);         // middling shine is the drum's own tone
        else if (c.key == u"glide") v = own + f.glide;
        else if (c.key == u"punch") v = own + 0.8 * (shine - 0.5);
        e.controls.push_back(std::isfinite(v) ? std::clamp(v, c.min, c.max) : c.def);
    }
    return e;
}

}

namespace turnings {

PlayEvent voice(const totem::Sounding &s, const Flow &f, double x, const Registry &reg) {
    PlayEvent e;
    e.instrument = reg.find(s.sound);
    if (!e.instrument) return e;
    const double shine = std::clamp(f.shine, 0.0, 1.0);
    const double cents = nudged(0, QStringLiteral("tune"), f, -100, 100, false);
    for (const ControlSpec &c : e.instrument->controls) {
        double own = c.def;
        for (const auto &[key, value] : s.controls) if (key == c.key) own = value;
        if (c.key != u"freq" && c.key != u"amp" && c.key != u"dur" && c.key != u"pan") own = nudged(own, c.key, f, c.min, c.max, c.unit == u"Hz");
        double v = own;
        if (c.key == u"freq") v = own * std::pow(2.0, (f.lift + cents / 100) / 12.0);
        else if (c.key == u"amp") v = own * std::clamp(f.reach, 0.0, 1.0) * nudged(1.0, QStringLiteral("level"), f, 0, 1.5, false);
        else if (c.key == u"dur") v = nudged(own, c.key, f, std::max(c.min, 0.02), std::min(c.max, 6.0), true);
        else if (c.key == u"pan") v = own + panAt(x) + f.lean;
        else if (c.key == u"cutoff") v = own * std::pow(2.0, (shine - 0.5) * 5.5);
        else if (c.key == u"glide") v = own + f.glide;
        else if (c.key == u"punch") v = own + 0.8 * (shine - 0.5);
        e.controls.push_back(std::isfinite(v) ? std::clamp(v, c.min, c.max) : c.def);
    }
    return e;
}

QString soundProblem(const totem::Carved &c, const Registry &reg) {
    for (const totem::Node &n : c.nodes) {
        if (n.op != totem::Op::Play || n.tag != totem::Tag::Form) continue;
        const QString sound = c.nodes[size_t(n.kids[0])].value;
        const InstrumentPtr def = reg.find(sound);
        if (!def) return QStringLiteral("There is no instrument called '%1'").arg(sound);
        for (size_t i = 1; i < n.kids.size(); ++i)
            if (def->controlIndex(c.nodes[size_t(n.kids[i])].value) < 0) return QStringLiteral("%1 has no control called :%2").arg(sound, c.nodes[size_t(n.kids[i])].value);
    }
    return {};
}

const Material &materialOf(const Part &p) {
    static const Material marble{"", "marble", 0xd9d4c8, 220};
    if (p.kind != Kind::Totem) return material(p.sound);
    const totem::CarvedPtr c = totem::carve(p.face());
    return c->sounds.isEmpty() ? marble : material(c->sounds.first());
}

}
