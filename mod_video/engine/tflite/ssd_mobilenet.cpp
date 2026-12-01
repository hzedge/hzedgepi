#include "ssd_mobilenet.h"
#include "preprocess.h"
#include "file_utils.h"
#include "image_utils.h"
#include "tensorflow/lite/delegates/xnnpack/xnnpack_delegate.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SSD_NUM_CLASSES  90
#define SSD_SCORE_THRESH 0.5f

static char* ssd_labels[SSD_NUM_CLASSES];

static inline int32_t clamp_int(float v, int32_t lo, int32_t hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return (int32_t)v;
}

int32_t init_ssd_model(const char* model_path, int32_t num_threads, tflite_app_context_t* ctx)
{
    memset(ctx, 0, sizeof(*ctx));

    ctx->model = TfLiteModelCreateFromFile(model_path);
    if (!ctx->model) { printf("TfLiteModelCreateFromFile fail!\n"); return -1; }

    ctx->options = TfLiteInterpreterOptionsCreate();
    TfLiteInterpreterOptionsSetNumThreads(ctx->options, num_threads);

    // XNNPACK delegate：先存进ctx，等interpreter销毁后再释放
    TfLiteXNNPackDelegateOptions xnn_opts = TfLiteXNNPackDelegateOptionsDefault();
    xnn_opts.num_threads = num_threads;
    ctx->xnn_delegate = TfLiteXNNPackDelegateCreate(&xnn_opts);
    if (ctx->xnn_delegate)
    {
        TfLiteInterpreterOptionsAddDelegate(ctx->options, ctx->xnn_delegate);
    }
    else
    {
        printf("warning: XNNPACK delegate create failed, fallback to CPU kernels\n");
    }

    ctx->interpreter = TfLiteInterpreterCreate(ctx->model, ctx->options);
    if (!ctx->interpreter) { printf("TfLiteInterpreterCreate fail!\n"); return -1; }

    if (TfLiteInterpreterAllocateTensors(ctx->interpreter) != kTfLiteOk)
    {
        printf("AllocateTensors fail!\n");
        return -1;
    }

    // 输入张量：类型/形状/量化参数
    const TfLiteTensor* input = TfLiteInterpreterGetInputTensor(ctx->interpreter, 0);
    if (!input || TfLiteTensorNumDims(input) != 4)
    {
        printf("bad input tensor\n");
        return -1;
    }
    ctx->model_channel = TfLiteTensorDim(input, 3);
    ctx->model_height  = TfLiteTensorDim(input, 1);
    ctx->model_width   = TfLiteTensorDim(input, 2);
    ctx->input_type = TfLiteTensorType(input);
    TfLiteQuantizationParams qp = TfLiteTensorQuantizationParams(input);
    ctx->input_scale = qp.scale;
    ctx->input_zero_point = qp.zero_point;
    printf("tflite input %dx%dx%d type=%d scale=%f zp=%d\n",
           ctx->model_width, ctx->model_height, ctx->model_channel,
           ctx->input_type, ctx->input_scale, ctx->input_zero_point);

    // 一次性构建256项量化查找表
    for (int32_t p = 0; p < 256; p++)
    {
        float f = (2.0f / 255.0f) * p - 1.0f;
        int32_t v = (int32_t)lrintf(f / ctx->input_scale) + ctx->input_zero_point;
        ctx->input_lut[p] = (ctx->input_type == kTfLiteInt8)
                          ? (uint8_t)(int8_t)clamp_int(v, -128, 127)
                          : (uint8_t)clamp_int(v, 0, 255);
    }

    // 预分配letterbox RGB缓冲
    int32_t n = ctx->model_width * ctx->model_height * ctx->model_channel;
    ctx->dst_rgb = (unsigned char*)malloc(n);
    if (!ctx->dst_rgb) { printf("malloc dst_rgb fail!\n"); return -1; }

    // 输出0的检测框数量
    const TfLiteTensor* boxes = TfLiteInterpreterGetOutputTensor(ctx->interpreter, 0);
    ctx->max_detections = (boxes && TfLiteTensorNumDims(boxes) >= 2)
                          ? TfLiteTensorDim(boxes, 1) : 10;
    printf("tflite max_detections=%d\n", ctx->max_detections);
    return 0;
}

int32_t release_ssd_model(tflite_app_context_t* ctx)
{
    // 顺序很重要：先删interpreter，再删delegate，最后options/model
    if (ctx->interpreter)  { TfLiteInterpreterDelete(ctx->interpreter); ctx->interpreter = nullptr; }
    if (ctx->xnn_delegate) { TfLiteXNNPackDelegateDelete(ctx->xnn_delegate); ctx->xnn_delegate = nullptr; }
    if (ctx->options)      { TfLiteInterpreterOptionsDelete(ctx->options); ctx->options = nullptr; }
    if (ctx->model)        { TfLiteModelDelete(ctx->model); ctx->model = nullptr; }
    if (ctx->dst_rgb)      { free(ctx->dst_rgb); ctx->dst_rgb = nullptr; }
    return 0;
}

int32_t inference_ssd_model(tflite_app_context_t* ctx, image_buffer_t* img,
                        object_detect_result_list* od_results)
{
    if (!ctx || !img || !od_results) return -1;

    const int32_t W = ctx->model_width, H = ctx->model_height, C = ctx->model_channel;
    const int32_t n = W * H * C;
    image_buffer_t dst_img; letterbox_t letter_box;
    memset(&dst_img, 0, sizeof(dst_img)); memset(&letter_box, 0, sizeof(letter_box));
    memset(od_results, 0, sizeof(*od_results));

    // 1) letterbox 预处理：复用预分配缓冲
    dst_img.width = W; dst_img.height = H; dst_img.format = IMAGE_FORMAT_RGB888;
    dst_img.size = n;
    dst_img.virt_addr = ctx->dst_rgb;

    if (preprocess_with_libyuv(img, &dst_img, &letter_box, 128) != 0)
        return -1;

    // 2) 量化：LUT查表，直接写入输入张量，无浮点、无malloc
    TfLiteTensor* input = TfLiteInterpreterGetInputTensor(ctx->interpreter, 0);
    uint8_t* in_data = (uint8_t*)TfLiteTensorData(input);
    uint8_t* src = dst_img.virt_addr;
    for (int32_t i = 0; i < n; i++)
        in_data[i] = ctx->input_lut[src[i]];

    // 3) 推理
    if (TfLiteInterpreterInvoke(ctx->interpreter) != kTfLiteOk)
    {
        printf("TfLiteInterpreterInvoke fail!\n");
        return -1;
    }

    // 4) 读取输出
    const float* boxes  = (const float*)TfLiteTensorData(
                            TfLiteInterpreterGetOutputTensor(ctx->interpreter, 0));
    const float* cls    = (const float*)TfLiteTensorData(
                            TfLiteInterpreterGetOutputTensor(ctx->interpreter, 1));
    const float* scores = (const float*)TfLiteTensorData(
                            TfLiteInterpreterGetOutputTensor(ctx->interpreter, 2));
    const float* num    = (const float*)TfLiteTensorData(
                            TfLiteInterpreterGetOutputTensor(ctx->interpreter, 3));

    int32_t ndet = num ? (int32_t)num[0] : 0;
    if (ndet > ctx->max_detections) ndet = ctx->max_detections;

    int32_t count = 0;
    for (int32_t i = 0; i < ndet && count < OBJ_NUMB_MAX_SIZE; i++)
    {
        float score = scores[i];
        if (score < SSD_SCORE_THRESH) continue;

        float y1 = boxes[i*4+0], x1 = boxes[i*4+1];
        float y2 = boxes[i*4+2], x2 = boxes[i*4+3];

        float px1 = x1 * W, py1 = y1 * H, px2 = x2 * W, py2 = y2 * H;
        object_detect_result* r = &od_results->results[count];
        r->box.left   = clamp_int((px1 - letter_box.x_pad) / letter_box.scale, 0, img->width);
        r->box.top    = clamp_int((py1 - letter_box.y_pad) / letter_box.scale, 0, img->height);
        r->box.right  = clamp_int((px2 - letter_box.x_pad) / letter_box.scale, 0, img->width);
        r->box.bottom = clamp_int((py2 - letter_box.y_pad) / letter_box.scale, 0, img->height);
        r->prop   = score;
        r->cls_id = (int32_t)cls[i];
        count++;
    }
    od_results->count = count;
    return 0;
}

// 标签, labelmapping.txt，90行，保留空行
int32_t init_ssd_labels(const char* label_path)
{
    for (int32_t i = 0; i < SSD_NUM_CLASSES; i++)
    {
        free(ssd_labels[i]);
        ssd_labels[i] = nullptr;
    }
    
    int32_t n = 0;
    char** lines = read_lines_from_file(label_path, &n);
    if (!lines || n < SSD_NUM_CLASSES)
    {
        printf("load %s fail!\n", label_path);
        return -1;
    }
    for (int32_t i = 0; i < SSD_NUM_CLASSES; i++)
        ssd_labels[i] = strdup(lines[i]);
    free_lines(lines, n);
    return 0;
}

const char* ssd_cls_to_name(int32_t cls_id)
{
    if (cls_id < 0 || cls_id >= SSD_NUM_CLASSES) return "null";
    const char* s = ssd_labels[cls_id];
    return (s && s[0]) ? s : "null";
}

void deinit_ssd_labels()
{
    for (int32_t i = 0; i < SSD_NUM_CLASSES; i++)
    {
        free(ssd_labels[i]);
        ssd_labels[i] = nullptr;
    }
}