// SPDX-License-Identifier: GPL-3.0-or-later
// Headless integration with the installed libobs and D3D11 runtime.
// No frontend, scene collection, user profile, capture device or encoder is opened.
#include <obs.h>
#include <graphics/vec4.h>
#include <util/platform.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#include <windows.h>

namespace fs = std::filesystem;
constexpr auto filterID = "rotagimbal_live";
static std::atomic<int> errors{0};
static void logger(int level, const char *fmt, va_list args, void *)
{
    if (level <= LOG_ERROR) ++errors;
    if (level <= LOG_INFO || strstr(fmt, "Loading module:")) {
        vfprintf(stderr, fmt, args);
        fputc('\n', stderr);
    }
}
static void check(bool ok, const char *what)
{
    if (!ok) throw std::runtime_error(what);
}
using Source = std::unique_ptr<obs_source_t, decltype(&obs_source_release)>;
using Data = std::unique_ptr<obs_data_t, decltype(&obs_data_release)>;
using Props = std::unique_ptr<obs_properties_t, decltype(&obs_properties_destroy)>;
static Source make(const char *type, obs_data_t *settings = nullptr)
{
    Source s(obs_source_create_private(type, nullptr, settings), obs_source_release);
    check(s && obs_source_get_id(s.get()) && !strcmp(type, obs_source_get_id(s.get())), "Could not create OBS source");
    return s;
}
static void initialize(const std::string &plugins)
{
    // The libobs destruction barrier needs its internal audio thread even
    // when no physical devices are opened.
    obs_audio_info audio{48000,SPEAKERS_STEREO};
    check(obs_reset_audio(&audio), "Could not start internal audio mixer");
    obs_video_info vi{};
    vi.graphics_module = "./libobs-d3d11.dll";
    vi.base_width = vi.output_width = 3840;
    vi.base_height = vi.output_height = 2160;
    vi.fps_num = 60;
    vi.fps_den = 1;
    vi.output_format = VIDEO_FORMAT_NV12;
    vi.colorspace = VIDEO_CS_709;
    vi.range = VIDEO_RANGE_PARTIAL;
    vi.gpu_conversion = true;
    vi.scale_type = OBS_SCALE_BICUBIC;
    check(obs_reset_video(&vi) == OBS_VIDEO_SUCCESS, "D3D11 video initialization failed");
    std::string bin = plugins + "/%module%";
    std::string data = bin + "/data";
    obs_runtime_module_info info{};
    info.path_info.binary = bin.c_str();
    info.path_info.data = data.c_str();
    info.type = OBS_MODULE_TYPE_PLUGIN;
    obs_module_failure_info failures{};
    obs_load_plugins(&info, &failures);
    bool loaded = failures.count == 0 && obs_get_module("obs-rotaeno-gimbal");
    obs_module_failure_info_free(&failures);
    check(loaded, "Plugin discovery failed");
    auto *name = obs_source_get_display_name(filterID);
    check(name && !strcmp(name, "RotaGimbal 旋转稳定"), "Localized filter is missing");
    printf("OBS %s | %s\n", obs_get_version_string(), name);
}
#include "render.hpp"
#include "pattern.hpp"
#include "options.hpp"
#include "codec.hpp"
#include "perf.hpp"
#include "compass.hpp"
static void runTests(const fs::path &dest)
{
    Source f = make(filterID);
    check(obs_source_get_width(f.get()) == 3840 && obs_source_get_height(f.get()) == 2160,
          "Filter creation or default output failed");
    Props props(obs_source_properties(f.get()), obs_properties_destroy);
    Data original(obs_source_get_settings(f.get()), obs_data_release);
    obs_properties_apply_settings(props.get(), original.get());
    check(!obs_property_visible(obs_properties_get(props.get(), "left")), "Manual crop is visible by default");
    obs_data_set_int(original.get(), "crop", 2);
    obs_properties_apply_settings(props.get(), original.get());
    check(obs_property_visible(obs_properties_get(props.get(), "left")), "Manual crop did not expand");
    registerInput();
    basicTest(dest);
    checkCrops();
    checkSettings(dest);
    checkStyle();
    checkWeakBits();
    checkDeviceProfiles();
    checkFixedBackground();
}
int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    if (!strcmp(argv[1], "--generate") && argc == 5) {
        generateTablet(argv[2], std::stoi(argv[3]), std::stoi(argv[4]));
        return 0;
    }
    if (!AddDllDirectory(fs::current_path().c_str())) return 4;
    base_set_log_handler(logger, nullptr);
    if (!obs_startup("zh-CN", nullptr, nullptr)) return 3;
    int ret = 0;
    try {
        initialize(fs::absolute(argv[1]).generic_u8string());
        if (argc == 7 && !strcmp(argv[3], "--compass")) {
            generateCompass(fs::absolute(argv[4]),fs::absolute(argv[2])/"input.rgba",std::stoi(argv[5]),std::stoi(argv[6]));
        } else if (argc == 6 && !strcmp(argv[3], "--clip")) {
            registerInput();
            renderClip(fs::absolute(argv[4]),fs::absolute(argv[2])/"output.rgba",std::stoi(argv[5]));
        } else if (argc == 6 && !strcmp(argv[3], "--benchmark")) {
            registerInput();
            benchmark(fs::absolute(argv[4]), std::stoi(argv[5]));
        } else if (argc == 5 && !strcmp(argv[3], "--mobcam")) {
            codecTest(fs::absolute(argv[4]),fs::absolute(argv[2]),true);
        } else if (argc == 4) {
            registerInput();
            codecTest(fs::absolute(argv[3]), fs::absolute(argv[2]));
        } else {
            runTests(fs::absolute(argv[2]));
        }
    } catch (const std::exception &ex) {
        fprintf(stderr, "FAIL: %s\n", ex.what());
        ret = 1;
    }
    obs_wait_for_destroy_queue();
    obs_shutdown();
    if (errors) ret = 1;
    if (!ret) puts("PASS: libobs integration");
    return ret;
}
