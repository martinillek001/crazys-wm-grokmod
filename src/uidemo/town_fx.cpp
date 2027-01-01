// Effects over the town map of the game, with the graphics card: the map is drawn as ever by SDL, then a shader turns
// it into a town that lives: water, shadows of clouds, dusk and night with lit windows, smoke, rain and snow.
#include "town_fx.h"
#include <SDL_opengl.h>
#include <cmath>
#include <iostream>
#include <map>
#include <string>

namespace {
#define GL_FUNCTIONS(X) X(PFNGLCREATESHADERPROC, glCreateShader) X(PFNGLSHADERSOURCEPROC, glShaderSource) \
    X(PFNGLCOMPILESHADERPROC, glCompileShader) X(PFNGLGETSHADERIVPROC, glGetShaderiv) \
    X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) X(PFNGLCREATEPROGRAMPROC, glCreateProgram) \
    X(PFNGLATTACHSHADERPROC, glAttachShader) X(PFNGLLINKPROGRAMPROC, glLinkProgram) X(PFNGLUSEPROGRAMPROC, glUseProgram) \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) X(PFNGLUNIFORM1IPROC, glUniform1i) \
    X(PFNGLUNIFORM1FPROC, glUniform1f) X(PFNGLUNIFORM2FPROC, glUniform2f) X(PFNGLUNIFORM4FPROC, glUniform4f) \
    X(PFNGLACTIVETEXTUREPROC, glActiveTexture_) X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) \
    X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D)
#define X(type, name) type name = nullptr;
GL_FUNCTIONS(X)
#undef X

const char* VERTEX = "#version 130\nout vec2 uv; void main() { uv = gl_MultiTexCoord0.xy; gl_Position = gl_Vertex; }";

// what glows in the picture: the warm light of windows and lanterns
const char* GLOW = R"(#version 130
in vec2 uv; uniform sampler2D scene; out vec4 o;
void main() {
    vec3 c = texture(scene, uv).rgb;
    float l = max(c.r, max(c.g, c.b));
    float warm = smoothstep(.74, .92, c.r) * smoothstep(.07, .20, c.g - c.b) * smoothstep(.50, .68, c.g) * smoothstep(-.02, .05, c.r - c.g);
    o = vec4(c * warm * l, 1.);
})";

const char* BLUR = R"(#version 130
in vec2 uv; uniform sampler2D scene; uniform vec2 way; out vec4 o;
void main() {
    vec3 s = vec3(0.); float n = 0.;
    for (int i = -10; i <= 10; ++i) { float w = exp(-float(i * i) / 36.); s += texture(scene, uv + way * float(i)).rgb * w; n += w; }
    o = vec4(s / n, 1.);
})";

const char* TOWN = R"(#version 130
in vec2 uv; out vec4 o;
uniform sampler2D scene, near_glow, far_glow;
uniform vec2 screen, corner; uniform float zoom, time, night, dusk, rain, snow, clouds;
float hash(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p); f = f * f * (3. - 2. * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p) { float v = 0., a = .5; for (int i = 0; i < 4; ++i) { v += a * noise(p); p = p * 2.03 + 17.; a *= .5; } return v; }
float watery(vec3 c) { return smoothstep(.06, .16, c.b - c.r) * smoothstep(.0, .05, c.b - c.g); }
void main() {
    vec2 px = vec2(uv.x, 1. - uv.y) * screen;
    vec2 map = corner + px / zoom;
    vec3 c = texture(scene, uv).rgb;
    // the river: between its banks, and blue
    float river = step(2114. - (4240. - map.y) * -1.955, map.x) * step(map.x, 3990. + (4240. - map.y) * 1.935);
    float water = river * watery(c);
    vec2 wave = vec2(0.);
    if (water > .01) {
        vec2 q = map / vec2(46., 20.);
        wave = vec2(noise(q + vec2(time * .9, time * .35)) - .5, noise(q * 1.3 + vec2(-time * .7, time * .5)) - .5);
        vec2 at = uv + wave * vec2(14., 9.) * zoom / screen;
        vec3 moved = texture(scene, at).rgb;
        c = mix(c, moved, water * watery(moved));
    }
    vec3 day = c;
    // shadows of clouds
    float cloud = smoothstep(.48, .72, fbm(map / 1100. + vec2(time * .05, time * .018)));
    c *= 1. - .42 * clouds * cloud * (1. - .6 * night);
    // snow on grass, trees and roofs
    if (snow > 0.) {
        float green = smoothstep(.0, .10, day.g - max(day.b, day.r * .86));
        float roof = smoothstep(.14, .30, day.r - max(day.g, day.b)) * smoothstep(.25, .5, day.r);
        float lie = clamp(green * .92 + roof * .85, 0., 1.) * smoothstep(.12, .5, fbm(map / 60.) + snow * .35) * snow;
        float light = dot(day, vec3(.35, .5, .15));
        c = mix(c, vec3(.80, .87, .98) * (.42 + 1.05 * light), lie * (1. - water));
        c = mix(vec3(dot(c, vec3(.3, .5, .2))), c, 1. - .25 * snow);
    }
    // dusk and night
    c *= mix(vec3(1.), vec3(1.02, .83, .79), dusk);
    c = mix(c, vec3(dot(c, vec3(.3, .5, .2))), .45 * water * night);
    vec3 dark = c * vec3(.19, .26, .46) + vec3(.004, .008, .03);
    c = mix(c, dark, night * (1. - .18 * rain));
    vec3 glow = texture(near_glow, uv).rgb, far = texture(far_glow, uv).rgb;
    float lit = max(night, max(dusk * .40, rain * .75));
    float small = smoothstep(.45, .25, zoom);        // the whole town: the windows are only dots, so they shine more
    glow *= 1. + 1.3 * small; far *= 1. + 1.6 * small;
    c *= 1. + .35 * small * night;
    float flicker = .93 + .07 * sin(time * 7. + map.x * .05 + map.y * .03);
    float warm = smoothstep(.74, .92, day.r) * smoothstep(.07, .20, day.g - day.b) * smoothstep(.50, .68, day.g) * smoothstep(-.02, .05, day.r - day.g);
    c = mix(c, day * vec3(1.15, .95, .7), warm * lit);
    c += (glow * vec3(1.25, .74, .34) * 1.9 + far * vec3(1.2, .55, .28) * 3.2) * lit * flicker * (.45 + 1.3 * day);
    c += (glow * .6 + far * 1.5) * vec3(1., .55, .25) * lit * .55;
    if (water > .01) {
        float spark = pow(noise(map / vec2(15., 5.) + vec2(time * 1.6, -time * .9)), 9.);
        c += water * spark * mix(mix(vec3(1.), vec3(1., .6, .4), dusk), vec3(.45, .6, 1.), night) * (1. - .8 * rain) * 1.5;
        // the lights of the town on the river
        vec3 mirror = texture(far_glow, uv + vec2(wave.x * 30., 90. + wave.y * 60.) * zoom / screen).rgb;
        c += water * mirror * vec3(1.3, .7, .3) * lit * 2.;
    }
    if (rain > 0.) {
        c = mix(c, vec3(dot(c, vec3(.3, .5, .2))) * vec3(.82, .92, 1.08), .45 * rain) * (1. - .22 * rain);
        float drops = 0.;
        for (int i = 0; i < 3; ++i) {
            float s = 1. + float(i) * .6;
            vec2 q = vec2(px.x + px.y * .18, px.y) / vec2(7., 120.) * s + vec2(float(i) * 31., -time * (9. + 2. * float(i)));
            float h = hash(floor(q)); vec2 f = fract(q);
            drops += step(.90, h) * smoothstep(.5, .1, abs(f.x - .5)) * smoothstep(0., .9, f.y) * .20;
        }
        c += drops * rain * vec3(.7, .8, 1.);
        c = mix(c, vec3(.50, .56, .66) * (1. - .75 * night), .20 * rain * fbm(map / 700. - vec2(time * .12, 0.)));
    }
    if (snow > 0.) for (int i = 0; i < 4; ++i) {
        float s = 34. + float(i) * 22.;
        vec2 q = (px + vec2(sin(time * .7 + float(i)) * 24. + time * 14., -time * (46. + 20. * float(i)))) / s;
        vec2 cell = floor(q); float h = hash(cell + float(i) * 7.);
        vec2 at = vec2(.2 + .6 * h, .2 + .6 * fract(h * 57.));
        c += step(.55, h) * smoothstep(.10, .02, length(fract(q) - at)) * .75 * snow;
    }
    vec2 v = uv - .5;
    c *= 1. - dot(v, v) * .45;
    o = vec4(c, 1.);
})";

// one puff of smoke, or a firefly: a soft disc
const char* PUFF = R"(#version 130
in vec2 uv; uniform vec4 tint; out vec4 o;
void main() { float d = length(uv - .5) * 2.; float a = smoothstep(1., 0., d); o = vec4(tint.rgb, tint.a * a * a); })";

GLuint program(const char* fragment) {
    GLuint p = glCreateProgram();
    for (auto [kind, text] : {std::pair<GLenum, const char*>{GL_VERTEX_SHADER, VERTEX}, {GL_FRAGMENT_SHADER, fragment}}) {
        GLuint s = glCreateShader(kind);
        glShaderSource(s, 1, &text, nullptr);
        glCompileShader(s);
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) { char log[2000]; glGetShaderInfoLog(s, sizeof log, nullptr, log); std::cout << "shader: " << log << "\n"; }
        glAttachShader(p, s);
    }
    glLinkProgram(p);
    return p;
}

GLuint texture(int w, int h) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
    for (GLenum f : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, f, GL_LINEAR);
    for (GLenum f : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, f, GL_CLAMP_TO_EDGE);
    return t;
}

void quad(float x0 = -1, float y0 = -1, float x1 = 1, float y1 = 1) {
    glBegin(GL_TRIANGLE_STRIP);
    glTexCoord2f(0, 0); glVertex2f(x0, y0);
    glTexCoord2f(1, 0); glVertex2f(x1, y0);
    glTexCoord2f(0, 1); glVertex2f(x0, y1);
    glTexCoord2f(1, 1); glVertex2f(x1, y1);
    glEnd();
}

float random(int n) { float s = std::sin((float)n * 12.9898f) * 43758.547f; return s - std::floor(s); }
}

sTownFx::sTownFx(SDL_Renderer* r, int width, int height) : renderer(r), w(width), h(height) {
#define X(type, name) name = (type)SDL_GL_GetProcAddress(std::string(#name) == "glActiveTexture_" ? "glActiveTexture" : #name);
    GL_FUNCTIONS(X)
#undef X
    SDL_RenderFlush(renderer);
    GLint bound;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    glow = program(GLOW); blur = program(BLUR); town = program(TOWN); puff = program(PUFF);
    scene = texture(w, h);
    for (auto& t : small) t = texture(w / 2, h / 2);
    for (auto& t : tiny) t = texture(w / 8, h / 8);
    glGenFramebuffers(1, &target);
    glBindTexture(GL_TEXTURE_2D, (GLuint)bound);
}

void sTownFx::Draw(const cTownCamera& camera, float time, const sWeather& now) {
    SDL_RenderFlush(renderer);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    GLint used;
    glGetIntegerv(GL_CURRENT_PROGRAM, &used);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D);
    glActiveTexture_(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, scene);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, w, h);

    auto pass = [&](GLuint to, int tw, int th, GLuint p, GLuint from, float dx = 0, float dy = 0) {
        glBindFramebuffer(GL_FRAMEBUFFER, target);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, to, 0);
        glViewport(0, 0, tw, th);
        glUseProgram(p);
        glBindTexture(GL_TEXTURE_2D, from);
        glUniform1i(glGetUniformLocation(p, "scene"), 0);
        glUniform2f(glGetUniformLocation(p, "way"), dx / (float)tw, dy / (float)th);
        quad();
    };
    pass(small[0], w / 2, h / 2, glow, scene);
    pass(small[1], w / 2, h / 2, blur, small[0], .8f, 0);
    pass(small[0], w / 2, h / 2, blur, small[1], 0, .8f);
    pass(tiny[1], w / 8, h / 8, blur, small[0], .9f, 0);
    pass(tiny[0], w / 8, h / 8, blur, tiny[1], 0, .9f);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w, h);
    glUseProgram(town);
    auto set = [&](const char* name, float v) { glUniform1f(glGetUniformLocation(town, name), v); };
    int unit = 0;
    for (auto [name, t] : {std::pair<const char*, GLuint>{"scene", scene}, {"near_glow", small[0]}, {"far_glow", tiny[0]}}) {
        glActiveTexture_(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, t);
        glUniform1i(glGetUniformLocation(town, name), unit++);
    }
    glActiveTexture_(GL_TEXTURE0);
    const SDL_Rect& vp = camera.viewport();
    const float zoom = camera.zoom();
    glUniform2f(glGetUniformLocation(town, "screen"), (float)w, (float)h);
    glUniform2f(glGetUniformLocation(town, "corner"), camera.left() - (float)vp.x / zoom, camera.top() - (float)vp.y / zoom);
    set("zoom", zoom); set("time", time); set("night", now.night); set("dusk", now.dusk); set("rain", now.rain);
    set("snow", now.snow); set("clouds", now.clouds);
    quad();

    // smoke from the chimneys
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(puff);
    const GLint tint = glGetUniformLocation(puff, "tint");
    auto disc = [&](SDL_FPoint p, float r) {
        const float x = p.x / (float)w * 2 - 1, y = 1 - p.y / (float)h * 2;
        quad(x - r / (float)w * 2, y - r / (float)h * 2, x + r / (float)w * 2, y + r / (float)h * 2);
    };
    const float grey = 1.f - .62f * now.night;
    for (int i = 0; i < (int)chimneys.size(); ++i) {
        for (int k = 0; k < 9; ++k) {
            const float age = std::fmod(time / 6.f + random(i) + (float)k / 9.f, 1.f);
            const float side = (10 + 60 * age) * age + 7.f * std::sin(time * .8f + (float)(i + k)) * age;
            SDL_FPoint p = camera.ToScreen(chimneys[i].x + side, chimneys[i].y - 150.f * age);
            glUniform4f(tint, .80f * grey, .80f * grey, .86f * grey, .34f * std::sin(3.14159f * std::sqrt(age)) * (1 - age * .5f));
            disc(p, (7.f + 34.f * age) * zoom);
        }
    }
    // fireflies over the gardens on a clear night
    if (now.night > .5f && now.rain < .1f && now.snow < .1f) {
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        for (int i = 0; i < 260; ++i) {
            SDL_FPoint p = camera.ToScreen(8000 * random(i * 3) + 50 * std::sin(time * .5f + (float)i), 4240 * random(i * 3 + 1) + 30 * std::cos(time * .7f + (float)i * 2));
            glUniform4f(tint, .8f, 1.f, .35f, .9f * std::max(0.f, std::sin(time * 1.7f + (float)i * 1.7f)) * now.night);
            disc(p, 5.f * std::max(zoom, .6f));
        }
    }
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glUseProgram((GLuint)used);
    glPopAttrib();
}
