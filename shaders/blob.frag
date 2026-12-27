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
    int ditherEnabled;
    float ditherCellSize;
    float _pad0;
    vec4 rectData[80];
};

float sdRoundedBox(vec2 p, vec2 center, vec2 halfSize, float radius) {
    vec2 d = abs(p - center) - halfSize + vec2(radius);
    return length(max(d, vec2(0.0))) + min(max(d.x, d.y), 0.0) - radius;
}

float sdRoundedBox4(vec2 p, vec2 center, vec2 halfSize, vec4 r) {
    // r = (topRight, bottomRight, bottomLeft, topLeft)
    p -= center;
    r.xy = (p.x > 0.0) ? r.xy : r.wz;
    r.x  = (p.y > 0.0) ? r.y : r.x;
    vec2 q = abs(p) - halfSize + r.x;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r.x;
}

float sdBox(vec2 p, vec2 center, vec2 halfSize) {
    vec2 d = abs(p - center) - halfSize;
    return length(max(d, vec2(0.0))) + min(max(d.x, d.y), 0.0);
}

float smin(float a, float b, float k) {
    // Circular smooth min: true circular-arc fillet of radius k, tangent to both surfaces.
    // Deviates from min(a, b) only where BOTH a < k and b < k.
    return max(k, min(a, b)) - length(max(vec2(k) - vec2(a, b), vec2(0.0)));
}

float smaxSharpA(float a, float b, float k) {
    // Circular smax variant keeping a's boundary sharp at a = 0 (for outer frame edges).
    float sm = min(-k, max(a, b)) + length(max(vec2(a, b) + vec2(k), vec2(0.0)));
    float blend = (sm - max(a, b)) * smoothstep(0.0, k * 0.5, -a);
    return max(a, b) + blend;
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

float bayer2(vec2 a) {
    a = floor(a);
    return fract(a.x / 2.0 + a.y * a.y * 0.75);
}

float bayer8(vec2 a) {
    return bayer2(0.25 * a) * 0.0625 + bayer2(0.5 * a) * 0.25 + bayer2(a) + 0.5 / 64.0;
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
    vec2 pixel = vec2(paddedX, paddedY) + qt_TexCoord0 * vec2(paddedW, paddedH);
    float cell = max(ditherCellSize, 1.0);
    vec2 cellCoord = floor(pixel / cell);
    vec2 evalPixel = (ditherEnabled != 0) ? (cellCoord + 0.5) * cell : pixel;

    float k = max(smoothFactor, 0.0);
    float shadowMargin = (shadowEnabled != 0 && shadowRadius > 0.0 && shadowOpacity > 0.0 && shadowColor.a > 0.0)
        ? shadowRadius
        : 0.0;
    float ownerMargin = max(k, shadowMargin) + 2.0;
    float aabbPad = max(k * 1.5, k + shadowMargin) + 2.0;

    // Phase 1: per-rect SDF evaluation and single-owner arbitration.
    float dArr[16];
    int owner = -2;
    float minDist = 1e10;
    vec4 ownerKey = vec4(1e10);

    for (int i = 0; i < rectCount; i++) {
        vec4 rect = rectData[i * 5];         // cx, cy, hw, hh
        vec4 props = rectData[i * 5 + 1];    // excludeMask(int bits), offsetX, offsetY, minEig
        vec4 invDm = rectData[i * 5 + 2];    // inverse deform matrix (col-major)
        vec4 sh = rectData[i * 5 + 3];       // screenHalfX, screenHalfY, 0, 0
        vec4 radii = rectData[i * 5 + 4];    // effective per-corner radii (tr, br, bl, tl)

        vec2 center = rect.xy + props.yz;

        vec2 extent = sh.xy + vec2(aabbPad);
        if (abs(evalPixel.x - center.x) > extent.x || abs(evalPixel.y - center.y) > extent.y) {
            dArr[i] = 1e10;
            continue;
        }

        mat2 invDeform = mat2(invDm.xy, invDm.zw);
        vec2 transformedPixel = center + invDeform * (evalPixel - center);

        float d = sdRoundedBox4(transformedPixel, center, rect.zw, radii);
        d *= max(props.w, 0.01);

        // Scale SDF on the axis facing a nearby inverted border to narrow the blend zone.
        if (hasInverted != 0 && k > 0.0) {
            vec2 screenHalf = sh.xy;

            float distY0 = (center.y + screenHalf.y) - (invertedInner.y - invertedInner.w);
            float distY1 = (invertedInner.y + invertedInner.w) - (center.y - screenHalf.y);
            float distX0 = (center.x + screenHalf.x) - (invertedInner.x - invertedInner.z);
            float distX1 = (invertedInner.x + invertedInner.z) - (center.x - screenHalf.x);

            float yProx = 1.0 - min(
                smoothstep(0.0, k, distY0),
                smoothstep(0.0, k, distY1)
            );
            float xProx = 1.0 - min(
                smoothstep(0.0, k, distX0),
                smoothstep(0.0, k, distX1)
            );

            vec2 q = abs(evalPixel - center) - screenHalf;
            vec2 qp = max(q, vec2(0.0));
            float cornerLen = length(qp);

            float gradX = qp.x / max(cornerLen, 0.001);
            float gradY = qp.y / max(cornerLen, 0.001);

            float faceY = smoothstep(-4.0, 4.0, q.y - q.x);
            float faceX = 1.0 - faceY;

            float t = smoothstep(0.0, 2.0, cornerLen);
            float xWeight = mix(faceX, gradX, t);
            float yWeight = mix(faceY, gradY, t);

            float boost = 3.0;
            d *= 1.0 + (xProx * xWeight + yProx * yWeight) * boost;
        }

        dArr[i] = d;
        vec4 key = vec4(center, rect.zw);
        if (d < ownerMargin && isBetterOwner(d, key, minDist, ownerKey)) {
            minDist = d;
            owner = i;
            ownerKey = key;
        }
    }

    // Phase 2: hard-min baseline over all rects.
    float mergedSdf = 1e10;
    for (int i = 0; i < rectCount; i++) {
        mergedSdf = min(mergedSdf, dArr[i]);
    }

    // Phase 3: pairwise circular smin, skipping mutually excluded pairs.
    if (k > 0.0) {
        for (int i = 0; i < rectCount; i++) {
            if (dArr[i] >= 1e9)
                continue;
            int excludeMask = floatBitsToInt(rectData[i * 5 + 1].x);
            for (int j = i + 1; j < rectCount; j++) {
                if (dArr[j] >= 1e9)
                    continue;
                if ((excludeMask & (1 << j)) != 0)
                    continue;
                if (max(dArr[i], dArr[j]) >= k)
                    continue;
                mergedSdf = min(mergedSdf, smin(dArr[i], dArr[j], k));
            }
        }
    }

    if (hasInverted != 0) {
        float dOuter = sdBox(evalPixel, invertedOuter.xy, invertedOuter.zw) - 1.0;
        float dInner = sdRoundedBox(evalPixel, invertedInner.xy, invertedInner.zw, invertedRadius);

        float innerTop = invertedInner.y - invertedInner.w;
        float innerBot = invertedInner.y + invertedInner.w;
        float innerLeft = invertedInner.x - invertedInner.z;
        float innerRight = invertedInner.x + invertedInner.z;
        float outerTop = invertedOuter.y - invertedOuter.w;
        float outerBot = invertedOuter.y + invertedOuter.w;
        float outerLeft = invertedOuter.x - invertedOuter.z;
        float outerRight = invertedOuter.x + invertedOuter.z;

        float sinkValue = 0.0;
        float preOff = k * (2.0 - sqrt(2.0)) * 0.5;
        float latSpan = max(k * 2.0, 1.0);

        for (int i = 0; i < rectCount; i++) {
            vec4 rect = rectData[i * 5];
            vec4 sinkProps = rectData[i * 5 + 1];
            vec2 sinkSh = rectData[i * 5 + 3].xy;
            vec2 ctr = rect.xy + sinkProps.yz;

            float topPen = clamp(innerTop - (ctr.y + sinkSh.y) - preOff, 0.0, innerTop - outerTop);
            float botPen = clamp((ctr.y - sinkSh.y) - innerBot - preOff, 0.0, outerBot - innerBot);
            float leftPen = clamp(innerLeft - (ctr.x + sinkSh.x) - preOff, 0.0, innerLeft - outerLeft);
            float rightPen = clamp((ctr.x - sinkSh.x) - innerRight - preOff, 0.0, outerRight - innerRight);

            float hLat = max(abs(evalPixel.x - ctr.x) - sinkSh.x, 0.0);
            float vLat = max(abs(evalPixel.y - ctr.y) - sinkSh.y, 0.0);

            float topZone = k > 0.0 ? (1.0 - smoothstep(innerTop, innerTop + k, evalPixel.y)) : step(evalPixel.y, innerTop);
            float botZone = k > 0.0 ? smoothstep(innerBot - k, innerBot, evalPixel.y) : step(innerBot, evalPixel.y);
            float leftZone = k > 0.0 ? (1.0 - smoothstep(innerLeft, innerLeft + k, evalPixel.x)) : step(evalPixel.x, innerLeft);
            float rightZone = k > 0.0 ? smoothstep(innerRight - k, innerRight, evalPixel.x) : step(innerRight, evalPixel.x);

            float sink = max(
                max(topPen * smoothstep(latSpan, 0.0, hLat) * topZone,
                    botPen * smoothstep(latSpan, 0.0, hLat) * botZone),
                max(leftPen * smoothstep(latSpan, 0.0, vLat) * leftZone,
                    rightPen * smoothstep(latSpan, 0.0, vLat) * rightZone)
            );
            sinkValue = max(sinkValue, sink);
        }

        dInner -= sinkValue;

        float minThick = min(min(innerTop - outerTop, outerBot - innerBot),
                             min(innerLeft - outerLeft, outerRight - innerRight));
        float dFrame;
        if (k > 0.0) {
            float kFrame = clamp(min(k, minThick - 1.0), 1.0, k);
            dFrame = smaxSharpA(dOuter, -dInner, kFrame);
            mergedSdf = smin(mergedSdf, dFrame, k);
        } else {
            dFrame = max(dOuter, -dInner);
            mergedSdf = min(mergedSdf, dFrame);
        }

        // Inverted frame takes deterministic priority on exact ties across all quads.
        if (dFrame < ownerMargin && dFrame <= minDist) {
            owner = -1;
            minDist = dFrame;
        }
    }

    // Derivatives must run before any discard/divergent branch.
    float fw = max(fwidth(mergedSdf), 0.001);

    // Strict single-owner shading prevents double-blending across overlapping padded rects and shadows.
    if (owner != myIndex)
        discard;

    float coverage = 1.0 - smoothstep(-fw, fw, mergedSdf);
    float srcAlpha = coverage * color.a;

    float shAlpha = 0.0;
    if (shadowMargin > 0.0 && mergedSdf < shadowMargin && (mergedSdf > -fw || srcAlpha < 0.999)) {
        shAlpha = gaussianCdfShadow(mergedSdf, shadowMargin) * shadowOpacity * shadowColor.a;
    }

    if (ditherEnabled != 0) {
        // Quantize coverage/shadow tone through an 8x8 Bayer matrix onto a 3-step alpha/ink ramp from color.
        float tone = clamp(max(coverage, shAlpha), 0.0, 1.0);
        float scaled = tone * 3.0;
        float idx = floor(scaled);
        idx = min(idx + step(bayer8(cellCoord), scaled - idx), 3.0);
        float alpha = (idx / 3.0) * color.a;
        fragColor = vec4(color.rgb * alpha, alpha) * qt_Opacity;
        return;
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
