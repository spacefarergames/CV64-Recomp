#include "hd_textures.h"
#include <cstdio>
#include "common/rt64_hd_effects.h"
#include <thread>
#include <fstream>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <cstdlib>
#include <string>
#endif

void hd_textures::start_bundled_worker(const std::filesystem::path& data_folder) {
#ifdef _WIN32
    // Report pressure from a separate low-frequency writer, never from an audio
    // callback or the render thread. The worker yields until deadlines recover.
    const auto* launcherData=_wgetenv(L"RECOMPLAUNCHER_DATA");
    const bool managed=launcherData&&*launcherData;
    const bool externalRoot=!managed&&_wgetenv(L"CV64_HD_ROOT")!=nullptr;
    const auto monitorRoot=externalRoot?std::filesystem::path(_wgetenv(L"CV64_HD_ROOT")):(managed?data_folder/L"cache"/L"hd":data_folder/L"hd");
    if(managed){
        std::filesystem::create_directories(monitorRoot);
        // Seed immutable release profiles, never migrate an old player's data.
        for(const auto* name:{L"materials.json",L"material-overrides.json"}){
            const auto source=std::filesystem::path(L"hd")/name,target=monitorRoot/name;
            std::error_code ec;if(std::filesystem::is_regular_file(source)&&!std::filesystem::exists(target))std::filesystem::copy_file(source,target,std::filesystem::copy_options::none,ec);
        }
    }
    RT64::HD::markRenderPressure(5000);
    static std::jthread monitor([monitorRoot](std::stop_token stop) {
        std::error_code ec;std::filesystem::create_directories(monitorRoot,ec);
        while(!stop.stop_requested()) {
            const auto now=RT64::HD::steadyMs(),until=RT64::HD::backgroundPauseUntilMs.load();
            const auto updated=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
            const auto temp=monitorRoot/L"performance.tmp",dest=monitorRoot/L"performance.json";
            {std::ofstream f(temp);f<<"{\"updated_ms\":"<<updated<<",\"cooldown_ms\":"<<(until>now?until-now:0)<<",\"frame_ms\":"<<RT64::HD::presentFrameMs.load()<<",\"gameplay\":"<<(RT64::HD::gameplay.load()?"true":"false")<<"}";}
            MoveFileExW(temp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING);
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
    });
    // The command-line HD launcher already owns a worker if it supplied this variable.
    // Material profiles must also work without the optional AI worker bundle.
    _wputenv_s(L"CV64_HD_ROOT", monitorRoot.c_str());
    if (externalRoot) {
        return;
    }
    std::wstring executable(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
    if (length == 0 || length == executable.size()) {
        return;
    }
    executable.resize(length);
    const auto program = std::filesystem::path(executable).parent_path();
    const auto python = program / "python" / "python.exe";
    const auto script = program / "tools" / "hd_textures.py";
    const auto binary = program / "upscayl" / "bin" / "upscayl-bin.exe";
    const auto models = program / "upscayl" / "models";
    std::error_code ec;
    if (!std::filesystem::is_regular_file(python, ec) ||
        !std::filesystem::is_regular_file(script, ec) ||
        !std::filesystem::is_regular_file(binary, ec) ||
        !std::filesystem::is_regular_file(models / "upscayl-lite-4x.bin", ec) ||
        !std::filesystem::is_regular_file(models / "upscayl-lite-4x.param", ec)) {
        return; // Development and unbundled builds don't require the HD tools.
    }
    const auto root = std::filesystem::absolute(monitorRoot, ec);
    if (ec) {
        return;
    }
    std::filesystem::create_directories(root, ec);
    if (ec) {
        fprintf(stderr, "HD: cannot create the texture folder: %s\n", ec.message().c_str());
        return;
    }
    auto quote = [](const std::filesystem::path& path) { return L"\"" + path.wstring() + L"\""; };
    std::wstring command = quote(python) + L" " + quote(script) + L" --root " + quote(root) +
        L" --binary " + quote(binary) + L" --models " + quote(models) +
        L" --model upscayl-lite-4x --settings " + quote(data_folder / "graphics.json") +
        L" --watch-pid " + std::to_wstring(GetCurrentProcessId());
    const auto baseline=program / "mods" / "Castlevania64-HD.rtz";
    if(std::filesystem::is_regular_file(baseline,ec))command+=L" --base-pack "+quote(baseline);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (CreateProcessW(python.c_str(), command.data(), nullptr, nullptr, FALSE,
        CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, program.c_str(), &startup, &process)) {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        _wputenv_s(L"CV64_HD_ROOT", root.c_str());
        fprintf(stderr, "HD: automatic capture and Upscayl Lite 4x enabled\n");
    }
    else {
        fprintf(stderr, "HD: could not start the Upscayl Lite worker (Windows error %lu)\n", GetLastError());
    }
#else
    (void)data_folder;
#endif
}
