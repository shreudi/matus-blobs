#pragma once

#include <qcolor.h>
#include <qsgmaterial.h>
#include <qsgmaterialshader.h>

namespace matus::blobs {

// Max rects the shader evaluates; must match array sizes in blob.vert/blob.frag.
inline constexpr int k_maxRects = 16;

// Max jelly-slap dents on BlobInvertedRect; must match invertedDents array size in blob.vert/blob.frag.
inline constexpr int k_maxInvertedDents = 3;

// Stride in vec4s per rect inside rectData[].
inline constexpr int k_rectVec4Stride = 7;

// Header size in bytes before rectData[] (16 vec4s).
inline constexpr int k_uniformHeaderSize = 256;

// Total std140 uniform buffer size in bytes (header 256 + 16 * 7 * 16).
inline constexpr int k_uniformBufferSize = 2048;

struct BlobDentData {
    float cx = 0.0f;
    float cy = 0.0f;
    float radius = 0.0f;
    float depth = 0.0f;
};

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
    // Per-shape smoothing override (< 0 inherits group smoothing)
    float smoothing = -1.0f;
    // Effective per-corner radii (tr, br, bl, tl), pre-computed on CPU
    float radius[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    // Bitmask of indices in m_cachedRects mutually excluded with this rect (bits 0..15).
    quint32 excludeMask = 0;
    // When false, rect participates in fill/fillets but is excluded from shadow SDF.
    bool castShadow = true;
    // When true, rect does not smooth-union with BlobInvertedRect.
    bool excludeInverted = false;
    // Scene-space elliptical local body dent
    float dentCx = 0.0f;
    float dentCy = 0.0f;
    float dentRx = 0.0f;
    float dentRy = 0.0f;
    float dentDepth = 0.0f;
    // Actual scene-space padded QSGGeometryNode quad bounds (center + half-extents)
    float quadCx = 0.0f;
    float quadCy = 0.0f;
    float quadHw = 0.0f;
    float quadHh = 0.0f;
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
    float m_maxSmoothFactor = 32.0f;
    int m_rectCount = 0;
    int m_myIndex = -2;
    QColor m_color{ 0x44, 0x88, 0xff };
    int m_hasInverted = 0;
    float m_invertedRadius = 0.0f;
    float m_invertedOuterRadius = 0.0f;
    int m_dentCount = 0;
    float m_devicePixelRatio = 1.0f;
    BlobDentData m_invertedDents[k_maxInvertedDents] = {};
    int m_shadowEnabled = 0;
    float m_shadowRadius = 0.0f;
    float m_invertedOuter[4] = {};
    float m_invertedInner[4] = {};
    QColor m_shadowColor{ Qt::transparent };
    float m_shadowOpacity = 0.0f;
    BlobRectData m_rects[k_maxRects] = {};
};

class BlobMaterialShader : public QSGMaterialShader {
public:
    BlobMaterialShader();
    bool updateUniformData(RenderState& state, QSGMaterial* newMaterial, QSGMaterial* oldMaterial) override;
};

} // namespace matus::blobs
