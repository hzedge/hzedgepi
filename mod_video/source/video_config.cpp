#include "video_config.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "support/json/json.h"
#include "support/logger/logger.h"

namespace mod_video
{
namespace
{

bool readFile(const std::string& path, std::string& out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open())
    {
        return false;
    }

    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

std::string resolvePath(const std::string& baseDir, const std::string& p)
{
    if (p.empty())
    {
        return p;
    }

    std::filesystem::path path(p);
    if (path.is_absolute())
    {
        return p;
    }

    return (std::filesystem::path(baseDir) / path).string();
}

} // namespace

bool loadVideoConfig(const std::string& configPath, VideoAppConfig& out)
{
    std::string text;
    if (!readFile(configPath, text))
    {
        logError("loadVideoConfig(): cannot open config file: {}", configPath);
        return false;
    }

    json::Document doc = json::parse(text);
    if (doc.HasParseError())
    {
        logError("loadVideoConfig(): JSON parse error at offset {}", doc.GetErrorOffset());
        return false;
    }
    if (!doc.IsObject())
    {
        logError("loadVideoConfig(): config root must be an object");
        return false;
    }

    if (doc.HasMember("camera") && doc["camera"].IsObject())
    {
        const auto& c = doc["camera"];
        if (c.HasMember("device") && c["device"].IsString())
        {
            out.device = c["device"].GetString();
        }

        if (c.HasMember("width") && c["width"].IsInt())
        {
            out.width  = c["width"].GetInt();
        }

        if (c.HasMember("height") && c["height"].IsInt())
        {
            out.height = c["height"].GetInt();
        }

        if (c.HasMember("fps") && c["fps"].IsInt())
        {
            out.fps = c["fps"].GetInt();
        }
    }
    if (doc.HasMember("model") && doc["model"].IsObject())
    {
        const auto& m = doc["model"];
        if (m.HasMember("model_path") && m["model_path"].IsString())
        {
            out.modelPath  = m["model_path"].GetString();
        }

        if (m.HasMember("label_path") && m["label_path"].IsString())
        {
            out.labelPath = m["label_path"].GetString();
        }
    }
    if (doc.HasMember("person_class_id") && doc["person_class_id"].IsInt())
    {
        out.personClassId = doc["person_class_id"].GetInt();
    }
    if (doc.HasMember("tflite_threads") && doc["tflite_threads"].IsInt())
    {
        out.tfliteThreads = doc["tflite_threads"].GetInt();
    }

    if (doc.HasMember("infer_every_n_frames") && doc["infer_every_n_frames"].IsInt())
    {
        out.inferEveryNFrames = doc["infer_every_n_frames"].GetInt();
    }

    // 安全兜底
    if (out.tfliteThreads <= 0)
    {
        out.tfliteThreads = 2;
    }
    if (out.inferEveryNFrames <= 0)
    {
        out.inferEveryNFrames = 1;
    }

    const std::string base = std::filesystem::path(configPath).parent_path().string();
    out.modelPath = resolvePath(base, out.modelPath);
    out.labelPath = resolvePath(base, out.labelPath);

    logInfo("loadVideoConfig(): loaded (device={}, {}x{}@{}fps, model={}, tflite_threads={}, infer_every_n_frames={})",
                 out.device, out.width, out.height, out.fps,
                 out.modelPath, out.tfliteThreads, out.inferEveryNFrames);
    return true;
}

} // namespace mod_video