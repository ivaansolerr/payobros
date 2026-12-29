#pragma once

#include <raylib.h>

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

#ifndef MAYOBROS_ASSET_DIR
#define MAYOBROS_ASSET_DIR "/usr/share/mayobros/assets"
#endif

// El gestor es dueño de los recursos hasta unloadAll(), que se llama antes de
// cerrar la ventana de Raylib. Los estados pueden compartir handles sin cargar
// dos veces el mismo archivo ni liberarlo mientras otro estado lo usa.
class AssetManager {
public:
    static AssetManager& instance() {
        static AssetManager manager;
        return manager;
    }

    AssetManager(const AssetManager&) = delete;
    AssetManager& operator=(const AssetManager&) = delete;

    Texture2D texture(const std::string& path) {
        const std::string resolved = resolvePath(path);
        const auto found = textures_.find(resolved);
        if (found != textures_.end()) return found->second;

        Texture2D loaded = LoadTexture(resolved.c_str());
        if (loaded.id != 0) textures_.emplace(resolved, loaded);
        return loaded;
    }

    Font font(const std::string& path, int size,
              const std::vector<int>& codepoints = {}) {
        const std::string resolved = resolvePath(path);
        std::string key = resolved + "#" + std::to_string(size);
        for (const int codepoint : codepoints) {
            key += ":" + std::to_string(codepoint);
        }
        const auto found = fonts_.find(key);
        if (found != fonts_.end()) return found->second;

        Font loaded = LoadFontEx(resolved.c_str(), size,
                                 codepoints.empty() ? nullptr : const_cast<int*>(codepoints.data()),
                                 static_cast<int>(codepoints.size()));
        if (loaded.texture.id != 0) fonts_.emplace(key, loaded);
        return loaded;
    }

    bool exists(const std::string& path) const {
        return std::filesystem::exists(resolvePath(path));
    }

    static std::string resolvePath(const std::string& path) {
        namespace fs = std::filesystem;
        if (fs::exists(path)) return path;

        constexpr const char* sourcePrefix = "src/assets/";
        if (path.rfind(sourcePrefix, 0) == 0) {
            const fs::path relative = path.substr(std::char_traits<char>::length(sourcePrefix));
            const fs::path executableAssets =
                fs::path(GetApplicationDirectory()) / "../share/mayobros/assets" / relative;
            if (fs::exists(executableAssets)) return executableAssets.lexically_normal().string();

            const fs::path installed = fs::path(MAYOBROS_ASSET_DIR) / relative;
            if (fs::exists(installed)) return installed.string();
        }
        return path;
    }

    // Handles are shared and retained in the cache. State destruction must not
    // unload them; these helpers intentionally only clear the caller's handle.
    static void release(Texture2D& texture) { texture = {}; }
    static void release(Font& font) { font = {}; }

    void unloadAll() {
        for (auto& entry : textures_) UnloadTexture(entry.second);
        textures_.clear();
        for (auto& entry : fonts_) UnloadFont(entry.second);
        fonts_.clear();
    }

private:
    AssetManager() = default;
    ~AssetManager() = default;

    std::unordered_map<std::string, Texture2D> textures_;
    std::unordered_map<std::string, Font> fonts_;
};
