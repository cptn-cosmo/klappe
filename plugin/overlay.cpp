// SPDX-License-Identifier: GPL-3.0-or-later

// Loaded by gpu-screen-recorder to draw mouse clicks and pressed keys into the video.
// Without Klappe providing data it draws nothing, but still loads: failing would end the recording.

#include <gsr/plugin.h>

#include <GLES3/gl3.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "overlaydata.h"

#define EXPORT extern "C" __attribute__((visibility("default")))

// The recorder uses either OpenGL ES or desktop OpenGL, so nothing is linked.
#define GL_FUNCTIONS(F) \
    F(ActiveTexture) F(AttachShader) F(BindAttribLocation) F(BindBuffer) F(BindTexture) F(BindVertexArray) F(BlendFuncSeparate) F(BufferData) \
    F(CompileShader) F(CreateProgram) F(CreateShader) F(DeleteBuffers) F(DeleteProgram) F(DeleteShader) F(DeleteTextures) F(DeleteVertexArrays) \
    F(Disable) F(DrawArrays) F(Enable) F(EnableVertexAttribArray) F(GenBuffers) F(GenTextures) F(GenVertexArrays) F(GetIntegerv) \
    F(GetProgramiv) F(GetUniformLocation) F(IsEnabled) F(LinkProgram) F(ShaderSource) F(TexImage2D) F(TexParameteri) F(Uniform1f) F(Uniform1i) \
    F(Uniform2f) F(Uniform3f) F(Uniform4f) F(UseProgram) F(VertexAttribPointer)

namespace
{
struct Functions {
#define DECLARE(name) decltype(&gl##name) name;
    GL_FUNCTIONS(DECLARE)
#undef DECLARE

    bool load(bool es)
    {
        void *library = dlopen(es ? "libGLESv2.so.2" : "libGL.so.1", RTLD_LAZY);
        if (!library)
            return false;
#define LOAD(name) \
    name = reinterpret_cast<decltype(name)>(dlsym(library, "gl" #name)); \
    if (!name) \
        return false;
        GL_FUNCTIONS(LOAD)
#undef LOAD
        return true;
    }
};

// A quad around a center; the first row of the framebuffer is the top of the video.
constexpr const char *VertexShader = R"(
attribute vec2 corner;
uniform vec4 rect;
uniform vec2 video;
varying vec2 at;
void main() {
    at = corner;
    gl_Position = vec4((rect.xy + corner * rect.zw) / video * 2.0 - 1.0, 0.0, 1.0);
})";

constexpr const char *SpriteShader = R"(
#ifdef GL_ES
precision highp float;
#endif
varying vec2 at;
uniform sampler2D image;
uniform float opacity;
void main() {
    gl_FragColor = texture2D(image, at * 0.5 + 0.5) * opacity;
})";

// A dot that fades and a ring that grows, each with a dark edge to stand out on any color.
constexpr const char *ClickShader = R"(
#ifdef GL_ES
precision highp float;
#endif
varying vec2 at;
uniform float radius;
uniform float progress;
uniform vec3 color;
float disc(float distance, float size) {
    return clamp(size - distance + 0.5, 0.0, 1.0);
}
void main() {
    float d = length(at) * radius;
    float size = radius * 0.85 * (0.3 + 0.7 * progress);
    float line = max(radius * 0.14 * (1.0 - 0.4 * progress), 2.0);
    float edge = line + max(radius * 0.06, 2.0);
    float fade = 1.0 - progress * progress * progress;
    float ring = disc(abs(d - size), line * 0.5);
    float shade = disc(abs(d - size), edge * 0.5) * 0.45;
    float dot = disc(d, radius * 0.3) * 0.7 * (1.0 - progress);
    float solid = max(ring, dot);
    float alpha = max(solid, shade);
    gl_FragColor = vec4(color * solid, alpha) * fade;
})";

struct Plugin {
    Functions gl{};
    Overlay::Data *data = nullptr;
    GLuint vertexArray = 0;
    GLuint buffer = 0;
    GLuint sprites = 0;
    GLuint clicks = 0;
    GLuint textures[Overlay::SpriteCount] = {};
    uint32_t uploaded[Overlay::SpriteCount] = {};
    uint32_t drawnRevision = 0;
    bool drewSomething = false;

    GLuint program(const char *fragmentSource) const
    {
        const GLuint program = gl.CreateProgram();
        const auto attach = [&](GLenum type, const char *source) {
            const GLuint shader = gl.CreateShader(type);
            gl.ShaderSource(shader, 1, &source, nullptr);
            gl.CompileShader(shader);
            gl.AttachShader(program, shader);
            gl.DeleteShader(shader);
        };
        attach(GL_VERTEX_SHADER, VertexShader);
        attach(GL_FRAGMENT_SHADER, fragmentSource);
        gl.BindAttribLocation(program, 0, "corner");
        gl.LinkProgram(program);
        GLint linked = 0;
        gl.GetProgramiv(program, GL_LINK_STATUS, &linked);
        return linked ? program : 0;
    }

    bool map()
    {
        const char *path = getenv(Overlay::EnvironmentVariable);
        if (!path)
            return false;
        const int fd = open(path, O_RDWR | O_CLOEXEC);
        if (fd < 0)
            return false;
        struct stat info;
        void *memory = MAP_FAILED;
        if (fstat(fd, &info) == 0 && size_t(info.st_size) == sizeof(Overlay::Data))
            memory = mmap(nullptr, sizeof(Overlay::Data), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        close(fd);
        if (memory == MAP_FAILED)
            return false;
        data = static_cast<Overlay::Data *>(memory);
        return data->version == Overlay::Version;
    }

    bool prepare(const gsr_plugin_init_params &params)
    {
        if (!map() || !gl.load(params.graphics_api == GSR_PLUGIN_GRAPHICS_API_EGL_ES))
            return false;
        sprites = program(SpriteShader);
        clicks = program(ClickShader);
        if (!sprites || !clicks)
            return false;

        constexpr float corners[] = {-1, -1, 1, -1, -1, 1, 1, 1};
        gl.GenVertexArrays(1, &vertexArray);
        gl.BindVertexArray(vertexArray);
        gl.GenBuffers(1, &buffer);
        gl.BindBuffer(GL_ARRAY_BUFFER, buffer);
        gl.BufferData(GL_ARRAY_BUFFER, sizeof(corners), corners, GL_STATIC_DRAW);
        gl.EnableVertexAttribArray(0);
        gl.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        gl.BindVertexArray(0);
        gl.BindBuffer(GL_ARRAY_BUFFER, 0);

        gl.GenTextures(Overlay::SpriteCount, textures);
        for (const GLuint texture : textures) {
            gl.BindTexture(GL_TEXTURE_2D, texture);
            gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
        gl.BindTexture(GL_TEXTURE_2D, 0);

        data->videoWidth = params.width;
        data->videoHeight = params.height;
        return true;
    }

    static Overlay::Motion motionOf(const Overlay::Sprite &sprite)
    {
        // Klappe writes this in no time, so there is no need to wait long.
        Overlay::Motion motion;
        for (int attempt = 0; attempt < 1000; ++attempt) {
            const uint32_t before = sprite.sequence.load(std::memory_order_acquire);
            motion = sprite.motion;
            std::atomic_thread_fence(std::memory_order_acquire);
            if (before % 2 == 0 && sprite.sequence.load(std::memory_order_relaxed) == before)
                break;
        }
        return motion;
    }

    void place(GLuint program, float x, float y, float halfWidth, float halfHeight, const gsr_plugin_draw_params &params) const
    {
        gl.Uniform4f(gl.GetUniformLocation(program, "rect"), x, y, halfWidth, halfHeight);
        gl.Uniform2f(gl.GetUniformLocation(program, "video"), float(params.width), float(params.height));
    }

    bool drawClicks(const gsr_plugin_draw_params &params, int64_t now) const
    {
        constexpr float colors[][3] = {{0.24f, 0.68f, 0.91f}, {0.96f, 0.45f, 0.f}, {0.15f, 0.68f, 0.38f}};
        bool drawn = false;
        for (const Overlay::Click &click : data->clicks) {
            const int64_t time = click.time.load(std::memory_order_acquire);
            const int64_t age = now - time;
            if (time == 0 || age < 0 || age >= Overlay::ClickDuration)
                continue;
            if (!drawn)
                gl.UseProgram(clicks);
            drawn = true;
            const float radius = float(std::min(params.width, params.height)) * 0.055f;
            place(clicks, click.x * float(params.width), click.y * float(params.height), radius, radius, params);
            const float t = float(double(age) / double(Overlay::ClickDuration));
            gl.Uniform1f(gl.GetUniformLocation(clicks, "progress"), 1 - (1 - t) * (1 - t));
            gl.Uniform1f(gl.GetUniformLocation(clicks, "radius"), radius);
            const float *color = colors[std::min(click.button, 2u)];
            gl.Uniform3f(gl.GetUniformLocation(clicks, "color"), color[0], color[1], color[2]);
            gl.DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        }
        return drawn;
    }

    bool drawSprites(const gsr_plugin_draw_params &params, int64_t now)
    {
        bool drawn = false;
        for (int i = 0; i < Overlay::SpriteCount; ++i) {
            const Overlay::Sprite &sprite = data->sprites[i];
            const Overlay::Motion motion = motionOf(sprite);
            const Overlay::State state = motion.at(now);
            const uint32_t image = sprite.image.load(std::memory_order_acquire);
            if (image == 0 || (state.opacity <= 0 && motion.to.opacity <= 0))
                continue;
            const uint32_t width = std::min(sprite.width, Overlay::MaxWidth);
            const uint32_t height = std::min(sprite.height, Overlay::MaxHeight);
            gl.BindTexture(GL_TEXTURE_2D, textures[i]);
            if (uploaded[i] != image) {
                gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, GLsizei(width), GLsizei(height), 0, GL_RGBA, GL_UNSIGNED_BYTE, data->pixels[i]);
                uploaded[i] = image;
            }
            if (!drawn) {
                gl.UseProgram(sprites);
                gl.Uniform1i(gl.GetUniformLocation(sprites, "image"), 0);
            }
            drawn = true;
            float x = state.x;
            float y = state.y;
            if (now >= motion.start + motion.duration && state.scale == 1) {
                // At rest, match the pixels exactly to keep text sharp.
                x = std::floor(x - float(width) / 2) + float(width) / 2;
                y = std::floor(y - float(height) / 2) + float(height) / 2;
            }
            place(sprites, x, y, float(width) / 2 * state.scale, float(height) / 2 * state.scale, params);
            gl.Uniform1f(gl.GetUniformLocation(sprites, "opacity"), state.opacity);
            gl.DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        }
        return drawn;
    }

    void draw(const gsr_plugin_draw_params &params)
    {
        const int64_t now = Overlay::now();
        drawnRevision = data->revision;

        // Leave everything the way the recorder had it.
        const bool blended = gl.IsEnabled(GL_BLEND);
        GLint blend[4];
        gl.GetIntegerv(GL_BLEND_SRC_RGB, &blend[0]);
        gl.GetIntegerv(GL_BLEND_DST_RGB, &blend[1]);
        gl.GetIntegerv(GL_BLEND_SRC_ALPHA, &blend[2]);
        gl.GetIntegerv(GL_BLEND_DST_ALPHA, &blend[3]);

        gl.Enable(GL_BLEND);
        gl.BlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
        gl.ActiveTexture(GL_TEXTURE0);
        gl.BindVertexArray(vertexArray);
        drewSomething = drawClicks(params, now);
        drewSomething |= drawSprites(params, now);

        gl.BindTexture(GL_TEXTURE_2D, 0);
        gl.BindVertexArray(0);
        gl.UseProgram(0);
        gl.BlendFuncSeparate(GLenum(blend[0]), GLenum(blend[1]), GLenum(blend[2]), GLenum(blend[3]));
        if (!blended)
            gl.Disable(GL_BLEND);
    }

    ~Plugin()
    {
        if (vertexArray) {
            gl.DeleteTextures(Overlay::SpriteCount, textures);
            gl.DeleteBuffers(1, &buffer);
            gl.DeleteVertexArrays(1, &vertexArray);
        }
        if (sprites)
            gl.DeleteProgram(sprites);
        if (clicks)
            gl.DeleteProgram(clicks);
        if (data)
            munmap(data, sizeof(Overlay::Data));
    }
};
}

EXPORT bool gsr_plugin_init(const gsr_plugin_init_params *params, gsr_plugin_init_return *result)
{
    auto *plugin = new Plugin;
    result->name = "klappe-overlay";
    result->version = 1;
    result->userdata = plugin;
    if (!plugin->prepare(*params)) {
        fprintf(stderr, "klappe-overlay: nothing to show\n");
        return true;
    }
    result->draw = [](const gsr_plugin_draw_params *drawParams, void *userdata) {
        static_cast<Plugin *>(userdata)->draw(*drawParams);
    };
    // The frame after the last one with something on it has to be captured too.
    result->is_damaged = [](void *userdata) {
        const auto *self = static_cast<Plugin *>(userdata);
        return self->drewSomething || self->data->revision != self->drawnRevision;
    };
    return true;
}

EXPORT void gsr_plugin_deinit(void *userdata)
{
    delete static_cast<Plugin *>(userdata);
}
