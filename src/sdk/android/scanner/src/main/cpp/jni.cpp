// What Kotlin calls; see Native.kt.
#include <android/bitmap.h>
#include <jni.h>
#include <cmath>
#include <optional>
#include <string>
#include <vector>
#include "editor.h"
#include "focus.h"
#include "mathocr.h"

using namespace mathocr;

#define CALL(type, name) extern "C" JNIEXPORT type JNICALL Java_com_mathocr_Native_##name

static std::vector<uint8_t> bytes(JNIEnv* env, jbyteArray array) {
    std::vector<uint8_t> out(env->GetArrayLength(array));
    env->GetByteArrayRegion(array, 0, jsize(out.size()), reinterpret_cast<jbyte*>(out.data()));
    return out;
}

static std::string text(JNIEnv* env, jstring s) {
    const char* chars = env->GetStringUTFChars(s, nullptr);
    std::string out = chars ? chars : "";
    if (chars) env->ReleaseStringUTFChars(s, chars);
    return out;
}

static jstring text(JNIEnv* env, const std::string& s) { return env->NewStringUTF(s.c_str()); }

// Nothing, if the bitmap can't be read.
static std::optional<std::vector<Exercise>> read(JNIEnv* env, jlong engine, jobject bitmap, size_t maxPieces) {
    AndroidBitmapInfo info;
    void* pixels = nullptr;
    if (AndroidBitmap_getInfo(env, bitmap, &info) != 0 || info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 ||
        AndroidBitmap_lockPixels(env, bitmap, &pixels) != 0)
        return std::nullopt;
    bool locked = true;
    try {  // such as out of memory: never crash the app that we're in
        const int w = int(info.width), h = int(info.height);
        std::vector<uint8_t> rgb(size_t(w) * h * 3);
        for (int y = 0; y < h; y++) {
            const uint8_t* from = static_cast<const uint8_t*>(pixels) + size_t(y) * info.stride;
            uint8_t* to = &rgb[size_t(y) * w * 3];
            // Anything see-through is on white paper.
            for (int x = 0; x < w; x++, from += 4)
                for (int c = 0; c < 3; c++) *to++ = uint8_t(from[c] + 255 - from[3]);
        }
        AndroidBitmap_unlockPixels(env, bitmap);
        locked = false;
        return reinterpret_cast<Engine*>(engine)->read(rgb.data(), w, h, w * 3, maxPieces);
    } catch (...) {
        if (locked) AndroidBitmap_unlockPixels(env, bitmap);
        return std::nullopt;
    }
}

// ---------- engine ----------

// Returns the engine, or 0 if the model is bad.
CALL(jlong, newEngine)(JNIEnv* env, jobject, jbyteArray param, jbyteArray bin) {
    std::vector<uint8_t> p = bytes(env, param);
    auto* engine = new Engine(std::string(p.begin(), p.end()), bytes(env, bin));
    if (engine->ok()) return reinterpret_cast<jlong>(engine);
    delete engine;
    return 0;
}

// Returns the exercises as JSON, with boxes `scale` times larger than in the bitmap. Null if the bitmap can't be read.
CALL(jstring, read)(JNIEnv* env, jobject, jlong engine, jobject bitmap, jdouble scale) {
    auto exercises = read(env, engine, bitmap, 0);
    if (!exercises) return nullptr;
    for (auto& e : *exercises)
        for (int* v : {&e.box.x, &e.box.y, &e.box.w, &e.box.h}) *v = int(std::lround(*v * scale));
    return text(env, toJson(*exercises));
}

// ---------- focus ----------

// x, y, width and height, 0 to 1, then 1 if it was tapped. `latex[0]` gets its LaTeX. Null if there's none.
static jdoubleArray give(JNIEnv* env, const Focus* focus, const std::optional<Target>& t, jobjectArray latex) {
    if (!t) return nullptr;
    jstring s = text(env, t->latex);
    env->SetObjectArrayElement(latex, 0, s);
    const double all[] = {t->x, t->y, t->w, t->h, focus->tapped() ? 1.0 : 0.0};
    jdoubleArray out = env->NewDoubleArray(5);
    if (out) env->SetDoubleArrayRegion(out, 0, 5, all);
    return out;
}

CALL(jlong, newFocus)(JNIEnv*, jobject) { return reinterpret_cast<jlong>(new Focus); }
CALL(void, deleteFocus)(JNIEnv*, jobject, jlong focus) { delete reinterpret_cast<Focus*>(focus); }

CALL(jdoubleArray, look)(JNIEnv* env, jobject, jlong focus, jlong engine, jobject bitmap, jint maxPieces, jobjectArray latex) {
    auto* f = reinterpret_cast<Focus*>(focus);
    AndroidBitmapInfo info;
    if (AndroidBitmap_getInfo(env, bitmap, &info) != 0) return nullptr;
    auto exercises = read(env, engine, bitmap, size_t(maxPieces));
    return give(env, f, f->look(exercises.value_or(std::vector<Exercise>{}), int(info.width), int(info.height)), latex);
}

CALL(jdoubleArray, tap)(JNIEnv* env, jobject, jlong focus, jdouble x, jdouble y, jobjectArray latex) {
    auto* f = reinterpret_cast<Focus*>(focus);
    return give(env, f, f->tap(x, y), latex);
}

// ---------- editor ----------

CALL(jstring, drawing)(JNIEnv* env, jobject, jstring latex) { return text(env, drawing(text(env, latex))); }
CALL(jlong, newEditor)(JNIEnv* env, jobject, jstring latex) { return reinterpret_cast<jlong>(new Editor(text(env, latex))); }
CALL(void, deleteEditor)(JNIEnv*, jobject, jlong editor) { delete reinterpret_cast<Editor*>(editor); }
CALL(jstring, state)(JNIEnv* env, jobject, jlong editor) { return text(env, reinterpret_cast<Editor*>(editor)->state()); }
CALL(void, press)(JNIEnv* env, jobject, jlong editor, jstring key) { reinterpret_cast<Editor*>(editor)->press(text(env, key)); }
CALL(void, place)(JNIEnv*, jobject, jlong editor, jint row, jint fraction, jboolean bottom, jint index, jboolean selected) {
    reinterpret_cast<Editor*>(editor)->place({row, fraction, bottom == JNI_TRUE, index, selected == JNI_TRUE});
}
