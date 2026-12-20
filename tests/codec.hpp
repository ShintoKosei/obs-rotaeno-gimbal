// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
constexpr FrameBox tablet{1920, 1440, 0, 0, 0, 0};
inline int tabletCode(int index) { return (3973 + index * 37) & 4095; }

inline void generateTablet(const fs::path &path, int count, int markerSize)
{
    std::ofstream file(path, std::ios::binary);
    for (int i=0; i<count; ++i) {
        int code = tabletCode(i);
        Image input = calibration(tablet, code, code, markerSize);
        // Simulate the dark bands above and below the playfield on a tablet.
        for (int y=0; y<180; ++y) {
            for (int x=0; x<input.w; ++x) {
                input.at(x,y) = {0,0,0,255};
                input.at(x,input.h-1-y) = {0,0,0,255};
            }
        }
        markers(input, tablet, code, markerSize);
        file.write(reinterpret_cast<const char *>(input.pixels.data()), input.pixels.size() * 4);
        check(file.good(), "Writing tablet signal failed");
    }
}

inline void codecTest(const fs::path &path, const fs::path &dest, bool useMobcam=false)
{
    Fixture f(useMobcam);
    std::ifstream raw(path, std::ios::binary);
    std::vector<uint8_t> frame(tablet.w * tablet.h * 3 / 2);
    const int count = int(fs::file_size(path)/frame.size());
    check(count > 0 && fs::file_size(path) % frame.size() == 0, "Bad NV12 frame count");
    double worst = 0.0;
    int failures = 0;
    Sequence(count, [&](int) {
        raw.read(reinterpret_cast<char *>(frame.data()), frame.size());
        check(raw.good(), "Reading NV12 failed");
        f.sendNV12(frame.data(), tablet.w, tablet.h);
    }, [&](int i) {
        Image out = f.render();
        const auto delta = residual(out, tablet);
        if (delta >= 1.5) {
            fprintf(stderr, "NV12 mismatch at frame %d, code %d\n", i, tabletCode(i));
            if (failures < 2) out.write(dest/("nv12-fail-" + std::to_string(i) + ".rgba"));
            ++failures;
        }
        if (i == 21) {
            out.write(dest/"nv12-960x540.rgba");
            f.render(3840,2160).write(dest/"nv12-3840x2160.rgba");
        }
        worst = std::max(worst, delta);
    });
    printf("Codec test: %d/%d within 1.5 px (worst %.3f px at 960x540)\n", count-failures, count, worst);
    check(failures == 0, "One or more decoded NV12 frames missed the target");
    if (useMobcam) {
        check(!obs_source_showing(f.src.get()), "Mobcam source unexpectedly visible");
        puts("PASS: installed Mobcam source with synthetic frames (offline; no live USB input)");
    }
}
