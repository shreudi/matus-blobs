#pragma once

#include <qcolor.h>
#include <qsgmaterial.h>
#include <qsgmaterialshader.h>

namespace matus::blobs {

// Max rects the shader evaluates; must match array sizes in blob.vert/blob.frag.
inline constexpr int k_maxRects = 16;

// Total std140 uniform buffer size in bytes (header 192 + 16 * 5 * 16).
inline constexpr int k_uniformBufferSize = 1472;

struct BlobRectData {
    float cx = 0.0f;
    float cy = 0.0f;
    float hw = 0.0f;
    float hh = 0.0f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float minEig = 1.0f;
    // Inverse of 2x2 deformation matrix, column-major for GLSL
    float invDeform[4] = { 1.0f, 0.0f, 0.0f, 1.0f };
    // Screen-space AABB half-extents of the deformed rect
    float screenHalfX = 0.0f;
    float screenHalfY = 0.0f;
    // Effective per-corner radii (tr, br, bl, tl), pre-computed on CPU
    float radius[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    // Bitmask of indices in m_cachedRects mutually excluded with this rect.
    quint32 excludeMask = 0;
};

class BlobMaterial : public QSGMaterial {
public:
    [[nodiscard]] QSGMaterialType* type() const override;
    [[nodiscard]] QSGMaterialShader* createShader(QSGRendererInterface::RenderMode mode) const override;
    int compare(const QSGMaterial* other) const override;

    float m_paddedX = 0.0f;
    float m_paddedY = 0.0f;
    float m_paddedW = 0.0f;
    float m_paddedH = 0.0f;
    float m_smoothFactor = 32.0f;
    int m_rectCount = 0;
    int m_myIndex = -2;
    QColor m_color{ 0x44, 0x88, 0xff };
    int m_hasInverted = 0;
    float m_invertedRadius = 0.0f;
    int m_shadowEnabled = 0;
    float m_shadowRadius = 0.0f;
    float m_invertedOuter[4] = {};
    float m_invertedInner[4] = {};
    QColor m_shadowColor{ Qt::transparent };
    float m_shadowOpacity = 0.0f;
    int m_ditherEnabled = 0;
    float m_ditherCellSize = 4.0f;
    BlobRectData m_rects[k_maxRects] = {};
};

class BlobMaterialShader : public QSGMaterialShader {
public:
    BlobMaterialShader();
    bool updateUniformData(RenderState& state, QSGMaterial* newMaterial, QSGMaterial* oldMaterial) override;
};

} // namespace matus::blobs
