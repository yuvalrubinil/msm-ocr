#include <cstdio>
#include "mathocr.h"

namespace mathocr {

std::string toJson(const std::vector<Exercise>& exercises, bool details) {
    std::string s = "{\"exercises\": [";
    auto quoted = [](const std::string& v) {
        std::string r = "\"";
        for (char c : v) r += c == '\\' ? "\\\\" : std::string(1, c);  // only LaTeX needs escaping
        return r + "\"";
    };
    auto box = [](const Box& b) {
        char buf[64];
        snprintf(buf, sizeof buf, "[%d, %d, %d, %d]", b.x, b.y, b.w, b.h);
        return std::string(buf);
    };
    auto decimal = [](float v) { return std::to_string(int(v * 100 + .5f) / 100) + "." + std::to_string(int(v * 100 + .5f) % 100 + 100).substr(1); };
    auto list = [&](const std::vector<std::string>& v) {
        std::string r = "[";
        for (size_t i = 0; i < v.size(); i++) r += (i ? ", " : "") + quoted(v[i]);
        return r + "]";
    };
    auto orNull = [&](const std::string& v) { return v.empty() ? "null" : quoted(v); };
    for (size_t i = 0; i < exercises.size(); i++) {
        const Exercise& e = exercises[i];
        s += std::string(i ? ",\n  " : "\n  ") + "{\"latex\": " + quoted(e.latex) + ", \"box\": " + box(e.box) + ", \"confidence\": " + decimal(e.confidence);
        if (details)
            s += ", \"text\": " + quoted(e.text) + ", \"operands\": " + list(e.operands) + ", \"operators\": " + list(e.operators) + ", \"answer\": " + orNull(e.answer);
        s += "}";
    }
    return s + "]}";
}

}  // namespace mathocr
