// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Generate an original 4:3 tablet signal with known encoded orientation.
inline void generateCompass(const fs::path &effectPath, const fs::path &path, int frames, int tile)
{
    std::ofstream file(path, std::ios::binary);
    check(file.good(), "Cannot create demo stream");
    obs_enter_graphics();
    char *err = nullptr;
    auto *effect = gs_effect_create_from_file(effectPath.generic_u8string().c_str(), &err);
    if (!effect && err) fprintf(stderr,"%s\n",err);
    bfree(err);
    auto *target = gs_texrender_create(GS_RGBA,GS_ZS_NONE);
    auto *stage = gs_stagesurface_create(1920,1440,GS_RGBA);
    obs_leave_graphics();
    Image frame(1920,1440);
    bool ok = effect && target && stage;
    for (int i=0; i<frames && ok; ++i) {
        const float t = float(i)/frames;
        const float p = tau*t;
        const float t2 = std::clamp((t-0.41f)/0.34f,0.0f,1.0f);
        const float motion = t2*t2*(3.0f-2.0f*t2);
        const float angle = 39.0f*std::sin(2*p-0.72f) + 13.0f*std::sin(3*p+0.35f) + 360.0f*motion;
        int bits = int(std::lround(angle * (4096.0f/360.0f))) & 4095;
        obs_enter_graphics();
        gs_begin_scene();
        gs_texrender_reset(target);
        ok = gs_texrender_begin(target,1920,1440);
        if (ok) {
            gs_ortho(0,1920,0,1440,-100,100);
            gs_blend_state_push();
            gs_enable_blending(false);
            gs_effect_set_float(gs_effect_get_param_by_name(effect,"phase"),p);
            gs_effect_set_float(gs_effect_get_param_by_name(effect,"code"),float(bits));
            gs_effect_set_float(gs_effect_get_param_by_name(effect,"tile"),float(tile));
            while(gs_effect_loop(effect,"Draw")) gs_draw_sprite(nullptr,0,1920,1440);
            gs_blend_state_pop();
            gs_texrender_end(target);
            gs_stage_texture(stage,gs_texrender_get_texture(target));
            uint8_t *src = nullptr;
            uint32_t stride = 0;
            ok = gs_stagesurface_map(stage,&src,&stride);
            if (ok) {
                for (int y=0; y<1440; ++y) memcpy(frame.pixels.data()+y*1920,src+size_t(y)*stride,1920*4);
                gs_stagesurface_unmap(stage);
            }
        }
        gs_end_scene();
        obs_leave_graphics();
        file.write(reinterpret_cast<const char *>(frame.pixels.data()), frame.pixels.size()*4);
        ok = ok && file.good();
    }
    obs_enter_graphics();
    if (stage) gs_stagesurface_destroy(stage);
    if (target) gs_texrender_destroy(target);
    if (effect) gs_effect_destroy(effect);
    obs_leave_graphics();
    check(ok, "Could not render compass");
}
inline void renderClip(const fs::path &path, const fs::path &target, int limit)
{
    Fixture f;
    std::ifstream raw(path,std::ios::binary);
    std::ofstream file(target,std::ios::binary);
    std::vector<uint8_t> frame(1920*1440*3/2);
    const int n=int(fs::file_size(path)/frame.size());
    check(n>0 && fs::file_size(path)%frame.size()==0,"Input must be 1920x1440 NV12");
    Sequence(limit>0?std::min(limit,n):n, [&](int) {
        raw.read(reinterpret_cast<char *>(frame.data()),frame.size());
        check(raw.good(),"Could not read clip");
        f.sendNV12(frame.data(),1920,1440);
    }, [&](int) {
        Image out=f.render(1920,1080);
        file.write(reinterpret_cast<const char *>(out.pixels.data()),out.pixels.size()*4);
        check(file.good(),"Could not write clip");
    });
}
