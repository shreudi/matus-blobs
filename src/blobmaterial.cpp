#include "blobmaterial.hpp"

#include <cstring>

namespace matus::blobs {

using Qt::StringLiterals::operator""_s;

static_assert(sizeof(decltype(BlobRectData::excludeMask)) == sizeof(float),
    "BlobMaterial packs excludeMask into a float slot via memcpy");
static_assert(192 + k_maxRects * 80 == k_uniformBufferSize,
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

    // Shadow opacity + dither params + pad (offset 176..191)
    const float pad0 = 0.0f;
    std::memcpy(data + 176, &mat->m_shadowOpacity, 4);
    std::memcpy(data + 180, &mat->m_ditherEnabled, 4);
    std::memcpy(data + 184, &mat->m_ditherCellSize, 4);
    std::memcpy(data + 188, &pad0, 4);

    // Rect data (offset 192, each rect = 5 vec4s = 80 bytes)
    const int count = qMin(mat->m_rectCount, k_maxRects);
    for (int i = 0; i < count; ++i) {
        const auto& r = mat->m_rects[i];
        const int base = 192 + i * 80;
        float maskAsFloat = 0.0f;
        std::memcpy(&maskAsFloat, &r.excludeMask, sizeof(float));
        const float d0[4] = { r.cx, r.cy, r.hw, r.hh };
        const float d1[4] = { maskAsFloat, r.offsetX, r.offsetY, r.minEig };
        const float d3[4] = { r.screenHalfX, r.screenHalfY, 0.0f, 0.0f };
        std::memcpy(data + base, d0, 16);
        std::memcpy(data + base + 16, d1, 16);
        std::memcpy(data + base + 32, r.invDeform, 16);
        std::memcpy(data + base + 48, d3, 16);
        std::memcpy(data + base + 64, r.radius, 16);
    }

    return true;
}

} // namespace matus::blobs
