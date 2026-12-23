#include "common/rt64_hd_material_profile.h"
#include <cassert>
#include <cstdio>
int main(int argc,char** argv){using namespace RT64::HD;assert(argc==2);const auto root=std::filesystem::path(argv[1]);std::filesystem::create_directories(root);
 auto merged=nlohmann::json::object();std::ofstream(root/"cache.json")<<R"({"1111111111111111":"none","2222222222222222":"water"})";
 std::ofstream(root/"release.json")<<R"({"1111111111111111":"turf","bad":7,"3333333333333333":false,"4444444444444444":"unknown"})";
 std::ofstream(root/"user.json")<<R"({"1111111111111111":"none"})";std::ofstream(root/"broken.json")<<"{";
 assert(mergeMaterialProfile(root/"cache.json",merged));assert(mergeMaterialProfile(root/"release.json",merged));assert(merged.size()==2&&merged["1111111111111111"]=="turf");
 assert(!mergeMaterialProfile(root/"broken.json",merged));assert(merged["2222222222222222"]=="water");assert(!mergeMaterialProfile(root/"missing.json",merged));
 assert(mergeMaterialProfile(root/"user.json",merged));assert(merged["1111111111111111"]=="none");
 puts("Material profiles PASS: release refresh, user precedence, malformed layer recovery and invalid entry filtering");}
