#include "cnn/net.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include <net.h>
#include "mathocr.h"

namespace mathocr {

struct SymbolNet::Impl {
    std::vector<uint8_t> bin;  // ncnn reads the weights from here, so it must outlive the net
    ncnn::Net net;
    bool ok = false;
};

SymbolNet::SymbolNet(const std::string& paramPath, const std::string& binPath) : impl(new Impl) {
    impl->net.opt.num_threads = 1;  // the model is tiny: more threads only add overhead
    impl->ok = impl->net.load_param(paramPath.c_str()) == 0 && impl->net.load_model(binPath.c_str()) == 0;
}

SymbolNet::SymbolNet(const std::string& param, std::vector<uint8_t> bin) : impl(new Impl) {
    impl->bin = std::move(bin);
    impl->net.opt.num_threads = 1;
    impl->ok = !impl->bin.empty() && impl->net.load_param_mem(param.c_str()) == 0 && impl->net.load_model(impl->bin.data()) > 0;
}

SymbolNet::~SymbolNet() = default;

bool SymbolNet::ok() const { return impl->ok; }

std::array<float, kClassCount> SymbolNet::run(const std::vector<uint8_t>& image) const {
    std::array<float, kClassCount> p{};
    ncnn::Mat in(kGlyphSize, kGlyphSize, 1), scores;
    for (int y = 0; y < kGlyphSize; y++)
        for (int x = 0; x < kGlyphSize; x++) in.channel(0).row(y)[x] = image[y * kGlyphSize + x] / 255.f;
    ncnn::Extractor ex = impl->net.create_extractor();
    ex.input("in0", in);
    if (ex.extract("out0", scores) != 0 || scores.w != kClassCount) return p;
    float top = *std::max_element((float*)scores, (float*)scores + kClassCount), sum = 0;
    for (int i = 0; i < kClassCount; i++) sum += p[i] = std::exp(scores[i] - top);
    for (float& v : p) v /= sum;
    return p;
}

}  // namespace mathocr
