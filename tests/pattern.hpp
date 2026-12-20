// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
constexpr float tau = 6.2831853071795864769f;
struct FrameBox {
    int w = 640, h = 480, left = 0, top = 0, right = 0, bottom = 0;
    int width() const { return w - left - right; }
    int height() const { return h - top - bottom; }
};
inline void markers(Image &img, FrameBox dim, int code, int size)
{
    for (int i = 0; i < 4; ++i) {
        const int bits = (code >> (9 - 3*i)) & 7;
        Pixel px{uint8_t((bits & 4) ? 255 : 0), uint8_t((bits & 2) ? 255 : 0), uint8_t((bits & 1) ? 255 : 0), 255};
        if (code < 0) px = {126, 126, 126, 255};
        const int x0 = (i & 1) ? dim.w - dim.right - size : dim.left;
        const int y0 = (i & 2) ? dim.h - dim.bottom - size : dim.top;
        for(int y=0; y<size; ++y) for(int x=0; x<size; ++x) img.at(x0+x, y0+y) = px;
    }
}
inline float visibleHeight(FrameBox dim)
{
    return std::min(float(dim.height()), float(dim.width()) / 1.7763157895f);
}
inline Image calibration(FrameBox dim, int marker, int physical, int size = 5)
{
    Image img(dim.w, dim.h);
    const int w = dim.width(), h = dim.height();
    float radius = 0.32f * visibleHeight(dim);
    float angle = physical * (tau/4096.0f);
    float x0 = 0.5f*w + radius*std::cos(angle), y0 = 0.5f*h + radius*std::sin(angle);
    float r = std::max(4.0f, float(w)*0.014f);
    for (int y=0; y<h; ++y) {
        for (int x=0; x<w; ++x) {
            Pixel col{uint8_t(24 + x*44/w), uint8_t(35 + y*140/h), uint8_t(80 + (x*6/w%2)*80), 255};
            float dx = x+0.5f-x0, dy = y+0.5f-y0;
            if(dx*dx + dy*dy < r*r) col = {255, 0, 0, 255};
            img.at(dim.left+x, dim.top+y) = col;
        }
    }
    markers(img, dim, marker, size);
    return img;
}
inline double residual(const Image &img, FrameBox dim, float zoom = 1.45f, bool tabletCrop = true)
{
    double x = 0.0, y = 0.0, n = 0;
    for (int j = img.h / 6; j < img.h * 5 / 6; ++j) {
        for (int i = img.w / 4; i < img.w * 3 / 4; ++i) {
            auto c = img.at(i, j);
            if(c.r > 192 && c.b < 55 && c.g < 55) { x += i+0.5; y += j+0.5; ++n; }
        }
    }
    const double height = tabletCrop ? visibleHeight(dim) : dim.height();
    const double scale = zoom * std::min(img.w, img.h) / std::hypot(double(dim.width()), height);
    const double refX = 0.5 * img.w + 0.32 * visibleHeight(dim) * scale;
    const double refY = 0.5 * img.h;
    if (n < 6) { fprintf(stderr, "Target not visible.\n"); return 9999; }
    double d = std::hypot(x/n-refX, y/n-refY);
    if (d > 1.2) fprintf(stderr, "Target at %.2f, %.2f; wanted %.2f, %.2f (%.2f px)\n", x/n,y/n,refX,refY,d);
    return d;
}
inline void basicTest(const fs::path &dest)
{
    Fixture f;
    FrameBox dim;
    double worst = 0;
    Sequence(67, [&](int i) {
        const int code = (3982 + i*67) % 4096;
        f.send(calibration(dim, code, code));
    }, [&](int i) {
        Image out = f.render();
        if (i == 0 || i == 9 || i == 17) out.write(dest/("probe-" + std::to_string(i) + ".rgba"));
        if (i == 9) check(out.pixels == f.render().pixels, "Repeated render changed the image");
        worst = std::max(worst, residual(out, dim));
        check(worst < 1.2, "Marker direction, angle, or aspect ratio mismatch");
        check(out.at(6, 6).a == 255, "Opaque blur did not cover output");
    });
    printf("PASS: full turn, wrap, same-tick redraw (worst %.3f px at 960x540)\n", worst);
}
