// Copyright (c) 2026 hzedge. All Rights Reserved.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#ifndef MOD_AUDIO_MFCC_FRONTEND_H
#define MOD_AUDIO_MFCC_FRONTEND_H

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace mod_audio
{

// ---- 前端配置常量（rfft 函数本身不依赖这些具体值）----
constexpr std::int32_t kWindowSize   = 640;   // 40ms @16k
constexpr std::int32_t kWindowStride = 320;   // 20ms
constexpr std::int32_t kNumFrames    = 49;
constexpr std::int32_t kNumMfcc      = 10;
constexpr std::int32_t kFeatureCount = kNumFrames * kNumMfcc;   // 490
constexpr std::int32_t kFftLength    = 1024;                    // 2 的幂
constexpr std::int32_t kFftBins      = kFftLength / 2 + 1;      // 513
constexpr std::int32_t kNumMelBins   = 40;
constexpr float kLowerFreq       = 20.0f;
constexpr float kUpperFreq       = 4000.0f;
constexpr float kFilterbankFloor = 1e-12f;
constexpr float kPi = 3.14159265358979323846f;

inline std::int32_t nextPow2(std::int32_t n)
{
    std::int32_t p = 1;
    while (p < n) p <<= 1;
    return p;
}

// ---- 通用 radix-2 复数 FFT（float，原地），n 为 2 的幂 ----
inline void fftFloat(std::complex<float>* a, std::int32_t n)
{
    for (std::int32_t i = 1, j = 0; i < n; ++i)
    {
        std::int32_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (std::int32_t len = 2; len <= n; len <<= 1)
    {
        const float ang = -2.0f * kPi / len;
        const std::complex<float> wlen(std::cos(ang), std::sin(ang));
        for (std::int32_t i = 0; i < n; i += len)
        {
            std::complex<float> w(1.0f, 0.0f);
            for (std::int32_t k = 0; k < len / 2; ++k)
            {
                const std::complex<float> u = a[i + k];
                const std::complex<float> v = a[i + k + len / 2] * w;
                a[i + k]          = u + v;
                a[i + k + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
}

// ---- MFCC 前端（与 TF audio_spectrogram + mfcc 等价）----
class MfccFrontend
{
public:
    MfccFrontend()
    {
        initHann();
        initMelFilterbank();
        initDct();
        mel_.resize(kNumMelBins);
        ensureRfftBuffers(kFftLength);
    }

    void compute(const float* pcm, float* out)
    {
        for (std::int32_t f = 0; f < kNumFrames; ++f)
        {
            const float* frame = pcm + f * kWindowStride;

            // 1) 加窗 + 补零（复用 rfftIn_）
            for (std::int32_t n = 0; n < kWindowSize; ++n)
                rfftIn_[n] = frame[n] * hann_[n];
            std::fill(rfftIn_.begin() + kWindowSize, rfftIn_.end(), 0.0f);

            // 2) 通用实数 FFT → 复 bin
            rfft(rfftIn_.data(), rfftOut_.data(), kFftLength);

            // 3) 功率谱
            for (std::int32_t k = 0; k < kFftBins; ++k)
            {
                const std::complex<float>& X = rfftOut_[k];
                power_[k] = X.real() * X.real() + X.imag() * X.imag();
            }

            // 4) Mel 滤波（复用 mel_）
            std::fill(mel_.begin(), mel_.end(), 0.0f);
            for (std::int32_t i = startIndex_; i <= endIndex_; ++i)
            {
                const float spec_val = std::sqrt(power_[i]);
                const float weighted = spec_val * weights_[i];
                std::int32_t channel = bandMapper_[i];
                if (channel >= 0) mel_[channel] += weighted;
                ++channel;
                if (channel < kNumMelBins) mel_[channel] += spec_val - weighted;
            }

            // 5) log
            for (std::int32_t c = 0; c < kNumMelBins; ++c)
                mel_[c] = std::log(mel_[c] < kFilterbankFloor ? kFilterbankFloor : mel_[c]);

            // 6) DCT-II → 10 维
            for (std::int32_t i = 0; i < kNumMfcc; ++i)
            {
                float sum = 0.0f;
                for (std::int32_t j = 0; j < kNumMelBins; ++j)
                    sum += dctCos_[i][j] * mel_[j];
                out[f * kNumMfcc + i] = sum;
            }
        }
    }

private:
    static float freqToMel(float f) { return 1127.0f * std::log1p(f / 700.0f); }

    // ---- 通用实数 FFT：n 个实样本 → n/2+1 个复 bin（n 为 2 的幂，n>=2）----
    void rfft(const float* x, std::complex<float>* out, std::int32_t n)
    {
        ensureRfftBuffers(n);          // n 变化时才重算 twiddle/重分配
        const std::int32_t n2 = n / 2;

        // 打包：偶数下标进实部，奇数下标进虚部
        for (std::int32_t j = 0; j < n2; ++j)
            pack_[j] = std::complex<float>(x[2 * j], x[2 * j + 1]);

        // n/2 点复数 FFT
        fftFloat(pack_.data(), n2);

        // 解包
        for (std::int32_t k = 0; k <= n2; ++k)
        {
            const std::int32_t m = (n2 - k) & (n2 - 1);   // (n2-k) % n2
            const std::complex<float> c = std::conj(pack_[m]);
            const std::complex<float> A = (pack_[k] + c) * 0.5f;
            const std::complex<float> B = (pack_[k] - c) * std::complex<float>(0.0f, -0.5f);
            out[k] = A + unpackW_[k] * B;
        }
    }

    void ensureRfftBuffers(std::int32_t n)
    {
        if (rfftN_ == n) return;
        rfftN_ = n;
        const std::int32_t n2 = n / 2;
        rfftIn_.resize(n);
        pack_.resize(n2);
        unpackW_.resize(n2 + 1);
        for (std::int32_t k = 0; k <= n2; ++k)
        {
            const float ang = -2.0f * kPi * k / n;
            unpackW_[k] = std::complex<float>(std::cos(ang), std::sin(ang));
        }
        rfftOut_.resize(n2 + 1);
        power_.resize(n2 + 1);
    }

    void initHann()
    {
        hann_.resize(kWindowSize);
        for (std::int32_t i = 0; i < kWindowSize; ++i)
            hann_[i] = 0.5f - 0.5f * std::cos(2.0f * kPi * i / kWindowSize);
    }

    void initMelFilterbank()
    {
        const float hzPerBin = 0.5f * 16000.0f / (kFftBins - 1.0f);   // 15.625
        const float melLow   = freqToMel(kLowerFreq);
        const float melHigh  = freqToMel(kUpperFreq);
        const float melSpacing = (melHigh - melLow) / (kNumMelBins + 1);

        std::vector<float> center(kNumMelBins + 1);
        for (std::int32_t i = 0; i <= kNumMelBins; ++i)
            center[i] = melLow + melSpacing * (i + 1);

        startIndex_ = static_cast<std::int32_t>(1.5f + kLowerFreq / hzPerBin);   // 2
        endIndex_   = static_cast<std::int32_t>(kUpperFreq / hzPerBin);          // 256

        bandMapper_.resize(kFftBins);
        weights_.resize(kFftBins);

        std::int32_t channel = 0;
        for (std::int32_t i = 0; i < kFftBins; ++i)
        {
            const float melf = freqToMel(i * hzPerBin);
            if (i < startIndex_ || i > endIndex_) bandMapper_[i] = -2;
            else
            {
                while (channel < kNumMelBins && center[channel] < melf) ++channel;
                bandMapper_[i] = channel - 1;
            }
        }
        for (std::int32_t i = 0; i < kFftBins; ++i)
        {
            const std::int32_t ch = bandMapper_[i];
            if (i < startIndex_ || i > endIndex_) weights_[i] = 0.0f;
            else
            {
                const float melf = freqToMel(i * hzPerBin);
                if (ch >= 0)      weights_[i] = (center[ch + 1] - melf) / (center[ch + 1] - center[ch]);
                else              weights_[i] = (center[0] - melf) / (center[0] - melLow);
            }
        }
    }

    void initDct()
    {
        const float fnorm = std::sqrt(2.0f / kNumMelBins);
        dctCos_.resize(kNumMfcc, std::vector<float>(kNumMelBins));
        for (std::int32_t i = 0; i < kNumMfcc; ++i)
            for (std::int32_t j = 0; j < kNumMelBins; ++j)
                dctCos_[i][j] = fnorm * std::cos(i * kPi / kNumMelBins * (j + 0.5f));
    }

    std::vector<float> hann_;
    std::vector<std::int32_t> bandMapper_;
    std::vector<float> weights_;
    std::vector<std::vector<float>> dctCos_;
    std::int32_t startIndex_ = 0, endIndex_ = 0;

    // ---- 复用缓冲（消除逐帧分配）----
    std::vector<float> rfftIn_;                    // n
    std::vector<std::complex<float>> pack_;        // n/2
    std::vector<std::complex<float>> rfftOut_;     // n/2+1
    std::vector<std::complex<float>> unpackW_;     // n/2+1（解包 twiddle，按 n 缓存）
    std::vector<float> power_;                     // n/2+1
    std::vector<float> mel_;                       // kNumMelBins
    std::int32_t rfftN_ = 0;                       // 已就绪的 n
};

} // namespace mod_audio

#endif // MOD_AUDIO_MFCC_FRONTEND_H