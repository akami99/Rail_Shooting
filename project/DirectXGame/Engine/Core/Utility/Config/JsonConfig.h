#pragma once

#include "Math/MathTypes.h"
#include <externals/nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <string>

namespace AreneMikanEngine {
namespace JsonConfig {

inline bool LoadFromFile(const std::string& filePath, nlohmann::json& outRoot) {
    std::ifstream file(filePath);
    if (!file.is_open()) {
        return false;
    }
    const nlohmann::json parsed = nlohmann::json::parse(file, nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object()) {
        return false;
    }
    outRoot = parsed;
    return true;
}

inline bool SaveToFile(const std::string& filePath, const nlohmann::json& root, int indent = 2) {
    const std::filesystem::path path(filePath);
    if (path.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream file(filePath);
    if (!file.is_open()) {
        return false;
    }
    file << root.dump(indent) << '\n';
    return file.good();
}

inline Vector2 ReadVec2(const nlohmann::json& obj, const char* key, Vector2 fallback) {
    if (!obj.contains(key) || !obj[key].is_array() || obj[key].size() < 2) {
        return fallback;
    }
    return {
        obj[key][0].get<float>(),
        obj[key][1].get<float>()
    };
}

inline Vector3 ReadVec3(const nlohmann::json& obj, const char* key, const Vector3& fallback) {
    if (!obj.contains(key) || !obj[key].is_array() || obj[key].size() < 3) {
        return fallback;
    }
    return {
        obj[key][0].get<float>(),
        obj[key][1].get<float>(),
        obj[key][2].get<float>()
    };
}

inline Vector4 ReadVec4(const nlohmann::json& obj, const char* key, const Vector4& fallback) {
    if (!obj.contains(key) || !obj[key].is_array() || obj[key].size() < 4) {
        return fallback;
    }
    return {
        obj[key][0].get<float>(),
        obj[key][1].get<float>(),
        obj[key][2].get<float>(),
        obj[key][3].get<float>()
    };
}

inline nlohmann::json ToJson(Vector2 v) {
    return nlohmann::json::array({ v.x, v.y });
}

inline nlohmann::json ToJson(const Vector3& v) {
    return nlohmann::json::array({ v.x, v.y, v.z });
}

inline nlohmann::json ToJson(const Vector4& v) {
    return nlohmann::json::array({ v.x, v.y, v.z, v.w });
}

} // namespace JsonConfig
} // namespace AreneMikanEngine
