#include "recomplauncher.h"
#include "util/file.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>
#include <SDL.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <shellapi.h>
#endif

namespace launcher_integration {
static Options launch_options;
const Options& options() { return launch_options; }
bool managed() {
#ifdef _WIN32
    const auto* value = _wgetenv(L"RECOMPLAUNCHER_DATA");
#else
    const auto* value = std::getenv("RECOMPLAUNCHER_DATA");
#endif
    return value && *value;
}

bool parse(int argc, char** argv) {
    std::vector<std::filesystem::path> arguments;
#ifdef _WIN32
    int count = 0;
    wchar_t** wide = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!wide) return false;
    for (int i = 1; i < count; ++i) arguments.emplace_back(wide[i]);
    LocalFree(wide);
#else
    for (int i = 1; i < argc; ++i) arguments.emplace_back(std::filesystem::u8path(argv[i]));
#endif
    for (size_t i = 0; i < arguments.size(); ++i) {
        const auto arg = arguments[i].u8string();
        if (arg == u8"--prepare") launch_options.prepare = true;
        else if (arg == u8"--play") launch_options.play = true;
        else if (arg == u8"--help") launch_options.help = true;
        else if (arg == u8"--game") {
            if (++i == arguments.size() || arguments[i].empty()) { fprintf(stderr, "--game needs a ROM path.\n"); return false; }
            launch_options.game = std::filesystem::absolute(arguments[i]);
        }
        else if (arg.starts_with(u8"--game=")) {
            if (arg.size() == 7) { fprintf(stderr, "--game needs a ROM path.\n"); return false; }
            launch_options.game = std::filesystem::absolute(std::filesystem::path(arg.substr(7)));
        }
        // Existing options, including --show-console, retain their normal handling.
    }
    if (managed() || launch_options.prepare || launch_options.play || !launch_options.game.empty()) {
        // Find shipped assets independently of the caller's working directory.
        char* base = SDL_GetBasePath();
        if (!base) { fprintf(stderr, "Cannot locate the game program folder.\n"); return false; }
        const auto install = std::filesystem::u8path(base); SDL_free(base);
        if (managed()) {
            // Resolve relative managed paths before changing the working directory.
            const auto data = recompui::file::get_app_folder_path();
#ifdef _WIN32
            _wputenv_s(L"RECOMPLAUNCHER_DATA", data.c_str());
#else
            setenv("RECOMPLAUNCHER_DATA", data.c_str(), 1);
#endif
        }
        std::filesystem::current_path(install);
    }
    return true;
}

int prepare_game(const recomp::GameEntry& game) {
    const auto data = recompui::file::get_app_folder_path();
    std::filesystem::create_directories(data);
    recomp::register_config_path(data);
    recomp::register_game(game);
    auto id = game.game_id;
    const auto marker = data / "setup" / "rom-ready.json";
    if (!launch_options.game.empty()) {
        std::error_code ignored; std::filesystem::remove(marker, ignored);
        if (launch_options.prepare) printf("progress 0.1 Checking and importing your ROM\n");
        const auto result = recomp::select_rom(launch_options.game, id);
        if (result != recomp::RomValidationError::Good) {
            const char* reason = result == recomp::RomValidationError::IncorrectVersion ?
                "This copy is a different revision. Choose Castlevania USA 1.0." :
                "Choose the original Castlevania USA 1.0 ROM (.z64, .n64, .v64), or a ZIP containing one ROM.";
            if (launch_options.prepare) printf("wrong-input game %s\n", reason);
            fprintf(stderr, "%s\n", reason); return 2;
        }
    }
    recomp::check_all_stored_roms();
    if (!recomp::is_rom_valid(id)) {
        if (launch_options.prepare) printf("wrong-input game Select your Castlevania USA 1.0 ROM to finish setup.\n");
        fprintf(stderr, "No supported ROM has been imported. Choose your Castlevania USA 1.0 copy.\n"); return 2;
    }
    std::filesystem::create_directories(marker.parent_path());
    const auto temporary = marker.parent_path() / "rom-ready.tmp";
    { std::ofstream file(temporary); file << "{\"format\":1,\"game\":\"cv64.us.1.0\"}\n"; if (!file) throw std::runtime_error("Cannot write setup marker"); }
    std::error_code ignored; std::filesystem::remove(marker, ignored);
    std::filesystem::rename(temporary, marker);
    if (launch_options.prepare) printf(launch_options.game.empty() ? "progress 1 Already built\n" : "progress 1 ROM imported and ready\n");
    return 0;
}

void start_logs() {
    if (!managed()) return;
    const auto logs = recompui::file::get_app_folder_path() / "logs";
    std::filesystem::create_directories(logs);
    std::error_code ignored;
    std::filesystem::remove(logs / "previous-2.log", ignored);
    if (std::filesystem::exists(logs / "previous.log")) std::filesystem::rename(logs / "previous.log", logs / "previous-2.log", ignored);
    if (std::filesystem::exists(logs / "game.log")) std::filesystem::rename(logs / "game.log", logs / "previous.log", ignored);
#ifdef _WIN32
    // The Windows CRT opens these streams exclusively. Sharing one path would
    // close stderr on failure and make the next diagnostic abort the process.
    FILE* output = nullptr;
    _wfreopen_s(&output, (logs / "stdout.log").c_str(), L"w", stdout);
    _wfreopen_s(&output, (logs / "game.log").c_str(), L"a", stderr);
#else
    freopen((logs / "stdout.log").c_str(), "w", stdout);
    freopen((logs / "game.log").c_str(), "a", stderr);
#endif
    setvbuf(stderr, nullptr, _IONBF, 0);
}

void seed_mod_defaults() {
    if (managed()) return;
    const auto target = recompui::file::get_app_folder_path() / "mods.json";
    const auto defaults = std::filesystem::path("mods.default.json");
    std::error_code error;
    if (!std::filesystem::exists(target) && std::filesystem::is_regular_file(defaults))
        std::filesystem::copy_file(defaults, target, std::filesystem::copy_options::none, error);
}
}
