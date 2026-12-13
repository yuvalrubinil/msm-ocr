#pragma once
#include <array>
#include <memory>
#include <string>
#include <vector>
#include <cstdint>

namespace mathocr {

// In the order the CNN was trained with; see cnn/training/model.py.
const char kClasses[] = "0123456789+*/?()<>~#";  // "~" is ≈; "#" is reject, and stays last
const int kClassCount = 20;

// Names one glyph.
class SymbolNet {
public:
    SymbolNet(const std::string& paramPath, const std::string& binPath);
    SymbolNet(const std::string& param, std::vector<uint8_t> bin);  // the contents of the two files
    ~SymbolNet();
    bool ok() const;
    // image: kGlyphSize x kGlyphSize bytes. Returns the probability of every class.
    std::array<float, kClassCount> run(const std::vector<uint8_t>& image) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

}  // namespace mathocr
