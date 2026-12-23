#pragma once
#include <filesystem>
#include "librecomp/game.hpp"

namespace launcher_integration {
struct Options {
    std::filesystem::path game;
    bool prepare = false;
    bool play = false;
    bool help = false;
};
const Options& options();
bool parse(int argc, char** argv);
bool managed();
int prepare_game(const recomp::GameEntry& game);
void start_logs();
void seed_mod_defaults();
}
