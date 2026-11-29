# Third-Party Notices

本工程包含或依赖以下第三方代码与二进制，版权归各自所有者，按各自许可证提供。

| 组件                                                         | 来源                                            | 许可证                                                       | 说明                                                         |
| ------------------------------------------------------------ | ----------------------------------------------- | ------------------------------------------------------------ | ------------------------------------------------------------ |
| rknn_model_zoo（yolo11示例与 utils）                   | https://github.com/airockchip/rknn_model_zoo    | Apache-2.0                                                   | 见third_party/rknn/rknn_zoo_utils/ 与mod_video/engine/       |
| RKNN Runtime (librknnrt.so / rknn_api.h，本项目不提供该库源文件，用户需自行下载) | https://github.com/airockchip/rknn-toolkit2     | Rockchip专有（RKNN SDK 许可）                                | 见third_party/rknn/rknpu2/                                   |
| TensorFlow Lite (libtensorflow-lite.so / c_api.h，本项目不提供，用户需自行下载) | https://github.com/tensorflow/tensorflow        | Apache-2.0                                                   | mod_audio依赖该库，mod_video仅在DISABLE_RKNN=ON时使用        |
| libyuv                                                       | https://chromium.googlesource.com/libyuv/libyuv | BSD 3-Clause                                                 | 见third_party/libyuv/（本工程有少量修改，见该目录Modifications_to_libyuv） |
| moodycamel/concurrentqueue                                   | https://github.com/cameron314/concurrentqueue   | Simplified BSD (2-Clause) 与 Boost Software License 1.0 双许可；lightweightsemaphore.h 为 zlib | 见third_party/moodycamel/                                    |
| RapidJSON                                                    | https://github.com/Tencent/rapidjson            | MIT                                                          | 见third_party/rapidjson/                                     |
| spdlog                                                       | https://github.com/gabime/spdlog                | MIT（依赖fmt，MIT）                                          | 见third_party/spdlog/                                        |