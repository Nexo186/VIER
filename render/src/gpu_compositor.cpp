// Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
#include "vier/render/gpu_compositor.hpp"

#include "vier/render/compositor.hpp"
#include "vier/render/color.hpp"
#include "vier/render/effects.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "gl_context.hpp"

namespace vier {
namespace {

// ---------------------------------------------------------------- GLSL
const char* kVertexShader = R"GLSL(#version 450 core
layout(location = 0) in vec2 aPos;
out vec2 vUV;
void main() { vUV = aPos * 0.5 + 0.5; gl_Position = vec4(aPos, 0.0, 1.0); }
)GLSL";

const char* kLayerShader = R"GLSL(#version 450 core
in vec2 vUV;
out vec4 fragColor;
uniform sampler2D uSrc;
uniform vec2 uOutSize;
uniform vec2 uSrcSize;
uniform vec4 uCrop;
uniform vec2 uOffset;
uniform float uScale;
uniform float uRotation;
uniform vec2 uAnchor;
uniform float uAlphaMul;
uniform int uFlipY;
uniform int uMaskShape;
uniform vec4 uMaskRect;
uniform float uMaskFeather;
uniform float uMaskOpacity;
uniform int uMaskInverted;
uniform int uMaskPointCount;
uniform vec2 uMaskPoints[64];

float clamp01(float v) { return clamp(v, 0.0, 1.0); }

float maskAlpha(vec2 n) {
    if (uMaskShape == 0) return 1.0;
    float inside = 0.0;
    if (uMaskShape == 1) {
        float dx = max(max(uMaskRect.x - n.x, n.x - (uMaskRect.x + uMaskRect.z)), 0.0);
        float dy = max(max(uMaskRect.y - n.y, n.y - (uMaskRect.y + uMaskRect.w)), 0.0);
        float dist = sqrt(dx * dx + dy * dy);
        inside = 1.0 - clamp01(dist / max(1e-6, uMaskFeather));
        if (n.x >= uMaskRect.x && n.x <= uMaskRect.x + uMaskRect.z &&
            n.y >= uMaskRect.y && n.y <= uMaskRect.y + uMaskRect.w) inside = 1.0;
    } else if (uMaskShape == 2) {
        vec2 c = uMaskRect.xy + uMaskRect.zw * 0.5;
        vec2 r = max(vec2(1e-6), uMaskRect.zw * 0.5);
        vec2 d = (n - c) / r;
        float dist = sqrt(dot(d, d));
        inside = 1.0 - clamp01(max(0.0, dist - 1.0) / max(1e-6, uMaskFeather));
        if (dist <= 1.0) inside = 1.0;
    } else if (uMaskShape == 3 && uMaskPointCount >= 3) {
        bool inPoly = false;
        for (int i = 0; i < uMaskPointCount; ++i) {
            int j = (i == 0) ? uMaskPointCount - 1 : i - 1;
            vec2 pi = uMaskPoints[i];
            vec2 pj = uMaskPoints[j];
            if (((pi.y > n.y) != (pj.y > n.y)) &&
                (n.x < (pj.x - pi.x) * (n.y - pi.y) / (pj.y - pi.y) + pi.x)) inPoly = !inPoly;
        }
        inside = inPoly ? 1.0 : 0.0;
    }
    if (uMaskInverted == 1) inside = 1.0 - inside;
    return clamp01(inside) * clamp01(uMaskOpacity);
}

void main() {
    vec2 pix = vec2(floor(gl_FragCoord.x), uOutSize.y - 1.0 - floor(gl_FragCoord.y));
    float cx0 = floor(uCrop.x * uSrcSize.x);
    float cy0 = floor(uCrop.z * uSrcSize.y);
    float cx1 = uSrcSize.x - floor(uCrop.y * uSrcSize.x);
    float cy1 = uSrcSize.y - floor(uCrop.w * uSrcSize.y);
    cx0 = clamp(cx0, 0.0, uSrcSize.x);
    cy0 = clamp(cy0, 0.0, uSrcSize.y);
    cx1 = max(cx0 + 1.0, min(uSrcSize.x, cx1));
    cy1 = max(cy0 + 1.0, min(uSrcSize.y, cy1));
    float sw = cx1 - cx0;
    float sh = cy1 - cy0;
    float fit = min(uOutSize.x / sw, uOutSize.y / sh);
    float sc = uScale == 0.0 ? 1.0 : uScale;
    vec2 center = uOutSize * 0.5 + uOffset * uOutSize;
    vec2 p = pix - center;
    float rad = radians(uRotation);
    float co = cos(rad);
    float si = sin(rad);
    vec2 r = vec2(p.x * co + p.y * si, -p.x * si + p.y * co);
    vec2 s = r / (fit * sc) + vec2(sw * uAnchor.x, sh * uAnchor.y);
    vec2 n = (pix + 0.5) / uOutSize;
    float m = maskAlpha(n) * clamp01(uAlphaMul);
    if (s.x < 0.0 || s.y < 0.0 || s.x >= sw || s.y >= sh) { fragColor = vec4(0.0, 0.0, 0.0, 0.0); return; }
    vec2 uv = (vec2(cx0, cy0) + s + 0.5) / uSrcSize;
    if (uFlipY == 1) uv.y = 1.0 - uv.y;
    vec4 c = texture(uSrc, uv);
    fragColor = vec4(c.rgb, c.a * m);
}
)GLSL";

const char* kPostShader = R"GLSL(#version 450 core
in vec2 vUV;
out vec4 fragColor;
uniform sampler2D uSrc;
uniform vec2 uSize;
uniform int uMode; // 0 grade, 1 brightness/contrast, 2 saturation, 3 vignette, 4 chroma key
uniform float uExposure;
uniform float uBrightness;
uniform float uContrast;
uniform float uSaturation;
uniform float uHue;
uniform float uTemperature;
uniform float uTint;
uniform vec3 uLift;
uniform vec3 uGamma;
uniform vec3 uGain;
uniform float uHslCenter;
uniform float uHslWidth;
uniform float uHslSat;
uniform float uStrength;
uniform vec4 uA;
uniform vec4 uB;

float clamp01(float v) { return clamp(v, 0.0, 1.0); }
float cFmod(float a, float b) { return a - b * trunc(a / b); }

vec3 rgb2hsl(vec3 c) {
    float mx = max(max(c.r, c.g), c.b);
    float mn = min(min(c.r, c.g), c.b);
    float l = (mx + mn) * 0.5;
    float d = mx - mn;
    if (d == 0.0) return vec3(0.0, 0.0, l);
    float s = l > 0.5 ? d / (2.0 - mx - mn) : d / (mx + mn);
    float h = 0.0;
    if (mx == c.r) h = 60.0 * cFmod((c.g - c.b) / d, 6.0);
    else if (mx == c.g) h = 60.0 * ((c.b - c.r) / d + 2.0);
    else h = 60.0 * ((c.r - c.g) / d + 4.0);
    if (h < 0.0) h += 360.0;
    return vec3(h, s, l);
}
vec3 hsl2rgb(float hDeg, float s, float l) {
    float h = cFmod(hDeg, 360.0);
    if (h < 0.0) h += 360.0;
    float c = (1.0 - abs(2.0 * l - 1.0)) * s;
    float x = c * (1.0 - abs(cFmod(h / 60.0, 2.0) - 1.0));
    float m = l - c * 0.5;
    float r = 0.0, g = 0.0, b = 0.0;
    if (h < 60.0) { r = c; g = x; }
    else if (h < 120.0) { r = x; g = c; }
    else if (h < 180.0) { g = c; b = x; }
    else if (h < 240.0) { g = x; b = c; }
    else if (h < 300.0) { r = x; b = c; }
    else { r = c; b = x; }
    return vec3(r + m, g + m, b + m);
}

vec3 gradePixel(vec3 rgb, float exposure, float brightness, float contrast, float saturation,
                float hue, float temperature, float tint, vec3 lift, vec3 gamma, vec3 gain,
                float hslCenter, float hslWidth, float hslSat) {
    vec3 orig = rgb;
    rgb.r *= 1.0 + 0.18 * temperature;
    rgb.b *= 1.0 - 0.18 * temperature;
    rgb.g *= 1.0 - 0.06 * tint;
    rgb.r *= 1.0 + 0.08 * tint;
    rgb.b *= 1.0 + 0.08 * tint;
    vec3 inC = clamp(rgb, 0.0, 1.0);
    vec3 outC;
    float mul = exp2(exposure);
    for (int i = 0; i < 3; ++i) {
        float v = inC[i] * mul;
        v += lift[i];
        float gam = gamma[i] == 0.0 ? 1.0 : gamma[i];
        v = pow(clamp(v, 0.0, 1.0), 1.0 / gam);
        v *= gain[i];
        outC[i] = v;
    }
    rgb = outC;
    rgb = (rgb - 0.5) * contrast + 0.5 + brightness;
    vec3 hsl = rgb2hsl(clamp(rgb, 0.0, 1.0));
    hsl.x += hue;
    hsl.y = clamp01(hsl.y * saturation);
    rgb = hsl2rgb(hsl.x, hsl.y, hsl.z);
    if (hslSat != 1.0 && hslWidth > 0.0) {
        vec3 h2 = rgb2hsl(clamp(rgb, 0.0, 1.0));
        float dh = abs(cFmod(h2.x - hslCenter + 540.0, 360.0) - 180.0);
        float w = smoothstep(0.0, 1.0, clamp01(1.0 - dh / hslWidth));
        h2.y = clamp01(h2.y * (1.0 + (hslSat - 1.0) * w));
        rgb = hsl2rgb(h2.x, h2.y, h2.z);
    }
    return clamp(orig + (clamp(rgb, 0.0, 1.0) - orig), 0.0, 1.0);
}

void main() {
    vec4 px = texture(uSrc, vUV);
    vec3 c = px.rgb;
    if (uMode == 0) {
        c = gradePixel(c, uExposure, uBrightness, uContrast, uSaturation, uHue, uTemperature, uTint,
                       uLift, uGamma, uGain, uHslCenter, uHslWidth, uHslSat);
        c = clamp(px.rgb + (c - px.rgb) * uStrength, 0.0, 1.0);
    } else if (uMode == 1) {
        c = gradePixel(c, 0.0, uA.x, uA.y, 1.0, 0.0, 0.0, 0.0, vec3(0.0), vec3(1.0), vec3(1.0), 0.0, 60.0, 1.0);
    } else if (uMode == 2) {
        c = gradePixel(c, 0.0, 0.0, 1.0, uA.x, uA.y, 0.0, 0.0, vec3(0.0), vec3(1.0), vec3(1.0), 0.0, 60.0, 1.0);
    } else if (uMode == 3) {
        vec2 pix = vec2(floor(gl_FragCoord.x), uSize.y - 1.0 - floor(gl_FragCoord.y));
        vec2 ctr = uSize * 0.5;
        float maxd = sqrt(ctr.x * ctr.x + ctr.y * ctr.y);
        float d = length(pix - ctr) / max(1.0, maxd);
        float f = 1.0 - uA.x * max(0.0, d - 0.35) / 0.65;
        c = clamp(c * f, 0.0, 1.0);
    } else if (uMode == 4) {
        float dr = c.r - uA.x, dg = c.g - uA.y, db = c.b - uA.z;
        float dist = sqrt(dr * dr + dg * dg + db * db);
        float tol = max(0.001, uA.w);
        float alpha = dist >= tol ? 1.0 : max(0.0, dist / tol);
        if (dist > tol * 0.7 && dist < tol) alpha = 0.7 + 0.3 * (dist - tol * 0.7) / (tol * 0.3);
        float spill = clamp01(uB.x);
        if (spill > 0.0) {
            float excess = uA.y > 0.5 ? (c.g - max(c.r, c.b)) : (c.g - min(c.r, c.b));
            if (excess > 0.0) c.g -= excess * spill;
        }
        fragColor = vec4(clamp(c, 0.0, 1.0), px.a * clamp01(alpha));
        return;
    }
    fragColor = vec4(clamp(c, 0.0, 1.0), px.a);
}
)GLSL";

const char* kBlendShader = R"GLSL(#version 450 core
in vec2 vUV;
out vec4 fragColor;
uniform sampler2D uDst;
uniform sampler2D uSrc;
uniform int uMode;
uniform float uOpacity;

float clamp01(float v) { return clamp(v, 0.0, 1.0); }
float cFmod(float a, float b) { return a - b * trunc(a / b); }

vec3 rgb2hsl(vec3 c) {
    float mx = max(max(c.r, c.g), c.b);
    float mn = min(min(c.r, c.g), c.b);
    float l = (mx + mn) * 0.5;
    float d = mx - mn;
    if (d == 0.0) return vec3(0.0, 0.0, l);
    float s = l > 0.5 ? d / (2.0 - mx - mn) : d / (mx + mn);
    float h = 0.0;
    if (mx == c.r) h = 60.0 * cFmod((c.g - c.b) / d, 6.0);
    else if (mx == c.g) h = 60.0 * ((c.b - c.r) / d + 2.0);
    else h = 60.0 * ((c.r - c.g) / d + 4.0);
    if (h < 0.0) h += 360.0;
    return vec3(h, s, l);
}
vec3 hsl2rgb(float hDeg, float s, float l) {
    float h = cFmod(hDeg, 360.0);
    if (h < 0.0) h += 360.0;
    float c = (1.0 - abs(2.0 * l - 1.0)) * s;
    float x = c * (1.0 - abs(cFmod(h / 60.0, 2.0) - 1.0));
    float m = l - c * 0.5;
    float r = 0.0, g = 0.0, b = 0.0;
    if (h < 60.0) { r = c; g = x; }
    else if (h < 120.0) { r = x; g = c; }
    else if (h < 180.0) { g = c; b = x; }
    else if (h < 240.0) { g = x; b = c; }
    else if (h < 300.0) { r = x; b = c; }
    else { r = c; b = x; }
    return vec3(r + m, g + m, b + m);
}

float chan(float d, float s, int m) {
    if (m == 0) return s;
    if (m == 1) return d * s;
    if (m == 2) return 1.0 - (1.0 - d) * (1.0 - s);
    if (m == 3) return d < 0.5 ? 2.0 * d * s : 1.0 - 2.0 * (1.0 - d) * (1.0 - s);
    if (m == 4) return s < 0.5 ? d - (1.0 - 2.0 * s) * d * (1.0 - d) : d + (2.0 * s - 1.0) * (sqrt(d) - d);
    if (m == 5) return s < 0.5 ? 2.0 * d * s : 1.0 - 2.0 * (1.0 - d) * (1.0 - s);
    if (m == 6) return min(d, s);
    if (m == 7) return max(d, s);
    if (m == 8) return abs(d - s);
    if (m == 9) return clamp01(d + s);
    if (m == 10) return d + s - 2.0 * d * s;
    return s;
}

void main() {
    vec4 dst = texture(uDst, vUV);
    vec4 src = texture(uSrc, vUV);
    float a = clamp01(src.a) * clamp01(uOpacity);
    if (a <= 0.0) { fragColor = dst; return; }
    vec3 blended;
    if (uMode >= 11) {
        vec3 dHsl = rgb2hsl(dst.rgb);
        vec3 sHsl = rgb2hsl(src.rgb);
        float h = dHsl.x, s = dHsl.y, l = dHsl.z;
        if (uMode == 11) h = sHsl.x;
        else if (uMode == 12) s = sHsl.y;
        else if (uMode == 13) { h = sHsl.x; s = sHsl.y; }
        else l = sHsl.z;
        blended = hsl2rgb(h, s, l);
    } else {
        blended = vec3(chan(dst.r, src.r, uMode), chan(dst.g, src.g, uMode), chan(dst.b, src.b, uMode));
    }
    float da = clamp01(dst.a);
    float outA = a + da * (1.0 - a);
    vec3 rgb = blended * a + dst.rgb * da * (1.0 - a);
    if (outA > 0.0) rgb /= outA;
    fragColor = vec4(rgb, outA);
}
)GLSL";

const char* kTransitionShader = R"GLSL(#version 450 core
in vec2 vUV;
out vec4 fragColor;
uniform sampler2D uBase;
uniform sampler2D uIncoming;
uniform vec2 uSize;
uniform vec2 uBaseSize;
uniform vec2 uInSize;
uniform int uType; // 0 cut, 1 dissolve, 2 wipe, 3 wipe_left, 4 slide, 5 zoom, 6 dip
uniform float uProgress;
uniform float uDip;
uniform float uFeather;

vec4 sampleTopLeft(sampler2D tex, vec2 p, vec2 size) {
    if (p.x < 0.0 || p.y < 0.0 || p.x >= size.x || p.y >= size.y) return vec4(0.0);
    return texture(tex, (p + 0.5) / size);
}

void main() {
    vec2 pix = vec2(floor(gl_FragCoord.x), uSize.y - 1.0 - floor(gl_FragCoord.y));
    float progress = clamp(uProgress, 0.0, 1.0);
    vec4 base = sampleTopLeft(uBase, pix, uBaseSize);
    float mixv = 0.0;
    vec2 sp = pix;
    if (uType == 0) {
        mixv = progress < 1.0 ? 0.0 : 1.0;
    } else if (uType == 1) {
        mixv = progress;
    } else if (uType == 6) {
        if (progress < uDip) {
            float f = 1.0 - progress / max(1e-9, uDip);
            fragColor = vec4(base.rgb * f, base.a);
            return;
        }
        mixv = (progress - uDip) / max(1e-9, 1.0 - uDip);
    } else if (uType == 2 || uType == 3) {
        float edge = uType == 3 ? (1.0 - progress) * uSize.x : progress * uSize.x;
        mixv = pix.x < edge ? 1.0 : 0.0;
        if (uFeather > 0.0) {
            float dist = abs(pix.x - edge);
            mixv = clamp(1.0 - max(0.0, dist - 8.0) / 16.0, 0.0, 1.0) * (pix.x < edge ? 1.0 : 0.0) +
                   (pix.x >= edge ? clamp((edge + 8.0 - pix.x) / 16.0, 0.0, 1.0) : 0.0);
        }
        if (uType == 3) mixv = (pix.x > edge || progress >= 1.0) ? 1.0 : 0.0;
        if (progress >= 1.0) mixv = 1.0;
    } else if (uType == 4) {
        float shift = (1.0 - progress) * uSize.x;
        sp = vec2(pix.x - shift, pix.y);
        if (sp.x < 0.0 || sp.x >= uSize.x) { fragColor = base; return; }
        mixv = 1.0;
    } else if (uType == 5) {
        float sc = 0.5 + 0.5 * progress;
        vec2 ctr = uSize * 0.5;
        sp = ctr + (pix - ctr) / sc;
        mixv = progress;
        if (sp.x < 0.0 || sp.y < 0.0 || sp.x >= uSize.x || sp.y >= uSize.y) {
            float fade = 1.0 - progress;
            fragColor = vec4(base.rgb * fade, base.a);
            return;
        }
    }
    vec4 inc = sampleTopLeft(uIncoming, sp, uInSize);
    fragColor = vec4(mix(base.rgb, inc.rgb, mixv), mix(base.a, inc.a, mixv));
}
)GLSL";

bool portedEffect(const std::string& type) {
    return type == "brightness_contrast" || type == "saturation" || type == "vignette" || type == "chroma_key";
}

ColorGrade gradeFromEffect(const EffectInstance& fx, Us t) {
    ColorGrade g;
    g.exposureStops = fx.param("exposure", t, 0.0);
    g.brightness = fx.param("brightness", t, 0.0);
    g.contrast = fx.param("contrast", t, 1.0);
    g.saturation = fx.param("saturation", t, 1.0);
    g.hueDegrees = fx.param("hue", t, 0.0);
    g.temperature = fx.param("temperature", t, 0.0);
    g.tint = fx.param("tint", t, 0.0);
    g.lift[0] = fx.param("lift_r", t, 0.0);
    g.lift[1] = fx.param("lift_g", t, 0.0);
    g.lift[2] = fx.param("lift_b", t, 0.0);
    g.gamma[0] = fx.param("gamma_r", t, 1.0);
    g.gamma[1] = fx.param("gamma_g", t, 1.0);
    g.gamma[2] = fx.param("gamma_b", t, 1.0);
    g.gain[0] = fx.param("gain_r", t, 1.0);
    g.gain[1] = fx.param("gain_g", t, 1.0);
    g.gain[2] = fx.param("gain_b", t, 1.0);
    g.hslHueCenter = fx.param("hsl_hue", t, 0.0);
    g.hslHueWidth = fx.param("hsl_hue_width", t, 60.0);
    g.hslHueSaturation = fx.param("hsl_saturation", t, 1.0);
    return g;
}

} // namespace

// ---------------------------------------------------------------- shader accessors
const char* gpuVertexShaderSource() { return kVertexShader; }
const char* gpuLayerShaderSource() { return kLayerShader; }
const char* gpuPostShaderSource() { return kPostShader; }
const char* gpuBlendShaderSource() { return kBlendShader; }
const char* gpuTransitionShaderSource() { return kTransitionShader; }

#ifdef VIER_HAS_GL
namespace gl {
bool Api::load(ProcLoader loader) {
    bool ok = true;
#define VIER_GL_LOAD(type, name) \
    name = reinterpret_cast<type>(loader(#name)); \
    if (!name) ok = false;
    VIER_GL_FUNCTIONS(VIER_GL_LOAD)
#undef VIER_GL_LOAD
    return ok;
}
} // namespace gl

namespace {

struct Program { GLuint id = 0; };
struct Tex { GLuint id = 0; int w = 0; int h = 0; };

} // namespace

struct GpuCompositor::Impl {
    std::unique_ptr<gl::Context> ctx;
    bool ready = false;
    std::string error;
    GpuInfo info;
    GLuint vao = 0, vbo = 0;
    Program layerProg, postProg, blendProg, transitionProg;

    ~Impl() {
        if (!ctx || !ready) return;
        if (!ctx->makeCurrent()) return;
        auto& gl = api();
        for (Program* p : {&layerProg, &postProg, &blendProg, &transitionProg})
            if (p->id) gl.glDeleteProgram(p->id);
        if (vbo) gl.glDeleteBuffers(1, &vbo);
        if (vao) gl.glDeleteVertexArrays(1, &vao);
        ctx->doneCurrent();
    }

    gl::Api& api() { return ctx->api; }

    GLuint compile(GLenum type, const char* src) {
        auto& gl = api();
        GLuint sh = gl.glCreateShader(type);
        gl.glShaderSource(sh, 1, &src, nullptr);
        gl.glCompileShader(sh);
        GLint ok = 0;
        gl.glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[4096];
            GLsizei len = 0;
            gl.glGetShaderInfoLog(sh, sizeof(log), &len, log);
            error.append(log, static_cast<std::size_t>(std::max<GLsizei>(0, len)));
            gl.glDeleteShader(sh);
            return 0;
        }
        return sh;
    }

    bool link(const char* vs, const char* fs, Program& out) {
        auto& gl = api();
        GLuint v = compile(GL_VERTEX_SHADER, vs);
        GLuint f = compile(GL_FRAGMENT_SHADER, fs);
        if (!v || !f) { if (v) gl.glDeleteShader(v); if (f) gl.glDeleteShader(f); return false; }
        out.id = gl.glCreateProgram();
        gl.glAttachShader(out.id, v);
        gl.glAttachShader(out.id, f);
        gl.glLinkProgram(out.id);
        gl.glDeleteShader(v);
        gl.glDeleteShader(f);
        GLint ok = 0;
        gl.glGetProgramiv(out.id, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[4096];
            GLsizei len = 0;
            gl.glGetProgramInfoLog(out.id, sizeof(log), &len, log);
            error.append(log, static_cast<std::size_t>(std::max<GLsizei>(0, len)));
            gl.glDeleteProgram(out.id);
            out.id = 0;
            return false;
        }
        return true;
    }

    Tex makeTexture(int w, int h, const Frame* src) {
        Tex t;
        t.w = w;
        t.h = h;
        glGenTextures(1, &t.id);
        glBindTexture(GL_TEXTURE_2D, t.id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                     src && !src->empty() ? src->rgba.data() : nullptr);
        return t;
    }

    GLuint makeFbo(const Tex& t) {
        auto& gl = api();
        GLuint fbo = 0;
        gl.glGenFramebuffers(1, &fbo);
        gl.glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        gl.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.id, 0);
        if (gl.glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            gl.glDeleteFramebuffers(1, &fbo);
            return 0;
        }
        return fbo;
    }

    void destroyTex(Tex& t) {
        if (t.id) glDeleteTextures(1, &t.id);
        t = {};
    }
    void destroyFbo(GLuint& f) {
        if (f) api().glDeleteFramebuffers(1, &f);
        f = 0;
    }

    void bindTarget(GLuint fbo, int w, int h) {
        auto& gl = api();
        gl.glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, w, h);
        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
    }

    void drawQuad(GLuint prog) {
        auto& gl = api();
        gl.glUseProgram(prog);
        gl.glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }

    GLint u(GLuint prog, const char* name) { return api().glGetUniformLocation(prog, name); }

    Frame readTex(const Tex& t) {
        auto& gl = api();
        GLuint fbo = makeFbo(t);
        Frame out = Frame::solid(t.w, t.h, 0, 0, 0, 0);
        std::vector<std::uint8_t> buf(static_cast<std::size_t>(t.w) * t.h * 4);
        gl.glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glReadPixels(0, 0, t.w, t.h, GL_RGBA, GL_UNSIGNED_BYTE, buf.data());
        destroyFbo(fbo);
        for (int y = 0; y < t.h; ++y)
            std::memcpy(out.rgba.data() + static_cast<std::size_t>(y) * t.w * 4,
                        buf.data() + static_cast<std::size_t>(t.h - 1 - y) * t.w * 4,
                        static_cast<std::size_t>(t.w) * 4);
        return out;
    }

    void updateTex(Tex& t, const Frame& f) {
        // Texture rows are GL-bottom-up for FBO outputs; re-upload a CPU
        // (top-down) frame flipped so the texture keeps that orientation.
        std::vector<std::uint8_t> flipped(f.rgba.size());
        const std::size_t row = static_cast<std::size_t>(f.width) * 4;
        for (int y = 0; y < f.height; ++y)
            std::memcpy(flipped.data() + static_cast<std::size_t>(y) * row,
                        f.rgba.data() + static_cast<std::size_t>(f.height - 1 - y) * row, row);
        glBindTexture(GL_TEXTURE_2D, t.id);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, t.w, t.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, flipped.data());
    }

    void runLayerPass(const Tex& src, const Tex& dst, GLuint fbo, const GpuLayer& layer,
                      bool maskOnly, double alphaMul) {
        auto& gl = api();
        bindTarget(fbo, dst.w, dst.h);
        GLuint p = layerProg.id;
        gl.glUseProgram(p);
        gl.glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, src.id);
        gl.glUniform1i(u(p, "uSrc"), 0);
        gl.glUniform2f(u(p, "uOutSize"), static_cast<float>(dst.w), static_cast<float>(dst.h));
        gl.glUniform2f(u(p, "uSrcSize"), static_cast<float>(src.w), static_cast<float>(src.h));
        const TransformParams tp = maskOnly ? TransformParams{} : layer.transform;
        gl.glUniform4f(u(p, "uCrop"), static_cast<float>(tp.cropL), static_cast<float>(tp.cropR),
                       static_cast<float>(tp.cropT), static_cast<float>(tp.cropB));
        gl.glUniform2f(u(p, "uOffset"), static_cast<float>(tp.x), static_cast<float>(tp.y));
        gl.glUniform1f(u(p, "uScale"), static_cast<float>(tp.scale));
        gl.glUniform1f(u(p, "uRotation"), static_cast<float>(tp.rotationDeg));
        gl.glUniform2f(u(p, "uAnchor"), static_cast<float>(tp.anchorX), static_cast<float>(tp.anchorY));
        gl.glUniform1f(u(p, "uAlphaMul"), static_cast<float>(alphaMul));
        gl.glUniform1i(u(p, "uFlipY"), maskOnly ? 1 : 0);
        Mask mask = maskOnly ? layer.mask : Mask{};
        mask.x = mask.evalParam("x", mask.x, layer.localUs);
        mask.y = mask.evalParam("y", mask.y, layer.localUs);
        mask.w = mask.evalParam("w", mask.w, layer.localUs);
        mask.h = mask.evalParam("h", mask.h, layer.localUs);
        mask.feather = mask.evalParam("feather", mask.feather, layer.localUs);
        int shape = mask.shape == Mask::Shape::Rectangle ? 1 : mask.shape == Mask::Shape::Ellipse ? 2 : mask.shape == Mask::Shape::Polygon ? 3 : 0;
        gl.glUniform1i(u(p, "uMaskShape"), shape);
        gl.glUniform4f(u(p, "uMaskRect"), static_cast<float>(mask.x), static_cast<float>(mask.y),
                       static_cast<float>(mask.w), static_cast<float>(mask.h));
        gl.glUniform1f(u(p, "uMaskFeather"), static_cast<float>(mask.feather));
        gl.glUniform1f(u(p, "uMaskOpacity"), static_cast<float>(mask.opacity));
        gl.glUniform1i(u(p, "uMaskInverted"), mask.inverted ? 1 : 0);
        int np = std::min<int>(64, static_cast<int>(mask.points.size()));
        gl.glUniform1i(u(p, "uMaskPointCount"), shape == 3 ? np : 0);
        if (shape == 3 && np > 0) {
            std::vector<float> pts;
            pts.reserve(static_cast<std::size_t>(np) * 2);
            for (int i = 0; i < np; ++i) {
                pts.push_back(static_cast<float>(mask.points[static_cast<std::size_t>(i)].first));
                pts.push_back(static_cast<float>(mask.points[static_cast<std::size_t>(i)].second));
            }
            gl.glUniform2fv(u(p, "uMaskPoints"), np, pts.data());
        }
        drawQuad(p);
    }

    void runGrade(const Tex& src, const Tex& dst, GLuint fbo, const ColorGrade& g) {
        auto& gl = api();
        bindTarget(fbo, dst.w, dst.h);
        GLuint p = postProg.id;
        gl.glUseProgram(p);
        gl.glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, src.id);
        gl.glUniform1i(u(p, "uSrc"), 0);
        gl.glUniform2f(u(p, "uSize"), static_cast<float>(dst.w), static_cast<float>(dst.h));
        gl.glUniform1i(u(p, "uMode"), 0);
        gl.glUniform1f(u(p, "uExposure"), static_cast<float>(g.exposureStops));
        gl.glUniform1f(u(p, "uBrightness"), static_cast<float>(g.brightness));
        gl.glUniform1f(u(p, "uContrast"), static_cast<float>(g.contrast));
        gl.glUniform1f(u(p, "uSaturation"), static_cast<float>(g.saturation));
        gl.glUniform1f(u(p, "uHue"), static_cast<float>(g.hueDegrees));
        gl.glUniform1f(u(p, "uTemperature"), static_cast<float>(g.temperature));
        gl.glUniform1f(u(p, "uTint"), static_cast<float>(g.tint));
        gl.glUniform3f(u(p, "uLift"), static_cast<float>(g.lift[0]), static_cast<float>(g.lift[1]), static_cast<float>(g.lift[2]));
        gl.glUniform3f(u(p, "uGamma"), static_cast<float>(g.gamma[0]), static_cast<float>(g.gamma[1]), static_cast<float>(g.gamma[2]));
        gl.glUniform3f(u(p, "uGain"), static_cast<float>(g.gain[0]), static_cast<float>(g.gain[1]), static_cast<float>(g.gain[2]));
        gl.glUniform1f(u(p, "uHslCenter"), static_cast<float>(g.hslHueCenter));
        gl.glUniform1f(u(p, "uHslWidth"), static_cast<float>(g.hslHueWidth));
        gl.glUniform1f(u(p, "uHslSat"), static_cast<float>(g.hslHueSaturation));
        gl.glUniform1f(u(p, "uStrength"), static_cast<float>(g.strength));
        drawQuad(p);
    }

    void runEffect(const Tex& src, const Tex& dst, GLuint fbo, const EffectInstance& fx, Us t) {
        auto& gl = api();
        int mode = 0;
        float ax = 0, ay = 0, az = 0, aw = 0, bx = 0;
        if (fx.type == "brightness_contrast") {
            mode = 1;
            ax = static_cast<float>(fx.param("brightness", t, 0.0));
            ay = static_cast<float>(fx.param("contrast", t, 1.0));
        } else if (fx.type == "saturation") {
            mode = 2;
            ax = static_cast<float>(fx.param("amount", t, 1.0));
            ay = static_cast<float>(fx.param("hue", t, 0.0));
        } else if (fx.type == "vignette") {
            mode = 3;
            ax = static_cast<float>(fx.param("strength", t, 0.5));
        } else if (fx.type == "chroma_key") {
            mode = 4;
            ax = static_cast<float>(fx.param("key_r", t, 0.0));
            ay = static_cast<float>(fx.param("key_g", t, 1.0));
            az = static_cast<float>(fx.param("key_b", t, 0.0));
            aw = static_cast<float>(fx.param("tolerance", t, 0.35));
            bx = static_cast<float>(fx.param("spill", t, 0.5));
        } else {
            return;
        }
        bindTarget(fbo, dst.w, dst.h);
        GLuint p = postProg.id;
        gl.glUseProgram(p);
        gl.glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, src.id);
        gl.glUniform1i(u(p, "uSrc"), 0);
        gl.glUniform2f(u(p, "uSize"), static_cast<float>(dst.w), static_cast<float>(dst.h));
        gl.glUniform1i(u(p, "uMode"), mode);
        gl.glUniform4f(u(p, "uA"), ax, ay, az, aw);
        gl.glUniform4f(u(p, "uB"), bx, 0, 0, 0);
        drawQuad(p);
    }

    void runBlend(const Tex& dstTex, const Tex& srcTex, const Tex& outTex, GLuint fbo,
                  BlendMode mode, double opacity) {
        auto& gl = api();
        bindTarget(fbo, outTex.w, outTex.h);
        GLuint p = blendProg.id;
        gl.glUseProgram(p);
        gl.glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, dstTex.id);
        gl.glUniform1i(u(p, "uDst"), 0);
        gl.glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, srcTex.id);
        gl.glUniform1i(u(p, "uSrc"), 1);
        gl.glUniform1i(u(p, "uMode"), static_cast<int>(mode));
        gl.glUniform1f(u(p, "uOpacity"), static_cast<float>(opacity));
        drawQuad(p);
        gl.glActiveTexture(GL_TEXTURE0);
    }
};

#else // !VIER_HAS_GL
struct GpuCompositor::Impl {};
#endif

GpuCompositor::GpuCompositor() : impl_(std::make_unique<Impl>()) {}
GpuCompositor::~GpuCompositor() = default;

#ifdef VIER_HAS_GL
bool GpuCompositor::initialize(std::string* error) {
    auto& im = *impl_;
    if (im.ready) return true;
    im.ctx = gl::createContext(im.error);
    if (!im.ctx) {
        im.info.error = im.error;
        if (error) *error = im.error;
        return false;
    }
    if (!im.ctx->makeCurrent()) {
        im.error = "could not make the OpenGL context current";
        im.info.error = im.error;
        if (error) *error = im.error;
        return false;
    }
    auto finish = [&](bool ok) {
        if (ok) {
            im.info.available = true;
            im.info.renderer = im.ctx->renderer();
            im.info.version = im.ctx->version();
            im.info.error.clear();
            im.ready = true;
        } else {
            im.info.error = im.error;
        }
        im.ctx->doneCurrent();
        if (error) *error = im.error;
        return ok;
    };
    auto& gl = im.api();
    gl.glGenVertexArrays(1, &im.vao);
    gl.glBindVertexArray(im.vao);
    gl.glGenBuffers(1, &im.vbo);
    gl.glBindBuffer(GL_ARRAY_BUFFER, im.vbo);
    const float verts[] = {-1.f, -1.f, 1.f, -1.f, -1.f, 1.f, 1.f, 1.f};
    gl.glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
    gl.glEnableVertexAttribArray(0);
    gl.glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    gl.glBindVertexArray(0);

    if (!im.link(kVertexShader, kLayerShader, im.layerProg)) return finish(false);
    if (!im.link(kVertexShader, kPostShader, im.postProg)) return finish(false);
    if (!im.link(kVertexShader, kBlendShader, im.blendProg)) return finish(false);
    if (!im.link(kVertexShader, kTransitionShader, im.transitionProg)) return finish(false);
    return finish(true);
}

bool GpuCompositor::available() const { return impl_->ready; }

GpuInfo GpuCompositor::info() const { return impl_->info; }

Frame GpuCompositor::composite(const std::vector<GpuLayer>& layers, int outW, int outH) {
    auto& im = *impl_;
    if (!im.ready || outW <= 0 || outH <= 0) {
        // CPU fallback: transform/mask/blend per layer.
        Frame canvas = Frame::solid(std::max(1, outW), std::max(1, outH), 0, 0, 0, 0);
        for (const auto& l : layers) {
            Frame layer = applyClipTransform(l.frame, l.transform, canvas.width, canvas.height);
            if (l.hasGrade) applyColorGrade(layer, l.grade);
            applyEffects(layer, l.effects, l.localUs);
            applyMask(layer, l.mask, l.localUs);
            blendFrame(canvas, layer, l.blend, l.opacity);
        }
        return canvas;
    }
    im.ctx->makeCurrent();
    Frame result;
    Tex canvasTex = im.makeTexture(outW, outH, nullptr);
    Tex scratchTex = im.makeTexture(outW, outH, nullptr);
    GLuint canvasFbo = im.makeFbo(canvasTex);
    GLuint scratchFbo = im.makeFbo(scratchTex);
    if (!canvasFbo || !scratchFbo) {
        im.destroyFbo(canvasFbo);
        im.destroyFbo(scratchFbo);
        im.destroyTex(canvasTex);
        im.destroyTex(scratchTex);
        im.ctx->doneCurrent();
        return Frame::solid(outW, outH, 0, 0, 0, 0);
    }
    im.bindTarget(canvasFbo, outW, outH);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);

    for (const auto& layer : layers) {
        if (layer.frame.empty()) continue;
        Tex srcTex = im.makeTexture(layer.frame.width, layer.frame.height, &layer.frame);
        Tex a = im.makeTexture(outW, outH, nullptr);
        Tex b = im.makeTexture(outW, outH, nullptr);
        GLuint aFbo = im.makeFbo(a);
        GLuint bFbo = im.makeFbo(b);
        if (!aFbo || !bFbo) {
            im.destroyFbo(aFbo); im.destroyFbo(bFbo);
            im.destroyTex(srcTex); im.destroyTex(a); im.destroyTex(b);
            continue;
        }
        // 1. transform
        im.runLayerPass(srcTex, a, aFbo, layer, false, 1.0);
        Tex cur = a, other = b;
        GLuint curFbo = aFbo, otherFbo = bFbo;
        auto swap = [&] { std::swap(cur, other); std::swap(curFbo, otherFbo); };
        // 2. effects in order (grade/ported on GPU, others CPU readback)
        for (const auto& fx : layer.effects) {
            if (!fx.enabled) continue;
            if (fx.type == "color_grade") {
                im.runGrade(cur, other, otherFbo, gradeFromEffect(fx, layer.localUs));
                swap();
            } else if (portedEffect(fx.type)) {
                im.runEffect(cur, other, otherFbo, fx, layer.localUs);
                swap();
            } else {
                Frame f = im.readTex(cur);
                applyEffects(f, {fx}, layer.localUs);
                im.updateTex(cur, f);
            }
        }
        if (layer.hasGrade) {
            im.runGrade(cur, other, otherFbo, layer.grade);
            swap();
        }
        // 3. mask + fade envelope
        im.runLayerPass(cur, other, otherFbo, layer, true, layer.opacity);
        swap();
        // 4. blend into the canvas (ping-pong)
        im.runBlend(canvasTex, cur, scratchTex, scratchFbo, layer.blend, 1.0);
        std::swap(canvasTex, scratchTex);
        std::swap(canvasFbo, scratchFbo);
        im.destroyTex(srcTex);
        im.destroyTex(a);
        im.destroyTex(b);
        im.destroyFbo(aFbo);
        im.destroyFbo(bFbo);
    }
    result = im.readTex(canvasTex);
    im.destroyFbo(canvasFbo);
    im.destroyFbo(scratchFbo);
    im.destroyTex(canvasTex);
    im.destroyTex(scratchTex);
    im.ctx->doneCurrent();
    return result;
}

Frame GpuCompositor::transition(const Frame& base, const Frame& incoming, const std::string& type,
                                double progress, const std::map<std::string, double>& params) {
    auto& im = *impl_;
    if (!im.ready || base.empty() || incoming.empty()) {
        Frame out = base;
        applyTransition(out, incoming, type, progress, params);
        return out;
    }
    im.ctx->makeCurrent();
    auto& gl = im.api();
    Tex baseTex = im.makeTexture(base.width, base.height, &base);
    Tex inTex = im.makeTexture(incoming.width, incoming.height, &incoming);
    int w = std::min(base.width, incoming.width);
    int h = std::min(base.height, incoming.height);
    Tex outTex = im.makeTexture(w, h, nullptr);
    GLuint fbo = im.makeFbo(outTex);
    Frame out;
    if (fbo) {
        im.bindTarget(fbo, w, h);
        GLuint p = im.transitionProg.id;
        gl.glUseProgram(p);
        gl.glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, baseTex.id);
        gl.glUniform1i(im.u(p, "uBase"), 0);
        gl.glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, inTex.id);
        gl.glUniform1i(im.u(p, "uIncoming"), 1);
        gl.glUniform2f(im.u(p, "uSize"), static_cast<float>(w), static_cast<float>(h));
        gl.glUniform2f(im.u(p, "uBaseSize"), static_cast<float>(base.width), static_cast<float>(base.height));
        gl.glUniform2f(im.u(p, "uInSize"), static_cast<float>(incoming.width), static_cast<float>(incoming.height));
        int t = 1;
        if (type == "cut") t = 0;
        else if (type == "wipe" || type == "wipe_right") t = 2;
        else if (type == "wipe_left") t = 3;
        else if (type == "slide" || type == "push") t = 4;
        else if (type == "zoom") t = 5;
        else if (type == "dip" || type == "dip_to_black") t = 6;
        gl.glUniform1i(im.u(p, "uType"), t);
        gl.glUniform1f(im.u(p, "uProgress"), static_cast<float>(progress));
        auto dip = params.find("dip");
        gl.glUniform1f(im.u(p, "uDip"), static_cast<float>(dip == params.end() ? 0.5 : dip->second));
        auto feather = params.find("feather");
        gl.glUniform1f(im.u(p, "uFeather"), static_cast<float>(feather == params.end() ? 0.0 : feather->second));
        im.drawQuad(p);
        gl.glActiveTexture(GL_TEXTURE0);
        out = im.readTex(outTex);
    }
    im.destroyFbo(fbo);
    im.destroyTex(baseTex);
    im.destroyTex(inTex);
    im.destroyTex(outTex);
    im.ctx->doneCurrent();
    return out;
}

Frame GpuCompositor::render(const Project& project, const Sequence& sequence, Us timeUs,
                            const FrameProvider& provider, int outW, int outH) {
    auto& im = *impl_;
    Compositor cpu;
    if (!im.ready) return cpu.render(project, sequence, timeUs, provider, outW, outH);
    if (outW <= 0) outW = sequence.width;
    if (outH <= 0) outH = sequence.height;

    // Unsupported constructs fall back to the CPU reference compositor.
    for (const auto& tr : sequence.transitions)
        if (timeUs >= tr.startUs && timeUs < tr.startUs + tr.durationUs)
            return cpu.render(project, sequence, timeUs, provider, outW, outH);
    for (const auto& track : sequence.tracks) {
        if (track.kind == TrackKind::Subtitle && !track.hidden && !track.locked &&
            sequence.clipAt(track.id, timeUs))
            return cpu.render(project, sequence, timeUs, provider, outW, outH);
        if (track.kind != TrackKind::Video) continue;
        if (const Clip* clip = sequence.clipAt(track.id, timeUs)) {
            if (!clip->nestedSequenceId.empty()) return cpu.render(project, sequence, timeUs, provider, outW, outH);
            if (clip->mask.points.size() > 64) return cpu.render(project, sequence, timeUs, provider, outW, outH);
        }
    }

    bool anyVideoSolo = false;
    for (const auto& t : sequence.tracks)
        if (t.kind == TrackKind::Video && t.solo && !t.locked) anyVideoSolo = true;

    std::vector<GpuLayer> layers;
    for (const auto& track : sequence.tracks) {
        if (track.kind != TrackKind::Video || track.hidden || track.locked) continue;
        if (anyVideoSolo && !track.solo) continue;
        const Clip* clip = sequence.clipAt(track.id, timeUs);
        if (!clip) continue;
        Us localUs = timeUs - clip->startUs;
        Frame source;
        if (const MediaAsset* asset = project.findAsset(clip->assetId))
            if (auto f = provider(*asset, clip->sourceTimeAt(timeUs), outW, outH)) source = std::move(*f);
        if (source.empty()) source = Frame::solid(outW, outH, 0, 0, 0, 0);
        GpuLayer layer;
        layer.frame = std::move(source);
        layer.transform = clipTransform(*clip, localUs);
        layer.mask = clip->mask;
        layer.localUs = localUs;
        layer.blend = clip->blend;
        layer.opacity = clip->param("opacity", localUs, clip->opacity) * clip->envelopeAt(timeUs);
        for (const auto& fx : clip->effects) layer.effects.push_back(fx);
        for (const auto& fx : track.effects) layer.effects.push_back(fx);
        layers.push_back(std::move(layer));
    }
    return composite(layers, outW, outH);
}

#else // !VIER_HAS_GL

bool GpuCompositor::initialize(std::string* error) {
    impl_->error = "OpenGL support was not found at build time";
    if (error) *error = impl_->error;
    return false;
}
bool GpuCompositor::available() const { return false; }
GpuInfo GpuCompositor::info() const {
    GpuInfo i;
    i.error = "OpenGL support was not found at build time";
    return i;
}
Frame GpuCompositor::composite(const std::vector<GpuLayer>& layers, int outW, int outH) {
    Frame canvas = Frame::solid(std::max(1, outW), std::max(1, outH), 0, 0, 0, 0);
    for (const auto& l : layers) {
        Frame layer = applyClipTransform(l.frame, l.transform, canvas.width, canvas.height);
        applyEffects(layer, l.effects, l.localUs);
        applyMask(layer, l.mask, l.localUs);
        blendFrame(canvas, layer, l.blend, l.opacity);
    }
    return canvas;
}
Frame GpuCompositor::transition(const Frame& base, const Frame& incoming, const std::string& type,
                                double progress, const std::map<std::string, double>& params) {
    Frame out = base;
    applyTransition(out, incoming, type, progress, params);
    return out;
}
Frame GpuCompositor::render(const Project& project, const Sequence& sequence, Us timeUs,
                            const FrameProvider& provider, int outW, int outH) {
    return Compositor().render(project, sequence, timeUs, provider, outW, outH);
}

#endif // VIER_HAS_GL

} // namespace vier
