#version 440
// Soft color blobs drifting organically over a base color (docs/design.md, "Generated covers").
// Drawn per pixel in one pass with gentle domain warping, so drifting costs no blur and no
// offscreen texture.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 itemSize;
    float radius;
    float dpr;
    // 0..2π over one cycle. Every motion uses whole multiples of it, so the loop has no seam.
    float phase;
    vec4 color1;
    vec4 color2;
    vec4 color3;
};

float blob(vec2 p, vec2 center, float size)
{
    vec2 d = p - center;
    return exp(-dot(d, d) / (size * size));
}

void main()
{
    float aspect = itemSize.x / max(itemSize.y, 1.0);
    vec2 p = vec2(qt_TexCoord0.x * aspect, qt_TexCoord0.y);
    float t = phase;

    // Gentle low-frequency swirl/warp so edges flow organically rather than sliding as rigid discs.
    vec2 center = vec2(0.5 * aspect, 0.5);
    vec2 rel = p - center;
    float angle = 0.28 * sin(t) + 0.14 * cos(2.0 * t + 0.9) + length(rel) * 0.45 * sin(t - 0.6);
    float s = sin(angle);
    float c = cos(angle);
    vec2 warped = center + mat2(c, -s, s, c) * rel;
    warped += vec2(0.055 * sin(warped.y * 3.1 + t) + 0.03 * cos(warped.x * 2.3 - 2.0 * t),
                   0.055 * cos(warped.x * 2.9 - t + 0.5) + 0.03 * sin(warped.y * 2.5 + 2.0 * t));

    vec2 c2 = vec2((0.18 + 0.24 * sin(t) + 0.07 * sin(2.0 * t + 0.4)) * aspect,
                   0.22 + 0.20 * cos(t - 0.3) + 0.06 * sin(2.0 * t));
    vec2 c3 = vec2((0.84 - 0.25 * sin(t + 1.3) + 0.06 * cos(2.0 * t)) * aspect,
                   0.82 - 0.19 * sin(t + 0.6) - 0.07 * cos(2.0 * t + 0.4));
    vec2 c4 = vec2((0.50 + 0.28 * cos(t + 2.1) + 0.05 * sin(2.0 * t)) * aspect,
                   0.52 + 0.24 * sin(t - 0.7) + 0.05 * cos(2.0 * t + 1.1));
    vec2 c5 = vec2((0.28 + 0.22 * cos(t - 1.2)) * aspect,
                   0.78 - 0.22 * cos(t + 0.8) + 0.06 * sin(2.0 * t + 1.5));

    // Slight breathing radius on each blob keeps the blend alive without pulsing abruptly.
    float b2 = blob(warped, c2, 0.56 + 0.07 * sin(t + 0.7));
    float b3 = blob(warped, c3, 0.62 + 0.08 * cos(t + 1.9));
    float b4 = blob(warped, c4, 0.46 + 0.06 * sin(2.0 * t - 0.4));
    float b5 = blob(warped, c5, 0.50 + 0.06 * cos(t - 1.1));

    vec3 color = color1.rgb;
    color = mix(color, color2.rgb, 0.88 * b2);
    color = mix(color, color3.rgb, 0.86 * b3);
    color = mix(color, mix(color2.rgb, color3.rgb, 0.48), 0.72 * b4);
    color = mix(color, mix(color1.rgb, color2.rgb, 0.65), 0.52 * b5);

    // Subtle richness lift so overlapping blends don't flatten into grey.
    float luma = dot(color, vec3(0.2126, 0.7152, 0.0722));
    color = clamp(mix(vec3(luma), color, 1.12), 0.0, 1.0);

    // A little noise keeps the soft gradients from banding.
    float noise = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
    color += (noise - 0.5) / 255.0;

    vec2 halfSize = itemSize * 0.5;
    vec2 q = abs(qt_TexCoord0 * itemSize - halfSize) - (halfSize - vec2(radius));
    float distance = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - radius;
    float coverage = clamp(0.5 - distance * dpr, 0.0, 1.0);

    fragColor = vec4(color, 1.0) * coverage * qt_Opacity;
}
