// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
#pragma once

namespace PX68kShaders {

inline constexpr const char* kCommonVS = R"(#version 300 es
precision highp float;

out vec2 vTexCoord;

void main() {
    float x = float((gl_VertexID & 1) << 2) - 1.0;
    float y = float((gl_VertexID & 2) << 1) - 1.0;
    vTexCoord = vec2((x + 1.0) * 0.5, (y + 1.0) * 0.5);
    gl_Position = vec4(x, y, 0.0, 1.0);
}
)";

// Screen presentation vertex shader: flips Y so row 0 of the framebuffer is at the top of the screen
inline constexpr const char* kFlipVS = R"(#version 300 es
precision highp float;

out vec2 vTexCoord;

void main() {
    float x = float((gl_VertexID & 1) << 2) - 1.0;
    float y = float((gl_VertexID & 2) << 1) - 1.0;
    vTexCoord = vec2((x + 1.0) * 0.5, 1.0 - (y + 1.0) * 0.5);
    gl_Position = vec4(x, y, 0.0, 1.0);
}
)";

// Filter 0: Nearest (with optional real-time post-FX)
inline constexpr const char* kNearestFS = R"(#version 300 es
precision highp float;

in vec2 vTexCoord;
out vec4 fragColor;

uniform sampler2D uSrcTex;
uniform vec2 uSourceSizeInv;
uniform float uScanlineStrength;
uniform float uVignetteStrength;
uniform float uAberrationPx;
uniform float uCurvatureAmount;
uniform float uMaskStrength;
uniform float uScanlineNativeHeight;

const float PI = 3.14159265358979323846;

void main() {
    vec2 uv = vTexCoord;
    if (uCurvatureAmount > 0.001) {
        vec2 cc = uv * 2.0 - 1.0;
        cc *= 1.0 + uCurvatureAmount * dot(cc, cc);
        uv = cc * 0.5 + 0.5;
        if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
            fragColor = vec4(0.0, 0.0, 0.0, 1.0);
            return;
        }
    }

    vec3 col;
    if (uAberrationPx > 0.001) {
        vec2 shift = uSourceSizeInv * uAberrationPx;
        col.r = texture(uSrcTex, uv - shift).r;
        col.g = texture(uSrcTex, uv).g;
        col.b = texture(uSrcTex, uv + shift).b;
    } else {
        col = texture(uSrcTex, uv).rgb;
    }

    if (uScanlineStrength > 0.001) {
        float wave = 0.5 - 0.5 * cos(uv.y * uScanlineNativeHeight * 2.0 * PI);
        col *= mix(1.0 - uScanlineStrength, 1.0, wave);
    }
    if (uMaskStrength > 0.001) {
        float mx = mod(floor(gl_FragCoord.x), 2.0);
        col *= (mx < 0.5) ? (1.0 + 0.12 * uMaskStrength) : (1.0 - 0.30 * uMaskStrength);
    }
    if (uVignetteStrength > 0.001) {
        vec2 vc = uv * 2.0 - 1.0;
        col *= clamp(1.0 - dot(vc, vc) * uVignetteStrength, 0.0, 1.0);
    }
    fragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
)";

// Filter 1 (and presentation pass for Super-xBR / Scale2x): Sharp-Bilinear + post-FX
inline constexpr const char* kSharpBilinearFS = R"(#version 300 es
precision highp float;

in vec2 vTexCoord;
out vec4 fragColor;

uniform sampler2D uSrcTex;
uniform vec2 uSourceSize;
uniform vec2 uSourceSizeInv;
uniform vec2 uOutputSize;
uniform float uScanlineStrength;
uniform float uVignetteStrength;
uniform float uAberrationPx;
uniform float uCurvatureAmount;
uniform float uMaskStrength;
uniform float uScanlineNativeHeight;

const float PI = 3.14159265358979323846;

vec3 sampleSharp(vec2 uv) {
    vec2 texel = uv * uSourceSize;
    vec2 prescale = max(floor(uOutputSize / uSourceSize), vec2(1.0));
    vec2 texelFloored = floor(texel);
    vec2 s = fract(texel);
    vec2 regionRange = 0.5 - 0.5 / prescale;

    vec2 centerDist = s - 0.5;
    vec2 f = (centerDist - clamp(centerDist, -regionRange, regionRange)) * prescale + 0.5;
    vec2 modTexel = (texelFloored + f) / uSourceSize;
    return texture(uSrcTex, modTexel).rgb;
}

void main() {
    vec2 uv = vTexCoord;
    if (uCurvatureAmount > 0.001) {
        vec2 cc = uv * 2.0 - 1.0;
        cc *= 1.0 + uCurvatureAmount * dot(cc, cc);
        uv = cc * 0.5 + 0.5;
        if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
            fragColor = vec4(0.0, 0.0, 0.0, 1.0);
            return;
        }
    }

    vec3 col;
    if (uAberrationPx > 0.001) {
        vec2 shift = uSourceSizeInv * uAberrationPx;
        col.r = sampleSharp(uv - shift).r;
        col.g = sampleSharp(uv).g;
        col.b = sampleSharp(uv + shift).b;
    } else {
        col = sampleSharp(uv);
    }

    if (uScanlineStrength > 0.001) {
        float wave = 0.5 - 0.5 * cos(uv.y * uScanlineNativeHeight * 2.0 * PI);
        col *= mix(1.0 - uScanlineStrength, 1.0, wave);
    }
    if (uMaskStrength > 0.001) {
        float mx = mod(floor(gl_FragCoord.x), 2.0);
        col *= (mx < 0.5) ? (1.0 + 0.12 * uMaskStrength) : (1.0 - 0.30 * uMaskStrength);
    }
    if (uVignetteStrength > 0.001) {
        vec2 vc = uv * 2.0 - 1.0;
        col *= clamp(1.0 - dot(vc, vc) * uVignetteStrength, 0.0, 1.0);
    }
    fragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
)";

// Filter 2 (Pass A): Super-xBR Pass 1 (W x H -> 2W x 2H, diagonal edge reconstruction)
inline constexpr const char* kSuperXbrPass1FS = R"(#version 300 es
precision highp float;

in vec2 vTexCoord;
out vec4 fragColor;

uniform sampler2D uSrcTex;
uniform vec2 uSourceSize;
uniform vec2 uSourceSizeInv;
uniform float uSharpness;

const float wp1 = 2.0;
const float wp2 = 1.0;
const float wp3 = -1.0;
const float wp4 = 4.0;
const float wp5 = -1.0;
const float wp6 = 1.0;

float lum(vec3 c) {
    return dot(c, vec3(0.299, 0.587, 0.114));
}

float df(float a, float b) {
    return abs(a - b);
}

float d_wd(float b0, float b1, float c0, float c1, float c2, float d0, float d1, float d2, float d3, float e1, float e2, float e3, float f2, float f3) {
    return (wp1 * (df(c1, c2) + df(c1, c0) + df(e2, e1) + df(e2, e3))
          + wp2 * (df(d2, d3) + df(d0, d1))
          + wp3 * (df(d1, d3) + df(d0, d2))
          + wp4 * df(d1, d2)
          + wp5 * (df(c0, c2) + df(e1, e3))
          + wp6 * (df(b0, b1) + df(f2, f3)));
}

vec3 min4(vec3 a, vec3 b, vec3 c, vec3 d) {
    return min(min(a, b), min(c, d));
}

vec3 max4(vec3 a, vec3 b, vec3 c, vec3 d) {
    return max(max(a, b), max(c, d));
}

void main() {
    vec2 pos = vTexCoord * uSourceSize;
    vec2 f = fract(pos);
    vec2 tex = (floor(pos) + vec2(0.5)) * uSourceSizeInv;
    vec2 dx = vec2(uSourceSizeInv.x, 0.0);
    vec2 dy = vec2(0.0, uSourceSizeInv.y);

    vec3 P0 = texture(uSrcTex, tex - dx - dy).rgb;
    vec3 P1 = texture(uSrcTex, tex      - dy).rgb;
    vec3 P2 = texture(uSrcTex, tex + dx - dy).rgb;
    vec3 P3 = texture(uSrcTex, tex + 2.0 * dx - dy).rgb;

    vec3 A0 = texture(uSrcTex, tex - dx).rgb;
    vec3 A1 = texture(uSrcTex, tex     ).rgb;
    vec3 A2 = texture(uSrcTex, tex + dx).rgb;
    vec3 A3 = texture(uSrcTex, tex + 2.0 * dx).rgb;

    vec3 B0 = texture(uSrcTex, tex - dx + dy).rgb;
    vec3 B1 = texture(uSrcTex, tex      + dy).rgb;
    vec3 B2 = texture(uSrcTex, tex + dx + dy).rgb;
    vec3 B3 = texture(uSrcTex, tex + 2.0 * dx + dy).rgb;

    vec3 C0 = texture(uSrcTex, tex - dx + 2.0 * dy).rgb;
    vec3 C1 = texture(uSrcTex, tex      + 2.0 * dy).rgb;
    vec3 C2 = texture(uSrcTex, tex + dx + 2.0 * dy).rgb;
    vec3 C3 = texture(uSrcTex, tex + 2.0 * dx + 2.0 * dy).rgb;

    if (f.x < 0.5 && f.y < 0.5) {
        fragColor = vec4(A1, 1.0);
        return;
    }

    float p0 = lum(P0), p1 = lum(P1), p2 = lum(P2), p3 = lum(P3);
    float a0 = lum(A0), a1 = lum(A1), a2 = lum(A2), a3 = lum(A3);
    float b0 = lum(B0), b1 = lum(B1), b2 = lum(B2), b3 = lum(B3);
    float c0 = lum(C0), c1 = lum(C1), c2 = lum(C2), c3 = lum(C3);

    float d_edge = d_wd(a0, b0, p1, a1, b1, p0, a1, b2, c3, p2, a2, b2, b3, c2)
                 - d_wd(b0, a0, c1, b1, a1, c0, b1, a2, p3, c2, b2, a2, a3, p2);

    float weight1 = 0.129633 + 0.045 * uSharpness;
    float weight2 = 0.175068 + 0.045 * uSharpness;

    vec3 diagC = (d_edge <= 0.0)
        ? ((0.5 + weight1) * (A1 + B2) - weight1 * (P0 + C3))
        : ((0.5 + weight1) * (A2 + B1) - weight1 * (P3 + C0));

    vec3 minC = min4(A1, A2, B1, B2);
    vec3 maxC = max4(A1, A2, B1, B2);
    diagC = clamp(diagC, minC, maxC);

    if (f.x >= 0.5 && f.y >= 0.5) {
        fragColor = vec4(diagC, 1.0);
    } else if (f.x >= 0.5) {
        vec3 h = (0.5 + weight2) * (A1 + A2) - weight2 * (A0 + A3);
        fragColor = vec4(clamp(h, min(A1, A2), max(A1, A2)), 1.0);
    } else {
        vec3 v = (0.5 + weight2) * (A1 + B1) - weight2 * (P1 + C1);
        fragColor = vec4(clamp(v, min(A1, B1), max(A1, B1)), 1.0);
    }
}
)";

// Filter 2 (Pass B): Super-xBR Pass 2 (2W x 2H -> 2W x 2H orthogonal refinement)
inline constexpr const char* kSuperXbrPass2FS = R"(#version 300 es
precision highp float;

in vec2 vTexCoord;
out vec4 fragColor;

uniform sampler2D uSrcTex;
uniform vec2 uSourceSizeInv;
uniform float uSharpness;

float lum(vec3 c) {
    return dot(c, vec3(0.299, 0.587, 0.114));
}

void main() {
    vec2 dx = vec2(uSourceSizeInv.x, 0.0);
    vec2 dy = vec2(0.0, uSourceSizeInv.y);

    vec3 C = texture(uSrcTex, vTexCoord).rgb;
    vec3 N = texture(uSrcTex, vTexCoord - dy).rgb;
    vec3 S = texture(uSrcTex, vTexCoord + dy).rgb;
    vec3 W = texture(uSrcTex, vTexCoord - dx).rgb;
    vec3 E = texture(uSrcTex, vTexCoord + dx).rgb;

    vec3 NW = texture(uSrcTex, vTexCoord - dx - dy).rgb;
    vec3 NE = texture(uSrcTex, vTexCoord + dx - dy).rgb;
    vec3 SW = texture(uSrcTex, vTexCoord - dx + dy).rgb;
    vec3 SE = texture(uSrcTex, vTexCoord + dx + dy).rgb;

    float lC = lum(C);
    float dH = abs(lum(W) - lC) + abs(lum(E) - lC);
    float dV = abs(lum(N) - lC) + abs(lum(S) - lC);
    float dD1 = abs(lum(NW) - lC) + abs(lum(SE) - lC);
    float dD2 = abs(lum(NE) - lC) + abs(lum(SW) - lC);

    vec3 ortho = (dH < dV) ? 0.5 * (W + E) : 0.5 * (N + S);
    vec3 diag  = (dD1 < dD2) ? 0.5 * (NW + SE) : 0.5 * (NE + SW);

    float minD = min(min(dH, dV), min(dD1, dD2));
    vec3 dirBlend = (min(dH, dV) <= min(dD1, dD2)) ? ortho : diag;

    float k = clamp(0.18 + 0.14 * (1.0 - uSharpness), 0.05, 0.35);
    float contrast = clamp(1.0 - minD * 2.5, 0.0, 1.0);
    vec3 res = mix(C, dirBlend, k * contrast);

    vec3 blur = (N + S + W + E) * 0.25;
    res = clamp(res + (res - blur) * (0.15 * uSharpness), 0.0, 1.0);

    fragColor = vec4(res, 1.0);
}
)";

// Filter 3: xBR-lv2
inline constexpr const char* kXbrLv2FS = R"(#version 300 es
precision highp float;

in vec2 vTexCoord;
out vec4 fragColor;

uniform sampler2D uSrcTex;
uniform vec2 uSourceSize;
uniform vec2 uSourceSizeInv;
uniform float uScanlineStrength;
uniform float uVignetteStrength;
uniform float uAberrationPx;
uniform float uCurvatureAmount;
uniform float uMaskStrength;
uniform float uSharpness;
uniform float uScanlineNativeHeight;

const float PI = 3.14159265358979323846;
const vec3 YUV_WEIGHT = vec3(48.0, 7.0, 6.0);

float df(vec3 a, vec3 b) {
    vec3 d = abs(a - b);
    float y = dot(d, vec3(0.299, 0.587, 0.114));
    float u = abs((a.b - b.b) * 0.492);
    float v = abs((a.r - b.r) * 0.877);
    return y * YUV_WEIGHT.x + u * YUV_WEIGHT.y + v * YUV_WEIGHT.z;
}

void main() {
    vec2 uv = vTexCoord;
    if (uCurvatureAmount > 0.001) {
        vec2 cc = uv * 2.0 - 1.0;
        cc *= 1.0 + uCurvatureAmount * dot(cc, cc);
        uv = cc * 0.5 + 0.5;
        if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
            fragColor = vec4(0.0, 0.0, 0.0, 1.0);
            return;
        }
    }

    vec2 pos = uv * uSourceSize;
    vec2 fp = fract(pos) - vec2(0.5);
    vec2 tc = (floor(pos) + vec2(0.5)) * uSourceSizeInv;
    vec2 dx = vec2(uSourceSizeInv.x, 0.0);
    vec2 dy = vec2(0.0, uSourceSizeInv.y);

    vec3 E  = texture(uSrcTex, tc).rgb;

    vec3 B  = texture(uSrcTex, tc - dy).rgb;
    vec3 D  = texture(uSrcTex, tc - dx).rgb;
    vec3 F  = texture(uSrcTex, tc + dx).rgb;
    vec3 H  = texture(uSrcTex, tc + dy).rgb;

    vec3 A  = texture(uSrcTex, tc - dx - dy).rgb;
    vec3 C  = texture(uSrcTex, tc + dx - dy).rgb;
    vec3 G  = texture(uSrcTex, tc - dx + dy).rgb;
    vec3 I  = texture(uSrcTex, tc + dx + dy).rgb;

    vec3 A1 = texture(uSrcTex, tc - dx - 2.0 * dy).rgb;
    vec3 B1 = texture(uSrcTex, tc      - 2.0 * dy).rgb;
    vec3 C1 = texture(uSrcTex, tc + dx - 2.0 * dy).rgb;

    vec3 A0 = texture(uSrcTex, tc - 2.0 * dx - dy).rgb;
    vec3 D0 = texture(uSrcTex, tc - 2.0 * dx     ).rgb;
    vec3 G0 = texture(uSrcTex, tc - 2.0 * dx + dy).rgb;

    vec3 C4 = texture(uSrcTex, tc + 2.0 * dx - dy).rgb;
    vec3 F4 = texture(uSrcTex, tc + 2.0 * dx     ).rgb;
    vec3 I4 = texture(uSrcTex, tc + 2.0 * dx + dy).rgb;

    vec3 G5 = texture(uSrcTex, tc - dx + 2.0 * dy).rgb;
    vec3 H5 = texture(uSrcTex, tc      + 2.0 * dy).rgb;
    vec3 I5 = texture(uSrcTex, tc + dx + 2.0 * dy).rgb;

    vec4 e = vec4(
        df(E, C) + df(E, G) + df(I, F4) + df(I, H5) + 4.0 * df(H, F),
        df(E, A) + df(E, I) + df(G, D0) + df(G, G5) + 4.0 * df(D, H),
        df(E, I) + df(E, A) + df(C, F4) + df(C, B1) + 4.0 * df(F, B),
        df(E, G) + df(E, C) + df(A, D0) + df(A, A1) + 4.0 * df(B, D)
    );
    vec4 i = vec4(
        df(H, D) + df(H, I5) + df(F, B) + df(F, I4) + 4.0 * df(E, I),
        df(D, B) + df(D, G0) + df(H, F) + df(H, G5) + 4.0 * df(E, G),
        df(F, H) + df(F, C4) + df(B, D) + df(B, C1) + 4.0 * df(E, C),
        df(B, F) + df(B, A1) + df(D, H) + df(D, A0) + 4.0 * df(E, A)
    );

    bvec4 edr = lessThan(e, i);
    bvec4 edrLeft = bvec4(
        df(F, B) <= df(F, I4) && df(E, G) < df(H, D),
        df(H, F) <= df(H, G5) && df(E, A) < df(D, B),
        df(B, D) <= df(B, C1) && df(E, I) < df(F, H),
        df(D, H) <= df(D, A0) && df(E, C) < df(B, F)
    );
    bvec4 edrUp = bvec4(
        df(H, D) <= df(H, I5) && df(E, C) < df(F, B),
        df(D, B) <= df(D, G0) && df(E, I) < df(H, F),
        df(F, H) <= df(F, C4) && df(E, A) < df(B, D),
        df(B, F) <= df(B, A1) && df(E, G) < df(D, H)
    );

    vec3 res = E;

    if (fp.x >= 0.0 && fp.y >= 0.0) {
        if (edr.x) {
            vec3 px = (df(E, F) <= df(E, H)) ? F : H;
            float w = edrLeft.x ? (2.0 * fp.x + fp.y - 1.0)
                    : (edrUp.x  ? (fp.x + 2.0 * fp.y - 1.0)
                                : (fp.x + fp.y - 0.5));
            res = mix(E, px, clamp(w * 2.5, 0.0, 1.0));
        }
    } else if (fp.x < 0.0 && fp.y >= 0.0) {
        float fx = -fp.x;
        if (edr.y) {
            vec3 px = (df(E, D) <= df(E, H)) ? D : H;
            float w = edrLeft.y ? (2.0 * fx + fp.y - 1.0)
                    : (edrUp.y  ? (fx + 2.0 * fp.y - 1.0)
                                : (fx + fp.y - 0.5));
            res = mix(E, px, clamp(w * 2.5, 0.0, 1.0));
        }
    } else if (fp.x >= 0.0 && fp.y < 0.0) {
        float fy = -fp.y;
        if (edr.z) {
            vec3 px = (df(E, F) <= df(E, B)) ? F : B;
            float w = edrLeft.z ? (2.0 * fp.x + fy - 1.0)
                    : (edrUp.z  ? (fp.x + 2.0 * fy - 1.0)
                                : (fp.x + fy - 0.5));
            res = mix(E, px, clamp(w * 2.5, 0.0, 1.0));
        }
    } else {
        float fx = -fp.x;
        float fy = -fp.y;
        if (edr.w) {
            vec3 px = (df(E, D) <= df(E, B)) ? D : B;
            float w = edrLeft.w ? (2.0 * fx + fy - 1.0)
                    : (edrUp.w  ? (fx + 2.0 * fy - 1.0)
                                : (fx + fy - 0.5));
            res = mix(E, px, clamp(w * 2.5, 0.0, 1.0));
        }
    }

    if (uAberrationPx > 0.001) {
        vec2 shift = uSourceSizeInv * uAberrationPx;
        res.r = mix(res.r, texture(uSrcTex, uv - shift).r, 0.75);
        res.b = mix(res.b, texture(uSrcTex, uv + shift).b, 0.75);
    }
    if (uScanlineStrength > 0.001) {
        float wave = 0.5 - 0.5 * cos(uv.y * uScanlineNativeHeight * 2.0 * PI);
        res *= mix(1.0 - uScanlineStrength, 1.0, wave);
    }
    if (uMaskStrength > 0.001) {
        float mx = mod(floor(gl_FragCoord.x), 2.0);
        res *= (mx < 0.5) ? (1.0 + 0.12 * uMaskStrength) : (1.0 - 0.30 * uMaskStrength);
    }
    if (uVignetteStrength > 0.001) {
        vec2 vc = uv * 2.0 - 1.0;
        res *= clamp(1.0 - dot(vc, vc) * uVignetteStrength, 0.0, 1.0);
    }

    fragColor = vec4(clamp(res, 0.0, 1.0), 1.0);
}
)";

// Filter 4: EPX / AdvMAME Scale2x
inline constexpr const char* kScale2xFS = R"(#version 300 es
precision highp float;

in vec2 vTexCoord;
out vec4 fragColor;

uniform sampler2D uSrcTex;
uniform vec2 uSourceSize;
uniform vec2 uSourceSizeInv;

bool eq(vec3 a, vec3 b) {
    vec3 d = abs(a - b);
    return (d.r + d.g + d.b) < 0.04;
}

void main() {
    vec2 pos = vTexCoord * uSourceSize;
    vec2 f = fract(pos);
    vec2 tc = (floor(pos) + vec2(0.5)) * uSourceSizeInv;
    vec2 dx = vec2(uSourceSizeInv.x, 0.0);
    vec2 dy = vec2(0.0, uSourceSizeInv.y);

    vec3 E = texture(uSrcTex, tc).rgb;
    vec3 B = texture(uSrcTex, tc - dy).rgb;
    vec3 D = texture(uSrcTex, tc - dx).rgb;
    vec3 F = texture(uSrcTex, tc + dx).rgb;
    vec3 H = texture(uSrcTex, tc + dy).rgb;

    vec3 res = E;
    if (!eq(B, H) && !eq(D, F)) {
        if (f.x < 0.5 && f.y < 0.5) {
            res = eq(D, B) ? D : E;
        } else if (f.x >= 0.5 && f.y < 0.5) {
            res = eq(B, F) ? F : E;
        } else if (f.x < 0.5 && f.y >= 0.5) {
            res = eq(D, H) ? D : E;
        } else {
            res = eq(H, F) ? F : E;
        }
    }
    fragColor = vec4(res, 1.0);
}
)";

// Filter 5: Jinc2-Sharper
inline constexpr const char* kJinc2SharperFS = R"(#version 300 es
precision highp float;

in vec2 vTexCoord;
out vec4 fragColor;

uniform sampler2D uSrcTex;
uniform vec2 uSourceSize;
uniform vec2 uSourceSizeInv;
uniform float uSharpness;
uniform float uScanlineStrength;
uniform float uVignetteStrength;
uniform float uAberrationPx;
uniform float uCurvatureAmount;
uniform float uMaskStrength;
uniform float uScanlineNativeHeight;

const float PI = 3.14159265358979323846;

float d(vec2 pt1, vec2 pt2) {
    vec2 v = pt2 - pt1;
    return sqrt(dot(v, v));
}

vec4 resampler(vec4 x, float wa, float wb) {
    vec4 r = vec4(0.0);
    for (int i = 0; i < 4; i++) {
        float v = x[i];
        if (v < 0.0001) {
            r[i] = 1.0;
        } else {
            float p = v * PI;
            float s1 = sin(p * wa) / (p * wa);
            float s2 = sin(p * wb) / (p * wb);
            r[i] = s1 * s2;
        }
    }
    return r;
}

void main() {
    vec2 uv = vTexCoord;
    if (uCurvatureAmount > 0.001) {
        vec2 cc = uv * 2.0 - 1.0;
        cc *= 1.0 + uCurvatureAmount * dot(cc, cc);
        uv = cc * 0.5 + 0.5;
        if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
            fragColor = vec4(0.0, 0.0, 0.0, 1.0);
            return;
        }
    }

    float wa = 0.5 * PI;
    float wb = 0.85 + 0.35 * uSharpness;

    vec2 pc = uv * uSourceSize;
    vec2 tc = floor(pc - vec2(0.5)) + vec2(0.5);

    vec4 weights[4];
    vec3 c[16];
    vec3 minSample = vec3(1.0);
    vec3 maxSample = vec3(0.0);

    vec3 colorSum = vec3(0.0);
    float weightSum = 0.0;

    for (int y = -1; y <= 2; y++) {
        vec4 dRow;
        for (int x = -1; x <= 2; x++) {
            vec2 samplePos = tc + vec2(float(x), float(y));
            dRow[x + 1] = d(pc, samplePos);
            vec3 s = texture(uSrcTex, samplePos * uSourceSizeInv).rgb;
            if (x >= 0 && x <= 1 && y >= 0 && y <= 1) {
                minSample = min(minSample, s);
                maxSample = max(maxSample, s);
            }
            c[(y + 1) * 4 + (x + 1)] = s;
        }
        weights[y + 1] = resampler(dRow, wa, wb);
    }

    for (int j = 0; j < 16; j++) {
        float w = weights[j / 4][j % 4];
        colorSum += c[j] * w;
        weightSum += w;
    }

    vec3 res = (weightSum > 0.0001) ? (colorSum / weightSum) : c[5];
    vec3 antiRinging = clamp(res, minSample, maxSample);
    res = mix(res, antiRinging, 0.85);

    if (uAberrationPx > 0.001) {
        vec2 shift = uSourceSizeInv * uAberrationPx;
        res.r = mix(res.r, texture(uSrcTex, uv - shift).r, 0.75);
        res.b = mix(res.b, texture(uSrcTex, uv + shift).b, 0.75);
    }
    if (uScanlineStrength > 0.001) {
        float wave = 0.5 - 0.5 * cos(uv.y * uScanlineNativeHeight * 2.0 * PI);
        res *= mix(1.0 - uScanlineStrength, 1.0, wave);
    }
    if (uMaskStrength > 0.001) {
        float mx = mod(floor(gl_FragCoord.x), 2.0);
        res *= (mx < 0.5) ? (1.0 + 0.12 * uMaskStrength) : (1.0 - 0.30 * uMaskStrength);
    }
    if (uVignetteStrength > 0.001) {
        vec2 vc = uv * 2.0 - 1.0;
        res *= clamp(1.0 - dot(vc, vc) * uVignetteStrength, 0.0, 1.0);
    }

    fragColor = vec4(clamp(res, 0.0, 1.0), 1.0);
}
)";

// Filter 6: PC-98 CRT Filter (EOTF/OETF gamma-correct CRT)
inline constexpr const char* kCrtGammaFS = R"(#version 300 es
precision highp float;

in vec2 vTexCoord;
out vec4 fragColor;

uniform sampler2D uSrcTex;
uniform vec2 uSourceSizeInv;
uniform float uScanlineStrength;
uniform float uVignetteStrength;
uniform float uAberrationPx;
uniform float uCurvatureAmount;
uniform float uScanlineNativeHeight;
uniform float uSmoothstepEnabled;

const float PI = 3.14159265358979323846;

vec3 EotfSrgbToLinear(vec3 c) {
    return pow(max(c, vec3(0.0)), vec3(2.2));
}

vec3 OetfLinearToSrgb(vec3 c) {
    return pow(max(c, vec3(0.0)), vec3(1.0 / 2.2));
}

vec4 SampleGammaBilinear(vec2 uv, vec2 texelSize) {
    vec2 texSize = 1.0 / texelSize;
    vec2 pixel   = uv * texSize - 0.5;
    vec2 base    = floor(pixel);
    vec2 f       = pixel - base;

    if (uSmoothstepEnabled > 0.5) {
        f = smoothstep(vec2(0.0), vec2(1.0), f);
    }

    vec2 uv00 = (base + vec2(0.5, 0.5)) * texelSize;
    vec2 uv10 = (base + vec2(1.5, 0.5)) * texelSize;
    vec2 uv01 = (base + vec2(0.5, 1.5)) * texelSize;
    vec2 uv11 = (base + vec2(1.5, 1.5)) * texelSize;

    vec4 c00 = texture(uSrcTex, uv00);
    vec4 c10 = texture(uSrcTex, uv10);
    vec4 c01 = texture(uSrcTex, uv01);
    vec4 c11 = texture(uSrcTex, uv11);

    c00.rgb = EotfSrgbToLinear(c00.rgb);
    c10.rgb = EotfSrgbToLinear(c10.rgb);
    c01.rgb = EotfSrgbToLinear(c01.rgb);
    c11.rgb = EotfSrgbToLinear(c11.rgb);

    vec4 top    = mix(c00, c10, f.x);
    vec4 bottom = mix(c01, c11, f.x);
    vec4 result = mix(top, bottom, f.y);

    result.rgb = OetfLinearToSrgb(result.rgb);
    return result;
}

void main() {
    vec2 uv = vTexCoord;

    if (uCurvatureAmount > 0.0) {
        vec2 cc = uv * 2.0 - 1.0;
        float r2 = dot(cc, cc);
        cc *= 1.0 + uCurvatureAmount * r2;
        uv = cc * 0.5 + 0.5;
    }

    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
        fragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    vec2 texelSize = uSourceSizeInv;
    vec4 col;
    if (uAberrationPx > 0.0) {
        vec2 shift = texelSize * uAberrationPx;
        vec4 c_r = SampleGammaBilinear(uv - shift, texelSize);
        vec4 c_g = SampleGammaBilinear(uv,         texelSize);
        vec4 c_b = SampleGammaBilinear(uv + shift, texelSize);
        col = vec4(c_r.r, c_g.g, c_b.b, c_g.a);
    } else {
        col = SampleGammaBilinear(uv, texelSize);
    }

    if (uScanlineStrength > 0.0) {
        float native_y = uv.y * uScanlineNativeHeight;
        float wave     = 0.5 - 0.5 * cos(native_y * 2.0 * PI);
        float scan     = mix(1.0 - uScanlineStrength, 1.0, wave);
        col.rgb *= scan;
    }

    if (uVignetteStrength > 0.0) {
        vec2 vc  = uv * 2.0 - 1.0;
        float vig = 1.0 - dot(vc, vc) * uVignetteStrength;
        col.rgb *= clamp(vig, 0.0, 1.0);
    }

    fragColor = vec4(col.rgb, 1.0);
}
)";

// Filter 7: CRT-Lottes
inline constexpr const char* kCrtLottesFS = R"(#version 300 es
precision highp float;

in vec2 vTexCoord;
out vec4 fragColor;

uniform sampler2D uSrcTex;
uniform vec2 uSourceSize;
uniform vec2 uSourceSizeInv;
uniform vec2 uOutputSize;
uniform float uScanlineStrength;
uniform float uCurvatureAmount;
uniform float uVignetteStrength;
uniform float uMaskStrength;
uniform float uScanlineNativeHeight;

const float PI = 3.14159265358979323846;

vec3 toLinear(vec3 c) {
    return pow(max(c, vec3(0.0)), vec3(2.2));
}

vec3 toSrgb(vec3 c) {
    return pow(max(c, vec3(0.0)), vec3(1.0 / 2.2));
}

vec3 fetch(vec2 pos, vec2 off) {
    vec2 p = (floor(pos * uSourceSize + off) + vec2(0.5)) * uSourceSizeInv;
    if (p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0)
        return vec3(0.0);
    return toLinear(texture(uSrcTex, p).rgb);
}

vec2 dist(vec2 pos) {
    pos = pos * uSourceSize;
    return -((pos - floor(pos)) - vec2(0.5));
}

float gaus(float pos, float scale) {
    return exp2(scale * pos * pos);
}

vec3 horz3(vec2 pos, float off, float hardPix) {
    vec3 b = fetch(pos, vec2(-1.0, off));
    vec3 c = fetch(pos, vec2( 0.0, off));
    vec3 d = fetch(pos, vec2( 1.0, off));
    float dst = dist(pos).x;
    float wb = gaus(dst - 1.0, hardPix);
    float wc = gaus(dst + 0.0, hardPix);
    float wd = gaus(dst + 1.0, hardPix);
    return (b * wb + c * wc + d * wd) / (wb + wc + wd);
}

vec3 horz5(vec2 pos, float off, float hardPix) {
    vec3 a = fetch(pos, vec2(-2.0, off));
    vec3 b = fetch(pos, vec2(-1.0, off));
    vec3 c = fetch(pos, vec2( 0.0, off));
    vec3 d = fetch(pos, vec2( 1.0, off));
    vec3 e = fetch(pos, vec2( 2.0, off));
    float dst = dist(pos).x;
    float wa = gaus(dst - 2.0, hardPix);
    float wb = gaus(dst - 1.0, hardPix);
    float wc = gaus(dst + 0.0, hardPix);
    float wd = gaus(dst + 1.0, hardPix);
    float we = gaus(dst + 2.0, hardPix);
    return (a * wa + b * wb + c * wc + d * wd + e * we) / (wa + wb + wc + wd + we);
}

void main() {
    vec2 uv = vTexCoord;
    if (uCurvatureAmount > 0.0) {
        vec2 cc = uv * 2.0 - 1.0;
        cc *= vec2(1.0 + uCurvatureAmount * cc.y * cc.y, 1.0 + uCurvatureAmount * cc.x * cc.x);
        uv = cc * 0.5 + 0.5;
    }
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
        fragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    float hardPix = -2.8;

    float dy = dist(uv).y;
    vec3 a = horz3(uv, -1.0, hardPix);
    vec3 b = horz5(uv,  0.0, hardPix);
    vec3 c = horz3(uv,  1.0, hardPix);
    vec3 col;
    if (uScanlineStrength > 0.001) {
        float hardScan = mix(-2.5, -9.0, uScanlineStrength);
        float wa = gaus(dy - 1.0, hardScan);
        float wb = gaus(dy + 0.0, hardScan);
        float wc = gaus(dy + 1.0, hardScan);
        col = a * wa + b * wb + c * wc;
    } else {
        float wa = gaus(dy - 1.0, -3.0);
        float wb = gaus(dy + 0.0, -3.0);
        float wc = gaus(dy + 1.0, -3.0);
        col = (a * wa + b * wb + c * wc) / (wa + wb + wc);
    }

    if (uMaskStrength > 0.0) {
        vec2 px = gl_FragCoord.xy;
        float m = fract(px.x / 3.0);
        vec3 mask = vec3(1.0 - uMaskStrength * 0.65);
        if (m < 0.333)      mask.r = 1.0 + uMaskStrength * 0.35;
        else if (m < 0.666) mask.g = 1.0 + uMaskStrength * 0.35;
        else                mask.b = 1.0 + uMaskStrength * 0.35;
        col *= mask;
    }

    if (uScanlineStrength > 0.001 && uScanlineNativeHeight > 1.0 && uScanlineNativeHeight < uSourceSize.y * 0.75) {
        float wave = 0.5 - 0.5 * cos(uv.y * uScanlineNativeHeight * 2.0 * PI);
        col *= mix(1.0 - uScanlineStrength, 1.0, wave);
    }

    if (uVignetteStrength > 0.0) {
        vec2 vc = uv * 2.0 - 1.0;
        col *= clamp(1.0 - dot(vc, vc) * uVignetteStrength, 0.0, 1.0);
    }

    fragColor = vec4(toSrgb(col * 1.12), 1.0);
}
)";

// Filter 8: CRT-Easymode
inline constexpr const char* kCrtEasymodeFS = R"(#version 300 es
precision highp float;

in vec2 vTexCoord;
out vec4 fragColor;

uniform sampler2D uSrcTex;
uniform vec2 uSourceSize;
uniform vec2 uSourceSizeInv;
uniform float uScanlineStrength;
uniform float uMaskStrength;
uniform float uSharpness;
uniform float uScanlineNativeHeight;
uniform float uCurvatureAmount;
uniform float uVignetteStrength;

const float PI = 3.14159265358979323846;

float lanczos(float x) {
    if (abs(x) < 0.0001) return 1.0;
    if (abs(x) >= 2.0) return 0.0;
    float p = PI * x;
    return (sin(p) / p) * (sin(p * 0.5) / (p * 0.5));
}

void main() {
    vec2 uv = vTexCoord;
    if (uCurvatureAmount > 0.001) {
        vec2 cc = uv * 2.0 - 1.0;
        cc *= 1.0 + uCurvatureAmount * dot(cc, cc);
        uv = cc * 0.5 + 0.5;
        if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
            fragColor = vec4(0.0, 0.0, 0.0, 1.0);
            return;
        }
    }

    vec2 pos = uv * uSourceSize;
    vec2 base = floor(pos - vec2(0.5)) + vec2(0.5);
    vec2 f = pos - base;

    float sharpBoost = mix(1.0, 1.8, uSharpness);
    vec3 row0 = vec3(0.0);
    vec3 row1 = vec3(0.0);
    float wSum = 0.0;

    for (int x = -1; x <= 2; x++) {
        float wx = lanczos((float(x) - f.x) * sharpBoost);
        vec3 s0 = pow(max(texture(uSrcTex, (base + vec2(float(x), 0.0)) * uSourceSizeInv).rgb, vec3(0.0)), vec3(2.2));
        vec3 s1 = pow(max(texture(uSrcTex, (base + vec2(float(x), 1.0)) * uSourceSizeInv).rgb, vec3(0.0)), vec3(2.2));
        row0 += s0 * wx;
        row1 += s1 * wx;
        wSum += wx;
    }
    row0 /= max(wSum, 0.0001);
    row1 /= max(wSum, 0.0001);

    float wy = smoothstep(0.0, 1.0, f.y);
    vec3 col = mix(row0, row1, wy);

    if (uScanlineStrength > 0.0) {
        float beam = abs(sin(uv.y * uScanlineNativeHeight * PI));
        float lum = dot(col, vec3(0.299, 0.587, 0.114));
        float scanMin = 1.0 - uScanlineStrength * mix(0.85, 0.45, lum);
        col *= mix(scanMin, 1.08, beam);
    }

    if (uMaskStrength > 0.0) {
        float mx = mod(floor(gl_FragCoord.x), 2.0);
        float my = mod(floor(gl_FragCoord.y), 2.0);
        float dotMask = (mx == 0.0) ? (1.0 + 0.15 * uMaskStrength) : (1.0 - 0.35 * uMaskStrength);
        float rowMask = (my == 0.0) ? 1.0 : (1.0 - 0.15 * uMaskStrength);
        col *= dotMask * rowMask;
    }

    col = pow(max(col, vec3(0.0)), vec3(1.0 / 2.2));
    if (uVignetteStrength > 0.001) {
        vec2 vc = uv * 2.0 - 1.0;
        col *= clamp(1.0 - dot(vc, vc) * uVignetteStrength, 0.0, 1.0);
    }
    fragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
)";

// Filter 9: LCD-Grid
inline constexpr const char* kLcdGridFS = R"(#version 300 es
precision highp float;

in vec2 vTexCoord;
out vec4 fragColor;

uniform sampler2D uSrcTex;
uniform vec2 uSourceSize;
uniform vec2 uSourceSizeInv;
uniform float uMaskStrength;
uniform float uScanlineStrength;
uniform float uScanlineNativeHeight;

const float PI = 3.14159265358979323846;

void main() {
    vec2 pos = vTexCoord * uSourceSize;
    vec2 f = fract(pos);
    vec2 tc = (floor(pos) + vec2(0.5)) * uSourceSizeInv;
    vec3 col = texture(uSrcTex, tc).rgb;

    float grid = clamp(uMaskStrength, 0.15, 1.0);
    float vx = smoothstep(0.0, 0.14, f.x) * (1.0 - smoothstep(0.86, 1.0, f.x));
    float vy = smoothstep(0.0, 0.16, f.y) * (1.0 - smoothstep(0.84, 1.0, f.y));
    float cell = mix(1.0, vx * vy, grid * 0.65);

    vec3 sub = vec3(1.0);
    if (f.x < 0.333)      sub = vec3(1.12, 0.92, 0.92);
    else if (f.x < 0.666) sub = vec3(0.92, 1.12, 0.92);
    else                  sub = vec3(0.92, 0.92, 1.12);

    col *= mix(vec3(1.0), sub, grid * 0.45) * cell;
    if (uScanlineStrength > 0.001) {
        float wave = 0.5 - 0.5 * cos(vTexCoord.y * uScanlineNativeHeight * 2.0 * PI);
        col *= mix(1.0 - uScanlineStrength, 1.0, wave);
    }
    fragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
)";

} // namespace PX68kShaders
