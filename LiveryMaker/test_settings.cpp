#include "settings.hpp"
#include <iostream>
using namespace livery;
using namespace livery::update;
int main() {
    try {
        GError *error = nullptr;
        gchar *directory = g_dir_make_tmp("customs-settings-XXXXXX", &error);
        if (!directory) {
            std::string message =
                error ? error->message : "Cannot create temporary settings folder";
            if (error)
                g_error_free(error);
            throw std::runtime_error(message);
        }
        g_setenv("XDG_CONFIG_HOME", directory, true);
#ifdef _WIN32
        g_setenv("APPDATA", directory, true);
#endif
        auto file = fs::u8path(settingsPath());
        fs::create_directories(file.parent_path());
        const char *initial = "[Update]\nChannel=beta\nCheckAtStartup=false\nLastCheck=123\n\n["
                              "Editor]\nGameFolder=/old\n";
        require(g_file_set_contents(file.u8string().c_str(), initial, -1, nullptr) != 0,
                "Cannot write test settings");

        auto before = readSettings();
        require(before.channel == Channel::Beta && !before.checkAtStartup &&
                    before.lastCheck == 123,
                "Cannot read update settings");
        rememberFolder("/new");
        auto after = readSettings();
        require(after.channel == Channel::Beta && !after.checkAtStartup && after.lastCheck == 123,
                "Remembering the game folder wiped update settings");
        require(rememberedFolder() == "/new", "Game folder was not remembered");

        after.channel = Channel::Stable;
        after.checkAtStartup = true;
        after.lastCheck = 456;
        writeSettings(after);
        require(rememberedFolder() == "/new", "Saving update settings wiped the game folder");
        auto final = readSettings();
        require(final.channel == Channel::Stable && final.checkAtStartup && final.lastCheck == 456,
                "Update settings did not survive a write");

        fs::remove_all(directory);
        g_free(directory);
        std::cout << "PASS settings preserve update and editor sections\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "FAIL: " << error.what() << "\n";
        return 1;
    }
}
