// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <functional>
#include <future>
#include <exception>
#include <array>

struct Pixel {
    uint8_t r, g, b, a;
    bool operator==(const Pixel &p) const {return r == p.r && g == p.g && b == p.b && a == p.a;}
};
static_assert(sizeof(Pixel) == 4);

struct Image {
    int w = 0, h = 0;
    std::vector<Pixel> pixels;
    Image() = default;
    Image(int width, int height, Pixel fill = {0,0,0,255})
        : w(width), h(height), pixels(size_t(width) * height, fill) {}
    Pixel &at(int x, int y) { return pixels.at(size_t(y) * w + x); }
    const Pixel &at(int x, int y) const { return pixels.at(size_t(y) * w + x); }
    void write(const fs::path &path) const
    {
        std::ofstream out(path, std::ios::binary);
        out.write(reinterpret_cast<const char *>(pixels.data()), pixels.size() * sizeof(Pixel));
        check(out.good(), "Test frame write failed");
    }
};

static const char *testName(void *) { return "Rota test input"; }
static void *createInput(obs_data_t *, obs_source_t *source) { return source; }
static void freeInput(void *) {}
static void registerInput()
{
    obs_source_info async{};
    async.id = "rota_test_async";
    async.type = OBS_SOURCE_TYPE_INPUT;
    async.output_flags = OBS_SOURCE_ASYNC_VIDEO | OBS_SOURCE_DO_NOT_DUPLICATE;
    async.get_name = testName;
    async.create = createInput;
    async.destroy = freeInput;
    obs_register_source(&async);
}

inline Source offlineMobcam()
{
    // Work only with a new private, hidden instance. Mobcam's
    // disconnect_when_hidden setting keeps its USB receiver stopped.
    const auto dll = fs::absolute("../../obs-plugins/64bit/mobcam.dll").lexically_normal();
    const auto data = fs::absolute("../../data/obs-plugins/mobcam").lexically_normal();
    check(fs::is_regular_file(dll) && fs::is_directory(data), "Mobcam not installed in this OBS tree");
    obs_module_t *module = nullptr;
    check(obs_open_module(&module,dll.generic_u8string().c_str(),data.generic_u8string().c_str()) == MODULE_SUCCESS &&
          obs_init_module(module), "Mobcam failed to load");
    auto flags = obs_get_source_output_flags("mobcam_source");
    check((flags & OBS_SOURCE_ASYNC_VIDEO) == OBS_SOURCE_ASYNC_VIDEO, "Unexpected Mobcam video flags");
    Data cfg(obs_get_source_defaults("mobcam_source"), obs_data_release);
    check(cfg && obs_data_has_default_value(cfg.get(), "disconnect_when_hidden"),
          "Mobcam lacks the hidden/disconnected option");
    obs_data_set_bool(cfg.get(), "disconnect_when_hidden", true);
    obs_data_set_bool(cfg.get(), "buffering", false);
    obs_data_set_string(cfg.get(), "device", "offline-synthetic-test");
    return make("mobcam_source",cfg.get());
}

struct Fixture {
    bool offline;
    Source src;
    Source filter = make(filterID);
    gs_texrender_t *target = nullptr;
    gs_stagesurf_t *surface = nullptr;
    uint32_t sw = 0, sh = 0;

    explicit Fixture(bool useMobcam=false)
        : offline(useMobcam),src(offline ? offlineMobcam() : make("rota_test_async"))
    {
        obs_source_set_async_unbuffered(src.get(), true);
        obs_source_filter_add(src.get(), filter.get());
        check(obs_source_filter_count(src.get())==1,"Effect filter attachment failed");
        if (!offline) obs_source_inc_active(src.get());
        else check(!obs_source_showing(src.get()),"Test Mobcam source must stay hidden");
        obs_enter_graphics();
        target = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
        obs_leave_graphics();
        check(target != nullptr, "Test render target failed");
    }
    ~Fixture()
    {
        if (!offline) obs_source_dec_active(src.get());
        obs_source_filter_remove(src.get(), filter.get());
        obs_enter_graphics();
        if (surface) gs_stagesurface_destroy(surface);
        gs_texrender_destroy(target);
        obs_leave_graphics();
    }
    void configure(const char *json)
    {
        Data settings(obs_data_create_from_json(json), obs_data_release);
        check(bool(settings), "Malformed test settings");
        obs_source_update(filter.get(), settings.get());
    }
    void send(const Image &img)
    {
        obs_source_frame frame{};
        frame.format = VIDEO_FORMAT_RGBA;
        frame.width = img.w;
        frame.height = img.h;
        frame.data[0] = reinterpret_cast<uint8_t *>(const_cast<Pixel *>(img.pixels.data()));
        frame.linesize[0] = img.w * 4;
        frame.timestamp = obs_get_video_frame_time();
        frame.full_range = true;
        obs_source_output_video(src.get(), &frame);
    }
    void sendNV12(uint8_t *buffer, uint32_t w, uint32_t h)
    {
        obs_source_frame frame{};
        frame.format = VIDEO_FORMAT_NV12;
        frame.width = w;
        frame.height = h;
        frame.data[0] = buffer;
        frame.data[1] = buffer + size_t(w)*h;
        frame.linesize[0] = frame.linesize[1] = w;
        frame.timestamp = obs_get_video_frame_time();
        frame.full_range = false;
        frame.trc = VIDEO_TRC_DEFAULT;
        check(video_format_get_parameters_for_format(VIDEO_CS_709, VIDEO_RANGE_PARTIAL, frame.format,
              frame.color_matrix, frame.color_range_min, frame.color_range_max), "Missing BT.709 transform");
        obs_source_output_video(src.get(), &frame);
    }

    // Only the test harness downloads pixels for assertions. The filter never maps a frame.
    Image render(uint32_t width = 960, uint32_t height = 540, bool read = true)
    {
        const uint32_t ow = obs_source_get_width(src.get()), oh = obs_source_get_height(src.get());
        check(ow != 0 && oh != 0, "No video size");
        gs_texrender_reset(target);
        check(gs_texrender_begin(target, width, height), "Could not begin test frame");
        vec4 clear{};
        gs_clear(GS_CLEAR_COLOR, &clear, 0.0f, 0);
        gs_ortho(0, float(ow), 0, float(oh), -100, 100);
        obs_source_video_render(src.get());
        gs_texrender_end(target);
        if (!read) return {};
        if (!surface || sw != width || sh != height) {
            if (surface) gs_stagesurface_destroy(surface);
            sw = width; sh = height;
            surface = gs_stagesurface_create(sw, sh, GS_RGBA);
        }
        check(surface != nullptr, "No staging surface for test");
        gs_stage_texture(surface, gs_texrender_get_texture(target));
        Image result(int(width), int(height), {0,0,0,0});
        uint8_t *data = nullptr;
        uint32_t stride = 0;
        check(gs_stagesurface_map(surface, &data, &stride), "Test readback failed");
        for (size_t y = 0; y < height; ++y)
            memcpy(result.pixels.data() + y*width, data + y*stride, width*4);
        gs_stagesurface_unmap(surface);
        return result;
    }
};

// Send one async frame before source ticks, then render on the same OBS video thread.
class Sequence {
    std::function<void(int)> before, after;
    int index = 0, count;
    bool armed = false, done = false;
    std::promise<void> completion;
    static void tick(void *ptr, float)
    {
        auto &s = *static_cast<Sequence *>(ptr);
        if (s.done) return;
        try {
            s.before(s.index);
            s.armed = true;
        } catch (...) {
            s.done = true;
            s.completion.set_exception(std::current_exception());
        }
    }
    static void draw(void *ptr, uint32_t, uint32_t)
    {
        auto &s = *static_cast<Sequence *>(ptr);
        if (s.done || !s.armed) return;
        try {
            s.armed = false;
            s.after(s.index);
            if (++s.index == s.count) {
                s.done = true;
                s.completion.set_value();
            }
        } catch (...) {
            s.done = true;
            s.completion.set_exception(std::current_exception());
        }
    }
public:
    static void rendered(void *ptr) { draw(ptr,0,0); }
    Sequence(int n, std::function<void(int)> pre, std::function<void(int)> post, bool afterMain = false)
        : before(std::move(pre)), after(std::move(post)), count(n)
    {
        auto result = completion.get_future();
        if (afterMain) obs_add_main_rendered_callback(rendered, this);
        else obs_add_main_render_callback(draw, this);
        obs_add_tick_callback(tick, this);
        const auto status = result.wait_for(std::chrono::seconds(30 + n / 10));
        obs_remove_tick_callback(tick, this);
        if (afterMain) obs_remove_main_rendered_callback(rendered, this);
        else obs_remove_main_render_callback(draw, this);
        check(status == std::future_status::ready, "Timed out waiting for video ticks");
        result.get();
    }
};
