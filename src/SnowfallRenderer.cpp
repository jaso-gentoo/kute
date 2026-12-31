#include "SnowfallRenderer.h"

#include <QImage>
#include <QRandomGenerator>
#include <QQuickWindow>
#include <QRectF>
#include <QSGGeometry>
#include <QSGGeometryNode>
#include <QSGMaterial>
#include <QSGNode>
#include <QSGTexture>
#include <QSGTextureMaterial>
#include <QSGVertexColorMaterial>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace {

constexpr qreal Pi = 3.14159265358979323846;
constexpr qreal AverageFlakeSpeed = 42.5;

constexpr qreal MinFlakeRadius = 0.75;
constexpr qreal MaxFlakeRadius = 1.45;

constexpr int FlakeRadiusLevels = 32;
constexpr int FlakeAlphaLevels = 6;
constexpr int FlakeAtlasColumns = 16;
constexpr int FlakeTileSize = 34;
constexpr int FlakeAtlasRows =
    (FlakeRadiusLevels * FlakeAlphaLevels + FlakeAtlasColumns - 1)
    / FlakeAtlasColumns;

constexpr int FlakeAtlasWidth = FlakeAtlasColumns * FlakeTileSize;
constexpr int FlakeAtlasHeight = FlakeAtlasRows * FlakeTileSize;

constexpr int CurveSteps = 8;
constexpr qreal StrokeFeather = 0.45;
constexpr qreal SurfaceFeather = 0.85;

struct VertexColor {
    int r;
    int g;
    int b;
    int a;
};

struct RenderVertex {
    QPointF point;
    VertexColor color;
};

struct TexturedVertex {
    QPointF point;
    qreal u;
    qreal v;
};

class SnowGeometryNode final : public QSGGeometryNode
{
public:
    int allocatedVertices = 0;
};

class SnowFlakeGeometryNode final : public QSGGeometryNode
{
public:
    ~SnowFlakeGeometryNode() override
    {
        delete texture;
    }

    QSGTexture *texture = nullptr;
    qreal textureDpr = 0;
    int allocatedVertices = 0;
    bool textureDarkSnow = false;
};

class SnowRootNode final : public QSGNode
{
public:
    SnowGeometryNode *surface = nullptr;
    SnowFlakeGeometryNode *flakes = nullptr;
};

qreal randomBetween(qreal minimum, qreal maximum)
{
    return minimum
        + QRandomGenerator::global()->generateDouble() * (maximum - minimum);
}

bool sameValue(qreal a, qreal b)
{
    return qFuzzyCompare(a + 1.0, b + 1.0);
}

QVector<QPointF> buildQuadraticPath(const QVector<QPointF> &points)
{
    QVector<QPointF> result;

    if (points.isEmpty())
        return result;

    result.reserve(1 + (points.size() - 1) * (CurveSteps + 1));
    result.push_back(points.first());

    QPointF current = points.first();

    for (int i = 1; i < points.size(); ++i) {
        const QPointF control = points[i - 1];
        const QPointF end = (points[i - 1] + points[i]) * 0.5;

        for (int step = 1; step <= CurveSteps; ++step) {
            const qreal t =
                static_cast<qreal>(step) / CurveSteps;

            const qreal inverse = 1.0 - t;

            const QPointF point =
                current * (inverse * inverse)
                + control * (2.0 * inverse * t)
                + end * (t * t);

            result.push_back(point);
        }

        current = end;
    }

    if (result.isEmpty() || result.last() != points.last())
        result.push_back(points.last());

    return result;
}

QPointF transformClumpPoint(
    qreal clumpX,
    qreal clumpY,
    qreal fallY,
    const QPointF &point,
    qreal cosine,
    qreal sine)
{
    return QPointF(
        clumpX + point.x() * cosine - point.y() * sine,
        clumpY + fallY + point.x() * sine + point.y() * cosine
    );
}

VertexColor gradientColor(
    qreal y,
    qreal startY,
    qreal endY,
    qreal opacity,
    bool darkSnow)
{
    const qreal range = qMax<qreal>(0.001, endY - startY);
    const qreal position = qBound<qreal>(
        0.0,
        (y - startY) / range,
        1.0
    );

    qreal r;
    qreal g;
    qreal b;

    if (darkSnow) {
        if (position <= 0.55) {
            const qreal t = position / 0.55;

            r = 42.0 + (32.0 - 42.0) * t;
            g = 43.0 + (34.0 - 43.0) * t;
            b = 49.0 + (39.0 - 49.0) * t;
        } else {
            const qreal t = (position - 0.55) / 0.45;

            r = 32.0 + (21.0 - 32.0) * t;
            g = 34.0 + (22.0 - 34.0) * t;
            b = 39.0 + (27.0 - 39.0) * t;
        }
    } else if (position <= 0.55) {
        const qreal t = position / 0.55;

        r = 255.0 + (240.0 - 255.0) * t;
        g = 255.0 + (246.0 - 255.0) * t;
        b = 255.0 + (252.0 - 255.0) * t;
    } else {
        const qreal t = (position - 0.55) / 0.45;

        r = 240.0 + (213.0 - 240.0) * t;
        g = 246.0 + (227.0 - 246.0) * t;
        b = 252.0 + (240.0 - 252.0) * t;
    }

    return {
        qRound(r),
        qRound(g),
        qRound(b),
        qRound(qBound<qreal>(0.0, opacity, 1.0) * 255.0)
    };
}

VertexColor whiteColor(qreal opacity, bool darkSnow)
{
    const int channel = darkSnow ? 25 : 255;

    return {
        channel,
        darkSnow ? 26 : 255,
        darkSnow ? 31 : 255,
        qRound(qBound<qreal>(0.0, opacity, 1.0) * 255.0)
    };
}

VertexColor transparentColor()
{
    return {
        255,
        255,
        255,
        0
    };
}

void appendQuad(
    QVector<RenderVertex> &vertices,
    const QPointF &topLeft,
    const QPointF &topRight,
    const QPointF &bottomRight,
    const QPointF &bottomLeft,
    const VertexColor &topLeftColor,
    const VertexColor &topRightColor,
    const VertexColor &bottomRightColor,
    const VertexColor &bottomLeftColor)
{
    vertices.push_back({topLeft, topLeftColor});
    vertices.push_back({topRight, topRightColor});
    vertices.push_back({bottomRight, bottomRightColor});

    vertices.push_back({topLeft, topLeftColor});
    vertices.push_back({bottomRight, bottomRightColor});
    vertices.push_back({bottomLeft, bottomLeftColor});
}

void appendTriangle(
    QVector<RenderVertex> &vertices,
    const QPointF &a,
    const QPointF &b,
    const QPointF &c,
    const VertexColor &colorA,
    const VertexColor &colorB,
    const VertexColor &colorC)
{
    vertices.push_back({a, colorA});
    vertices.push_back({b, colorB});
    vertices.push_back({c, colorC});
}

void appendSoftCircle(
    QVector<RenderVertex> &vertices,
    const QPointF &center,
    qreal radius,
    qreal feather,
    const VertexColor &color)
{
    const VertexColor transparent = transparentColor();
    const QPointF centerPoint = center;

    for (int i = 0; i < 16; ++i) {
        const qreal angle1 =
            2.0 * Pi * static_cast<qreal>(i) / 16.0;

        const qreal angle2 =
            2.0 * Pi * static_cast<qreal>(i + 1) / 16.0;

        const QPointF direction1(
            std::cos(angle1),
            std::sin(angle1)
        );

        const QPointF direction2(
            std::cos(angle2),
            std::sin(angle2)
        );

        const QPointF inner1 = center + direction1 * radius;
        const QPointF inner2 = center + direction2 * radius;

        const QPointF outer1 = center + direction1 * (radius + feather);
        const QPointF outer2 = center + direction2 * (radius + feather);

        appendTriangle(
            vertices,
            centerPoint,
            inner1,
            inner2,
            color,
            color,
            color
        );

        appendQuad(
            vertices,
            inner1,
            inner2,
            outer2,
            outer1,
            color,
            color,
            transparent,
            transparent
        );
    }
}

void appendStrokePolyline(
    QVector<RenderVertex> &vertices,
    const QVector<QPointF> &points,
    qreal width,
    qreal opacity,
    qreal feather,
    bool closed,
    bool darkSnow)
{
    if (points.size() < 2)
        return;

    const qreal halfWidth = width * 0.5;
    const VertexColor solid = whiteColor(opacity, darkSnow);
    const VertexColor transparent = transparentColor();

    const int segmentCount = closed
        ? static_cast<int>(points.size())
        : static_cast<int>(points.size()) - 1;

    for (int i = 0; i < segmentCount; ++i) {
        const QPointF a = points[i];
        const QPointF b = points[(i + 1) % points.size()];

        const QPointF delta = b - a;
        const qreal length = std::sqrt(
            delta.x() * delta.x() + delta.y() * delta.y()
        );

        if (length <= 0.0001)
            continue;

        QPointF normal(
            -delta.y() / length,
            delta.x() / length
        );

        if (normal.y() > 0)
            normal = -normal;

        const QPointF innerA = a + normal * halfWidth;
        const QPointF innerB = b + normal * halfWidth;
        const QPointF lowerA = a - normal * halfWidth;
        const QPointF lowerB = b - normal * halfWidth;

        appendQuad(
            vertices,
            innerA,
            innerB,
            lowerB,
            lowerA,
            solid,
            solid,
            solid,
            solid
        );

        if (feather > 0) {
            const QPointF upperOuterA = a + normal * (halfWidth + feather);
            const QPointF upperOuterB = b + normal * (halfWidth + feather);

            appendQuad(
                vertices,
                upperOuterA,
                upperOuterB,
                innerB,
                innerA,
                transparent,
                transparent,
                solid,
                solid
            );

            const QPointF lowerOuterA = a - normal * (halfWidth + feather);
            const QPointF lowerOuterB = b - normal * (halfWidth + feather);

            appendQuad(
                vertices,
                lowerA,
                lowerB,
                lowerOuterB,
                lowerOuterA,
                solid,
                solid,
                transparent,
                transparent
            );
        }
    }

    if (!closed) {
        appendSoftCircle(
            vertices,
            points.first(),
            halfWidth,
            feather,
            solid
        );

        appendSoftCircle(
            vertices,
            points.last(),
            halfWidth,
            feather,
            solid
        );
    }
}

void appendUpperFeatherPolyline(
    QVector<RenderVertex> &vertices,
    const QVector<QPointF> &points,
    qreal feather,
    qreal opacity,
    bool darkSnow)
{
    if (points.size() < 2 || feather <= 0)
        return;

    const VertexColor solid = whiteColor(opacity, darkSnow);
    const VertexColor transparent = transparentColor();

    for (int i = 0; i + 1 < points.size(); ++i) {
        const QPointF a = points[i];
        const QPointF b = points[i + 1];

        const QPointF delta = b - a;
        const qreal length = std::sqrt(
            delta.x() * delta.x() + delta.y() * delta.y()
        );

        if (length <= 0.0001)
            continue;

        QPointF normal(
            delta.y() / length,
            -delta.x() / length
        );

        if (normal.y() > 0)
            normal = -normal;

        const QPointF outerA = a + normal * feather;
        const QPointF outerB = b + normal * feather;

        appendQuad(
            vertices,
            outerA,
            outerB,
            b,
            a,
            transparent,
            transparent,
            solid,
            solid
        );
    }
}

QImage createFlakeAtlas(qreal dpr, bool darkSnow)
{
    QImage image(
        FlakeAtlasWidth,
        FlakeAtlasHeight,
        QImage::Format_ARGB32_Premultiplied
    );

    image.fill(Qt::transparent);

    const qreal fringe = 0.5 / qMax<qreal>(1.0, dpr);
    const qreal outerRadius = 16.0;

    const int baseRed = darkSnow ? 22 : 245;
    const int baseGreen = darkSnow ? 23 : 250;
    const int baseBlue = darkSnow ? 28 : 255;

    for (int radiusIndex = 0; radiusIndex < FlakeRadiusLevels; ++radiusIndex) {
        const qreal t = static_cast<qreal>(radiusIndex)
            / static_cast<qreal>(FlakeRadiusLevels - 1);

        const qreal radius = MinFlakeRadius
            + t * (MaxFlakeRadius - MinFlakeRadius);

        const qreal coreRadius =
            outerRadius * radius / (radius + fringe);

        for (int alphaIndex = 0; alphaIndex < FlakeAlphaLevels; ++alphaIndex) {
            const int tileIndex =
                radiusIndex * FlakeAlphaLevels + alphaIndex;

            const int tileX =
                (tileIndex % FlakeAtlasColumns) * FlakeTileSize;

            const int tileY =
                (tileIndex / FlakeAtlasColumns) * FlakeTileSize;

            const qreal opacity = 0.4 + alphaIndex * 0.1;

            for (int y = 0; y < FlakeTileSize; ++y) {
                for (int x = 0; x < FlakeTileSize; ++x) {
                    const qreal dx = static_cast<qreal>(x) - 16.5;
                    const qreal dy = static_cast<qreal>(y) - 16.5;
                    const qreal distance = std::sqrt(dx * dx + dy * dy);

                    qreal coverage = 0;

                    if (distance <= coreRadius) {
                        coverage = 1.0;
                    } else if (distance < outerRadius) {
                        const qreal edge =
                            (distance - coreRadius)
                            / (outerRadius - coreRadius);

                        coverage = 1.0 - edge;
                    }

                    const int alpha = qBound(
                        0,
                        qRound(coverage * opacity * 255.0),
                        255
                    );

                    const int red = (baseRed * alpha + 127) / 255;
                    const int green = (baseGreen * alpha + 127) / 255;
                    const int blue = (baseBlue * alpha + 127) / 255;

                    image.setPixel(
                        tileX + x,
                        tileY + y,
                        qRgba(red, green, blue, alpha)
                    );
                }
            }
        }
    }

    return image;
}

void uploadSurfaceGeometry(
    QSGGeometry *geometry,
    SnowGeometryNode *node,
    const QVector<RenderVertex> &vertices)
{
    const int count = static_cast<int>(vertices.size());

#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    if (count > node->allocatedVertices) {
        node->allocatedVertices = qMax(
            256,
            qMax(count, node->allocatedVertices * 2)
        );

        geometry->allocate(node->allocatedVertices);
    }

    geometry->setVertexCount(count);
#else
    if (geometry->vertexCount() != count)
        geometry->allocate(count);
#endif

    auto *target = geometry->vertexDataAsColoredPoint2D();

    for (int i = 0; i < count; ++i) {
        const RenderVertex &vertex = vertices[i];
        const int alpha = qBound(0, vertex.color.a, 255);

        const auto premultiply = [alpha](int channel) -> quint8 {
            channel = qBound(0, channel, 255);
            return static_cast<quint8>((channel * alpha + 127) / 255);
        };

        target[i].set(
            static_cast<float>(vertex.point.x()),
            static_cast<float>(vertex.point.y()),
            premultiply(vertex.color.r),
            premultiply(vertex.color.g),
            premultiply(vertex.color.b),
            static_cast<quint8>(alpha)
        );
    }

    geometry->markVertexDataDirty();
    node->markDirty(QSGNode::DirtyGeometry);
}

void uploadFlakeGeometry(
    QSGGeometry *geometry,
    SnowFlakeGeometryNode *node,
    const QVector<TexturedVertex> &vertices)
{
    const int count = static_cast<int>(vertices.size());

#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    if (count > node->allocatedVertices) {
        node->allocatedVertices = qMax(
            256,
            qMax(count, node->allocatedVertices * 2)
        );

        geometry->allocate(node->allocatedVertices);
    }

    geometry->setVertexCount(count);
#else
    if (geometry->vertexCount() != count)
        geometry->allocate(count);
#endif

    auto *target = geometry->vertexDataAsTexturedPoint2D();

    for (int i = 0; i < count; ++i) {
        const TexturedVertex &vertex = vertices[i];

        target[i].set(
            static_cast<float>(vertex.point.x()),
            static_cast<float>(vertex.point.y()),
            static_cast<float>(vertex.u),
            static_cast<float>(vertex.v)
        );
    }

    geometry->markVertexDataDirty();
    node->markDirty(QSGNode::DirtyGeometry);
}

void appendTexturedQuad(
    QVector<TexturedVertex> &vertices,
    const QPointF &topLeft,
    const QPointF &topRight,
    const QPointF &bottomRight,
    const QPointF &bottomLeft,
    qreal u0,
    qreal v0,
    qreal u1,
    qreal v1)
{
    vertices.push_back({topLeft, u0, v0});
    vertices.push_back({topRight, u1, v0});
    vertices.push_back({bottomRight, u1, v1});

    vertices.push_back({topLeft, u0, v0});
    vertices.push_back({bottomRight, u1, v1});
    vertices.push_back({bottomLeft, u0, v1});
}

}

SnowfallRenderer::SnowfallRenderer(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
    setAcceptedMouseButtons(Qt::NoButton);

    m_timer.setTimerType(Qt::PreciseTimer);
    m_timer.setInterval(16);

    m_flakes.reserve(1024);
    m_clumps.reserve(16);
    m_depthProfile.fill(0.0, 2);

    connect(
        &m_timer,
        &QTimer::timeout,
        this,
        &SnowfallRenderer::advance
    );

    connect(
        this,
        &QQuickItem::visibleChanged,
        this,
        &SnowfallRenderer::updateTimerState
    );

    connect(
        this,
        &QQuickItem::windowChanged,
        this,
        [this](QQuickWindow *) {
            updateTimerState();
        }
    );

    connect(
        this,
        &QQuickItem::widthChanged,
        this,
        [this]() {
            QTimer::singleShot(0, this, [this]() {
                handleSizeChanged();
            });
        }
    );

    connect(
        this,
        &QQuickItem::heightChanged,
        this,
        [this]() {
            QTimer::singleShot(0, this, [this]() {
                handleSizeChanged();
            });
        }
    );
}

void SnowfallRenderer::componentComplete()
{
    QQuickItem::componentComplete();

    m_componentComplete = true;
    m_previousWidth = width();
    m_previousHeight = height();

    updateTimerState();
}

qreal SnowfallRenderer::barX() const
{
    return m_barX;
}

qreal SnowfallRenderer::barY() const
{
    return m_barY;
}

qreal SnowfallRenderer::barWidth() const
{
    return m_barWidth;
}

qreal SnowfallRenderer::barHeight() const
{
    return m_barHeight;
}

qreal SnowfallRenderer::barRadius() const
{
    return m_barRadius;
}

bool SnowfallRenderer::reduceFpsWhenUnfocused() const
{
    return m_reduceFpsWhenUnfocused;
}

bool SnowfallRenderer::windowActive() const
{
    return m_windowActive;
}

bool SnowfallRenderer::darkSnow() const
{
    return m_darkSnow;
}

void SnowfallRenderer::setBarX(qreal value)
{
    if (sameValue(m_barX, value))
        return;

    m_barX = value;
    emit barGeometryChanged();
    update();
}

void SnowfallRenderer::setBarY(qreal value)
{
    if (sameValue(m_barY, value))
        return;

    m_barY = value;
    emit barGeometryChanged();
    update();
}

void SnowfallRenderer::setBarWidth(qreal value)
{
    value = qMax<qreal>(0.0, value);

    if (sameValue(m_barWidth, value))
        return;

    m_barWidth = value;
    resizeProfile();

    emit barGeometryChanged();
    update();
}

void SnowfallRenderer::setBarHeight(qreal value)
{
    value = qMax<qreal>(0.0, value);

    if (sameValue(m_barHeight, value))
        return;

    m_barHeight = value;

    emit barGeometryChanged();
    update();
}

void SnowfallRenderer::setBarRadius(qreal value)
{
    value = qMax<qreal>(0.0, value);

    if (sameValue(m_barRadius, value))
        return;

    m_barRadius = value;

    emit barGeometryChanged();
    update();
}

void SnowfallRenderer::setReduceFpsWhenUnfocused(bool value)
{
    if (m_reduceFpsWhenUnfocused == value)
        return;

    m_reduceFpsWhenUnfocused = value;

    emit reduceFpsWhenUnfocusedChanged();
    updateTimerInterval();
}

void SnowfallRenderer::setWindowActive(bool value)
{
    if (m_windowActive == value)
        return;

    m_windowActive = value;

    emit windowActiveChanged();
    updateTimerInterval();
}

void SnowfallRenderer::setDarkSnow(bool value)
{
    if (m_darkSnow == value)
        return;

    m_darkSnow = value;

    emit darkSnowChanged();
    update();
}

void SnowfallRenderer::updateTimerInterval()
{
    const int interval = m_reduceFpsWhenUnfocused && !m_windowActive
        ? 33
        : 16;

    if (m_timer.interval() != interval)
        m_timer.setInterval(interval);
}

void SnowfallRenderer::updateTimerState()
{
    if (
        !m_componentComplete
        || !isVisible()
        || !window()
    ) {
        if (m_timer.isActive())
            m_timer.stop();

        m_frameClock.invalidate();
        return;
    }

    updateTimerInterval();

    if (!m_timer.isActive()) {
        m_frameClock.start();
        m_timer.start();
        update();
    }
}

void SnowfallRenderer::handleSizeChanged()
{
    const qreal newWidth = qMax<qreal>(0.0, width());
    const qreal newHeight = qMax<qreal>(0.0, height());

    const qreal oldWidth = m_previousWidth;
    const qreal oldHeight = m_previousHeight;

    m_previousWidth = newWidth;
    m_previousHeight = newHeight;

    if (
        !m_componentComplete
        || oldWidth <= 0
        || oldHeight <= 0
        || newWidth <= 0
        || newHeight <= 0
    )
        return;

    if (
        sameValue(oldWidth, newWidth)
        && sameValue(oldHeight, newHeight)
    )
        return;

    m_clumps.clear();

    if (m_barWidth > 0 && m_barHeight > 0) {
        const qreal margin = MaxFlakeRadius + 0.5;

        const QRectF barBounds(
            m_barX - margin,
            m_barY - margin,
            m_barWidth + margin * 2.0,
            m_barHeight + margin * 2.0
        );

        int write = 0;

        for (int i = 0; i < m_flakes.size(); ++i) {
            const Flake &particle = m_flakes[i];

            const QRectF particleBounds(
                particle.x - particle.radius,
                particle.y - particle.radius,
                particle.radius * 2.0,
                particle.radius * 2.0
            );

            if (particleBounds.intersects(barBounds))
                continue;

            if (write != i)
                m_flakes[write] = particle;

            ++write;
        }

        m_flakes.resize(write);
    }

    const qreal widthGrowth = qMax<qreal>(
        0.0,
        newWidth - oldWidth
    );

    const qreal heightGrowth = qMax<qreal>(
        0.0,
        newHeight - oldHeight
    );

    if (widthGrowth <= 0 && heightGrowth <= 0) {
        update();
        return;
    }

    const qreal widthArea = widthGrowth * newHeight;
    const qreal bottomWidth = qMin(oldWidth, newWidth);
    const qreal bottomArea = bottomWidth * heightGrowth;

    QVector<QRectF> sourceAreas;
    sourceAreas.reserve(2);

    if (widthArea > 0) {
        sourceAreas.push_back(
            QRectF(oldWidth, 0.0, widthGrowth, newHeight)
        );
    }

    if (bottomArea > 0) {
        sourceAreas.push_back(
            QRectF(0.0, oldHeight, bottomWidth, heightGrowth)
        );
    }

    QVector<QRectF> availableAreas;
    availableAreas.reserve(8);

    const bool hasBar = m_barWidth > 0 && m_barHeight > 0;
    const qreal margin = MaxFlakeRadius + 0.5;

    const QRectF excludedArea(
        m_barX - margin,
        m_barY - margin,
        m_barWidth + margin * 2.0,
        m_barHeight + margin * 2.0
    );

    const auto appendValidRect = [&availableAreas](
        qreal x,
        qreal y,
        qreal rectWidth,
        qreal rectHeight
    ) {
        if (rectWidth > 0.01 && rectHeight > 0.01)
            availableAreas.push_back(
                QRectF(x, y, rectWidth, rectHeight)
            );
    };

    for (const QRectF &area : sourceAreas) {
        if (area.isEmpty())
            continue;

        if (!hasBar) {
            availableAreas.push_back(area);
            continue;
        }

        const QRectF overlap = area.intersected(excludedArea);

        if (overlap.isEmpty()) {
            availableAreas.push_back(area);
            continue;
        }

        appendValidRect(
            area.left(),
            area.top(),
            area.width(),
            overlap.top() - area.top()
        );

        appendValidRect(
            area.left(),
            overlap.bottom(),
            area.width(),
            area.bottom() - overlap.bottom()
        );

        appendValidRect(
            area.left(),
            overlap.top(),
            overlap.left() - area.left(),
            overlap.height()
        );

        appendValidRect(
            overlap.right(),
            overlap.top(),
            area.right() - overlap.right(),
            overlap.height()
        );
    }

    qreal availableArea = 0;

    for (const QRectF &area : availableAreas)
        availableArea += area.width() * area.height();

    if (availableArea <= 0) {
        update();
        return;
    }

    const qreal expectedParticles =
        availableArea * spawnRate()
        / (newWidth * AverageFlakeSpeed);

    m_resizeSpawnAccumulator += expectedParticles;

    const int particleCount = static_cast<int>(
        std::floor(m_resizeSpawnAccumulator)
    );

    m_resizeSpawnAccumulator -= particleCount;

    if (particleCount <= 0) {
        update();
        return;
    }

    QVector<qreal> areaWeights;
    areaWeights.reserve(availableAreas.size());

    for (const QRectF &area : availableAreas)
        areaWeights.push_back(area.width() * area.height());

    for (int i = 0; i < particleCount; ++i) {
        qreal selection = randomBetween(0.0, availableArea);
        int selectedIndex = areaWeights.size() - 1;

        for (int j = 0; j < areaWeights.size(); ++j) {
            if (selection < areaWeights[j]) {
                selectedIndex = j;
                break;
            }

            selection -= areaWeights[j];
        }

        const QRectF &area = availableAreas[selectedIndex];

        spawnFlakeAt(
            randomBetween(area.left(), area.right()),
            randomBetween(area.top(), area.bottom()),
            true
        );
    }

    update();
}

void SnowfallRenderer::resizeProfile()
{
    const int count = qMax(
        2,
        static_cast<int>(std::ceil(m_barWidth / CellSize)) + 1
    );

    if (m_depthProfile.size() == count)
        return;

    QVector<qreal> next(count, 0.0);

    if (m_depthProfile.size() >= 2) {
        const int oldCount = static_cast<int>(m_depthProfile.size());

        for (int i = 0; i < count; ++i) {
            const qreal position =
                static_cast<qreal>(i)
                / static_cast<qreal>(count - 1)
                * static_cast<qreal>(oldCount - 1);

            const int index = static_cast<int>(std::floor(position));
            const qreal fraction = position - index;

            const qreal a = m_depthProfile[qMin(index, oldCount - 1)];
            const qreal b = m_depthProfile[qMin(index + 1, oldCount - 1)];

            next[i] = a + (b - a) * fraction;
        }
    }

    m_depthProfile = std::move(next);
}

void SnowfallRenderer::clearSnow()
{
    m_flakes.clear();
    m_clumps.clear();

    m_spawnAccumulator = 0;
    m_resizeSpawnAccumulator = 0;
    m_releaseCooldown = 0;

    const int count = qMax(
        2,
        static_cast<int>(std::ceil(m_barWidth / CellSize)) + 1
    );

    m_depthProfile.fill(0.0, count);

    if (m_timer.isActive())
        m_frameClock.start();
    else
        m_frameClock.invalidate();

    update();
}

qreal SnowfallRenderer::cornerOffset(qreal localX) const
{
    const qreal radius = qMin(
        m_barRadius,
        qMin(m_barWidth * 0.5, m_barHeight * 0.5)
    );

    if (radius <= 0)
        return 0;

    const qreal x = qBound<qreal>(0.0, localX, m_barWidth);

    if (x < radius) {
        const qreal distance = radius - x;

        return radius - std::sqrt(
            qMax<qreal>(
                0.0,
                radius * radius - distance * distance
            )
        );
    }

    if (x > m_barWidth - radius) {
        const qreal distance = x - (m_barWidth - radius);

        return radius - std::sqrt(
            qMax<qreal>(
                0.0,
                radius * radius - distance * distance
            )
        );
    }

    return 0;
}

qreal SnowfallRenderer::groundAt(qreal x) const
{
    return m_barY + cornerOffset(x - m_barX);
}

qreal SnowfallRenderer::profilePosition(qreal x) const
{
    if (m_depthProfile.size() < 2 || m_barWidth <= 0)
        return 0;

    const qreal localX = qBound<qreal>(
        0.0,
        x - m_barX,
        m_barWidth
    );

    return localX / m_barWidth
        * static_cast<qreal>(m_depthProfile.size() - 1);
}

qreal SnowfallRenderer::depthAt(qreal x) const
{
    if (m_depthProfile.size() < 2)
        return 0;

    const qreal position = profilePosition(x);
    const int index = static_cast<int>(std::floor(position));
    const qreal fraction = position - index;

    const int last = static_cast<int>(m_depthProfile.size()) - 1;

    const qreal a = m_depthProfile[qMin(index, last)];
    const qreal b = m_depthProfile[qMin(index + 1, last)];

    return a + (b - a) * fraction;
}

qreal SnowfallRenderer::surfaceAt(qreal x) const
{
    return groundAt(x) - depthAt(x);
}

qreal SnowfallRenderer::profileX(int index) const
{
    if (m_depthProfile.size() < 2)
        return m_barX;

    return m_barX
        + static_cast<qreal>(index)
        / static_cast<qreal>(m_depthProfile.size() - 1)
        * m_barWidth;
}

qreal SnowfallRenderer::spawnRate() const
{
    return qMin<qreal>(
        18.0,
        qMax<qreal>(12.0, m_barWidth / 65.0)
    );
}

void SnowfallRenderer::addSnow(qreal x, qreal amount)
{
    if (m_depthProfile.size() < 2 || m_barWidth <= 0)
        return;

    static constexpr qreal weights[11] = {
        0.10, 0.22, 0.38, 0.62, 0.86,
        1.0,
        0.86, 0.62, 0.38, 0.22, 0.10
    };

    const int center = static_cast<int>(
        std::round(profilePosition(x))
    );

    const int count = static_cast<int>(m_depthProfile.size());

    for (int offset = -5; offset <= 5; ++offset) {
        const int index = center + offset;

        if (index < 0 || index >= count)
            continue;

        m_depthProfile[index] = qMin(
            MaxDepth,
            m_depthProfile[index] + amount * weights[offset + 5]
        );
    }
}

int SnowfallRenderer::findReleaseCenter() const
{
    int bestCenter = -1;
    qreal bestScore = -1;
    int bestSupport = 0;

    const int supportRadius = 9;
    const qreal threshold = MaxDepth - 0.01;
    const int count = static_cast<int>(m_depthProfile.size());

    for (int i = 0; i < count; ++i) {
        if (m_depthProfile[i] < threshold)
            continue;

        qreal score = 0;
        int support = 0;

        const int start = qMax(0, i - supportRadius);
        const int end = qMin(count - 1, i + supportRadius);

        for (int j = start; j <= end; ++j) {
            score += m_depthProfile[j];

            if (m_depthProfile[j] >= MaxDepth * 0.24)
                ++support;
        }

        bool better = bestCenter < 0 || score > bestScore;

        if (
            !better
            && bestCenter >= 0
            && qAbs(score - bestScore) < 0.001
        ) {
            better = qAbs(i - (count - 1) * 0.5)
                < qAbs(bestCenter - (count - 1) * 0.5);
        }

        if (support >= 6 && better) {
            bestCenter = i;
            bestScore = score;
            bestSupport = support;
        }
    }

    return bestSupport >= 6 ? bestCenter : -1;
}

void SnowfallRenderer::releaseClump(int center)
{
    const int count = static_cast<int>(m_depthProfile.size());

    if (center < 0 || center >= count)
        return;

    const int radius = 9;
    const int start = qMax(0, center - radius);
    const int end = qMin(count - 1, center + radius);
    const int segmentCount = end - start + 1;

    if (segmentCount < 5)
        return;

    const qreal centerX = profileX(center);

    QVector<qreal> depths;
    QVector<qreal> xOffsets;
    QVector<qreal> topOffsets;
    QVector<qreal> bottomOffsets;

    depths.reserve(segmentCount);
    xOffsets.reserve(segmentCount);
    topOffsets.reserve(segmentCount);
    bottomOffsets.reserve(segmentCount);

    for (int i = start; i <= end; ++i) {
        const qreal previous = m_depthProfile[qMax(0, i - 1)];
        const qreal current = m_depthProfile[i];
        const qreal next = m_depthProfile[qMin(count - 1, i + 1)];

        depths.push_back(
            (previous + current * 2.0 + next) * 0.25
        );
    }

    qreal minTop = std::numeric_limits<qreal>::max();
    qreal maxBottom = std::numeric_limits<qreal>::lowest();
    qreal maxExtentX = 0;
    qreal maxExtentY = 0;

    for (int i = start; i <= end; ++i) {
        const int localIndex = i - start;
        const qreal x = profileX(i);
        const qreal baseOffset = groundAt(x) - m_barY;
        const qreal depth = depths[localIndex];

        const qreal distance = qAbs(i - center)
            / static_cast<qreal>(radius);

        const qreal envelope = std::pow(
            qMax<qreal>(
                0.0,
                std::cos(distance * Pi * 0.5)
            ),
            1.25
        );

        const qreal available = qMax<qreal>(0.0, depth - 3.2);
        const qreal removed = qMin(
            available,
            (MaxDepth - 3.2) * envelope
        );

        const qreal remaining = qMax<qreal>(0.0, depth - removed);

        const qreal top = baseOffset - depth;
        const qreal bottom = baseOffset - remaining;
        const qreal xOffset = x - centerX;

        m_depthProfile[i] = remaining;

        xOffsets.push_back(xOffset);
        topOffsets.push_back(top);
        bottomOffsets.push_back(bottom);

        minTop = qMin(minTop, top);
        maxBottom = qMax(maxBottom, bottom);
        maxExtentX = qMax(maxExtentX, qAbs(xOffset));
        maxExtentY = qMax(
            maxExtentY,
            qMax(qAbs(top), qAbs(bottom))
        );
    }

    Clump clump;

    clump.x = centerX;
    clump.y = m_barY;
    clump.xOffsets = std::move(xOffsets);
    clump.topOffsets = std::move(topOffsets);
    clump.bottomOffsets = std::move(bottomOffsets);
    clump.top = minTop;
    clump.bottom = maxBottom;
    clump.boundsRadius = std::sqrt(
        maxExtentX * maxExtentX + maxExtentY * maxExtentY
    );
    clump.rotation = 0;
    clump.rotationSpeed = randomBetween(-0.012, 0.012);
    clump.vx = randomBetween(-1.0, 1.0);
    clump.vy = 65;
    clump.fallY = 0;

    m_clumps.push_back(std::move(clump));
}

void SnowfallRenderer::spawnFlakeAt(qreal x, qreal y, bool fadeIn)
{
    Flake flake;

    flake.x = x;
    flake.y = y;
    flake.radius = randomBetween(MinFlakeRadius, MaxFlakeRadius);
    flake.alpha = 0.4 + QRandomGenerator::global()->bounded(6) * 0.1;
    flake.speed = randomBetween(34.0, 51.0);
    flake.drift = randomBetween(-1.7, 1.7);
    flake.sway = randomBetween(0.7, 2.2);
    flake.phase = randomBetween(0.0, Pi * 2.0);
    flake.age = fadeIn ? randomBetween(0.0, 8.0) : 0.0;
    flake.opacity = fadeIn ? 0.0 : 1.0;
    flake.fadeInDuration = fadeIn
        ? randomBetween(0.45, 0.9)
        : 0.0;

    m_flakes.push_back(flake);
}

void SnowfallRenderer::spawnFlake()
{
    spawnFlakeAt(
        randomBetween(0.0, width()),
        randomBetween(-26.0, -8.0),
        false
    );
}

void SnowfallRenderer::advance()
{
    if (
        !m_componentComplete
        || !isVisible()
        || !window()
    ) {
        updateTimerState();
        return;
    }

    qint64 elapsed = 16;

    if (m_frameClock.isValid()) {
        elapsed = m_frameClock.restart();
    } else {
        m_frameClock.start();
    }

    const qreal dt = qBound<qreal>(
        0.001,
        static_cast<qreal>(elapsed) / 1000.0,
        0.12
    );

    if (m_barWidth <= 0 || m_depthProfile.size() < 2)
        return;

    m_releaseCooldown = qMax<qreal>(
        0.0,
        m_releaseCooldown - dt
    );

    m_spawnAccumulator += dt * spawnRate();

    while (m_spawnAccumulator >= 1.0) {
        spawnFlake();
        m_spawnAccumulator -= 1.0;
    }

    int clumpWrite = 0;

    for (int i = 0; i < m_clumps.size(); ++i) {
        Clump &particle = m_clumps[i];

        particle.vy = qMin<qreal>(
            115.0,
            particle.vy + 20.0 * dt
        );

        particle.fallY += particle.vy * dt;
        particle.x += particle.vx * dt;
        particle.rotation += particle.rotationSpeed * dt;

        const bool passedBottom =
            particle.y + particle.fallY
            - particle.boundsRadius > height() + 2.0;

        const bool passedSide =
            particle.x + particle.boundsRadius < -4.0
            || particle.x - particle.boundsRadius > width() + 4.0;

        if (!passedBottom && !passedSide) {
            if (clumpWrite != i)
                m_clumps[clumpWrite] = std::move(particle);

            ++clumpWrite;
        }
    }

    m_clumps.resize(clumpWrite);

    int flakeWrite = 0;

    for (int i = 0; i < m_flakes.size(); ++i) {
        Flake &particle = m_flakes[i];

        particle.age += dt;

        if (particle.opacity < 1.0) {
            particle.opacity = qMin(
                1.0,
                particle.opacity + dt / particle.fadeInDuration
            );
        }

        particle.x += (
            particle.drift
            + std::sin(particle.age * 1.1 + particle.phase)
                * particle.sway
        ) * dt;

        particle.y += particle.speed * dt;

        if (
            particle.x >= m_barX
            && particle.x <= m_barX + m_barWidth
            && particle.y + particle.radius >= surfaceAt(particle.x)
        ) {
            addSnow(
                particle.x,
                0.62 + particle.radius * 0.055
            );

            continue;
        }

        if (
            particle.y < height() + 12.0
            && particle.x > -12.0
            && particle.x < width() + 12.0
        ) {
            if (flakeWrite != i)
                m_flakes[flakeWrite] = particle;

            ++flakeWrite;
        }
    }

    m_flakes.resize(flakeWrite);

    if (m_releaseCooldown <= 0) {
        const int center = findReleaseCenter();

        if (center >= 0) {
            releaseClump(center);
            m_releaseCooldown = 0.85;
        }
    }

    update();
}

QSGNode *SnowfallRenderer::updatePaintNode(
    QSGNode *oldNode,
    UpdatePaintNodeData *)
{
    auto *root = static_cast<SnowRootNode *>(oldNode);

    if (!root) {
        root = new SnowRootNode;

        auto *surfaceNode = new SnowGeometryNode;

        auto *surfaceGeometry = new QSGGeometry(
            QSGGeometry::defaultAttributes_ColoredPoint2D(),
            0
        );

        surfaceGeometry->setDrawingMode(QSGGeometry::DrawTriangles);
        surfaceGeometry->setVertexDataPattern(QSGGeometry::StreamPattern);

        surfaceNode->setGeometry(surfaceGeometry);
        surfaceNode->setFlag(QSGNode::OwnsGeometry);

        auto *surfaceMaterial = new QSGVertexColorMaterial;
        surfaceMaterial->setFlag(QSGMaterial::Blending, true);

        surfaceNode->setMaterial(surfaceMaterial);
        surfaceNode->setFlag(QSGNode::OwnsMaterial);

        root->surface = surfaceNode;
        root->appendChildNode(surfaceNode);
    }

    const qreal dpr = window()
        ? qMax<qreal>(1.0, window()->effectiveDevicePixelRatio())
        : 1.0;

    if (!root->flakes && window()) {
        QSGTexture *texture = window()->createTextureFromImage(
            createFlakeAtlas(dpr, m_darkSnow)
        );

        if (texture) {
            auto *flakeNode = new SnowFlakeGeometryNode;

            auto *flakeGeometry = new QSGGeometry(
                QSGGeometry::defaultAttributes_TexturedPoint2D(),
                0
            );

            flakeGeometry->setDrawingMode(QSGGeometry::DrawTriangles);
            flakeGeometry->setVertexDataPattern(QSGGeometry::StreamPattern);

            flakeNode->setGeometry(flakeGeometry);
            flakeNode->setFlag(QSGNode::OwnsGeometry);

            auto *flakeMaterial = new QSGTextureMaterial;
            flakeMaterial->setTexture(texture);
            flakeMaterial->setFiltering(QSGTexture::Linear);
            flakeMaterial->setMipmapFiltering(QSGTexture::None);
            flakeMaterial->setHorizontalWrapMode(QSGTexture::ClampToEdge);
            flakeMaterial->setVerticalWrapMode(QSGTexture::ClampToEdge);
            flakeMaterial->setFlag(QSGMaterial::Blending, true);

            flakeNode->setMaterial(flakeMaterial);
            flakeNode->setFlag(QSGNode::OwnsMaterial);

            flakeNode->texture = texture;
            flakeNode->textureDpr = dpr;
            flakeNode->textureDarkSnow = m_darkSnow;

            root->flakes = flakeNode;
            root->appendChildNode(flakeNode);
        }
    }

    if (
        root->flakes
        && (
            !qFuzzyCompare(root->flakes->textureDpr, dpr)
            || root->flakes->textureDarkSnow != m_darkSnow
        )
        && window()
    ) {
        QSGTexture *newTexture = window()->createTextureFromImage(
            createFlakeAtlas(dpr, m_darkSnow)
        );

        if (newTexture) {
            auto *material = static_cast<QSGTextureMaterial *>(
                root->flakes->material()
            );

            QSGTexture *oldTexture = root->flakes->texture;

            material->setTexture(newTexture);

            root->flakes->texture = newTexture;
            root->flakes->textureDpr = dpr;
            root->flakes->textureDarkSnow = m_darkSnow;

            delete oldTexture;
        }
    }

    QVector<RenderVertex> surfaceVertices;
    surfaceVertices.reserve(
        m_depthProfile.size() * CurveSteps * 30
        + m_clumps.size() * 2048
    );

    qreal totalDepth = 0;
    int coveredCount = 0;

    for (qreal depth : m_depthProfile) {
        if (depth > 0.015) {
            totalDepth += depth;
            ++coveredCount;
        }
    }

    const qreal surfaceAlpha = coveredCount > 0
        ? qBound<qreal>(
            0.025,
            (totalDepth / coveredCount) / 2.2,
            1.0
        )
        : 0.0;

    const qreal gradientStart = m_barY - MaxDepth;
    const qreal gradientEnd = m_barY + m_barRadius + 2.0;

    if (coveredCount > 0) {
        const int count = static_cast<int>(m_depthProfile.size());

        int index = 0;

        while (index < count) {
            while (index < count && m_depthProfile[index] <= 0.015)
                ++index;

            if (index >= count)
                break;

            const int start = qMax(0, index - 1);
            int end = index;

            while (end + 1 < count && m_depthProfile[end + 1] > 0.015)
                ++end;

            const int finish = qMin(count - 1, end + 1);

            QVector<QPointF> rawPoints;
            rawPoints.reserve(finish - start + 1);

            for (int i = start; i <= finish; ++i) {
                const qreal x = profileX(i);
                const qreal y = groundAt(x) - m_depthProfile[i];

                rawPoints.push_back(QPointF(x, y));
            }

            const QVector<QPointF> curve =
                buildQuadraticPath(rawPoints);

            for (int i = 0; i + 1 < curve.size(); ++i) {
                const QPointF topLeft = curve[i];
                const QPointF topRight = curve[i + 1];

                const QPointF bottomLeft(
                    topLeft.x(),
                    groundAt(topLeft.x())
                );

                const QPointF bottomRight(
                    topRight.x(),
                    groundAt(topRight.x())
                );

                appendQuad(
                    surfaceVertices,
                    topLeft,
                    topRight,
                    bottomRight,
                    bottomLeft,
                    gradientColor(
                        topLeft.y(),
                        gradientStart,
                        gradientEnd,
                        surfaceAlpha,
                        m_darkSnow
                    ),
                    gradientColor(
                        topRight.y(),
                        gradientStart,
                        gradientEnd,
                        surfaceAlpha,
                        m_darkSnow
                    ),
                    gradientColor(
                        bottomRight.y(),
                        gradientStart,
                        gradientEnd,
                        surfaceAlpha,
                        m_darkSnow
                    ),
                    gradientColor(
                        bottomLeft.y(),
                        gradientStart,
                        gradientEnd,
                        surfaceAlpha,
                        m_darkSnow
                    )
                );
            }

            appendUpperFeatherPolyline(
                surfaceVertices,
                curve,
                SurfaceFeather,
                surfaceAlpha * 0.92,
                m_darkSnow
            );

            index = finish + 1;
        }
    }

    for (const Clump &clump : m_clumps) {
        const int count = static_cast<int>(clump.xOffsets.size());

        if (count < 2)
            continue;

        QVector<QPointF> rawTop;
        QVector<QPointF> rawBottom;

        rawTop.reserve(count);
        rawBottom.reserve(count);

        for (int i = 0; i < count; ++i) {
            rawTop.push_back(QPointF(
                clump.xOffsets[i],
                clump.topOffsets[i]
            ));
        }

        for (int i = count - 1; i >= 0; --i) {
            rawBottom.push_back(QPointF(
                clump.xOffsets[i],
                clump.bottomOffsets[i]
            ));
        }

        const QVector<QPointF> topLocal =
            buildQuadraticPath(rawTop);

        QVector<QPointF> bottomLocal =
            buildQuadraticPath(rawBottom);

        std::reverse(
            bottomLocal.begin(),
            bottomLocal.end()
        );

        const int pointCount = qMin(
            static_cast<int>(topLocal.size()),
            static_cast<int>(bottomLocal.size())
        );

        if (pointCount < 2)
            continue;

        const qreal cosine = std::cos(clump.rotation);
        const qreal sine = std::sin(clump.rotation);

        QVector<QPointF> topScene;
        QVector<QPointF> bottomScene;

        topScene.reserve(pointCount);
        bottomScene.reserve(pointCount);

        for (int i = 0; i < pointCount; ++i) {
            topScene.push_back(
                transformClumpPoint(
                    clump.x,
                    clump.y,
                    clump.fallY,
                    topLocal[i],
                    cosine,
                    sine
                )
            );

            bottomScene.push_back(
                transformClumpPoint(
                    clump.x,
                    clump.y,
                    clump.fallY,
                    bottomLocal[i],
                    cosine,
                    sine
                )
            );
        }

        for (int i = 0; i + 1 < pointCount; ++i) {
            const QPointF topLeft = topScene[i];
            const QPointF topRight = topScene[i + 1];
            const QPointF bottomRight = bottomScene[i + 1];
            const QPointF bottomLeft = bottomScene[i];

            appendQuad(
                surfaceVertices,
                topLeft,
                topRight,
                bottomRight,
                bottomLeft,
                gradientColor(
                    topLocal[i].y(),
                    clump.top,
                    clump.bottom,
                    1.0,
                    m_darkSnow
                ),
                gradientColor(
                    topLocal[i + 1].y(),
                    clump.top,
                    clump.bottom,
                    1.0,
                    m_darkSnow
                ),
                gradientColor(
                    bottomLocal[i + 1].y(),
                    clump.top,
                    clump.bottom,
                    1.0,
                    m_darkSnow
                ),
                gradientColor(
                    bottomLocal[i].y(),
                    clump.top,
                    clump.bottom,
                    1.0,
                    m_darkSnow
                )
            );
        }

        QVector<QPointF> outline;
        outline.reserve(pointCount * 2);

        for (const QPointF &point : topScene)
            outline.push_back(point);

        for (int i = pointCount - 1; i >= 0; --i)
            outline.push_back(bottomScene[i]);

        appendStrokePolyline(
            surfaceVertices,
            outline,
            0.8,
            0.88,
            StrokeFeather,
            true,
            m_darkSnow
        );
    }

    uploadSurfaceGeometry(
        root->surface->geometry(),
        root->surface,
        surfaceVertices
    );

    if (root->flakes) {
        QVector<TexturedVertex> flakeVertices;
        flakeVertices.reserve(m_flakes.size() * 6);

        const qreal fringe =
            0.5 / qMax<qreal>(1.0, dpr);

        for (const Flake &flake : m_flakes) {
            const int radiusIndex = qBound(
                0,
                qRound(
                    (flake.radius - MinFlakeRadius)
                    / (MaxFlakeRadius - MinFlakeRadius)
                    * (FlakeRadiusLevels - 1)
                ),
                FlakeRadiusLevels - 1
            );

            const qreal radius =
                MinFlakeRadius
                + static_cast<qreal>(radiusIndex)
                / static_cast<qreal>(FlakeRadiusLevels - 1)
                * (MaxFlakeRadius - MinFlakeRadius);

            const int alphaIndex = qBound(
                0,
                qRound((flake.alpha - 0.4) * 10.0),
                FlakeAlphaLevels - 1
            );

            const int tileIndex =
                radiusIndex * FlakeAlphaLevels + alphaIndex;

            const int tileX =
                (tileIndex % FlakeAtlasColumns) * FlakeTileSize;

            const int tileY =
                (tileIndex / FlakeAtlasColumns) * FlakeTileSize;

            const qreal u0 =
                (tileX + 0.5) / static_cast<qreal>(FlakeAtlasWidth);

            const qreal v0 =
                (tileY + 0.5) / static_cast<qreal>(FlakeAtlasHeight);

            const qreal u1 =
                (tileX + FlakeTileSize - 0.5)
                / static_cast<qreal>(FlakeAtlasWidth);

            const qreal v1 =
                (tileY + FlakeTileSize - 0.5)
                / static_cast<qreal>(FlakeAtlasHeight);

            const qreal drawRadius = radius + fringe;

            const QPointF topLeft(
                flake.x - drawRadius,
                flake.y - drawRadius
            );

            const QPointF topRight(
                flake.x + drawRadius,
                flake.y - drawRadius
            );

            const QPointF bottomRight(
                flake.x + drawRadius,
                flake.y + drawRadius
            );

            const QPointF bottomLeft(
                flake.x - drawRadius,
                flake.y + drawRadius
            );

            appendTexturedQuad(
                flakeVertices,
                topLeft,
                topRight,
                bottomRight,
                bottomLeft,
                u0,
                v0,
                u1,
                v1
            );
        }

        uploadFlakeGeometry(
            root->flakes->geometry(),
            root->flakes,
            flakeVertices
        );
    }

    return root;
}