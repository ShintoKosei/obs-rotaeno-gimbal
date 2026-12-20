// SPDX-License-Identifier: GPL-3.0-or-later
#include <obs-module.h>
#include <graphics/vec4.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <new>
#include <utility>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("obs-rotaeno-gimbal", "en-US")

namespace {
constexpr const char *id = "rotagimbal_live";
constexpr float degToRad = 0.01745329251994329577f;
const char *tr(const char *key) { return obs_module_text(key); }
const char *filterName(void *) { return tr("FilterName"); }

int integer(obs_data_t *s, const char *key, int min, int max)
{
    return int(std::clamp<long long>(obs_data_get_int(s, key), min, max));
}

float number(obs_data_t *s, const char *key, float min, float max)
{
    const float value = float(obs_data_get_double(s, key));
    return std::isfinite(value) ? std::clamp(value, min, max) : min;
}

struct Options {
    int output = 0, crop = 0;
    int deviceProfile = 0, deviceWidth = 1920, deviceHeight = 1440;
    int left = 0, top = 0, right = 0, bottom = 0;
    bool autoAngle = true, protect = true, compact = false, debug = false;
    bool background = true, playCrop = true, originalOnLoss = true;
    float inset = 1.0f, threshold = 0.5f, tolerance = 0.32f;
    float direction = 1.0f, offset = 0.0f, zoom = 1.45f;
    float border = 0.5f, radius = 100.0f, ring = 0.3f, disk = 0.1f;
    float blur = 1.0f, innerZoom = 1.0f, tintMix = 0.0f;
    unsigned color = 0;

    explicit Options(obs_data_t *s)
    {
        output = integer(s, "output", 0, 3);
        crop = integer(s, "crop", 0, 3);
        deviceProfile = integer(s, "device_profile", 0, 2);
        deviceWidth = integer(s, "device_width", 32, 16384);
        deviceHeight = integer(s, "device_height", 32, 16384);
        left = integer(s, "left", 0, 16384);
        top = integer(s, "top", 0, 16384);
        right = integer(s, "right", 0, 16384);
        bottom = integer(s, "bottom", 0, 16384);
        autoAngle = obs_data_get_bool(s, "auto_angle");
        protect = obs_data_get_bool(s, "protect");
        compact = obs_data_get_bool(s, "compact");
        debug = obs_data_get_bool(s, "debug");
        background = obs_data_get_bool(s, "background");
        playCrop = obs_data_get_bool(s, "play_crop");
        originalOnLoss = obs_data_get_bool(s, "original_on_loss");
        inset = float(integer(s, "inset", 0, 12));
        threshold = number(s, "threshold", 0.30f, 0.70f);
        tolerance = number(s, "tolerance", 0.10f, 0.49f);
        direction = obs_data_get_bool(s, "reverse") ? -1.0f : 1.0f;
        offset = number(s, "offset", -180.0f, 180.0f) * degToRad;
        zoom = number(s, "zoom", 0.50f, 3.00f);
        radius = float(integer(s, "radius", 0, 400));
        border = obs_data_get_bool(s, "border") ? float(integer(s, "border_alpha", 0, 100)) * 0.01f : -1.0f;
        ring = float(integer(s, "ring", 0, 100)) * 0.01f;
        disk = float(integer(s, "disk", 0, 100)) * 0.01f;
        blur = number(s, "blur", 0.25f, 3.0f);
        innerZoom = number(s, "inner_zoom", 1.0f, 3.0f);
        tintMix = float(integer(s, "tint_mix", 0, 100)) * 0.01f;
        color = unsigned(obs_data_get_int(s, "color"));
    }

    bool needsDetection(const Options &old) const
    {
        return crop != old.crop || deviceWidth != old.deviceWidth || deviceHeight != old.deviceHeight ||
               left != old.left || right != old.right || top != old.top ||
               bottom != old.bottom || inset != old.inset || compact != old.compact ||
               threshold != old.threshold || tolerance != old.tolerance || protect != old.protect ||
               autoAngle != old.autoAngle;
    }
};

void defaults(obs_data_t *s)
{
    for (const char *key : {"auto_angle", "protect", "background", "border", "play_crop", "original_on_loss"})
        obs_data_set_default_bool(s, key, true);
    for (const char *key : {"debug", "compact", "reverse", "advanced"})
        obs_data_set_default_bool(s, key, false);
    for (const char *key : {"output", "crop", "left", "right", "top", "bottom", "tint_mix", "color"})
        obs_data_set_default_int(s, key, 0);
    obs_data_set_default_int(s, "inset", 1);
    obs_data_set_default_int(s, "device_profile", 0);
    obs_data_set_default_int(s, "device_width", 1920);
    obs_data_set_default_int(s, "device_height", 1440);
    obs_data_set_default_double(s, "threshold", 0.5);
    obs_data_set_default_double(s, "tolerance", 0.32);
    obs_data_set_default_double(s, "zoom", 1.45);
    obs_data_set_default_double(s, "offset", 0.0);
    obs_data_set_default_double(s, "blur", 1.0);
    obs_data_set_default_double(s, "inner_zoom", 1.0);
    obs_data_set_default_int(s, "radius", 100);
    obs_data_set_default_int(s, "border_alpha", 50);
    obs_data_set_default_int(s, "ring", 30);
    obs_data_set_default_int(s, "disk", 10);
}

bool refresh(obs_properties_t *props, obs_property_t *, obs_data_t *s)
{
    const auto crop = obs_data_get_int(s, "crop");
    for (const char *key : {"left", "right", "top", "bottom"})
        obs_property_set_visible(obs_properties_get(props, key), crop == 2);
    for (const char *key : {"device_width", "device_height", "device_info"})
        obs_property_set_visible(obs_properties_get(props, key), crop == 3);
    obs_property_set_visible(obs_properties_get(props, "play_crop"), obs_data_get_int(s, "device_profile") != 2);
    obs_property_set_visible(obs_properties_get(props, "debug_help"), obs_data_get_bool(s, "debug"));
    obs_property_set_visible(obs_properties_get(props, "advanced_group"), obs_data_get_bool(s, "advanced"));
    obs_property_set_visible(obs_properties_get(props, "color"), obs_data_get_int(s, "tint_mix") > 0);
    const bool autoAngle = obs_data_get_bool(s, "auto_angle");
    for (const char *key : {"protect", "reverse", "threshold"})
        obs_property_set_enabled(obs_properties_get(props, key), autoAngle);
    for (const char *key : {"original_on_loss", "tolerance"})
        obs_property_set_enabled(obs_properties_get(props, key), autoAngle && obs_data_get_bool(s, "protect"));
    return true;
}

void percentage(obs_properties_t *props, const char *key, const char *name)
{
    auto *p = obs_properties_add_int_slider(props, key, tr(name), 0, 100, 1);
    obs_property_int_set_suffix(p, " %");
}

void hint(obs_properties_t *props, const char *key, const char *name)
{
    auto *p = obs_properties_add_text(props, key, tr(name), OBS_TEXT_INFO);
    obs_property_text_set_info_word_wrap(p, true);
}

obs_properties_t *properties(void *)
{
    auto *p = obs_properties_create();
    hint(p, "hint", "Hint");
    auto *out = obs_properties_add_list(p, "output", tr("Output"), OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
    obs_property_list_add_int(out, tr("Canvas"), 0);
    obs_property_list_add_int(out, tr("Native"), 1);
    obs_property_list_add_int(out, "1920 × 1080", 2);
    obs_property_list_add_int(out, "3840 × 2160", 3);
    auto *device = obs_properties_add_list(p, "device_profile", tr("Device"), OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
    obs_property_list_add_int(device, tr("DeviceAuto"), 0);
    obs_property_list_add_int(device, tr("DeviceTablet"), 1);
    obs_property_list_add_int(device, tr("DevicePhone"), 2);
    obs_property_set_modified_callback(device, refresh);
    auto *region = obs_properties_add_list(p, "crop", tr("Input"), OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
    obs_property_list_add_int(region, tr("Detect"), 0);
    obs_property_list_add_int(region, tr("Whole"), 1);
    obs_property_list_add_int(region, tr("Manual"), 2);
    obs_property_list_add_int(region, tr("DeviceFit"), 3);
    obs_property_set_modified_callback(region, refresh);
    obs_properties_add_int(p, "left", tr("Left"), 0, 16384, 1);
    obs_properties_add_int(p, "right", tr("Right"), 0, 16384, 1);
    obs_properties_add_int(p, "top", tr("Top"), 0, 16384, 1);
    obs_properties_add_int(p, "bottom", tr("Bottom"), 0, 16384, 1);
    obs_properties_add_int(p, "device_width", tr("DeviceWidth"), 32, 16384, 1);
    obs_properties_add_int(p, "device_height", tr("DeviceHeight"), 32, 16384, 1);
    hint(p, "device_info", "DeviceHelp");
    obs_property_set_modified_callback(obs_properties_add_bool(p, "debug", tr("Inspect")), refresh);
    hint(p, "debug_help", "InspectHelp");
    obs_properties_add_bool(p, "play_crop", tr("PlayCrop"));
    obs_properties_add_float_slider(p, "zoom", tr("Zoom"), 0.5, 3.0, 0.01);

    auto *bg = obs_properties_create();
    obs_properties_add_float_slider(bg, "blur", tr("Blur"), 0.25, 3.0, 0.05);
    obs_properties_add_float_slider(bg, "inner_zoom", tr("InnerZoom"), 1.0, 3.0, 0.05);
    percentage(bg, "tint_mix", "TintMix");
    obs_property_set_modified_callback(obs_properties_get(bg, "tint_mix"), refresh);
    obs_properties_add_color(bg, "color", tr("Tint"));
    obs_properties_add_group(p, "background", tr("Background"), OBS_GROUP_CHECKABLE, bg);

    auto *lines = obs_properties_create();
    obs_property_int_set_suffix(obs_properties_add_int_slider(lines, "radius", tr("Radius"), 0, 400, 1), " px");
    percentage(lines, "border_alpha", "BorderOpacity");
    obs_properties_add_group(p, "border", tr("Border"), OBS_GROUP_CHECKABLE, lines);
    percentage(p, "ring", "Ring");
    percentage(p, "disk", "Disk");

    obs_property_set_modified_callback(obs_properties_add_bool(p, "advanced", tr("Advanced")), refresh);
    auto *adv = obs_properties_create();
    obs_property_set_modified_callback(obs_properties_add_bool(adv, "auto_angle", tr("AutoAngle")), refresh);
    obs_properties_add_bool(adv, "reverse", tr("Reverse"));
    obs_property_float_set_suffix(obs_properties_add_float_slider(adv, "offset", tr("Offset"), -180, 180, 0.1), "°");
    obs_property_int_set_suffix(obs_properties_add_int_slider(adv, "inset", tr("Inset"), 0, 12, 1), " px");
    obs_properties_add_bool(adv, "compact", tr("Compact"));
    obs_properties_add_float_slider(adv, "threshold", tr("Threshold"), 0.30, 0.70, 0.01);
    obs_property_set_modified_callback(obs_properties_add_bool(adv, "protect", tr("Protect")), refresh);
    obs_properties_add_float_slider(adv, "tolerance", tr("Tolerance"), 0.10, 0.49, 0.01);
    obs_properties_add_bool(adv, "original_on_loss", tr("OnLoss"));
    hint(adv, "advanced_help", "AdvancedHelp");
    obs_properties_add_group(p, "advanced_group", tr("Calibration"), OBS_GROUP_NORMAL, adv);
    return p;
}

// A filter can be rendered several times per video tick (preview, projectors,
// child scenes). Cache its native source and reduced layers for that tick.
class Target {
    gs_texrender_t *rt;
public:
    explicit Target(gs_color_format format = GS_RGBA32F) : rt(gs_texrender_create(format, GS_ZS_NONE)) {}
    Target(const Target &) = delete;
    Target &operator=(const Target &) = delete;
    ~Target() { gs_texrender_destroy(rt); }

    gs_texture_t *tex() const { return rt ? gs_texrender_get_texture(rt) : nullptr; }
    bool begin(uint32_t w, uint32_t h)
    {
        if (!rt) return false;
        gs_texrender_reset(rt);
        if (!gs_texrender_begin(rt, w, h)) return false;
        gs_ortho(0.0f, float(w), 0.0f, float(h), -100.0f, 100.0f);
        return true;
    }
    void end() { gs_texrender_end(rt); }
};

class RenderState {
    const bool srgb;
    const bool linear;
public:
    RenderState() : srgb(gs_framebuffer_srgb_enabled()), linear(gs_set_linear_srgb(false))
    {
        gs_enable_framebuffer_srgb(false);
        gs_blend_state_push();
    }
    ~RenderState()
    {
        gs_blend_state_pop();
        gs_enable_framebuffer_srgb(srgb);
        gs_set_linear_srgb(linear);
    }
};

struct Filter {
    obs_source_t *context;
    Options opt;
    gs_effect_t *effect;
    Target frame{GS_RGBA};
    Target edges, reduced;
    Target rects[2], angles[2];
    Target blur[2] = {Target(GS_RGBA16F), Target(GS_RGBA16F)};
    int rectIndex = -1, angleIndex = -1;
    uint32_t w = 0, h = 0;
    std::atomic<uint32_t> outWidth{1920}, outHeight{1080};
    bool ready = false, failed = false, notified = false;
    float holdFrames = 12.0f;

    struct Region {
        int left, top, width, height;
    };

    Filter(obs_source_t *source, obs_data_t *settings, gs_effect_t *shader)
        : context(source), opt(settings), effect(shader) { dimensions(); }
    ~Filter() { gs_effect_destroy(effect); }

    void reset()
    {
        rectIndex = angleIndex = -1;
        ready = false;
    }

    void dimensions()
    {
        obs_video_info vi{};
        const bool haveVideo = obs_get_video_info(&vi);
        if (haveVideo && vi.fps_den)
            holdFrames = std::clamp(std::round(0.20f * float(vi.fps_num) / float(vi.fps_den)), 2.0f, 48.0f);
        uint32_t width = haveVideo ? vi.base_width : 1920;
        uint32_t height = haveVideo ? vi.base_height : 1080;
        if (opt.output == 1 && w && h) { width = w; height = h; }
        if (opt.output == 2) { width = 1920; height = 1080; }
        if (opt.output == 3) { width = 3840; height = 2160; }
        outWidth.store(width, std::memory_order_relaxed);
        outHeight.store(height, std::memory_order_relaxed);
    }

    void size(uint32_t width, uint32_t height)
    {
        if (w != width || h != height) {
            w = width;
            h = height;
            reset();
        }
        dimensions();
    }

    void tick()
    {
        // A source that wasn't drawn on the last tick may have reconnected,
        // changed orientation or been re-enabled in another scene.
        if (!ready) reset();
        ready = false;
        failed = false;
        auto *target = obs_filter_get_target(context);
        if (target) size(obs_source_get_base_width(target), obs_source_get_base_height(target));
    }

    gs_eparam_t *param(const char *name) const { return gs_effect_get_param_by_name(effect, name); }
    void scalar(const char *name, float value) { gs_effect_set_float(param(name), value); }
    void texture(const char *name, gs_texture_t *value) { gs_effect_set_texture(param(name), value); }
    void two(const char *name, float x, float y)
    {
        vec2 v;
        vec2_set(&v, x, y);
        gs_effect_set_vec2(param(name), &v);
    }
    void four(const char *name, float x, float y, float z, float a)
    {
        vec4 v;
        vec4_set(&v, x, y, z, a);
        gs_effect_set_vec4(param(name), &v);
    }
    void input()
    {
        texture("image", frame.tex());
        two("sourceSize", float(w), float(h));
    }
    void tracking()
    {
        four("tracking", opt.inset, float(opt.compact), opt.tolerance, float(opt.protect));
    }
    bool draw(const char *tech, uint32_t width, uint32_t height)
    {
        bool drew = false;
        while (gs_effect_loop(effect, tech)) {
            gs_draw_sprite(nullptr, 0, width, height);
            drew = true;
        }
        return drew;
    }
    bool pass(Target &target, const char *tech, uint32_t width, uint32_t height)
    {
        if (!target.begin(width, height)) return false;
        const bool done = draw(tech, width, height);
        target.end();
        return done && target.tex();
    }

    Region sourceRegion() const
    {
        const int width = int(w), height = int(h);
        if (opt.crop == 2)
            return {opt.left, opt.top, width - opt.left - opt.right, height - opt.top - opt.bottom};
        if (opt.crop != 3) return {0, 0, width, height};

        // Use the device's landscape aspect when a transport fits the screen into
        // a centred canvas. Absolute dimensions need not match the capture size.
        const int wide = std::max(opt.deviceWidth, opt.deviceHeight);
        const int shortSide = std::min(opt.deviceWidth, opt.deviceHeight);
        const int fitWidth = std::min(width, int(std::lround(double(height) * wide / shortSide)));
        const int fitHeight = std::min(height, int(std::lround(double(width) * shortSide / wide)));
        return {(width - fitWidth) / 2, (height - fitHeight) / 2, fitWidth, fitHeight};
    }

    bool locate()
    {
        const bool automatic = opt.crop == 0;
        // A screen inside a fixed-size Moblin stream can change its bounds
        // at any time. Only explicit full-frame or manual bounds are cached.
        if (rectIndex >= 0 && !automatic) return true;
        if (automatic) {
            input();
            if (!pass(edges, "Scan", 64, 32)) return false;
            texture("areas", edges.tex());
            if (!pass(reduced, "Reduce", 8, 4)) return false;
        }
        const int next = rectIndex == 0 ? 1 : 0;
        const auto region = sourceRegion();
        if (region.width < 32 || region.height < 32) return false;

        input();
        tracking();
        four("manualRect", float(region.left), float(region.top),
             float(region.left + region.width), float(region.top + region.height));
        scalar("autoRegion", float(automatic));
        scalar("hasHistory", float(rectIndex >= 0));
        texture("areas", automatic ? reduced.tex() : frame.tex());
        texture("history", rectIndex < 0 ? frame.tex() : rects[rectIndex].tex());
        if (!pass(rects[next], "Locate", 1, 1)) return false;
        rectIndex = next;
        return true;
    }

    bool decode()
    {
        const int next = angleIndex == 0 ? 1 : 0;
        input();
        tracking();
        texture("areas", rects[rectIndex].tex());
        texture("history", angleIndex < 0 ? frame.tex() : angles[angleIndex].tex());
        four("stateConfig", float(angleIndex >= 0), holdFrames, float(opt.autoAngle), opt.threshold);
        if (!pass(angles[next], "Decode", 1, 1)) return false;
        angleIndex = next;
        return true;
    }

    bool soften()
    {
        if (!opt.background || opt.debug) return true;
        const auto region = sourceRegion();
        uint32_t bw = uint32_t(region.width), bh = uint32_t(region.height);
        while (std::min(bw, bh) >= 256) { bw /= 2; bh /= 2; }
        gs_texture_t *tex = frame.tex();
        for (int i = 0; i < 6; ++i) {
            texture("image", tex);
            texture("areas", rects[rectIndex].tex());
            two("sourceSize", float(w), float(h));
            two("blurStep", i % 2 ? opt.blur / float(bw) : 0.0f, i % 2 ? 0.0f : opt.blur / float(bh));
            scalar("firstBlur", float(i == 0));
            if (!pass(blur[i % 2], "Blur", bw, bh)) return false;
            tex = blur[i % 2].tex();
        }
        return true;
    }

    bool prepare()
    {
        if (!frame.begin(w, h)) return false;
        vec4 clear{};
        gs_clear(GS_CLEAR_COLOR, &clear, 0.0f, 0);
        gs_enable_blending(true);
        gs_blend_function_separate(GS_BLEND_SRCALPHA, GS_BLEND_INVSRCALPHA, GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
        // Renders the preceding filter, a custom source, or libobs's native
        // async-video path (including Mobcam YUV -> RGB) exactly once.
        obs_source_skip_video_filter(context);
        frame.end();
        gs_enable_framebuffer_srgb(false);
        gs_enable_blending(false);
        if (!frame.tex()) return false;
        ready = true;
        failed = !locate() || !decode() || !soften();
        if (failed && !notified)
            blog(LOG_WARNING, "[obs-rotaeno-gimbal] Invalid crop or unavailable GPU pass; showing original.");
        notified = failed;
        return true;
    }

    bool render()
    {
        auto *target = obs_filter_get_target(context);
        if (!target || !obs_filter_get_parent(context)) return true;
        const uint32_t width = obs_source_get_base_width(target), height = obs_source_get_base_height(target);
        if (width != w || height != h) size(width, height);
        if (!w || !h) return true;
        if (w < 32 || h < 32 || w > 16384 || h > 16384) return false;

        RenderState saved;
        if (!ready && !prepare()) return false;
        const uint32_t ow = outWidth.load(std::memory_order_relaxed), oh = outHeight.load(std::memory_order_relaxed);
        gs_enable_blending(true);
        gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
        input();
        two("outputSize", float(ow), float(oh));
        if (failed) return draw("CopyFit", ow, oh);
        texture("areas", rects[rectIndex].tex());
        texture("rotationState", angles[angleIndex].tex());
        if (opt.debug) {
            tracking();
            return draw("DebugView", ow, oh);
        }
        scalar("showOriginal", float(opt.originalOnLoss));
        texture("softImage", (opt.background && blur[1].tex()) ? blur[1].tex() : frame.tex());
        four("frameStyle", opt.zoom, opt.radius, opt.border, float(opt.playCrop));
        scalar("deviceProfile", float(opt.deviceProfile));
        four("backdrop", opt.ring, opt.disk, opt.innerZoom, float(opt.background));
        two("angleControl", opt.direction, opt.offset);
        four("tint", float(opt.color & 255) / 255.0f, float((opt.color >> 8) & 255) / 255.0f,
             float((opt.color >> 16) & 255) / 255.0f, opt.tintMix);
        return draw("Draw", ow, oh);
    }
};

void *createFilter(obs_data_t *settings, obs_source_t *context)
{
    char *file = obs_module_file("rota.effect");
    char *errors = nullptr;
    obs_enter_graphics();
    auto *effect = file ? gs_effect_create_from_file(file, &errors) : nullptr;
    Filter *f = effect ? new (std::nothrow) Filter(context, settings, effect) : nullptr;
    if (!f && effect) gs_effect_destroy(effect);
    obs_leave_graphics();
    if (!f) blog(LOG_ERROR, "[obs-rotaeno-gimbal] Failed to create filter (%s): %s",
                 file ? file : "missing rota.effect", errors ? errors : "check graphics log");
    bfree(errors);
    bfree(file);
    return f;
}

void destroyFilter(void *data)
{
    obs_enter_graphics();
    delete static_cast<Filter *>(data);
    obs_leave_graphics();
}
void update(void *data, obs_data_t *settings)
{
    auto &f = *static_cast<Filter *>(data);
    Options next(settings);
    if (next.needsDetection(f.opt)) f.reset();
    f.opt = next;
    f.dimensions();
}
void videoTick(void *data, float) { static_cast<Filter *>(data)->tick(); }
void videoRender(void *data, gs_effect_t *)
{
    auto &f = *static_cast<Filter *>(data);
    if (!f.render()) obs_source_skip_video_filter(f.context);
}
uint32_t getWidth(void *data) { return static_cast<Filter *>(data)->outWidth.load(std::memory_order_relaxed); }
uint32_t getHeight(void *data) { return static_cast<Filter *>(data)->outHeight.load(std::memory_order_relaxed); }
} // namespace

MODULE_EXPORT const char *obs_module_name() { return "RotaGimbal"; }
MODULE_EXPORT const char *obs_module_description() { return tr("Description"); }
MODULE_EXPORT bool obs_module_load()
{
    obs_source_info info{};
    info.id = id;
    info.type = OBS_SOURCE_TYPE_FILTER;
    info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW;
    info.get_name = filterName;
    info.create = createFilter;
    info.destroy = destroyFilter;
    info.get_defaults = defaults;
    info.get_properties = properties;
    info.update = update;
    info.video_tick = videoTick;
    info.video_render = videoRender;
    info.get_width = getWidth;
    info.get_height = getHeight;
    obs_register_source(&info);
    blog(LOG_INFO, "[obs-rotaeno-gimbal] %s loaded (Stream Encoding V2)", ROTA_VERSION);
    return true;
}
