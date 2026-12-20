// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Drive the actual main OBS scene. No GPU readback, screen capture, or file
// encoding during timed frames. Only the generated test input is shown.
static void benchmark(const fs::path &rawPath, int frames)
{
    std::ifstream input(rawPath, std::ios::binary);
    size_t stride = size_t(tablet.w) * tablet.h * 3 / 2;
    const size_t sourceFrames = std::min<size_t>(120, fs::file_size(rawPath) / stride);
    check(sourceFrames >= 2, "Insufficient NV12 data");
    std::vector<uint8_t> data(sourceFrames * stride);
    input.read(reinterpret_cast<char *>(data.data()), data.size());
    check(input.good(), "Could not read performance signal");

    Fixture f;
    using Scene = std::unique_ptr<obs_scene_t, decltype(&obs_scene_release)>;
    using Canvas = std::unique_ptr<obs_canvas_t, decltype(&obs_canvas_release)>;
    Canvas canvas(obs_get_main_canvas(), obs_canvas_release);
    Scene scene(obs_canvas_scene_create(canvas.get(), "Synthetic tablet"), obs_scene_release);
    check(bool(scene) && obs_scene_add(scene.get(), f.src.get()), "No benchmark scene");
    obs_set_output_source(0, obs_scene_get_source(scene.get()));
    unsigned lag = 0, total = 0;
    uint64_t start = 0;
    const int warmup = 90;
    try {
        Sequence(frames + warmup + 1, [&](int i) {
            f.sendNV12(data.data() + (size_t(i) % sourceFrames) * stride, tablet.w, tablet.h);
        }, [&](int i) {
            if (i == 30) {
                auto *target = gs_get_render_target();
                check(target && gs_texture_get_width(target) == 3840 && gs_texture_get_height(target) == 2160,
                      "OBS main texture missing");
                const auto fmt = gs_texture_get_color_format(target);
                check(fmt == GS_RGBA || fmt == GS_BGRA, "Unexpected main texture format");
                Image img(3840,2160);
                auto *stage = gs_stagesurface_create(3840,2160,fmt);
                check(stage != nullptr, "No scene stage surface");
                gs_stage_texture(stage,target);
                uint8_t *ptr = nullptr;
                uint32_t pitch = 0;
                bool mapped = gs_stagesurface_map(stage,&ptr,&pitch);
                if (mapped) {
                    for (size_t y=0; y<2160; ++y)
                        memcpy(img.pixels.data()+y*3840,ptr+y*pitch,3840*4);
                    gs_stagesurface_unmap(stage);
                }
                gs_stagesurface_destroy(stage);
                check(mapped,"Could not read the OBS scene");
                if (fmt == GS_BGRA) for (auto &pix : img.pixels) std::swap(pix.r, pix.b);
                check(residual(img,tablet)<4.0 && img.at(20,20).a==255, "4K scene did not contain the stabilized signal");
                puts("PASS: verified target and background in actual 3840x2160 main scene texture during warmup");
            }
            if (i == warmup) {
                check(obs_source_get_width(f.src.get()) == 3840 && obs_source_get_height(f.src.get()) == 2160,
                      "Benchmark output is not 4K");
                start = os_gettime_ns();
                total = obs_get_total_frames();
                lag = obs_get_lagged_frames();
            }
            if (i == frames + warmup) {
                const double elapsed = (os_gettime_ns()-start)*1e-9;
                const unsigned dropped = obs_get_lagged_frames() - lag;
                const unsigned ticks = obs_get_total_frames() - total;
                printf("D3D11 | NV12 1920x1440 -> OBS scene 3840x2160 | %d updates | %.3f s | %.2f fps | "
                       "render lag %u/%u | OBS latest average %.3f ms\n",
                       frames, elapsed, frames / elapsed, dropped, ticks, obs_get_average_frame_time_ns()*1e-6);
            }
        }, true);
    } catch (...) {
        obs_set_output_source(0, nullptr);
        obs_source_remove(obs_scene_get_source(scene.get()));
        throw;
    }
    obs_set_output_source(0, nullptr);
    obs_source_remove(obs_scene_get_source(scene.get()));
}
