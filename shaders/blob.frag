#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float paddedX;
    float paddedY;
    float paddedW;
    float paddedH;
    float smoothFactor;
    int rectCount;
    int myIndex;
    vec4 color;
    int hasInverted;
    float invertedRadius;
    int shadowEnabled;
    float shadowRadius;
    vec4 invertedOuter;
    vec4 invertedInner;
    vec4 shadowColor;
    float shadowOpacity;
    float maxSmoothFactor;
    float invertedOuterRadius;
    int dentCount;
    float devicePixelRatio;
    float _pad0;
    float _pad1;
    float _pad2;
    vec4 invertedDents[3];
    vec4 rectData[112];
};

float sdRoundedBox(vec2 p, vec2 center, vec2 halfSize, float radius) {
    float r = min(radius, min(halfSize.x, halfSize.y));
    vec2 d = abs(p - center) - halfSize + vec2(r);
    return length(max(d, vec2(0.0))) + min(max(d.x, d.y), 0.0) - r;
}

float sdRoundedBox4(vec2 p, vec2 center, vec2 halfSize, vec4 r) {
    // r = (topRight, bottomRight, bottomLeft, topLeft)
    p -= center;
    r.xy = (p.x > 0.0) ? r.xy : r.wz;
    r.x  = (p.y > 0.0) ? r.y : r.x;
    float rClamped = min(r.x, min(halfSize.x, halfSize.y));
    vec2 q = abs(p) - halfSize + rClamped;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - rClamped;
}

float smin(float a, float b, float k) {
    if (k <= 0.001)
        return min(a, b);
    float h = clamp(0.5 + 0.5 * (b - a) / k, 0.0, 1.0);
    return mix(b, a, h) - k * h * (1.0 - h);
}

// Analytical Gaussian half-plane CDF: 0.5 * erfc(sDist / (sqrt(2) * sigma))
// via Abramowitz & Stegun 7.1.27 (matches MultiEffect Gaussian blur falloff).
float gaussianCdfShadow(float sDist, float shadowMargin) {
    float sigma = shadowMargin * 0.35;
    float sx = abs(sDist) / (1.41421356 * sigma);
    float sp = 1.0 + sx * (0.278393 + sx * (0.230389 + sx * (0.000972 + sx * 0.078108)));
    float sp2 = sp * sp;
    float halfErfc = 0.5 / (sp2 * sp2);
    float g = sDist < 0.0 ? (1.0 - halfErfc) : halfErfc;
    float fade = 1.0 - smoothstep(shadowMargin * 0.8, shadowMargin, max(sDist, 0.0));
    return g * fade;
}

// Deterministic world-space tie-break so overlapping quads always agree on a single owner.
bool isBetterOwner(float d, vec4 key, float minDist, vec4 ownerKey) {
    if (d < minDist)
        return true;
    if (d > minDist)
        return false;
    if (key.x != ownerKey.x)
        return key.x < ownerKey.x;
    if (key.y != ownerKey.y)
        return key.y < ownerKey.y;
    if (key.z != ownerKey.z)
        return key.z < ownerKey.z;
    return key.w < ownerKey.w;
}

void main() {
    vec2 rawPixel = vec2(paddedX, paddedY) + qt_TexCoord0 * vec2(paddedW, paddedH);
    float dpr = max(devicePixelRatio, 0.5);
    float pixelStep = max(
        length(vec2(dFdx(rawPixel.x), dFdy(rawPixel.x))),
        length(vec2(dFdx(rawPixel.y), dFdy(rawPixel.y)))
    );
    // Snap to physical pixel centers at 1:1 scale so overlapping quads evaluate bit-identical
    // coordinates for single-owner arbitration; stay continuous under scaling/rotation so
    // fwidth(mergedSdf) never collapses into quantized buckets.
    bool isUnscaled = abs(pixelStep * dpr - 1.0) < 0.02;
    vec2 pixel = isUnscaled ? ((floor(rawPixel * dpr) + 0.5) / dpr) : rawPixel;

    float k = max(smoothFactor, 0.0);
    float maxK = max(k, maxSmoothFactor);
    float shadowMargin = (shadowEnabled != 0 && shadowRadius > 0.0 && shadowOpacity > 0.0 && shadowColor.a > 0.0)
        ? shadowRadius
        : 0.0;
    float invOwnerMargin = maxK + shadowMargin + 4.0;

    // Phase 1: per-rect SDF evaluation and single-owner arbitration.
    float dArr[16];
    float kArr[16];
    int flagsArr[16];
    int owner = -2;
    float minDist = 1e10;
    vec4 ownerKey = vec4(1e10);

    for (int i = 0; i < rectCount; i++) {
        int base = i * 7;
        vec4 rect = rectData[base];          // cx, cy, hw, hh
        vec4 props = rectData[base + 1];     // biased packedFlags(int bits), offsetX, offsetY, minEig
        vec4 invDm = rectData[base + 2];     // inverse deform matrix (col-major)
        vec4 sh = rectData[base + 3];        // screenHalfX, screenHalfY, rectSmoothing, dentDepth
        vec4 radii = rectData[base + 4];     // effective per-corner radii (tr, br, bl, tl)
        vec4 dent = rectData[base + 5];      // dentCx, dentCy, dentRx, dentRy
        vec4 quad = rectData[base + 6];      // actual padded quad bounds (cx, cy, hw, hh)

        int flags = floatBitsToInt(props.x) & 0x3FFFF;
        float rectK = (sh.z >= 0.0) ? sh.z : k;
        float ownK = max(k, rectK);
        float outwardDent = (dent.z > 0.0 && dent.w > 0.0) ? max(0.0, -sh.w) : 0.0;
        float quadMargin = max(quad.z - sh.x, quad.w - sh.y);
        float aabbPad = max(max(ownK * 1.5, ownK + shadowMargin) + outwardDent + 4.0, quadMargin + 2.0);
        float ownOwnerMargin = ownK + shadowMargin + 4.0;

        vec2 center = rect.xy + props.yz;

        vec2 extent = sh.xy + vec2(aabbPad);
        if (abs(pixel.x - center.x) > extent.x || abs(pixel.y - center.y) > extent.y) {
            dArr[i] = 1e10;
            kArr[i] = rectK;
            flagsArr[i] = flags;
            continue;
        }

        mat2 invDeform = mat2(invDm.xy, invDm.zw);
        vec2 transformedPixel = center + invDeform * (pixel - center);

        float d = sdRoundedBox4(transformedPixel, center, rect.zw, radii);
        d *= max(props.w, 0.01);

        // Anchor-local elliptical body dent (applied in scene pixels).
        if (dent.z > 0.0 && dent.w > 0.0 && abs(sh.w) > 0.01) {
            vec2 normalized = (pixel - dent.xy) / dent.zw;
            float f = clamp(1.0 - length(normalized), 0.0, 1.0);
            d += sh.w * f * f * (3.0 - 2.0 * f);
        }

        dArr[i] = d;
        kArr[i] = rectK;
        flagsArr[i] = flags;

        // Only allow rect i to win owner strictly inside its own rasterized quad bounds.
        bool inOwnQuad = abs(pixel.x - quad.x) <= max(quad.z - 0.5, 0.0)
            && abs(pixel.y - quad.y) <= max(quad.w - 0.5, 0.0);
        vec4 key = vec4(center, rect.zw);
        if (inOwnQuad && d < ownOwnerMargin && isBetterOwner(d, key, minDist, ownerKey)) {
            minDist = d;
            owner = i;
            ownerKey = key;
        }
    }

    // Phase 2: evaluate inverted frame SDF (fill and shadow-suppressed variants).
    float dFrame = 1e10;
    float shadowFrameDist = 1e10;

    if (hasInverted != 0) {
        float dentOffset = 0.0;
        for (int i = 0; i < dentCount; ++i) {
            vec4 dent = invertedDents[i];
            if (dent.z <= 0.0 || abs(dent.w) <= 0.01)
                continue;
            float f = clamp(1.0 - length(pixel - dent.xy) / dent.z, 0.0, 1.0);
            dentOffset += dent.w * f * f * (3.0 - 2.0 * f);
        }

        dFrame = -sdRoundedBox(pixel, invertedInner.xy, invertedInner.zw, invertedRadius) + dentOffset;
        shadowFrameDist = dFrame;

        if (shadowMargin > 0.0) {
            float innerTop = invertedInner.y - invertedInner.w;
            float innerBot = invertedInner.y + invertedInner.w;
            float innerLeft = invertedInner.x - invertedInner.z;
            float innerRight = invertedInner.x + invertedInner.z;
            float outerTop = invertedOuter.y - invertedOuter.w;
            float outerBot = invertedOuter.y + invertedOuter.w;
            float outerLeft = invertedOuter.x - invertedOuter.z;
            float outerRight = invertedOuter.x + invertedOuter.z;

            if (innerLeft < outerLeft || innerTop < outerTop || innerRight > outerRight || innerBot > outerBot) {
                float suppressMargin = max(shadowMargin, maxK) + 2.0;
                float sLoX = innerLeft < outerLeft ? (outerLeft - suppressMargin) : innerLeft;
                float sLoY = innerTop < outerTop ? (outerTop - suppressMargin) : innerTop;
                float sHiX = innerRight > outerRight ? (outerRight + suppressMargin) : innerRight;
                float sHiY = innerBot > outerBot ? (outerBot + suppressMargin) : innerBot;
                vec2 sCentre = vec2(sLoX + sHiX, sLoY + sHiY) * 0.5;
                vec2 sHalf = max(vec2(sHiX - sLoX, sHiY - sLoY) * 0.5, vec2(0.0));
                shadowFrameDist = -sdRoundedBox(pixel, sCentre, sHalf, invertedRadius) + dentOffset;
            }
        }
    }

    // Phase 3: merge fill and shadow SDFs with per-shape smoothing, exclusions, and castShadow flags.
    float mergedSdf = hasInverted != 0 ? dFrame : 1e10;
    float shadowSdf = (hasInverted != 0 && shadowMargin > 0.0) ? shadowFrameDist : 1e10;

    for (int i = 0; i < rectCount; i++) {
        if (dArr[i] >= 1e9)
            continue;
        float di = dArr[i];
        float ki = kArr[i];
        int flagsI = flagsArr[i];
        bool castI = (flagsI & (1 << 16)) != 0;
        bool exclInvI = (flagsI & (1 << 17)) != 0;

        mergedSdf = min(mergedSdf, di);
        if (shadowMargin > 0.0 && castI)
            shadowSdf = min(shadowSdf, di);

        if (hasInverted != 0 && !exclInvI && ki > 0.001) {
            if (abs(di - dFrame) < ki)
                mergedSdf = min(mergedSdf, smin(di, dFrame, ki));
            if (shadowMargin > 0.0 && castI && abs(di - shadowFrameDist) < ki)
                shadowSdf = min(shadowSdf, smin(di, shadowFrameDist, ki));
        }

        for (int j = i + 1; j < rectCount; j++) {
            if (dArr[j] >= 1e9)
                continue;
            if ((flagsI & (1 << j)) != 0)
                continue;
            float kj = min(ki, kArr[j]);
            if (kj <= 0.001)
                continue;
            float dj = dArr[j];
            if (abs(di - dj) >= kj)
                continue;
            float sm = smin(di, dj, kj);
            mergedSdf = min(mergedSdf, sm);
            if (shadowMargin > 0.0 && castI && (flagsArr[j] & (1 << 16)) != 0)
                shadowSdf = min(shadowSdf, sm);
        }
    }

    if (hasInverted != 0) {
        // Inverted frame takes deterministic priority on exact ties across all quads.
        if (dFrame < invOwnerMargin && dFrame <= minDist) {
            owner = -1;
            minDist = dFrame;
        }
        if (invertedOuterRadius > 0.0) {
            float outerClip = sdRoundedBox(pixel, invertedOuter.xy, invertedOuter.zw, invertedOuterRadius);
            mergedSdf = max(mergedSdf, outerClip);
            if (shadowMargin > 0.0)
                shadowSdf = max(shadowSdf, outerClip);
        }
    }

    // Derivatives must run before any discard/divergent branch.
    // Clamp to the local pixel step so aabbPad early-skip discontinuities (1e10) can never
    // inflate fwidth into a 1px phantom outline far from the actual zero-level contour.
    float fw = clamp(fwidth(mergedSdf), 0.001, max(2.0 * pixelStep, 0.5));

    // Strict single-owner shading prevents double-blending across overlapping padded rects and shadows.
    if (owner != myIndex)
        discard;

    float coverage = 1.0 - smoothstep(-fw, fw, mergedSdf);
    float srcAlpha = coverage * color.a;

    float shAlpha = 0.0;
    if (shadowMargin > 0.0 && shadowSdf < shadowMargin && (shadowSdf > -fw || srcAlpha < 0.999)) {
        shAlpha = gaussianCdfShadow(shadowSdf, shadowMargin) * shadowOpacity * shadowColor.a;
    }

    vec3 outRgb = color.rgb * srcAlpha;
    float outAlpha = srcAlpha;
    if (shAlpha > 0.0) {
        vec3 shRgb = shadowColor.rgb * shAlpha;
        outRgb += shRgb * (1.0 - srcAlpha);
        outAlpha += shAlpha * (1.0 - srcAlpha);
    }

    fragColor = vec4(outRgb, outAlpha) * qt_Opacity;
}
