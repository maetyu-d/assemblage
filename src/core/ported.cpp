// The six pieces that come with Totems, standing here. Each of its totems is one here too, with the same code, and stands on a foot of its own or on
// the totem that it stood on. A list that totems hand to each other has been given a name, for that is how one is taken hold of here.
#include "core/mechanism.h"
#include "core/ported.h"
#include <algorithm>
#include <cmath>

namespace turnings {
using namespace Qt::StringLiterals;

static Part made(const char *code, int ticks, bool asleep = false) {
    Part p = makeTotem(QString::fromUtf8(code), ticks);
    p.asleep = asleep;
    return p;
}

// Every stack in a row, in the order that they stood in, with the loose pieces at the right. ears: which hears which, counted along the row and up each
// stack. sharer: the stack whose names all the others use, which turns their feet by belts. A place on the floor is a place between the speakers, and it
// was not in Totems. So each stack that is off the middle stands on a lean cam with one step, which leans its sound back to where it was.
static Document ported(int bpm, std::vector<Stack> stacks, Stack loose, const QList<QPair<int, int>> &ears, int sharer, const QStringList &names = {}) {
    Document d;
    d.bpm = bpm;
    constexpr double eighth = 900.0 / 8, gap = 30;           // so far along the floor is one step of a lean cam
    const auto half = [](const Stack &s) { double r = form::footRadius; for (const Part &p : s) r = std::max(r, form::spread(p)); return r; };
    const int n = int(stacks.size()), middle = (n - 1) / 2;
    std::vector<int> place(static_cast<size_t>(n), 0);
    for (const int way : {-1, 1})
        for (int i = middle + way; i >= 0 && i < n; i += way)
            place[size_t(i)] = place[size_t(i - way)] + way * int(std::ceil((half(stacks[size_t(i)]) + half(stacks[size_t(i - way)]) + gap) / eighth));
    QList<PartId> all, feet;
    double right = 0;
    for (int i = 0; i < n; ++i) {
        const double x = place[size_t(i)] * eighth;
        right = x + half(stacks[size_t(i)]);
        QStringList sounds;
        for (const Part &p : stacks[size_t(i)]) sounds << totem::carve(p.code)->sounds;
        const bool leans = place[size_t(i)] && !sounds.isEmpty();
        Stack s;
        if (leans) s.push_back(cam(CamKind::Lean, {std::clamp(-place[size_t(i)], -7, 7)}));
        for (Part &p : stacks[size_t(i)]) s.push_back(std::move(p));
        feet << add(d, x, std::move(s));
        d.sculpture(feet.last())->name = names.value(i);
        const Stack &there = d.sculpture(feet.last())->stack;
        for (size_t k = leans; k < there.size(); ++k) all << there[k].id;
    }
    for (const auto &[from, to] : ears) d.hear(all[from], all[to]);
    if (sharer >= 0) for (PartId foot : std::as_const(feet)) if (foot != feet[sharer]) d.belt(d.sculpture(feet[sharer])->stack[0].id, foot);
    for (Part &p : loose) {
        const double r = form::spread(p);
        right += gap + r;
        add(d, right, {std::move(p)}, false);
        right += r;
    }
    return d;
}

static Document firstGesture() {
    return ported(120, {
        {made(R"((when (zmod clock 4)
  (play pulse :freq 220 :amp 0.08 :dur 0.11))
(when (zmod clock 3)))", 16)},
        {made("(when (zmod clock 3))", 16, true)},
    }, {made(R"((play sine
  :freq (cycle (list 110 165 220 330 440))
  :dur 0.24))", 16), made("(list 400 900 1800)", 16), made("0.45", 16), made("clock", 16)},
    {}, -1);
}

static Document computedControls() {
    return ported(120, {
        {made(R"((let ((step (at (list 0 1 2 3 4) clock)))
  (when (zmod clock 2)
    (play pulse
      :freq (* 110 (pow 1.5 step))
      :cutoff (+ 400 (* 100 (mod clock 11)))
      :dur 0.16))))", 16)},
        {made(R"((when (zmod clock 8)
  (play noise
    :freq 6000
    :amp 0.05
    :dur 0.05)))", 16, true)},
    }, {made("(* 200 (+ 1 (mod clock 5)))", 16), made("(rand 100 900)", 16)},
    {}, -1);
}

static Document rotatingList() {
    return ported(120, {
        {made(R"((let ((line (list 400 900 1800)))
  (play pulse :cutoff (at line 0) :dur 0.08)
  (rotate line 1)))", 16)},
        {made(R"((when (zmod clock 4)
  (play sine :freq 110 :amp 0.1 :dur 0.3)))", 16, true)},
    }, {},
    {}, -1);
}

static Document acid() {
    return ported(130, {
        {made(R"((share ((section (/ (- clock (mod clock 64)) 64))
        (bar (at
               (list 0 0 3 -2)
               (/ (- clock (mod clock 16)) 16)))
        (gap (and
               (> (mod clock 640) 379)
               (< (mod clock 640) 384)))))
(when (= (mod clock 64) 16)
  (handover (of 1 line) (of 2 line) 16))
(when (= (mod clock 640) 447) (wake 1)))", 16)},
        {made(R"((let ((level (at
               (list 0 0 0.55 0.6 0 0 1 1 0.7 0.35)
               section)))
  (when (and (zmod clock 4) (> level 0))
    (play kick
      :freq 48
      :amp level
      :dur 0.32
      :punch (* 0.85 level))))
(when (= (mod clock 640) 384)
  (play kick
    :freq 36
    :amp 1
    :dur 1.4
    :punch 1)))", 16)},
        {made(R"((let ((level (at
               (list 0 0 0 0.6 0 0 1 1 0 0)
               section)))
  (when (and (zmod (+ clock 4) 8) (> level 0))
    (play clap :amp (* 0.55 level))))
(let ((roll (- (mod clock 640) 320)))
  (when (and (> roll 15) (< roll 60))
    (when (or
            (zmod clock 4)
            (or
              (and (> roll 31) (zmod clock 2))
              (> roll 47)))
      (play clap
        :freq 1900
        :amp (* 0.009 roll)
        :dur 0.1)))))", 16),
         made(R"((when (below)
  (play noise
    :freq 7000
    :amp 0.05
    :dur 0.3
    :pan -0.35)))", 16)},
        {made(R"((let ((level (at
               (list 0 0 0.45 0.7 0 0.5 1.1 1.2 0.5
                     0.25)
               section)))
  (when (and (> level 0) (not gap))
    (play hat
      :amp (* level
             (cycle (list 0.18 0.08 0.12 0.08)))
      :dur 0.04
      :pan 0.2))
  (when (and (zmod (+ clock 2) 4) (> level 0.65))
    (play hat
      :freq 7000
      :amp (* 0.3 level)
      :dur 0.17
      :pan -0.15))))", 16)},
        {made(R"((let ((line (list 0 0 12 0 3 0 10 12)))
  (let ((level (at
                 (list 0 0.3 0.6 0.7 0.3 0.7 1.35
                       1.4 0.8 0.35)
                 section))
        (filter (at
                  (list 150 150 240 380 170 200 1300
                        1600 400 170)
                  section))
        (climb (at
                 (list 1 2 1.6 1.6 1 10 1.3 1.3 0.4
                       0.6)
                 section))
        (note (cycle line))
        (push (cycle
                (list 2 1 0 1 1 2 1 0 2 1 1 0 1 2 0
                      1)))
        (duck (if (heard 1) 0.6 1)))
    (when (and (> (* push level) 0) (not gap))
      (play acid
        :freq (* 55 (pow 2 (/ (+ note bar) 12)))
        :amp (* 0.2 push level duck)
        :dur (cycle (list 0.1 0.1 0.13))
        :cutoff (* filter
                  (pow climb (/ (mod clock 64) 64)))
        :res 0.85
        :env (+ 1 push)
        :glide (cycle (list 0 0 0 -12 0)))))))", 16)},
        {made(R"((let ((soft (at
              (list 1 0.9 0 0 0.8 0 0 0 0 0.7)
              section))
      (lead (at (list 0 0 0 0 0 0 0 1 0 0) section))
      (line (list 12 -1 -1 15 -1 -1 12 -1 19 -1 17
                  -1 15 -1 10 -1))
      (slow (/ (- clock (mod clock 2)) 2)))
  (when (> soft 0)
    (when (and (zmod clock 2) (> (at line slow) 0))
      (play sine
        :freq (* 220 (pow 2 (/ (at line slow) 12)))
        :amp (* 0.2 soft)
        :dur 1.4
        :pan -0.2))
    (when (and
            (zmod (+ clock 1) 2)
            (> (at line (/ (- clock 3) 2)) 0))
      (play sine
        :freq (* 440
                (pow 2
                  (/ (at line (/ (- clock 3) 2)) 12)))
        :amp (* 0.07 soft)
        :dur 1.1
        :pan 0.6))
    (when (and
            (and (zmod clock 2) (> clock 5))
            (> (at line (- slow 3)) 0))
      (play sine
        :freq (* 220
                (pow 2 (/ (at line (- slow 3)) 12)))
        :amp (* 0.05 soft)
        :dur 1
        :pan -0.7)))
  (when (> lead 0)
    (when (> (at line clock) 0)
      (play pulse
        :freq (* 220 (pow 2 (/ (at line clock) 12)))
        :amp (* 0.25 lead)
        :dur 0.24
        :cutoff 3200
        :width 0.3
        :pan -0.2))
    (when (> (at line (- clock 3)) 0)
      (play pulse
        :freq (* 220
                (pow 2 (/ (at line (- clock 3)) 12)))
        :amp (* 0.12 lead)
        :dur 0.2
        :cutoff 1500
        :width 0.3
        :pan 0.5)))))", 16)},
        {made(R"((let ((level (at
               (list 0 0 0 0.6 0.8 0 1 1 0 0)
               section))
      (air (at
             (list 0 0.7 0.3 0 1 0.5 0 0 0 0.8)
             section)))
  (when (and
          (> level 0)
          (= (cycle (list 0 0 0 1 0 0 1 0)) 1))
    (play pulse
      :freq (* 220 (pow 2 (/ bar 12)))
      :amp (* 0.2 level)
      :dur 0.16
      :cutoff 1400)
    (play pulse
      :freq (* 220 (pow 2 (/ (+ bar 7) 12)))
      :amp (* 0.2 level)
      :dur 0.16
      :cutoff 1400
      :pan -0.5)
    (play pulse
      :freq (* 220 (pow 2 (/ (+ bar 14) 12)))
      :amp (* 0.17 level)
      :dur 0.16
      :cutoff 1800
      :pan 0.5))
  (when (and (> air 0) (zmod clock 16))
    (play pad
      :freq (* 110 (pow 2 (/ bar 12)))
      :amp (* 0.12 air)
      :dur 2.6
      :cutoff 900)
    (play pad
      :freq (* 110 (pow 2 (/ (+ bar 7) 12)))
      :amp (* 0.1 air)
      :dur 2.6
      :pan -0.5
      :cutoff 900)
    (play pad
      :freq (* 110 (pow 2 (/ (+ bar 12) 12)))
      :amp (* 0.08 air)
      :dur 2.6
      :pan 0.5
      :cutoff 1400))))", 16)},
        {made(R"((let ((rise (- (mod clock 640) 320)))
  (when (and
          (zmod clock 2)
          (and (> rise 0) (< rise 60)))
    (play noise
      :freq (* 500 (pow 24 (/ rise 64)))
      :amp (* 0.25 (/ rise 64))
      :dur 0.14
      :pan (rand -0.6 0.6))))
(when (or
        (= (mod clock 640) 384)
        (= (mod clock 640) 448))
  (play hat
    :freq 5000
    :amp 0.6
    :dur 1.6
    :pan 0.3)
  (play noise
    :freq 9000
    :amp 0.25
    :dur 2.2
    :pan -0.3)))", 16)},
        {made(R"((let ((line (list 0 12 3 15 0 10 7 12)))
  (when (zmod (+ clock 3) 8)
    (play noise
      :freq (rand 1500 6000)
      :amp 0.2
      :dur 0.09
      :pan (rand -0.8 0.8)))
  (when (= (mod clock 640) 575) (park self))))", 16, true)},
    }, {made("(list 0 0 0 0 12 12 3 3)", 16), made(R"((list 24 -1 22 -1 19 -1 22 -1 17 -1 19 -1 15 -1 12
      -1))", 16)},
    {{0, 9}, {0, 5}, {5, 1}}, 0, {u"conductor"_s, u"kick"_s, u"claps"_s, u"hats"_s, u"bass"_s, u"tune"_s, u"chords"_s, u"rise"_s, u"fill"_s});
}

static Document electropop() {
    return ported(124, {
        {made(R"((share ((section (/
                   (-
                     (mod clock 1152)
                     (mod clock 128))
                   128))
        (bar (/
               (- (mod clock 128) (mod clock 16))
               16))
        (eighth (/
                  (- (mod clock 128) (mod clock 2))
                  2))
        (quarter (/
                   (- (mod clock 128) (mod clock 4))
                   4))
        (kind (at (list 0 0 1 0 1 2 0 0 1) section))
        (root (at
                (list 0 -3 -7 -5 0 -3 -7 -5 -7 -5 4
                      -3 2 -5 0 0 0 0 0 -7 -7 0 2 -5)
                (+ (* 8 kind) bar)))
        (minor (at
                 (list 0 1 0 0 0 1 0 0 0 0 1 1 1 0 0
                       0 0 0 0 0 1 0 0 0)
                 (+ (* 8 kind) bar)))
        (drums (or (> section 0) (> bar 3)))
        (fill (> (mod clock 128) 123))))
(when (and
        (= (mod clock 128) 48)
        (not (= section 7)))
  (handover (of 1 line) (of 2 line) 16))
(when (= (mod clock 1152) 1023) (wake 1)))", 16)},
        {made(R"((let ((floor (at
               (list 0 0.55 0.68 0.58 0.68 0 0 0
                     0.72)
               section))
      (electro (at
                 (list 0.55 0 0 0 0 0.45 0 0 0)
                 section))
      (stutter (at
                 (list 0 0 0 0 0 0 0.62 0 0)
                 section)))
  (when (and (zmod clock 4) (> floor 0))
    (play kick
      :freq 50
      :amp floor
      :dur 0.3
      :punch 0.7))
  (when (and drums
          (>
            (* electro
              (cycle
                (list 1 0 0 0 0 0 1 0 0 0 1 0 0 1 0
                      0)))
            0))
    (play kick
      :freq 54
      :amp electro
      :dur 0.24
      :punch 0.9))
  (when (>
          (* stutter
            (cycle
              (list 1 0 0 0 1 0 0 0 1 0 0 0 1 0 1 1
                    1 0 0 0 1 0 0 0 1 1 1 1 1 1 1 1)))
          0)
    (play kick
      :freq 50
      :amp stutter
      :dur 0.2
      :punch 0.8)))
(when (and
        (= section 7)
        (or (> bar 3) (> (cycle (list 1 0 1 1)) 0)))
  (play kick
    :freq 56
    :amp (* 0.8 (cycle (list 1 0.75 0.88 0.75)))
    :dur 0.16
    :punch 1
    :pan (cycle (list -0.12 0.12))))
(when (= (mod clock 1152) 896)
  (play kick
    :freq 38
    :amp 0.5
    :dur 1.3
    :punch 1))
(when (or fill
        (and (= section 7) (> (mod clock 64) 59)))
  (play kick
    :freq (cycle (list 170 140 110 85))
    :amp 0.36
    :dur 0.22
    :punch 0.25
    :pan (cycle (list -0.5 -0.2 0.2 0.5)))))", 16)},
        {made(R"((let ((hands (at (list 0 0 1 0 1 0 0 0 1.1) section))
      (zap (at (list 0.8 1 0 1 0 0.5 1 0 0) section)))
  (when (and
          (> hands 0)
          (>
            (cycle
              (list 0 0 0 0 1 0 0 0 0 0 0 0 1 0 1 0))
            0))
    (play clap
      :freq 1200
      :amp (* 0.5 hands)))
  (when (and
          (and drums (> zap 0))
          (zmod (+ clock 4) 8))
    (play noise
      :freq 2600
      :amp (* 0.22 zap)
      :dur 0.09)
    (play clap
      :freq 2400
      :amp (* 0.2 zap)
      :dur 0.08)))
(when (and
        (= section 7)
        (or
          (= (mod clock 16) 8)
          (and (= bar 7) (zmod (+ clock 1) 2))))
  (play clap :freq 900 :amp 0.8 :dur 0.22)
  (play noise :freq 3200 :amp 0.25 :dur 0.2)
  (play kick
    :freq 175
    :amp 0.55
    :dur 0.16
    :punch 0.4))
(when fill
  (play clap
    :freq 1700
    :amp (* 0.08 (- (mod clock 128) 120))
    :dur 0.1)))", 16)},
        {made(R"((let ((level (at
               (list 0.6 1 1.2 1.1 1.3 0 1.1 0 1.4)
               section))
      (bells (at (list 0 0 1 0 1 0.5 0 0 1) section)))
  (when (and drums (> level 0))
    (play hat
      :amp (* level
             (cycle (list 0.16 0.06 0.11 0.06)))
      :dur 0.04
      :pan 0.25))
  (when (and (zmod (+ clock 2) 4) (> level 1.15))
    (play hat
      :freq 6500
      :amp (* 0.22 level)
      :dur 0.16
      :pan -0.2))
  (when (and (zmod clock 2) (> bells 0))
    (play hat
      :freq 12000
      :amp (* 0.1 bells (cycle (list 1 0 0.6 0)))
      :dur 0.09
      :pan -0.5)))
(when (and (= section 7) (zmod clock 4))
  (play hat
    :freq 2600
    :amp (cycle
           (list 0.44 0 0 0 0.34 0 0 0 0.4 0 0 0
                 0.34 0 0 0))
    :dur 0.5
    :pan -0.3)))", 16)},
        {made(R"((let ((level (at
               (list 0 0.9 1 0.9 1 0 0.8 0 1.1)
               section))
      (filter (at
                (list 300 420 650 460 700 380 340 0
                      800)
                section))
      (step (cycle
              (list 0 0 0 12 0 0 12 0 0 0 0 12 0 12
                    7 12)))
      (push (cycle (list 2 0 1 1 0 1 2 1)))
      (duck (if (heard 1) 0.7 1)))
  (when (> (* push level) 0)
    (play acid
      :freq (* 110 (pow 2 (/ (+ root step) 12)))
      :amp (* 0.16 push level duck)
      :dur 0.17
      :cutoff filter
      :res 0.35
      :env (+ 1 push)
      :wave 0.4))
  (when (and (= kind 2) (zmod clock 16))
    (play acid
      :freq (* 110
              (pow 2
                (/
                  (at
                    (list 0 -1 -2 -3 -4 -5 2 -5)
                    bar)
                  12)))
      :amp 0.22
      :dur 1.9
      :cutoff 480
      :res 0.2
      :env 1
      :wave 0.3))))", 16)},
        {made(R"((let ((line (list 0 7 12 7 4 7 12 7 0 7 12 19 12 7 4
                  7)))
  (let ((level (at
                 (list 1 0.5 0.7 0.8 0.7 0.4 1 0 0.9)
                 section))
        (bright (at
                  (list 450 1100 2200 1400 2400 900
                        1500 0 3000)
                  section))
        (open (at (list 6 1 1 1 1 1 2 0 1) section))
        (arp line))
    (when (> level 0)
      (play pulse
        :freq (* 220
                (pow 2
                  (/
                    (+ root
                      (-
                        (at arp clock)
                        (if (= (at arp clock) 4)
                          minor
                          0)))
                    12)))
        :amp (* 0.24 level)
        :dur 0.14
        :cutoff (* bright
                  (pow open (/ (mod clock 128) 128)))
        :width 0.18
        :pan -0.35)
      (play pulse
        :freq (* 220
                (pow 2
                  (/
                    (+ root
                      (-
                        (at arp (+ clock 13))
                        (if (=
                              (at arp (+ clock 13))
                              4)
                          minor
                          0)))
                    12)))
        :amp (* 0.1 level)
        :dur 0.14
        :cutoff (* 0.6
                  bright
                  (pow open (/ (mod clock 128) 128)))
        :width 0.18
        :pan 0.55)))))", 16)},
        {made(R"((let ((level (at
               (list 0 0.9 1 1 1 1 0 0 1.1)
               section))
      (verse (list 19 0 16 19 0 16 14 12 16 0 0 12 0
                   9 12 0 17 0 21 17 0 12 14 0 14 0
                   0 11 14 19 0 0))
      (chorus (list 21 0 24 21 19 0 23 19 19 0 16 19
                    21 0 0 16 17 0 21 17 19 0 23 26
                    24 0 0 19 16 0 12 0))
      (middle (list 19 0 16 0 19 0 16 0 19 0 22 19
                    21 0 0 17 20 0 0 17 19 0 16 12
                    14 0 18 21 19 0 0 0)))
  (when (and
          (and (= kind 0) (> level 0))
          (and
            (zmod clock 2)
            (> (at verse eighth) 0)))
    (play acid
      :freq (* 220 (pow 2 (/ (at verse eighth) 12)))
      :amp (* 0.25 level)
      :dur 0.23
      :cutoff 1500
      :res 0.1
      :env 1
      :wave 1
      :pan -0.1)
    (play pulse
      :freq (* 440 (pow 2 (/ (at verse eighth) 12)))
      :amp (* 0.1 level)
      :dur 0.3
      :cutoff 3000
      :width 0.3
      :pan 0.25))
  (when (and
          (= kind 1)
          (and
            (zmod clock 4)
            (> (at chorus quarter) 0)))
    (play acid
      :freq (* 220
              (pow 2 (/ (at chorus quarter) 12)))
      :amp (* 0.24 level)
      :dur 0.46
      :cutoff 1900
      :res 0.1
      :env 1
      :wave 1
      :pan -0.1)
    (play pulse
      :freq (* 440
              (pow 2 (/ (at chorus quarter) 12)))
      :amp (* 0.12 level)
      :dur 0.6
      :cutoff 3400
      :width 0.3
      :pan 0.25))
  (when (and
          (= kind 2)
          (and
            (zmod clock 4)
            (> (at middle quarter) 0)))
    (play sine
      :freq (* 220
              (pow 2 (/ (at middle quarter) 12)))
      :amp 0.25
      :dur 1.3
      :pan -0.1)
    (play sine
      :freq (* 440
              (pow 2 (/ (at middle quarter) 12)))
      :amp 0.08
      :dur 1
      :pan 0.4))))", 16)},
        {made(R"((let ((aah (at
             (list 0 0 1 0.4 1 0.8 0 0 1.1)
             section))
      (ooh (at (list 0 0 1 0 1 0 0 0 1) section))
      (high (at (list 0 0 0 0 0.6 0 0 0 1) section))
      (harmony (list 17 0 21 17 14 0 19 14 16 0 11
                     16 16 0 0 12 14 0 17 14 14 0 19
                     23 19 0 0 16 12 0 7 0))
      (falsetto (list 24 23 23 21 21 19 19 16)))
  (when (and (> aah 0) (zmod clock 16))
    (play pad
      :freq (* 220 (pow 2 (/ root 12)))
      :amp (* 0.17 aah)
      :dur 2.6
      :cutoff 1600)
    (play pad
      :freq (* 220
              (pow 2 (/ (+ root (- 4 minor)) 12)))
      :amp (* 0.15 aah)
      :dur 2.6
      :pan -0.6
      :cutoff 1800)
    (play pad
      :freq (* 220 (pow 2 (/ (+ root 7) 12)))
      :amp (* 0.15 aah)
      :dur 2.6
      :pan 0.6
      :cutoff 1800))
  (when (and
          (> ooh 0)
          (and
            (zmod clock 4)
            (> (at harmony quarter) 0)))
    (play sine
      :freq (* 220
              (pow 2 (/ (at harmony quarter) 12)))
      :amp (* 0.2 ooh)
      :dur 0.9
      :pan 0.35))
  (when (and (> high 0) (zmod clock 16))
    (play sine
      :freq (* 220 (pow 2 (/ (at falsetto bar) 12)))
      :amp (* 0.13 high)
      :dur 1.9
      :pan -0.4))))", 16),
         made(R"((when (below)
  (play noise
    :freq 8000
    :amp 0.03
    :dur 0.35
    :pan 0.3)))", 16)},
        {made(R"((let ((level (at (list 0 0 0 0.5 0 0 1 0 0) section))
      (hook (list 19 19 19 16 19 0 16 14 16 16 16 14
                  16 0 21 0 21 21 21 19 21 0 24 0 23
                  23 23 21 19 0 14 0)))
  (when (and
          (> level 0)
          (and
            (zmod clock 2)
            (> (at hook eighth) 0)))
    (play acid
      :freq (* 110 (pow 2 (/ (at hook eighth) 12)))
      :amp (* 0.2 level)
      :dur 0.26
      :cutoff 1100
      :res 0.15
      :env 1.5
      :wave 0.2
      :pan -0.3)
    (play acid
      :freq (* 110.8
              (pow 2 (/ (at hook eighth) 12)))
      :amp (* 0.16 level)
      :dur 0.26
      :cutoff 1100
      :res 0.15
      :env 1.5
      :wave 0.2
      :pan 0.3))))", 16)},
        {made(R"((let ((level (at
               (list 1 0.5 0 0.6 0 0 1 0 0.5)
               section)))
  (when (and
          (> level 0)
          (> (cycle (list 1 0 0 1 0 0 1 0 0 0 1)) 0))
    (play sine
      :freq (* 440
              (pow 2
                (/
                  (cycle
                    (list 12 19 14 21 16 24 19))
                  12)))
      :amp (* 0.15 level)
      :dur 0.07
      :pan (rand -0.7 0.7))))
(when (and (= kind 1) (= (mod clock 128) 0))
  (play hat
    :freq 5000
    :amp 0.5
    :dur 1.5
    :pan 0.3)
  (play noise
    :freq 9000
    :amp 0.2
    :dur 2
    :pan -0.3))
(when (and
        (and (= section 6) (> bar 5))
        (zmod clock 2))
  (play noise
    :freq (* 600
            (pow 16 (/ (- (mod clock 128) 96) 32)))
    :amp (* 0.2 (/ (- (mod clock 128) 96) 32))
    :dur 0.14
    :pan (rand -0.6 0.6))))", 16)},
        {made(R"((let ((line (list 12 7 4 7 12 7 0 7 12 19 12 7 4 7 0
                  7)))
  (when (zmod (+ clock 2) 4)
    (play hat
      :freq 13000
      :amp 0.2
      :dur 0.12
      :pan 0.6))
  (when (zmod clock 16)
    (play sine
      :freq (* 880 (pow 2 (/ (+ root 7) 12)))
      :amp 0.06
      :dur 0.5
      :pan 0.5))
  (when (= (mod clock 1152) 1151)
    (park self))))", 16, true)},
    }, {made("(list 0 12 0 12 7 12 7 12 4 12 4 12 7 12 7 12)", 16), made("(list 0 0 12 12 0 0 12 0 7 7 12 12 7 7 12 7)", 16)},
    {{0, 11}, {0, 5}, {4, 1}}, 0, {u"conductor"_s, u"kick"_s, u"claps"_s, u"hats"_s, u"bass"_s, u"arpeggio"_s, u"verse"_s, u"voices"_s, u"hook"_s, u"sparks"_s, u"chimes"_s});
}

static Document arpeggiosInPhase() {
    return ported(132, {
        {made(R"((share ((section (/
                   (-
                     (mod clock 1024)
                     (mod clock 128))
                   128))
        (bar (/
               (- (mod clock 128) (mod clock 16))
               16))
        (eighth (/ (- clock (mod clock 2)) 2))
        (turn (/
                (- (mod clock 128) (mod clock 32))
                32))
        (low (at (list 0 0 -2 -2) turn))
        (mid (at (list 3 3 3 2) turn))
        (top (at (list 7 8 7 7) turn))
        (deep (at (list 0 -4 -9 -5) turn))
        (chord (list low
                 mid
                 top
                 (+ low 12)
                 (+ mid 12)
                 (+ top 12)))
        (pattern (list 7 10 12 5 7 15 12 10 5 12 7
                       10))
        (together (> (mod clock 1024) 191))
        (phase (if (> (mod clock 1024) 191)
                 (/
                   (-
                     (- (mod clock 1024) 192)
                     (mod clock 64))
                   64)
                 0))))
(when (= (mod clock 128) 48)
  (handover (of 1 line) (of 2 line) 16))
(when (= (mod clock 1024) 895) (wake 1)))", 16)},
        {made(R"((let ((level (at
               (list 0.8 0.8 0.8 0.8 0.4 0 0.8 0.9)
               section)))
  (when (and
          (and (> level 0) (zmod clock 2))
          (or (> section 0) (> bar 3)))
    (play sine
      :freq (* 220
              (pow 2
                (/ (at (list top mid) eighth) 12)))
      :amp (* 0.25 level)
      :dur 0.32
      :pan 0.3))))", 16)},
        {made(R"((let ((line (list 0 1 2 0 1 2)))
  (let ((level (at
                 (list 1 1 0.8 0.8 0.4 0.6 0.9 1)
                 section))
        (figure line))
    (when (> level 0)
      (play pulse
        :freq (* 110
                (pow 2
                  (/
                    (at chord (at figure clock))
                    12)))
        :amp (* 0.25 level)
        :dur 0.2
        :cutoff 1800
        :width 0.4
        :pan -0.2)
      (play sine
        :freq (* 110
                (pow 2
                  (/
                    (at chord (at figure clock))
                    12)))
        :amp (* 0.16 level)
        :dur 0.2
        :pan -0.1)))))", 16)},
        {made(R"((let ((level (at (list 0 1 1 1 0.6 0.8 1 1) section))
      (pedal (at (list 0 0 0 0.7 0 0 0.8 1) section)))
  (when (and (> level 0) (zmod clock 32))
    (play pad
      :freq (* 55 (pow 2 (/ deep 12)))
      :amp (* 0.4 level)
      :dur 4.2
      :cutoff 900)
    (play pad
      :freq (* 55 (pow 2 (/ (+ deep 7) 12)))
      :amp (* 0.24 level)
      :dur 4.2
      :cutoff 1100
      :pan 0.3))
  (when (and (> pedal 0) (zmod clock 2))
    (play acid
      :freq (* 55 (pow 2 (/ deep 12)))
      :amp (* 0.22 pedal)
      :dur 0.2
      :cutoff 600
      :res 0.1
      :env 1
      :wave 1))))", 16)},
        {made(R"((let ((count (at (list 0 2 3 4 0 5 6 6) section)))
  (when (and (> count 0) (zmod clock 2))
    (play pulse
      :freq (* 220
              (pow 2
                (/ (at chord (mod eighth count)) 12)))
      :amp 0.2
      :dur 0.35
      :cutoff 2400
      :width 0.5
      :pan 0.1))))", 16)},
        {made(R"((let ((level (at (list 0 1 1 1 1 1 1 1) section)))
  (when (and together (> level 0))
    (play sine
      :freq (* 220
              (pow 2 (/ (at pattern clock) 12)))
      :amp (* 0.23 level)
      :dur 0.22
      :pan -0.6)
    (play sine
      :freq (* 440
              (pow 2 (/ (at pattern clock) 12)))
      :amp (* 0.09 level)
      :dur 0.08
      :pan -0.6))))", 16),
         made(R"((when (below)
  (play noise
    :freq 5000
    :amp 0.02
    :dur 0.03
    :pan -0.6)))", 16)},
        {made(R"((let ((level (at (list 0 1 1 1 1 1 1 1) section)))
  (when (and together (> level 0))
    (play sine
      :freq (* 220
              (pow 2
                (/ (at pattern (+ clock phase)) 12)))
      :amp (* 0.23 level)
      :dur 0.22
      :pan 0.6)
    (play sine
      :freq (* 440
              (pow 2
                (/ (at pattern (+ clock phase)) 12)))
      :amp (* 0.09 level)
      :dur 0.08
      :pan 0.6))))", 16)},
        {made(R"((let ((level (at (list 0 0 0 0 1 1 0 0.8) section))
      (hands (list 1 1 1 0 1 1 0 1 0 1 1 0)))
  (when (and (> level 0) (zmod clock 2))
    (when (> (at hands eighth) 0)
      (play clap
        :freq 1100
        :amp (* 0.2 level)
        :dur 0.12
        :pan -0.4))
    (when (> (at hands (+ eighth phase)) 0)
      (play clap
        :freq 1700
        :amp (* 0.2 level)
        :dur 0.12
        :pan 0.4)))))", 16)},
        {made(R"((let ((line (list 0 2 4 2 1 3)))
  (when (zmod clock 4)
    (play sine
      :freq (* 440
              (pow 2
                (/
                  (at chord
                    (+ 3
                      (mod
                        (/
                          (- clock (mod clock 4))
                          4)
                        3)))
                  12)))
      :amp 0.08
      :dur 0.5
      :pan 0.5))
  (when (= (mod clock 1024) 1023)
    (park self))))", 16, true)},
    }, {made("(list 0 1 2 3 2 1)", 16), made("(list 0 2 1 3 2 4)", 16)},
    {{0, 9}, {0, 2}}, 0, {u"conductor"_s, u"top line"_s, u"arpeggio"_s, u"bass"_s, u"counting"_s, u"figure"_s, u"figure, drifting"_s, u"claps"_s, u"chimes"_s});
}

const QList<Example> &portedPieces() {
    static const QList<Example> all = {
        {"first-gesture", "First gesture", firstGesture},
        {"computed-controls", "Computed controls", computedControls},
        {"rotating-list", "Rotating list", rotatingList},
        {"acid", "Acid", acid},
        {"electropop", "Electropop", electropop},
        {"arpeggios-in-phase", "Arpeggios in phase", arpeggiosInPhase},
    };
    return all;
}

}
