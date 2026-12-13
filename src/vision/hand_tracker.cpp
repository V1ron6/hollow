#include "vision/hand_tracker.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <opencv2/imgproc.hpp>

namespace hollow::vision {
namespace {

constexpr int kPalmSize = 192;
constexpr int kHandSize = 224;
// Thresholds chosen on real webcam-style frames: a low palm threshold is safe because the landmark
// model's confidence verifies every detection (0 false accepts on hand-free images in testing).
constexpr float kPalmScoreThresh = 0.25f;
constexpr float kAcquireConf = 0.7f;  // landmark confidence to start following a hand
constexpr float kTrackConf = 0.5f;    // ...to keep following it

using Clock = std::chrono::steady_clock;
double msSince(Clock::time_point t) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t).count();
}

// SSD anchors for BlazePalm 192x192: 24x24 grid x2, then 12x12 grid x6 = 2016.
const std::vector<cv::Point2f>& anchors() {
    static const std::vector<cv::Point2f> a = [] {
        std::vector<cv::Point2f> v;
        v.reserve(2016);
        for (auto [n, rep] : std::initializer_list<std::pair<int, int>>{{24, 2}, {12, 6}})
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                    for (int r = 0; r < rep; ++r)
                        v.emplace_back((x + 0.5f) / n, (y + 0.5f) / n);
        return v;
    }();
    return a;
}

// NHWC float blob (the zoo ONNX models take NHWC).
cv::Mat toBlobNHWC(const cv::Mat& rgb8u) {
    cv::Mat f;
    rgb8u.convertTo(f, CV_32F, 1.0 / 255.0);  // new, continuous
    const int sz[] = {1, f.rows, f.cols, 3};
    cv::Mat blob(4, sz, CV_32F);
    std::memcpy(blob.ptr<float>(), f.ptr<float>(), f.total() * 3 * sizeof(float));
    return blob;
}

}  // namespace

HandTracker::HandTracker(const std::string& palmModelPath, const std::string& landmarkModelPath) {
    palmNet_ = cv::dnn::readNet(palmModelPath);
    handNet_ = cv::dnn::readNet(landmarkModelPath);
    for (auto* n : {&palmNet_, &handNet_}) {
        n->setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
        n->setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
    }
    palmOuts_ = palmNet_.getUnconnectedOutLayersNames();
    handOuts_ = handNet_.getUnconnectedOutLayersNames();
}

std::optional<Hand> HandTracker::track(const cv::Mat& bgr) {
    if (bgr.empty()) return std::nullopt;
    palmMs_ = landmarkMs_ = 0;

    auto toHand = [&](const std::array<Landmark, 21>& px) {
        Hand h;
        for (int i = 0; i < 21; ++i) {
            prev_[i] = {px[i].x, px[i].y};
            h[i] = {px[i].x / float(bgr.cols), px[i].y / float(bgr.rows), px[i].z / float(bgr.cols)};
        }
        return h;
    };

    // 1. Follow the hand from last frame's landmarks (no palm detection).
    if (tracking_) {
        const auto t0 = Clock::now();
        const Roi roi = roiFromLandmarks(prev_);
        if (valid(roi, bgr.cols, bgr.rows)) {
            if (const auto px = runRoi(bgr, roi, kTrackConf)) {
                std::array<Vec2, 21> cur;
                for (int i = 0; i < 21; ++i) cur[i] = {(*px)[i].x, (*px)[i].y};
                if (plausibleStep(prev_, cur)) {  // else: size jumped, the model latched onto something else
                    landmarkMs_ = msSince(t0);
                    return toHand(*px);
                }
            }
        }
        landmarkMs_ = msSince(t0);
        tracking_ = false;  // lost: fall through and detect again in this same frame
    }

    // 2. Find the hand.
    auto t0 = Clock::now();
    const auto palm = detectPalm(bgr);
    palmMs_ = msSince(t0);
    if (!palm) return std::nullopt;

    t0 = Clock::now();
    const Roi roi = roiFromPalm({palm->box[0].x, palm->box[0].y, palm->box[1].x, palm->box[1].y},
                                {palm->lm[0].x, palm->lm[0].y}, {palm->lm[2].x, palm->lm[2].y});
    std::optional<Hand> hand;
    if (valid(roi, bgr.cols, bgr.rows))
        if (const auto px = runRoi(bgr, roi, kAcquireConf)) {
            hand = toHand(*px);
            tracking_ = true;
        }
    landmarkMs_ += msSince(t0);
    return hand;
}

std::optional<std::array<Landmark, 21>> HandTracker::runRoi(const cv::Mat& bgr, const Roi& roi, float minConf) {
    // Output pixel (u,v) of the model input samples the frame at A*(u,v,1); outside the frame is black.
    const auto m = roiMatrix(roi, kHandSize);
    const cv::Matx23d A(m[0], m[1], m[2], m[3], m[4], m[5]);
    cv::Mat crop, rgb;
    cv::warpAffine(bgr, crop, A, {kHandSize, kHandSize}, cv::INTER_LINEAR | cv::WARP_INVERSE_MAP,
                   cv::BORDER_CONSTANT, cv::Scalar(0, 0, 0));
    cv::cvtColor(crop, rgb, cv::COLOR_BGR2RGB);

    handNet_.setInput(toBlobNHWC(rgb));
    std::vector<cv::Mat> outs;
    handNet_.forward(outs, handOuts_);
    if (outs.size() < 2 || outs[0].total() != 63 || outs[1].total() != 1) return std::nullopt;
    if (outs[1].ptr<float>()[0] < minConf) return std::nullopt;
    const float* L = outs[0].ptr<float>();

    std::array<Landmark, 21> px;
    const double k = roi.size / kHandSize;
    for (int i = 0; i < 21; ++i) {
        const Vec2 p = apply(m, L[3 * i], L[3 * i + 1]);
        if (!std::isfinite(p.x) || !std::isfinite(p.y)) return std::nullopt;
        px[i] = {float(p.x), float(p.y), float(L[3 * i + 2] * k)};
    }
    return px;
}

std::optional<HandTracker::Palm> HandTracker::detectPalm(const cv::Mat& bgr) {
    const int h = bgr.rows, w = bgr.cols;
    const float ratio = std::min(float(kPalmSize) / h, float(kPalmSize) / w);
    const int rh = int(h * ratio), rw = int(w * ratio);

    cv::Mat resized, padded, rgb;
    cv::resize(bgr, resized, {rw, rh});
    const int padH = kPalmSize - rh, padW = kPalmSize - rw;
    const int left = padW / 2, top = padH / 2;
    cv::copyMakeBorder(resized, padded, top, padH - top, left, padW - left, cv::BORDER_CONSTANT,
                       cv::Scalar(0, 0, 0));
    cv::cvtColor(padded, rgb, cv::COLOR_BGR2RGB);
    const cv::Point2f padBias(float(int(left / ratio)), float(int(top / ratio)));

    palmNet_.setInput(toBlobNHWC(rgb));
    std::vector<cv::Mat> outs;
    palmNet_.forward(outs, palmOuts_);
    if (outs.size() != 2) return std::nullopt;
    // (1,2016,18) boxes+landmarks and (1,2016,1) scores; identify by size.
    const cv::Mat& deltas = outs[0].total() > outs[1].total() ? outs[0] : outs[1];
    const cv::Mat& scores = outs[0].total() > outs[1].total() ? outs[1] : outs[0];
    const float* d = deltas.ptr<float>();
    const float* s = scores.ptr<float>();
    const auto& A = anchors();
    if (deltas.total() != A.size() * 18 || scores.total() != A.size()) return std::nullopt;

    // Single hand: take the best-scoring anchor (no NMS needed).
    size_t best = 0;
    float bestRaw = s[0];
    for (size_t i = 1; i < A.size(); ++i)
        if (s[i] > bestRaw) { bestRaw = s[i]; best = i; }
    const float score = 1.f / (1.f + std::exp(-bestRaw));
    if (score < kPalmScoreThresh) return std::nullopt;

    const float scale = float(std::max(w, h));
    const float* r = d + best * 18;
    const cv::Point2f a = A[best];
    const cv::Point2f c(r[0] / kPalmSize, r[1] / kPalmSize);
    const cv::Point2f half(r[2] / kPalmSize * 0.5f, r[3] / kPalmSize * 0.5f);

    Palm p;
    p.score = score;
    p.box[0] = (c - half + a) * scale - padBias;
    p.box[1] = (c + half + a) * scale - padBias;
    for (int i = 0; i < 7; ++i) {
        const cv::Point2f l(r[4 + 2 * i] / kPalmSize, r[5 + 2 * i] / kPalmSize);
        p.lm[i] = (l + a) * scale - padBias;
    }
    return p;
}

}  // namespace hollow::vision
