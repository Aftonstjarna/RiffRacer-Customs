#pragma once
#include "update_channel.hpp"
#include <glib.h>
namespace livery {
inline std::string settingsPath() {
    return (fs::u8path(g_get_user_config_dir()) / "reriff-livery-maker" / "settings.ini")
        .u8string();
}

struct Settings {
    update::Channel channel = update::Channel::Stable;
    bool checkAtStartup = true;
    long long lastCheck = 0;
};

inline Settings readSettings() {
    Settings result;
    result.channel =
        update::installedBeta(CUSTOMS_VERSION) ? update::Channel::Beta : update::Channel::Stable;
    auto *file = g_key_file_new();
    if (g_key_file_load_from_file(file, settingsPath().c_str(), G_KEY_FILE_NONE, nullptr)) {
        auto *channel = g_key_file_get_string(file, "Update", "Channel", nullptr);
        if (channel) {
            result.channel = update::channelFromKey(channel);
            g_free(channel);
        }
        GError *error = nullptr;
        auto startup = g_key_file_get_boolean(file, "Update", "CheckAtStartup", &error);
        if (error)
            g_error_free(error);
        else
            result.checkAtStartup = startup != 0;
        error = nullptr;
        auto last = g_key_file_get_int64(file, "Update", "LastCheck", &error);
        if (error)
            g_error_free(error);
        else
            result.lastCheck = last;
    }
    g_key_file_unref(file);
    return result;
}

inline void writeSettings(const Settings &settings) {
    auto *file = g_key_file_new();
    g_key_file_load_from_file(file, settingsPath().c_str(), G_KEY_FILE_KEEP_COMMENTS, nullptr);
    g_key_file_set_string(file, "Update", "Channel", update::channelKey(settings.channel));
    g_key_file_set_boolean(file, "Update", "CheckAtStartup", settings.checkAtStartup);
    g_key_file_set_int64(file, "Update", "LastCheck", settings.lastCheck);
    gsize length = 0;
    auto *data = g_key_file_to_data(file, &length, nullptr);
    auto path = settingsPath();
    bool ok = g_mkdir_with_parents(fs::u8path(path).parent_path().u8string().c_str(), 0700) == 0 &&
              g_file_set_contents(path.c_str(), data, gssize(length), nullptr);
    g_free(data);
    g_key_file_unref(file);
    require(ok, "Cannot save update settings");
}

inline std::string rememberedFolder() {
    auto *settings = g_key_file_new();
    std::string folder;
    if (g_key_file_load_from_file(settings, settingsPath().c_str(), G_KEY_FILE_NONE, nullptr)) {
        auto *value = g_key_file_get_string(settings, "Editor", "GameFolder", nullptr);
        if (value) {
            folder = value;
            g_free(value);
        }
    }
    g_key_file_unref(settings);
    return folder;
}

inline void rememberFolder(const std::string &folder) {
    auto *settings = g_key_file_new();
    // Preserve [Update] and comments; replacing the file with a fresh key file
    // would erase the updater channel and startup preferences.
    g_key_file_load_from_file(settings, settingsPath().c_str(), G_KEY_FILE_KEEP_COMMENTS, nullptr);
    g_key_file_set_string(settings, "Editor", "GameFolder", folder.c_str());
    gsize length = 0;
    auto *data = g_key_file_to_data(settings, &length, nullptr);
    auto file = settingsPath();
    GError *error = nullptr;
    bool ok = g_mkdir_with_parents(fs::u8path(file).parent_path().u8string().c_str(), 0700) == 0 &&
              g_file_set_contents(file.c_str(), data, length, &error);
    std::string message = error ? error->message : "Cannot create editor settings directory";
    if (error)
        g_error_free(error);
    g_free(data);
    g_key_file_unref(settings);
    require(ok, message);
}
} // namespace livery
