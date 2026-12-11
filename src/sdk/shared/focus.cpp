#include "focus.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace mathocr {

namespace {

const double kFind = .15;    // how far from a tap to look for an exercise,
const double kFollow = .04;  // and how far from where it last was. Both next to the picture's shorter side
const int kPatience = 10;    // after this many pictures without it, forget the tap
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
        page.push_back({e.latex, double(e.box.x) / width, double(e.box.y) / height, double(e.box.w) / width, double(e.box.h) / height});
    return settle(pick());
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
    auto nearest = [&](double px, double py, double reach) {
        std::optional<Target> best;
        for (const Target& t : page) {
            double dx = std::max({t.x - px, 0.0, px - t.x - t.w}), dy = std::max({t.y - py, 0.0, py - t.y - t.h}) * aspect;
            double far = std::hypot(dx, dy);
            if (far < reach) best = t, reach = far;
        }
        return best;
    };
    if (aimed) {
        if (auto t = nearest(aimX, aimY, std::min(1.0, aspect) * (found ? kFollow : kFind))) {
            aimX = t->x + t->w / 2, aimY = t->y + t->h / 2;
            found = true, misses = 0;
            return t;
        }
        if (++misses < kPatience) return std::nullopt;
        aimed = false;
    }
    return nearest(.5, .5, 1e9);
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
