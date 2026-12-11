#include "mathocr_core.h"
#include <cstdlib>
#include <cstring>
#include <optional>
#include "editor.h"
#include "focus.h"
#include "mathocr.h"
#include "model.h"

using namespace mathocr;

static char* text(const std::string& s) { return strdup(s.c_str()); }

// Nothing if it failed, such as out of memory: never crash the app that we're in.
static std::optional<std::vector<Exercise>> read(void* engine, const mathocr_picture& p, size_t maxPieces) {
    if (!engine || p.width <= 0 || p.height <= 0) return std::nullopt;
    try {
        std::vector<uint8_t> rgb(size_t(p.width) * p.height * 3);
        uint8_t* to = rgb.data();
        for (int y = 0; y < p.height; y++) {
            const uint8_t* from = p.bgra + size_t(y) * p.stride;
            for (int x = 0; x < p.width; x++, from += 4) *to++ = from[2], *to++ = from[1], *to++ = from[0];
        }
        return static_cast<Engine*>(engine)->read(rgb.data(), p.width, p.height, p.width * 3, maxPieces);
    } catch (...) {
        return std::nullopt;
    }
}

static mathocr_target target(Focus* focus, const std::optional<Target>& t) {
    if (!t) return {};
    return {text(t->latex), t->x, t->y, t->w, t->h, focus->tapped()};
}

void mathocr_free(char* s) { free(s); }

void* mathocr_engine_new(void) {
    try {
        auto* engine = new Engine(std::string(kModelParam, kModelParam + sizeof kModelParam), std::vector<uint8_t>(kModelBin, kModelBin + sizeof kModelBin));
        if (engine->ok()) return engine;
        delete engine;
    } catch (...) {
    }
    return nullptr;
}

void mathocr_engine_delete(void* engine) { delete static_cast<Engine*>(engine); }

char* mathocr_read(void* engine, mathocr_picture picture) {
    auto exercises = read(engine, picture, 0);
    return exercises ? text(toJson(*exercises)) : nullptr;
}

void* mathocr_focus_new(void) { return new Focus; }
void mathocr_focus_delete(void* focus) { delete static_cast<Focus*>(focus); }

mathocr_target mathocr_focus_look(void* focus, void* engine, mathocr_picture picture, int max_pieces) {
    auto* f = static_cast<Focus*>(focus);
    auto exercises = read(engine, picture, size_t(max_pieces));
    return target(f, f->look(exercises.value_or(std::vector<Exercise>{}), picture.width, picture.height));
}

mathocr_target mathocr_focus_tap(void* focus, double x, double y) {
    auto* f = static_cast<Focus*>(focus);
    return target(f, f->tap(x, y));
}

char* mathocr_drawing(const char* latex) { return text(drawing(latex)); }
void* mathocr_editor_new(const char* latex) { return new Editor(latex); }
void mathocr_editor_delete(void* editor) { delete static_cast<Editor*>(editor); }
char* mathocr_editor_state(void* editor) { return text(static_cast<Editor*>(editor)->state()); }
void mathocr_editor_press(void* editor, const char* key) { static_cast<Editor*>(editor)->press(key); }
void mathocr_editor_place(void* editor, int row, int fraction, bool bottom, int index, bool selected) {
    static_cast<Editor*>(editor)->place({row, fraction, bottom, index, selected});
}
