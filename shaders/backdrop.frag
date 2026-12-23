#version 440
// Apple Music-style full-screen artwork backdrop (docs/design.md, "Full-screen player").
// Composes four softly rotating, counter-drifting layers of a small pre-blurred album cover
// using 4-tap cubic B-spline filtering so edges stay completely smooth at any display size.
// Blending happens in linear space with a gentle saturation lift and a soft luminance shoulder
// that keeps white text legible (WCAG 4.5:1) without a muddy flat black overlay.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 itemSize;
    vec2 texSize;
    // 0..2π over one cycle. Every motion uses whole multiples of it, so the loop has no seam.
    float phase;
};

layout(binding = 1) uniform sampler2D source;

vec2 mirrorUv(vec2 uv)
{
    return 1.0 - abs(mod(uv, 2.0) - 1.0);
}

vec4 bsplineWeights(float v)
{
    float v2 = v * v;
    float v3 = v2 * v;
    return vec4(
        (1.0 - 3.0 * v + 3.0 * v2 - v3) / 6.0,
        (4.0 - 6.0 * v2 + 3.0 * v3) / 6.0,
        (1.0 + 3.0 * v + 3.0 * v2 - 3.0 * v3) / 6.0,
        v3 / 6.0
    );
}

vec3 sampleSmooth(vec2 uv)
{
    vec2 inv = 1.0 / max(texSize, vec2(1.0));
    vec2 tc = uv * texSize - 0.5;
    vec2 f = fract(tc);
    tc -= f;

    vec4 wx = bsplineWeights(f.x);
    vec4 wy = bsplineWeights(f.y);

    vec2 g0 = vec2(wx.x + wx.y, wy.x + wy.y);
    vec2 g1 = vec2(wx.z + wx.w, wy.z + wy.w);
    vec2 h0 = vec2((wx.y / g0.x) - 0.5, (wy.y / g0.y) - 0.5);
    vec2 h1 = vec2((wx.w / g1.x) + 1.5, (wy.w / g1.y) + 1.5);

    vec2 u0 = mirrorUv((tc + h0) * inv);
    vec2 u1 = mirrorUv((tc + h1) * inv);

    vec3 s00 = texture(source, vec2(u0.x, u0.y)).rgb;
    vec3 s10 = texture(source, vec2(u1.x, u0.y)).rgb;
    vec3 s01 = texture(source, vec2(u0.x, u1.y)).rgb;
    vec3 s11 = texture(source, vec2(u1.x, u1.y)).rgb;

    vec3 srgb = mix(mix(s11, s01, g0.x), mix(s10, s00, g0.x), g0.y);
    return pow(max(srgb, vec3(0.0)), vec3(2.2));
}

mat2 rot2(float a)
{
    float s = sin(a);
    float c = cos(a);
    return mat2(c, -s, s, c);
}

void main()
{
    // Aspect-preserving square UV centered on the window so covers never stretch.
    float aspect = itemSize.x / max(itemSize.y, 1.0);
    vec2 p = qt_TexCoord0 - 0.5;
    vec2 coverP = aspect >= 1.0 ? vec2(p.x, p.y / aspect) : vec2(p.x * aspect, p.y);
    float t = phase;

    // Layer 1: full cover anchor, gently breathing and tilting so the palette matches the art.
    vec2 uv1 = 0.5 + rot2(0.18 * sin(t)) * (coverP * (0.88 + 0.05 * cos(t)));
    vec3 base = sampleSmooth(uv1);

    // Layer 2: warm/primary drifting bloom from upper-left quadrant.
    vec2 shift2 = vec2(0.14 * sin(t + 0.4), 0.12 * cos(t - 0.3));
    vec2 uv2 = 0.5 + rot2(t * 1.0 + 0.8) * ((coverP + shift2) * 0.72) - vec2(0.10, 0.08);
    vec3 layer2 = sampleSmooth(uv2);

    // Layer 3: counter-rotating bloom from lower-right quadrant.
    vec2 shift3 = vec2(-0.15 * cos(t + 1.1), 0.13 * sin(t + 0.6));
    vec2 uv3 = 0.5 + rot2(-t * 1.0 + 2.3) * ((coverP + shift3) * 0.68) + vec2(0.11, 0.09);
    vec3 layer3 = sampleSmooth(uv3);

    // Layer 4: softly warped folding ribbon for liquid silk motion across the middle.
    vec2 warp = vec2(0.06 * sin(coverP.y * 3.2 + t) + 0.03 * cos(coverP.x * 2.4 - 2.0 * t),
                     0.06 * cos(coverP.x * 3.0 - t + 0.5) + 0.03 * sin(coverP.y * 2.6 + 2.0 * t));
    vec2 uv4 = 0.5 + rot2(0.45 * sin(t - 0.9) + 3.14159) * ((coverP + warp) * 0.82);
    vec3 layer4 = sampleSmooth(uv4);

    // Soft spatial masks keep layers weaving together organically without muddying complementary hues.
    float w2 = smoothstep(0.88, 0.12, length(coverP - vec2(-0.22 + 0.14 * sin(t), -0.18 + 0.12 * cos(t))));
    float w3 = smoothstep(0.88, 0.12, length(coverP - vec2(0.24 - 0.14 * cos(t + 0.7), 0.20 + 0.12 * sin(t + 0.9))));
    float w4 = 0.20 + 0.12 * sin(t - coverP.x * 2.2 + coverP.y * 1.8);

    vec3 lin = base;
    lin = mix(lin, layer2, 0.44 * w2);
    lin = mix(lin, layer3, 0.42 * w3);
    lin = mix(lin, layer4, w4);

    // Lift saturation in linear space so overlapping hues stay luminous while monochrome stays neutral.
    float luma = dot(lin, vec3(0.2126, 0.7152, 0.0722));
    lin = max(mix(vec3(luma), lin, 1.42), vec3(0.0));

    // Soft per-pixel highlight shoulder caps bright white/yellow patches while keeping hue intact
    // and leaving dark covers deep and glowing: guarantees white text contrast >= 4.5:1 everywhere.
    const float maxLuma = 0.175;
    float compressedLuma = luma / (1.0 + luma / maxLuma);
    float gain = luma > 0.0001 ? compressedLuma / luma : 1.0;
    lin *= gain;

    // Gentle edge vignette adds depth behind the cover and lyrics.
    float vignette = mix(1.0, 0.78, smoothstep(0.32, 1.05, length(p * vec2(1.05, 1.15))));
    lin *= vignette;

    vec3 srgb = pow(clamp(lin, 0.0, 1.0), vec3(1.0 / 2.2));

    // Subtle dither prevents 8-bit banding across wide, smooth dark gradients.
    float noise = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
    srgb = clamp(srgb + (noise - 0.5) / 255.0, 0.0, 1.0);

    fragColor = vec4(srgb, 1.0) * qt_Opacity;
}
