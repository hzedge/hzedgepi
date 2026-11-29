#ifndef SSD_MOBILENET_H
#define SSD_MOBILENET_H

#include <stdint.h>
#include "common.h"
#include "od_result.h"
#include "tensorflow/lite/c/c_api.h"

typedef struct
{
    TfLiteModel* model;
    TfLiteInterpreterOptions* options;
    TfLiteInterpreter* interpreter;
    TfLiteDelegate* xnn_delegate;    // XNNPACK delegate，与interpreter共存亡

    int32_t model_width;
    int32_t model_height;
    int32_t model_channel;

    TfLiteType input_type;
    float     input_scale;
    int32_t   input_zero_point;

    int32_t max_detections;

    unsigned char* dst_rgb;          // 预分配W*H*C的 letterbox RGB缓冲
    uint8_t        input_lut[256];   // 像素值(0..255) -> 量化字节查找表
} tflite_app_context_t;

int32_t  init_ssd_model(const char* model_path, int32_t num_threads, tflite_app_context_t* ctx);
int32_t  release_ssd_model(tflite_app_context_t* ctx);
int32_t  inference_ssd_model(tflite_app_context_t* ctx,
                         image_buffer_t* img,
                         object_detect_result_list* od_results);

int32_t init_ssd_labels(const char* label_path);
void deinit_ssd_labels();
const char* ssd_cls_to_name(int32_t cls_id);

#endif // SSD_MOBILENET_H