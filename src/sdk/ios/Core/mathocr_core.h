// The C++ (src/vision_pipeline and src/sdk/shared) for Swift, which can't call C++ everywhere.
// Every char* that's returned must be freed with mathocr_free().
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MATHOCR_API __attribute__((visibility("default")))

#ifdef __cplusplus
extern "C" {
#endif

MATHOCR_API void mathocr_free(char* text);

// ---------- engine ----------

// 4 bytes a pixel, blue first, the right way up. Rows are `stride` bytes apart.
typedef struct {
    const uint8_t* bgra;
    int width, height, stride;
} mathocr_picture;

// The model is inside. NULL if it can't be loaded.
MATHOCR_API void* mathocr_engine_new(void);
MATHOCR_API void mathocr_engine_delete(void* engine);
// The exercises as JSON; see toJson(). NULL if it failed.
MATHOCR_API char* mathocr_read(void* engine, mathocr_picture picture);

// ---------- focus.h ----------

typedef struct {
    char* latex;  // NULL: no exercise
    double x, y, width, height;  // 0 to 1, across and down the picture
    bool tapped;
} mathocr_target;

MATHOCR_API void* mathocr_focus_new(void);
MATHOCR_API void mathocr_focus_delete(void* focus);
MATHOCR_API mathocr_target mathocr_focus_look(void* focus, void* engine, mathocr_picture picture, int max_pieces);
MATHOCR_API mathocr_target mathocr_focus_tap(void* focus, double x, double y);

// ---------- editor.h ----------

MATHOCR_API char* mathocr_drawing(const char* latex);
MATHOCR_API void* mathocr_editor_new(const char* latex);
MATHOCR_API void mathocr_editor_delete(void* editor);
MATHOCR_API char* mathocr_editor_state(void* editor);
MATHOCR_API void mathocr_editor_press(void* editor, const char* key);
MATHOCR_API void mathocr_editor_place(void* editor, int row, int fraction, bool bottom, int index, bool selected);

#ifdef __cplusplus
}
#endif
