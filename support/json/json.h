#ifndef SUPPORT_JSON_JSON_H
#define SUPPORT_JSON_JSON_H

#include <string>
#include <string_view>

#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>
#include <rapidjson/prettywriter.h>

// 轻量 JSON 适配器：项目代码只 #include "support/json/json.h"，
// 不直接 include rapidjson 头文件（与 spdlog -> logger.h 同样的隔离思路）。
namespace json
{

using Document    = rapidjson::Document;
using Value       = rapidjson::Value;
using Type        = rapidjson::Type;
using ParseResult = rapidjson::ParseResult;

// 解析一段 JSON 文本；调用方用 doc.HasParseError() 判断是否成功。
inline Document parse(std::string_view text)
{
    Document doc;
    doc.Parse(text.data(), text.size());
    return doc;
}

// 紧凑序列化
inline std::string stringify(const Value& value)
{
    rapidjson::StringBuffer buffer;
    rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
    value.Accept(writer);
    return std::string(buffer.GetString(), buffer.GetSize());
}

// 带缩进/换行的美化序列化
inline std::string stringifyPretty(const Value& value)
{
    rapidjson::StringBuffer buffer;
    rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(buffer);
    value.Accept(writer);
    return std::string(buffer.GetString(), buffer.GetSize());
}

} // namespace json

#endif // SUPPORT_JSON_JSON_H