#include "focus.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace mathocr {

namespace {

const double kTouch = .04;   // a tap this close to an exercise is on it: a finger isn't exact. Next to the shorter side
const double kSame = .15;    // the tapped exercise, in the next picture, overlaps where it was by this much at least
const int kPatience = 10;    // after this many pictures without it, forget the tap

double overlap(const Target& a, const Target& b) {
    double w = std::min(a.x + a.w, b.x + b.w) - std::max(a.x, b.x), h = std::min(a.y + a.h, b.y + b.h) - std::max(a.y, b.y);
    if (w <= 0 || h <= 0) return 0;
    return w * h / (a.w * a.h + b.w * b.h - w * h);
}
const size_t kLast = 5;      // pictures that vote

}  // namespace

bool Focus::tapped() const {
    std::lock_guard<std::mutex> lock(mutex);
    return aimed;
}

std::optional<Target> Focus::look(const std::vector<Exercise>& exercises, int width, int height) {
    std::lock_guard<std::mutex> lock(mutex);
    page.clear();
    aspect = double(height) / width;
    for (const Exercise& e : exercises)
        page.push_back({e.latex, double(e.box.x) / width, double(e.box.y) / height, double(e.box.w) / width, double(e.box.h) / height, e.guessed});
    bool waiting = aimed && !found;
    std::optional<Target> t = pick();
    if (waiting && found) {
        // The tapped exercise, found at last: show it at once, as a tap does.
        last = {t, t};
        shown = t->latex;
        return t;
    }
    return settle(t);
}

std::optional<Target> Focus::tap(double x, double y) {
    std::lock_guard<std::mutex> lock(mutex);
    aimed = true, found = false, misses = 0;
    aimX = x, aimY = y;
    // Show it at once.
    std::optional<Target> now = pick();
    last.clear();
    if (now) last = {now, now};
    shown = now ? now->latex : "";
    return now;
}

std::optional<Target> Focus::pick() {
    // The exercise nearest a point, within reach. Of those under it, the one whose middle is nearest.
    auto nearest = [&](double px, double py, double reach, bool guesses) {
        std::optional<Target> best;
        double least = reach, mid = 1e9;
        for (const Target& t : page) {
            if (t.guessed && !guesses) continue;
            double dx = std::max({t.x - px, 0.0, px - t.x - t.w}), dy = std::max({t.y - py, 0.0, py - t.y - t.h}) * aspect;
            double far = std::hypot(dx, dy), m = std::hypot(t.x + t.w / 2 - px, (t.y + t.h / 2 - py) * aspect);
            if (far < least - 1e-9 || (far <= least + 1e-9 && m < mid)) best = t, least = far, mid = m;
        }
        return best;
    };
    if (aimed) {
        std::optional<Target> t;
        double scale = std::min(1.0, aspect);
        if (found) {
            // The same exercise, where it just was. Never a neighbor: a missed picture is only a miss.
            double most = kSame;
            for (const Target& c : page)
                if (double o = overlap(c, held); o > most) most = o, t = c;
        } else {
            // Under the finger, even if it's only maybe an exercise. Never one next to it: the user tapped this one.
            t = nearest(aimX, aimY, kTouch * scale, true);
        }
        if (t) {
            held = *t, found = true, misses = 0;
            return t;
        }
        if (++misses < kPatience) return std::nullopt;
        aimed = false;
    }
    return nearest(.5, .5, 1e9, false);
}

std::optional<Target> Focus::settle(const std::optional<Target>& seen) {
    last.insert(last.begin(), seen);
    if (last.size() > kLast) last.resize(kLast);
    std::map<std::string, int> votes;
    for (auto& t : last)
        if (t) votes[t->latex]++;
    // What's shown stays while it has two votes, unless something else is well ahead.
    auto count = [&](const std::string& latex) { return votes.count(latex) ? votes[latex] : 0; };
    std::string best = count(shown) > 1 ? shown : "";
    int needs = best.empty() ? 2 : count(best) + 2;
    for (auto& v : votes)
        if (v.second >= needs) best = v.first, needs = v.second + 1;
    shown = best;
    if (!best.empty())
        for (auto& t : last)
            if (t && t->latex == best) return t;
    return std::nullopt;
}

}  // namespace mathocr
