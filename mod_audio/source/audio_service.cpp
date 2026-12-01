// Inspired by: https://docs.edgeimpulse.com/tutorials/topics/inference/sample-audio-continuously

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

#include "audio_service.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <memory>
#include <thread>
#include <vector>
#include <chrono>
#include <alsa/asoundlib.h>
#include "mfcc_frontend.h"
#include "tensorflow/lite/interpreter.h"
#include "tensorflow/lite/kernels/register.h"
#include "tensorflow/lite/model.h"
#include "tensorflow/lite/delegates/xnnpack/xnnpack_delegate.h"
#include "support/logger/logger.h"

namespace mod_audio
{
namespace
{

// ---- TFLite 模型封装：输入/输出按张量量化参数自适应（float 直拷 / int8 量化）----
class TFLiteModel
{
public:
    bool load(const std::string& path, std::int32_t numThreads)
    {
        model_ = tflite::FlatBufferModel::BuildFromFile(path.c_str());
        if (!model_)
        {
            logError("TFLiteModel::load(): build fail: {}", path);
            return false;
        }

        tflite::ops::builtin::BuiltinOpResolverWithoutDefaultDelegates resolver;
        tflite::InterpreterBuilder builder(*model_, resolver);
        if (builder(&interpreter_) != kTfLiteOk || !interpreter_)
        {
            logError("TFLiteModel::load(): builder fail: {}", path);
            return false;
        }

        interpreter_->SetNumThreads(numThreads);

        TfLiteXNNPackDelegateOptions xnnOpts = TfLiteXNNPackDelegateOptionsDefault();
        xnnOpts.num_threads = numThreads;
        xnnDelegate_ = TfLiteXNNPackDelegateCreate(&xnnOpts);
        if (xnnDelegate_)
        {
            if (interpreter_->ModifyGraphWithDelegate(xnnDelegate_) != kTfLiteOk)
            {
                TfLiteXNNPackDelegateDelete(xnnDelegate_);
                xnnDelegate_ = nullptr;
                logWarn("TFLiteModel::load(): XNNPACK attach fail, fallback CPU");
            }
        }

        if (!xnnDelegate_)
        {
            logWarn("TFLiteModel::load(): XNNPACK delegate create failed, fallback CPU");
        }

        if (interpreter_->AllocateTensors() != kTfLiteOk)
        {
            logError("TFLiteModel::load(): allocate fail: {}", path);
            interpreter_.reset();
            if (xnnDelegate_)
            {
                TfLiteXNNPackDelegateDelete(xnnDelegate_);
                xnnDelegate_ = nullptr;
            }
            return false;
        }
        return true;
    }

    void feedInput(const float* data, std::size_t n)
    {
        TfLiteTensor* in = interpreter_->input_tensor(0);
        if (in->type == kTfLiteFloat32)
        {
            std::memcpy(interpreter_->typed_input_tensor<float>(0), data, n * sizeof(float));
        }
        else if (in->type == kTfLiteInt8)
        {
            int8_t* q = interpreter_->typed_input_tensor<int8_t>(0);
            const float scale = in->params.scale;
            const std::int32_t zero  = in->params.zero_point;
            for (std::size_t i = 0; i < n; ++i)
            {
                std::int32_t v = static_cast<std::int32_t>(std::lround(data[i] / scale)) + zero;
                q[i] = static_cast<int8_t>(std::clamp(v, -128, 127));
            }
        }
    }

    void readLogits(float* out, std::size_t n)
    {
        TfLiteTensor* t = interpreter_->output_tensor(0);
        if (t->type == kTfLiteFloat32)
        {
            std::memcpy(out, interpreter_->typed_output_tensor<float>(0), n * sizeof(float));
        }
        else if (t->type == kTfLiteInt8)
        {
            const int8_t* q = interpreter_->typed_output_tensor<int8_t>(0);
            const float scale = t->params.scale;
            const std::int32_t zero  = t->params.zero_point;
            for (std::size_t i = 0; i < n; ++i)
            {
                out[i] = (static_cast<float>(q[i]) - zero) * scale;
            }
        }
    }

    std::size_t inputElems() const
    {
        TfLiteTensor* t = interpreter_->input_tensor(0);
        const std::size_t elemSize = (t->type == kTfLiteFloat32) ? sizeof(float) : sizeof(std::int8_t);
        return t->bytes / elemSize;
    }

    std::size_t outputElems() const
    {
        TfLiteTensor* t = interpreter_->output_tensor(0);
        const std::size_t elemSize = (t->type == kTfLiteFloat32) ? sizeof(float) : sizeof(int8_t);
        return t->bytes / elemSize;
    }

    bool invoke()
    {
        return interpreter_->Invoke() == kTfLiteOk;
    }

    ~TFLiteModel()
    {
        interpreter_.reset();
        if (xnnDelegate_) 
        {
            TfLiteXNNPackDelegateDelete(xnnDelegate_);
            xnnDelegate_ = nullptr;
        }
    }

private:
    std::unique_ptr<tflite::FlatBufferModel> model_;
    std::unique_ptr<tflite::Interpreter>     interpreter_;
    TfLiteDelegate* xnnDelegate_ = nullptr;
};

// 抗混叠重采样器
class Resampler
{
public:
    // numTaps: 0  = 自动根据重采样比计算足够阶数（推荐）
    //          >0 = 阶数下限（自动值更大时以自动值为准）
    Resampler(double inputRate, double outputRate, std::int32_t numTaps = 0)
    {
        const double scale = std::max(1.0, std::abs(inputRate));
        if (std::abs(inputRate - outputRate) < 1e-9 * scale)
        {
            identity_ = true;
            return;
        }

        ratio_ = inputRate / outputRate;              // m = fs_in / fs_out
        const double invM = 1.0 / ratio_;

        // ---- 归一化到输入采样率的单边截止频率（0~0.5）----
        //   下采样 m>1：必须 < 0.5/m，取 0.45/m
        //   上采样 m<1：取 0.45（保留输入奈奎斯特 90%，抑制插值镜像）
        const double fc = 0.45 * std::min(1.0, invM);

        // 阻带起点 = min(0.5, 0.5/m)，过渡带取阻带起点的 10%
        const double fStop = 0.5 * std::min(1.0, invM);
        const double df = 0.1 * fStop;

        // Blackman 窗过渡带宽 ≈ 5.5/N  =>  N ≥ 5.5/df
        // 对 m≥1 化简即 N ≥ 110·m，对 m<1 即 N ≥ 110
        std::int32_t taps = static_cast<std::int32_t>(std::ceil(5.5 / df));
        if (numTaps > taps) taps = numTaps;
        if (taps % 2 == 0) ++taps;                   // 奇数阶，中心对齐
        if (taps < 3) taps = 3;
        taps_ = taps;

        // ---- Blackman 窗 sinc 低通，DC 归一化 ----
        coeffs_.resize(taps_);
        const double half  = (taps_ - 1) * 0.5;
        const double denom = static_cast<double>(taps_ - 1);
        double sum = 0.0;
        for (std::int32_t i = 0; i < taps_; ++i)
        {
            const double n = i - half;
            const double s = (std::abs(n) < 1e-12)
                           ? 2.0 * fc
                           : std::sin(2.0 * kPi * fc * n) / (kPi * n);
            const double w = 0.42 - 0.5 * std::cos(2.0 * kPi * i / denom)
                                 + 0.08 * std::cos(4.0 * kPi * i / denom);
            coeffs_[i] = s * w;
            sum += coeffs_[i];
        }
        for (double& c : coeffs_) c /= sum;

        // ---- 分支判定：整数倍抽取 vs 任意比（含上采样）----
        const std::int32_t mi = static_cast<std::int32_t>(std::lround(ratio_));
        integerRatio_ = (mi >= 1) &&
                        (std::abs(ratio_ - static_cast<double>(mi)) < 1e-6);
        if (integerRatio_) decim_ = mi;

        ring_.assign(taps_, 0.0);
    }

    void feed(std::int16_t x, std::vector<std::int16_t>& out)
    {
        if (identity_) { out.push_back(x); return; }

        ring_[ri_] = static_cast<double>(x);
        ri_ = (ri_ + 1) % taps_;

        if (integerRatio_)
        {
            // 整数倍抽取：每 decim_ 个输入才做一次卷积
            if (++count_ < decim_) return;
            count_ = 0;
            out.push_back(clampToInt16(convolve()));
        }
        else
        {
            // 任意比：每个输入都滤波，再对滤波后的序列做线性插值
            const double yf = convolve();
            if (!havePrev_)
            {
                prevFiltered_ = yf;
                prevPos_      = 0.0;
                outPos_       = 0.0;
                havePrev_     = true;
                return;
            }
            const double curPos = prevPos_ + 1.0;
            while (outPos_ < curPos)
            {
                const double frac = outPos_ - prevPos_;
                const double v = prevFiltered_ + (yf - prevFiltered_) * frac;
                out.push_back(clampToInt16(v));
                outPos_ += ratio_;
            }
            prevFiltered_ = yf;
            prevPos_      = curPos;
        }
    }

private:
    static constexpr double kPi = 3.14159265358979323846;

    double convolve() const
    {
        // ring_[(ri_+k)%taps_]：k=0 最旧 … k=taps_-1 最新
        // 系数对称，顺序与反序等价，故直接点乘即标准卷积
        double y = 0.0;
        for (std::int32_t k = 0; k < taps_; ++k)
            y += ring_[(ri_ + k) % taps_] * coeffs_[k];
        return y;
    }

    static std::int16_t clampToInt16(double v)
    {
        v = std::max(-32768.0, std::min(32767.0, v));
        return static_cast<std::int16_t>(std::lround(v));
    }

    bool identity_     = false;
    bool integerRatio_ = false;

    std::int32_t decim_ = 1;
    std::int32_t taps_  = 0;

    std::vector<double> coeffs_;
    std::vector<double> ring_;
    std::int32_t ri_ = 0, count_ = 0;

    double ratio_        = 1.0;   // m = fs_in / fs_out
    double outPos_       = 0.0;
    double prevPos_      = 0.0;
    double prevFiltered_ = 0.0;
    bool   havePrev_     = false;
};

void softmax(const float* logits, std::int32_t n, float* probs)
{
    float mx = logits[0];
    for (std::int32_t i = 1; i < n; ++i)
    {
        mx = std::max(mx, logits[i]);
    }
    
    float sum = 0.f;
    for (std::int32_t i = 0; i < n; ++i)
    {
        probs[i] = std::exp(logits[i] - mx);
        sum += probs[i];
    }

    for (std::int32_t i = 0; i < n; ++i)
    {
        probs[i] /= sum;
    } 
}

// ALSA采集
snd_pcm_t* openCapture(const char* device, std::uint32_t channels, std::uint32_t captureRate,
                       std::uint32_t* actualRate, snd_pcm_uframes_t* outPeriod)
{
    snd_pcm_t* h = nullptr;
    if (snd_pcm_open(&h, device, SND_PCM_STREAM_CAPTURE, 0) < 0)
    {
        return nullptr;
    }

    snd_pcm_hw_params_t* p;
    snd_pcm_hw_params_alloca(&p);
    snd_pcm_hw_params_any(h, p);

    snd_pcm_hw_params_set_access(h, p, SND_PCM_ACCESS_RW_INTERLEAVED);
    snd_pcm_hw_params_set_format(h, p, SND_PCM_FORMAT_S16_LE);
    snd_pcm_hw_params_set_channels(h, p, channels);

    std::uint32_t rate = captureRate;
    snd_pcm_hw_params_set_rate_near(h, p, &rate, 0);

    snd_pcm_uframes_t period = 1024, buffer = 4096;
    snd_pcm_hw_params_set_period_size_near(h, p, &period, 0);
    snd_pcm_hw_params_set_buffer_size_near(h, p, &buffer);

    if (snd_pcm_hw_params(h, p) < 0)
    {
        snd_pcm_close(h);
        return nullptr;
    }

    snd_pcm_hw_params_get_rate(p, &rate, 0);
    snd_pcm_hw_params_get_period_size(p, &period, 0);
    *actualRate = rate;
    *outPeriod  = period;
    return h;
}

} // namespace

struct AudioService::Impl
{
    AudioAppConfig cfg;

    TFLiteModel model;
    MfccFrontend frontend;
    snd_pcm_t* cap = nullptr;
    std::unique_ptr<Resampler> resampler;

    // 采集临时缓冲（仅采样线程用）
    std::vector<std::int16_t> mono;
    std::vector<char>         capbuf;

    // FIFO 与同步（采样线程写，推理线程读）
    std::mutex              fifoMutex;
    std::condition_variable sliceCv;
    std::deque<float> fifo;                // 最近windowSamples个16k样本
    std::int32_t sliceCount    = 0;        // 当前切片已累计样本
    std::int32_t sliceSamples  = 0;        // = modelRate * sliceMs / 1000
    bool         sliceReady    = false;    // 通知推理线程

    // 推理缓冲
    std::vector<float> window;               // 最近 1s 归一化快照（windowSamples）
    std::vector<float> mfcc;                 // 490
    std::vector<float> logits;               // labels.size()
    std::vector<float> probs;                // labels.size()

    // 预测移动平均
    std::deque<std::vector<float>> scoreHistory;  // 最近 avgWindow 次 probs
    std::vector<float> smoothed;                  // labels.size()

    // 迟滞
    std::int32_t activeWord = -1;           // 当前已上报的词索引

    std::atomic<std::int64_t> totalOut{0};  // 已产出 16k 样本数

    std::thread captureThread;
    std::thread inferenceThread;
    std::atomic<bool> stop{false};

    bool init(const AudioAppConfig& c);
    void captureLoop();
    void inferenceLoop(const WordDetectedCallback& cb);
    void runInference();
    void runInferenceTimed(); // debug only
    void updateSmooth();
    void detectAndPublish(const WordDetectedCallback& cb);
};

AudioService::AudioService() : impl_(std::make_unique<Impl>()) {}
AudioService::~AudioService()
{
    stop();
}

bool AudioService::init(const AudioAppConfig& cfg)
{
    return impl_->init(cfg);
}

void AudioService::start(WordDetectedCallback cb)
{
    impl_->stop.store(false, std::memory_order_release);
    impl_->captureThread   = std::thread([this] { impl_->captureLoop(); });
    impl_->inferenceThread = std::thread([this, cb = std::move(cb)] { impl_->inferenceLoop(cb); });
}

void AudioService::stop()
{
    if (!impl_)
    {
        return;
    } 

    impl_->stop.store(true, std::memory_order_release);
    impl_->sliceCv.notify_all();
    if (impl_->captureThread.joinable())
    {
        impl_->captureThread.join();
    }

    if (impl_->inferenceThread.joinable())
    {
        impl_->inferenceThread.join();
    }

    if (impl_->cap)
    {
        snd_pcm_close(impl_->cap);
        impl_->cap = nullptr;
    }
}

bool AudioService::Impl::init(const AudioAppConfig& c)
{
    cfg = c;

    if (!model.load(cfg.modelPath, cfg.numThreads))
    {
        logCritical("AudioService::init(): model load failed: {}", cfg.modelPath);
        return false;
    }
    if (model.inputElems() != static_cast<std::size_t>(kFeatureCount))
    {
        logCritical("AudioService::init(): model input {} != {}", model.inputElems(), kFeatureCount);
        return false;
    }
    if (model.outputElems() != cfg.labels.size())
    {
        logCritical("AudioService::init(): model output {} != labels {}", model.outputElems(), cfg.labels.size());
        return false;
    }

    std::uint32_t actualRate = 0;
    snd_pcm_uframes_t period = 1024;
    cap = openCapture(cfg.device.c_str(),
                      static_cast<std::uint32_t>(cfg.channels),
                      static_cast<std::uint32_t>(cfg.captureRate),
                      &actualRate, &period);
    if (!cap)
    {
        logCritical("AudioService::init(): open capture fail: {}", cfg.device);
        return false;
    }

    resampler = std::make_unique<Resampler>(
        static_cast<double>(actualRate),
        static_cast<double>(cfg.modelRate));

    sliceSamples = cfg.modelRate * cfg.sliceMs / 1000;   // 16000*250/1000 = 4000

    // 复位
    sliceCount = 0; sliceReady = false;
    activeWord = -1; totalOut = 0;
    fifo.clear(); scoreHistory.clear();
    mono.reserve(8);
    capbuf.resize(period * cfg.channels * sizeof(std::int16_t));
    window.resize(cfg.windowSamples);
    mfcc.resize(kFeatureCount);
    logits.resize(cfg.labels.size());
    probs.resize(cfg.labels.size());
    smoothed.resize(cfg.labels.size());

    logInfo("AudioService::init(): rate={} slice={}ms avg={}",
                 actualRate, cfg.sliceMs, cfg.avgWindow);
    return true;
}

void AudioService::Impl::captureLoop()
{
    while (!stop.load(std::memory_order_acquire))
    {
        const snd_pcm_uframes_t frames = capbuf.size() / (cfg.channels * sizeof(std::int16_t));
        snd_pcm_sframes_t n = snd_pcm_readi(cap, capbuf.data(), frames);
        if (n < 0)
        {
            snd_pcm_recover(cap, static_cast<std::int32_t>(n), 1);
            continue;
        }

        const std::int16_t* p = reinterpret_cast<const std::int16_t*>(capbuf.data());
        for (snd_pcm_sframes_t i = 0; i < n; ++i)
        {
            std::int32_t acc = 0;
            for (std::int32_t ch = 0; ch < cfg.channels; ++ch)
            {
                acc += static_cast<std::int32_t>(p[i * cfg.channels + ch]);
            }
                
            const std::int16_t mono_s = static_cast<std::int16_t>(acc / cfg.channels);

            mono.clear();
            resampler->feed(mono_s, mono);

            bool madeSlice = false;
            {
                std::lock_guard<std::mutex> lk(fifoMutex);
                for (std::int16_t s : mono)
                {
                    fifo.push_back(static_cast<float>(s) / 32768.0f);
                    if (static_cast<std::int32_t>(fifo.size()) > cfg.windowSamples)
                    {
                        fifo.pop_front();
                    }
                    ++totalOut;
                    if (++sliceCount >= sliceSamples)
                    {
                        sliceCount = 0;
                        sliceReady = true;
                        madeSlice  = true;
                    }
                }
            }
            if (madeSlice)
            {
                sliceCv.notify_one();
            }
        }
    }
}

void AudioService::Impl::inferenceLoop(const WordDetectedCallback& cb)
{
    while (true)
    {
        {
            std::unique_lock<std::mutex> lk(fifoMutex);
            sliceCv.wait(lk, [this] { return sliceReady || stop.load(std::memory_order_acquire); });
            if (stop.load(std::memory_order_acquire))
            {
                break;
            }
            sliceReady = false;

            // 快照：把最近1s拷出来并归一化（锁内拷贝，推理在锁外）
            window.clear();
            window.reserve(fifo.size());
            for (float s : fifo)
            {
                window.push_back(s);
            }        
        }

        if (static_cast<std::int32_t>(window.size()) < cfg.windowSamples)
        {
            continue;
        } // 还没凑满1s，等下一个切片

        // runInferenceTimed(); // debug only
        runInference();
        updateSmooth();
        detectAndPublish(cb);
    }
}

void AudioService::Impl::runInference()
{
    frontend.compute(window.data(), mfcc.data());       // 16000 → 490 MFCC
    model.feedInput(mfcc.data(), mfcc.size());          // float→int8 量化
    if (!model.invoke())
    {
        logError("model invoke fail");
        return;
    }
    // 模型最后一层已含 softmax，反量化后就是 0~1 概率，直接当 probs 用，不要再 softmax
    model.readLogits(probs.data(), probs.size());
}

void AudioService::Impl::runInferenceTimed()
{
    using Clock = std::chrono::steady_clock;

    const auto t0 = Clock::now();
    frontend.compute(window.data(), mfcc.data());   // MFCC（预处理）
    model.feedInput(mfcc.data(), mfcc.size());      // int8 量化（预处理）
    const auto t1 = Clock::now();

    if (!model.invoke())                             // 推理
    {
        logError("model invoke fail");
        return;
    }
    const auto t2 = Clock::now();

    model.readLogits(probs.data(), probs.size());

    const double preMs   = std::chrono::duration<double, std::milli>(t1 - t0).count();
    const double inferMs = std::chrono::duration<double, std::milli>(t2 - t1).count();
    logInfo("AudioService::runInferenceTimed(): preprocess={:.3f}ms infer={:.3f}ms",
                 preMs, inferMs);
}

void AudioService::Impl::updateSmooth()
{
    scoreHistory.push_back(probs);
    if (static_cast<std::int32_t>(scoreHistory.size()) > cfg.avgWindow)
    {
        scoreHistory.pop_front();
    }
    
    std::fill(smoothed.begin(), smoothed.end(), 0.f);
    for (const auto& h : scoreHistory)
    {
        for (std::size_t i = 0; i < smoothed.size(); ++i)
        {
            smoothed[i] += h[i];
        }
    }
   
    for (std::size_t i = 0; i < smoothed.size(); ++i)
    {
        smoothed[i] /= static_cast<float>(scoreHistory.size());
    }  
}

void AudioService::Impl::detectAndPublish(const WordDetectedCallback& cb)
{
    std::int32_t best = 0;
    for (std::int32_t i = 1; i < static_cast<std::int32_t>(smoothed.size()); ++i)
    {
        if (smoothed[i] > smoothed[best]) best = i;
    }

    const double t = static_cast<double>(totalOut.load(std::memory_order_relaxed)) / cfg.modelRate;

    if (smoothed[best] >= cfg.threshold)
    {
        if (best != activeWord)   // 迟滞：同一个词只报一次
        {
            activeWord = best;
            const std::string& w = cfg.labels[best];
            if (w != "_silence_" && w != "_unknown_")
            {
                cb(w, smoothed[best], t);
            }
        }
    }
    else
    {
        activeWord = -1;   // 分数跌下来才允许下次再报
    }
}

} // namespace mod_audio