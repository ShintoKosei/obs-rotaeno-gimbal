// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
inline void checkCrops()
{
    std::array<FrameBox, 5> dims = {{
        {960,540,120,0,120,0}, {960,540,0,70,0,70},
        {960,540,80,40,80,40}, {960,540,39,15,175,95}, {736,552,0,0,0,0}
    }};
    Fixture f;
    for (size_t test=0; test<dims.size(); ++test) {
        FrameBox dim = dims[test];
        if (test==3) f.configure(R"({"crop":2,"left":39,"top":15,"right":175,"bottom":95})");
        if (test==4) f.configure(R"({"crop":1,"left":0,"top":0,"right":0,"bottom":0})");
        Sequence(17, [&](int i) {
            const int code = 3512 + i * 38;
            f.send(calibration(dim, code & 4095, code));
        }, [&](int i) {
            Image out = f.render();
            if (i > 0 && residual(out,dim) >= 1.2) {
                fprintf(stderr, "Mismatch for bounds case %zu, input frame %d\n",test,i);
                check(false,"Device bounds failed");
            }
        });
    }
    puts("PASS: pillarbox, letterbox, four-sided bars, asymmetric manual crop, input resize");
}
inline void checkSettings(const fs::path &dest)
{
    FrameBox dim;
    Fixture f;
    f.configure(R"({"crop":1,"ring":0,"disk":0,"background":false,"border":false})");
    Sequence(27, [&](int i) {
        const int physical = 410;
        int code = physical;
        if (i == 2) code = physical + 2048;
        if (i >= 4 && i < 18) code = -1;
        if (i == 19) f.configure(R"({"auto_angle":false,"offset":36.03515625})");
        if (i == 20) f.configure(R"({"auto_angle":true,"offset":0,"reverse":true})");
        if (i == 21) f.configure(R"({"reverse":false,"debug":true,"output":2})");
        if (i == 22) f.configure(R"({"debug":false,"output":1})");
        if (i == 23) f.configure(R"({"output":3,"crop":2,"left":9000})");
        if (i == 24) f.configure(R"({"crop":1,"left":0,"compact":true,"inset":0})");
        if (i == 25) obs_source_output_video(f.src.get(), nullptr);
        else f.send(calibration(dim, i==20? 4096-code: code, physical, i==24 ? 2 : 5));
    }, [&](int i) {
        const Image out = f.render();
        if (i == 21) {
            check(obs_source_get_width(f.src.get())==1920, "1080p selection failed");
            out.write(dest/"inspect-960x540.rgba");
            const auto p = out.at(121,200);
            check(p.r == 255 && p.g >= 174 && p.g < 178 && p.b < 34, "Expected amber on single-frame jump");
        } else if (i == 22) {
            check(obs_source_get_width(f.src.get())==640 && obs_source_get_height(f.src.get())==480,
                  "Match input selection failed");
        } else if (i == 16 || i == 17 || i == 23) {
            check(out.at(155,35).a==255 && out.at(45,20).a==0, "Lost signal or invalid crop fallback failed");
        } else if (i == 25) {
            check(out.at(480,270).a==0, "Disconnect was not transparent");
        } else {
            check(residual(out,dim)<1.2, "Hold, reverse, fixed angle or compact marker failed");
            check(out.at(480,270).a==255 && out.at(6,6).a==0, "Transparency failed");
        }
    });
    puts("PASS: bit glitch, missing markers, recovery, fixed/reverse, diagnostic, sizes, invalid crop, disconnect");
}

inline void checkStyle()
{
    Fixture f;
    const FrameBox dim{};
    Image frames[6];
    Sequence(6, [&](int i) {
        if (i == 0) f.configure(R"({"crop":1,"play_crop":true})");
        if (i == 1) f.configure(R"({"blur":2.9})");
        if (i == 2) f.configure(R"({"color":255,"tint_mix":100})");
        if (i == 3) f.configure(R"({"background":false})");
        if (i == 4) f.configure(R"({"ring":0,"disk":0})");
        if (i == 5) f.configure(R"({"border":false,"play_crop":false})");
        f.send(calibration(dim, 0, 0));
    }, [&](int i) { frames[i] = f.render(); });
    int changed = 0;
    for (int x=0; x<960; ++x)
        if (std::abs(frames[0].at(x,20).b - frames[1].at(x,20).b)>3) ++changed;
    check(changed > 50, "Blur strength has no effect");
    check(frames[0].at(480,270) == frames[1].at(480,270), "Blur modified foreground");
    check(frames[2].at(10,10) == Pixel{255,0,0,255}, "Tint is not red");
    check(frames[3].at(10,10).a == 0 && frames[3].at(480,55).a>=23 && frames[3].at(480,55).a<=28,
          "Alpha of disk or backdrop is wrong");
    check(frames[4].at(480,55).a == 0, "Disk did not switch off");
    check(frames[5].at(480,55).a == 255, "Tablet crop did not switch off");
    puts("PASS: blur control, sharp foreground, tint, disk, alpha, tablet frame");
}

inline void checkWeakBits()
{
    // Blue encodes 64 in the top-right corner, red encodes 32 at bottom-left.
    // Compression can make both channels marginal, with opposite bit errors.
    FrameBox dim;
    Fixture f;
    Sequence(14, [&](int i) {
        const int code = 2518 + (i-10)*81;
        auto img = calibration(dim,code,code);
        if (i == 10) {
            for (int y=0; y<5; ++y) for (int x=0; x<5; ++x) {
                img.at(dim.w-1-x, y).b = 117;
                img.at(x, dim.h-1-y).r = 140;
            }
        }
        f.send(img);
    }, [&](int) {
        Image out = f.render();
        check(residual(out,dim)<1.2, "Simultaneous weak channels were not corrected");
    });
    puts("PASS: two simultaneous marginal channels during a fast turn");
}

inline void checkDeviceProfiles()
{
    struct TestCase {
        FrameBox box;
        const char *settings;
        bool tabletCrop;
    };
    const std::array<TestCase, 7> cases = {{
        {{1920,1440}, R"({"device_profile":0,"crop":0})", true},
        {{2532,1170}, R"({"device_profile":2,"crop":0})", false},
        {{1920,1080,240,0,240,0}, R"({"device_profile":0,"crop":0})", true},
        {{1920,1080,0,96,0,96}, R"({"device_profile":0,"crop":0})", false},
        {{1920,1080,240,0,240,0}, R"({"device_profile":1,"crop":3,"device_width":1920,"device_height":1440})", true},
        {{1920,1080,0,96,0,97}, R"({"device_profile":2,"crop":3,"device_width":1170,"device_height":2532})", false},
        {{1920,1440}, R"({"device_profile":2,"crop":1})", false}
    }};
    constexpr int angle = 370;
    for (const auto &test : cases) {
        Fixture fixture;
        fixture.configure(test.settings);
        const auto frame = calibration(test.box, angle, angle);
        Sequence(3, [&](int) { fixture.send(frame); }, [&](int i) {
            if (i == 2)
                check(residual(fixture.render(), test.box, 1.45f, test.tabletCrop) < 1.2,
                      "Wrong device profile or device bounds");
        });
    }
    puts("PASS: tablet/phone profiles, 1920x1440 and 2532x1170 capture, 16:9 transport with bars");
}

inline void checkFixedBackground()
{
    Fixture fixture;
    auto frame = calibration(FrameBox{}, 0, 0);
    Image zero, rotated, next;
    fixture.configure(R"({"crop":1,"auto_angle":false,"zoom":0.8,"ring":0,"disk":0})");
    Sequence(3, [&](int i) {
        if (i == 1) fixture.configure(R"({"offset":67})");
        if (i == 2)
            for (auto &p : frame.pixels) p.b /= 2;
        fixture.send(frame);
    }, [&](int i) {
        auto output = fixture.render();
        if (i == 0) zero = std::move(output);
        if (i == 1) rotated = std::move(output);
        if (i == 2) next = std::move(output);
    });
    int backgroundChanges = 0;
    for (int y=15; y<85; ++y) {
        for (int x=20; x<170; ++x) {
            check(zero.at(x,y) == rotated.at(x,y), "Foreground angle changed the background coordinates");
            if (!(rotated.at(x,y) == next.at(x,y))) ++backgroundChanges;
        }
    }
    check(backgroundChanges > 9000, "Background did not follow video content");
    check(zero.pixels != rotated.pixels, "Foreground did not rotate");
    puts("PASS: blurred backdrop stays fixed under angle changes and samples new video content");
}
