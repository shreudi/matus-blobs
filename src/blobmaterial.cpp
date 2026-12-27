#include "blobmaterial.hpp"

#include <cstring>

namespace matus::blobs {

using Qt::StringLiterals::operator""_s;

static_assert(sizeof(decltype(BlobRectData::excludeMask)) == sizeof(float),
    "BlobMaterial packs excludeMask into a float slot via memcpy");
static_assert(k_uniformHeaderSize + k_maxRects * k_rectVec4Stride * 16 == k_uniformBufferSize,
    "BlobMaterialShader uniform buffer layout mismatch");

QSGMaterialType* BlobMaterial::type() const {
    static QSGMaterialType s_type;
    return &s_type;
}

QSGMaterialShader* BlobMaterial::createShader(QSGRendererInterface::RenderMode mode) const {
    Q_UNUSED(mode);
    return new BlobMaterialShader;
}

int BlobMaterial::compare(const QSGMaterial* other) const {
    if (this < other)
        return -1;
    if (this > other)
        return 1;
    return 0;
}

BlobMaterialShader::BlobMaterialShader() {
    setShaderFileName(VertexStage, u":/shaders/blob.vert.qsb"_s);
    setShaderFileName(FragmentStage, u":/shaders/blob.frag.qsb"_s);
}

bool BlobMaterialShader::updateUniformData(RenderState& state, QSGMaterial* newMaterial, QSGMaterial* oldMaterial) {
    Q_UNUSED(oldMaterial);
    auto* mat = static_cast<BlobMaterial*>(newMaterial);
    QByteArray* buf = state.uniformData();
    Q_ASSERT(buf->size() >= k_uniformBufferSize);

    char* data = buf->data();

    if (state.isMatrixDirty()) {
        const QMatrix4x4 m = state.combinedMatrix();
        std::memcpy(data, m.constData(), 64);
    }
    if (state.isOpacityDirty()) {
        const float opacity = state.opacity();
        std::memcpy(data + 64, &opacity, 4);
    }

    // Padded rect (offset 68..83)
    std::memcpy(data + 68, &mat->m_paddedX, 4);
    std::memcpy(data + 72, &mat->m_paddedY, 4);
    std::memcpy(data + 76, &mat->m_paddedW, 4);
    std::memcpy(data + 80, &mat->m_paddedH, 4);

    // Core params (offset 84..95)
    std::memcpy(data + 84, &mat->m_smoothFactor, 4);
    std::memcpy(data + 88, &mat->m_rectCount, 4);
    std::memcpy(data + 92, &mat->m_myIndex, 4);

    // Color as vec4 (offset 96..111)
    const float color[4] = {
        mat->m_color.redF(),
        mat->m_color.greenF(),
        mat->m_color.blueF(),
        mat->m_color.alphaF(),
    };
    std::memcpy(data + 96, color, 16);

    // Inverted + shadow header (offset 112..127)
    std::memcpy(data + 112, &mat->m_hasInverted, 4);
    std::memcpy(data + 116, &mat->m_invertedRadius, 4);
    std::memcpy(data + 120, &mat->m_shadowEnabled, 4);
    std::memcpy(data + 124, &mat->m_shadowRadius, 4);

    // Inverted rects (offset 128..159)
    std::memcpy(data + 128, mat->m_invertedOuter, 16);
    std::memcpy(data + 144, mat->m_invertedInner, 16);

    // Shadow color (offset 160..175)
    const float shadowColor[4] = {
        mat->m_shadowColor.redF(),
        mat->m_shadowColor.greenF(),
        mat->m_shadowColor.blueF(),
        mat->m_shadowColor.alphaF(),
    };
    std::memcpy(data + 160, shadowColor, 16);

    // Shadow opacity + maxSmoothFactor + inverted outer clip radius + dent count (offset 176..191)
    std::memcpy(data + 176, &mat->m_shadowOpacity, 4);
    std::memcpy(data + 180, &mat->m_maxSmoothFactor, 4);
    std::memcpy(data + 184, &mat->m_invertedOuterRadius, 4);
    std::memcpy(data + 188, &mat->m_dentCount, 4);

    // Device pixel ratio + std140 padding (offset 192..207)
    const float stateDpr = state.devicePixelRatio();
    const float dpr = stateDpr > 0.0f ? stateDpr : mat->m_devicePixelRatio;
    const float dprPadding[3] = { 0.0f, 0.0f, 0.0f };
    std::memcpy(data + 192, &dpr, 4);
    std::memcpy(data + 196, dprPadding, 12);

    // Inverted jelly-slap dents (offset 208..255, 3 vec4s)
    for (int i = 0; i < k_maxInvertedDents; ++i) {
        const auto& d = mat->m_invertedDents[i];
        const float dentVec[4] = { d.cx, d.cy, d.radius, d.depth };
        std::memcpy(data + 208 + i * 16, dentVec, 16);
    }

    // Rect data (offset 256, each rect = 7 vec4s = 112 bytes)
    const int count = qMin(mat->m_rectCount, k_maxRects);
    for (int i = 0; i < count; ++i) {
        const auto& r = mat->m_rects[i];
        const int base = k_uniformHeaderSize + i * k_rectVec4Stride * 16;
        quint32 packedFlags = r.excludeMask & 0xFFFFu;
        if (r.castShadow)
            packedFlags |= (1u << 16);
        if (r.excludeInverted)
            packedFlags |= (1u << 17);
        // Bias exponent to 1.0f..1.03125f so FTZ/DAZ GPUs never flush subnormal flag bits to 0.
        const quint32 biasedFlags = 0x3F800000u | (packedFlags & 0x0003FFFFu);
        float flagsAsFloat = 0.0f;
        std::memcpy(&flagsAsFloat, &biasedFlags, sizeof(float));
        const float d0[4] = { r.cx, r.cy, r.hw, r.hh };
        const float d1[4] = { flagsAsFloat, r.offsetX, r.offsetY, r.minEig };
        const float d3[4] = { r.screenHalfX, r.screenHalfY, r.smoothing, r.dentDepth };
        const float d5[4] = { r.dentCx, r.dentCy, r.dentRx, r.dentRy };
        const float d6[4] = { r.quadCx, r.quadCy, r.quadHw, r.quadHh };
        std::memcpy(data + base, d0, 16);
        std::memcpy(data + base + 16, d1, 16);
        std::memcpy(data + base + 32, r.invDeform, 16);
        std::memcpy(data + base + 48, d3, 16);
        std::memcpy(data + base + 64, r.radius, 16);
        std::memcpy(data + base + 80, d5, 16);
        std::memcpy(data + base + 96, d6, 16);
    }

    return true;
}

} // namespace matus::blobs
