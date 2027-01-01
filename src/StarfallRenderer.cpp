#include "StarfallRenderer.h"

#include <QRandomGenerator>
#include <QSGGeometry>
#include <QSGGeometryNode>
#include <QSGNode>
#include <QSGVertexColorMaterial>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

constexpr qreal Pi = 3.14159265358979323846;
constexpr qreal StarAreaPerStar = 14000.0;
constexpr int MinimumStarCount = 24;
constexpr int MaximumStarCount = 180;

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

class StarfallGeometryNode final : public QSGGeometryNode
{
public:
    int allocatedVertices = 0;
};

class StarfallRootNode final : public QSGNode
{
public:
    StarfallGeometryNode *geometry = nullptr;
};

qreal randomBetween(qreal minimum, qreal maximum)
{
    return minimum
        + QRandomGenerator::global()->generateDouble() * (maximum - minimum);
}

VertexColor whiteColor(int alpha)
{
    return {
        255,
        255,
        255,
        qBound(0, alpha, 255)
    };
}

VertexColor effectColor(int alpha, bool dark)
{
    return {
        dark ? 25 : 255,
        dark ? 26 : 255,
        dark ? 31 : 255,
        qBound(0, alpha, 255)
    };
}

VertexColor withAlpha(const VertexColor &source, qreal alpha)
{
    return {
        source.r,
        source.g,
        source.b,
        qBound(0, qRound(source.a * alpha), 255)
    };
}

VertexColor transparentWhite()
{
    return {255, 255, 255, 0};
}

void appendTriangle(
    QVector<RenderVertex> &vertices,
    const QPointF &a,
    const QPointF &b,
    const QPointF &c,
    const VertexColor &colorA,
    const VertexColor &colorB,
    const VertexColor &colorC
)
{
    vertices.push_back({a, colorA});
    vertices.push_back({b, colorB});
    vertices.push_back({c, colorC});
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
    const VertexColor &bottomLeftColor
)
{
    vertices.push_back({topLeft, topLeftColor});
    vertices.push_back({topRight, topRightColor});
    vertices.push_back({bottomRight, bottomRightColor});

    vertices.push_back({topLeft, topLeftColor});
    vertices.push_back({bottomRight, bottomRightColor});
    vertices.push_back({bottomLeft, bottomLeftColor});
}

void appendGlowCircle(
    QVector<RenderVertex> &vertices,
    const QPointF &center,
    qreal radius,
    const VertexColor &baseColor,
    int segments = 24
)
{
    if (radius <= 0)
        return;

    const VertexColor centerColor = withAlpha(baseColor, 0.48);
    const VertexColor edgeColor = transparentWhite();

    for (int i = 0; i < segments; ++i) {
        const qreal angle1 = 2.0 * Pi * i / segments;
        const qreal angle2 = 2.0 * Pi * (i + 1) / segments;

        const QPointF point1(
            center.x() + std::cos(angle1) * radius,
            center.y() + std::sin(angle1) * radius
        );

        const QPointF point2(
            center.x() + std::cos(angle2) * radius,
            center.y() + std::sin(angle2) * radius
        );

        appendTriangle(
            vertices,
            center,
            point1,
            point2,
            centerColor,
            edgeColor,
            edgeColor
        );
    }
}

void appendStarShape(
    QVector<RenderVertex> &vertices,
    const QPointF &center,
    qreal size,
    qreal rotation,
    bool fivePoint,
    const VertexColor &baseColor
)
{
    const int points = fivePoint ? 5 : 4;
    const int vertexCount = points * 2;
    const qreal innerRatio = fivePoint ? 0.43 : 0.24;

    QVector<QPointF> outline;
    outline.reserve(vertexCount);

    for (int i = 0; i < vertexCount; ++i) {
        const qreal angle = rotation - Pi * 0.5 + Pi * i / points;
        const qreal radius = i % 2 == 0
            ? size
            : size * innerRatio;

        outline.push_back(QPointF(
            center.x() + std::cos(angle) * radius,
            center.y() + std::sin(angle) * radius
        ));
    }

    const VertexColor centerColor = withAlpha(baseColor, 1.0);
    const VertexColor edgeColor = withAlpha(baseColor, 0.92);

    for (int i = 0; i < vertexCount; ++i) {
        appendTriangle(
            vertices,
            center,
            outline[i],
            outline[(i + 1) % vertexCount],
            centerColor,
            edgeColor,
            edgeColor
        );
    }
}

void appendRing(
    QVector<RenderVertex> &vertices,
    const QPointF &center,
    qreal radius,
    qreal width,
    const VertexColor &baseColor,
    int segments = 20
)
{
    if (radius <= 0 || width <= 0)
        return;

    const qreal outerRadius = radius + width * 0.5;
    const qreal innerRadius = qMax<qreal>(0.0, radius - width * 0.5);

    for (int i = 0; i < segments; ++i) {
        const qreal angle1 = 2.0 * Pi * i / segments;
        const qreal angle2 = 2.0 * Pi * (i + 1) / segments;

        const QPointF outer1(
            center.x() + std::cos(angle1) * outerRadius,
            center.y() + std::sin(angle1) * outerRadius
        );

        const QPointF outer2(
            center.x() + std::cos(angle2) * outerRadius,
            center.y() + std::sin(angle2) * outerRadius
        );

        const QPointF inner1(
            center.x() + std::cos(angle1) * innerRadius,
            center.y() + std::sin(angle1) * innerRadius
        );

        const QPointF inner2(
            center.x() + std::cos(angle2) * innerRadius,
            center.y() + std::sin(angle2) * innerRadius
        );

        appendQuad(
            vertices,
            outer1,
            outer2,
            inner2,
            inner1,
            baseColor,
            baseColor,
            baseColor,
            baseColor
        );
    }
}

void appendSegment(
    QVector<RenderVertex> &vertices,
    const QPointF &start,
    const QPointF &end,
    qreal width,
    const VertexColor &startColor,
    const VertexColor &endColor
)
{
    const QPointF delta = end - start;
    const qreal length = std::sqrt(
        delta.x() * delta.x() + delta.y() * delta.y()
    );

    if (length <= 0.001 || width <= 0)
        return;

    const QPointF normal(
        -delta.y() / length * width * 0.5,
        delta.x() / length * width * 0.5
    );

    appendQuad(
        vertices,
        start + normal,
        end + normal,
        end - normal,
        start - normal,
        startColor,
        endColor,
        endColor,
        startColor
    );
}

void uploadGeometry(
    StarfallGeometryNode *node,
    const QVector<RenderVertex> &vertices
)
{
    QSGGeometry *geometry = node->geometry();
    const int count = vertices.size();

    if (count > node->allocatedVertices) {
        node->allocatedVertices = qMax(
            256,
            qMax(count, node->allocatedVertices * 2)
        );

        geometry->allocate(node->allocatedVertices);
    }

    geometry->setVertexCount(count);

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

}

StarfallRenderer::StarfallRenderer(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
    setAcceptedMouseButtons(Qt::NoButton);

    m_timer.setTimerType(Qt::PreciseTimer);
    m_timer.setInterval(16);

    m_populationTimer.setSingleShot(true);
    m_populationTimer.setInterval(70);

    m_stars.reserve(MaximumStarCount);
    m_sparks.reserve(256);
    m_flashes.reserve(32);

    connect(
        &m_timer,
        &QTimer::timeout,
        this,
        &StarfallRenderer::advance
    );

    connect(
        &m_populationTimer,
        &QTimer::timeout,
        this,
        &StarfallRenderer::adjustPopulation
    );

    connect(
        this,
        &QQuickItem::visibleChanged,
        this,
        &StarfallRenderer::updateTimerState
    );

    connect(
        this,
        &QQuickItem::widthChanged,
        this,
        &StarfallRenderer::handleSizeChanged
    );

    connect(
        this,
        &QQuickItem::heightChanged,
        this,
        &StarfallRenderer::handleSizeChanged
    );

    connect(
        this,
        &QQuickItem::windowChanged,
        this,
        [this](QQuickWindow *) {
            updateTimerState();
        }
    );
}

void StarfallRenderer::componentComplete()
{
    QQuickItem::componentComplete();

    m_componentComplete = true;

    handleSizeChanged();
    updateTimerState();
}

qreal StarfallRenderer::barX() const
{
    return m_barX;
}

qreal StarfallRenderer::barY() const
{
    return m_barY;
}

qreal StarfallRenderer::barWidth() const
{
    return m_barWidth;
}

qreal StarfallRenderer::barHeight() const
{
    return m_barHeight;
}

qreal StarfallRenderer::barRadius() const
{
    return m_barRadius;
}

qreal StarfallRenderer::angle() const
{
    return m_angle;
}

bool StarfallRenderer::breakOnBar() const
{
    return m_breakOnBar;
}

bool StarfallRenderer::darkStars() const
{
    return m_darkStars;
}

void StarfallRenderer::setBarX(qreal value)
{
    if (qFuzzyCompare(m_barX + 1.0, value + 1.0))
        return;

    m_barX = value;
    emit barGeometryChanged();
    update();
}

void StarfallRenderer::setBarY(qreal value)
{
    if (qFuzzyCompare(m_barY + 1.0, value + 1.0))
        return;

    m_barY = value;
    emit barGeometryChanged();
    update();

    if (m_componentComplete)
        handleSizeChanged();
}

void StarfallRenderer::setBarWidth(qreal value)
{
    value = qMax<qreal>(0.0, value);

    if (qFuzzyCompare(m_barWidth + 1.0, value + 1.0))
        return;

    m_barWidth = value;
    emit barGeometryChanged();
    update();
}

void StarfallRenderer::setBarHeight(qreal value)
{
    value = qMax<qreal>(0.0, value);

    if (qFuzzyCompare(m_barHeight + 1.0, value + 1.0))
        return;

    m_barHeight = value;
    emit barGeometryChanged();
    update();
}

void StarfallRenderer::setBarRadius(qreal value)
{
    value = qMax<qreal>(0.0, value);

    if (qFuzzyCompare(m_barRadius + 1.0, value + 1.0))
        return;

    m_barRadius = value;
    emit barGeometryChanged();
    update();
}

void StarfallRenderer::setAngle(qreal value)
{
    value = qBound(-MaxAngle, value, MaxAngle);

    if (qFuzzyCompare(m_angle + 1.0, value + 1.0))
        return;

    m_angle = value;
    emit angleChanged();
    update();
}

void StarfallRenderer::setBreakOnBar(bool value)
{
    if (m_breakOnBar == value)
        return;

    m_breakOnBar = value;
    emit breakOnBarChanged();
}

void StarfallRenderer::setDarkStars(bool value)
{
    if (m_darkStars == value)
        return;

    m_darkStars = value;
    emit darkStarsChanged();
    update();
}

int StarfallRenderer::calculateTargetStarCount() const
{
    const qreal spawnTop = -height() * 0.12;
    const qreal spawnBottom = m_barY > 0
        ? qMin(m_barY, height())
        : height() * 0.78;

    const qreal spawnHeight = qMax<qreal>(
        1.0,
        spawnBottom - spawnTop
    );

    const qreal spawnArea = width() * spawnHeight;

    return qBound(
        MinimumStarCount,
        qRound(spawnArea / StarAreaPerStar),
        MaximumStarCount
    );
}

void StarfallRenderer::updateTimerState()
{
    const bool shouldRun =
        m_componentComplete
        && isVisible()
        && window()
        && width() > 0
        && height() > 0;

    if (shouldRun) {
        if (!m_timer.isActive()) {
            m_frameClock.start();
            m_timer.start();
        }
    } else {
        m_timer.stop();
        m_frameClock.invalidate();
    }
}

void StarfallRenderer::handleSizeChanged()
{
    if (!m_componentComplete || width() <= 0 || height() <= 0) {
        m_populationTimer.stop();
        updateTimerState();
        return;
    }

    m_targetStarCount = calculateTargetStarCount();

    if (m_stars.isEmpty()) {
        rebuildStars();
        return;
    }

    m_populationTimer.start();
    updateTimerState();
}

void StarfallRenderer::rebuildStars()
{
    if (!m_componentComplete || width() <= 0 || height() <= 0)
        return;

    m_populationTimer.stop();
    m_stars.clear();

    m_targetStarCount = calculateTargetStarCount();

    QVector<int> verticalSlots;
    verticalSlots.resize(m_targetStarCount);

    for (int i = 0; i < m_targetStarCount; ++i)
        verticalSlots[i] = i;

    for (int i = m_targetStarCount - 1; i > 0; --i) {
        const int other = QRandomGenerator::global()->bounded(i + 1);
        qSwap(verticalSlots[i], verticalSlots[other]);
    }

    const qreal spawnTop = -height() * 0.12;
    const qreal spawnBottom = m_barY > 0
        ? qMin(m_barY, height())
        : height() * 0.78;

    const qreal horizontalBand = width() / m_targetStarCount;
    const qreal verticalBand = qMax<qreal>(
        1.0,
        (spawnBottom - spawnTop) / m_targetStarCount
    );

    for (int i = 0; i < m_targetStarCount; ++i) {
        Star star;

        initializeStar(star, true);

        star.x = (i + randomBetween(0.15, 0.85)) * horizontalBand;
        star.y = spawnTop
            + (verticalSlots[i] + randomBetween(0.15, 0.85)) * verticalBand;

        star.opacity = 0.0;
        star.removing = false;

        m_stars.push_back(star);
    }

    update();
    updateTimerState();
}

void StarfallRenderer::adjustPopulation()
{
    if (!m_componentComplete || width() <= 0 || height() <= 0)
        return;

    if (m_stars.size() <= m_targetStarCount) {
        for (Star &star : m_stars)
            star.removing = false;
    }

    if (m_stars.size() < m_targetStarCount) {
        addStarInLargestGap();
    } else if (m_stars.size() > m_targetStarCount) {
        bool removalInProgress = false;

        for (const Star &star : m_stars) {
            if (star.removing) {
                removalInProgress = true;
                break;
            }
        }

        if (!removalInProgress) {
            const int index = starIndexForRemoval();

            if (index >= 0)
                m_stars[index].removing = true;
        }
    }

    bool removalInProgress = false;

    for (const Star &star : m_stars) {
        if (star.removing) {
            removalInProgress = true;
            break;
        }
    }

    if (m_stars.size() != m_targetStarCount || removalInProgress)
        m_populationTimer.start();

    update();
}

void StarfallRenderer::addStarInLargestGap()
{
    if (m_stars.size() >= m_targetStarCount || width() <= 0 || height() <= 0)
        return;

    QVector<qreal> xPositions;
    QVector<qreal> yPositions;

    xPositions.reserve(m_stars.size());
    yPositions.reserve(m_stars.size());

    for (const Star &existing : m_stars) {
        if (existing.removing)
            continue;

        xPositions.push_back(existing.x);
        yPositions.push_back(existing.y);
    }

    const auto findLargestGap = [](QVector<qreal> positions, qreal minimum, qreal maximum) {
        if (positions.isEmpty())
            return (minimum + maximum) * 0.5;

        std::sort(positions.begin(), positions.end());

        qreal bestStart = minimum;
        qreal bestGap = positions.first() - minimum;

        for (int i = 1; i < positions.size(); ++i) {
            const qreal gap = positions[i] - positions[i - 1];

            if (gap > bestGap) {
                bestGap = gap;
                bestStart = positions[i - 1];
            }
        }

        const qreal finalGap = maximum - positions.last();

        if (finalGap > bestGap) {
            bestGap = finalGap;
            bestStart = positions.last();
        }

        if (bestGap <= 1.0)
            return randomBetween(minimum, maximum);

        return bestStart + bestGap * randomBetween(0.35, 0.65);
    };

    const qreal spawnTop = -height() * 0.12;
    const qreal spawnBottom = m_barY > 0
        ? qMin(m_barY, height())
        : height() * 0.78;

    Star star;
    initializeStar(star, true);

    star.x = findLargestGap(xPositions, 0.0, width());
    star.y = findLargestGap(yPositions, spawnTop, spawnBottom);
    star.opacity = 0.0;
    star.removing = false;

    m_stars.push_back(star);
}

int StarfallRenderer::starIndexForRemoval() const
{
    if (m_stars.size() <= 1)
        return -1;

    int bestIndex = -1;
    qreal bestDistance = std::numeric_limits<qreal>::max();

    for (int i = 0; i < m_stars.size(); ++i) {
        if (m_stars[i].removing)
            continue;

        qreal nearestDistance = std::numeric_limits<qreal>::max();

        for (int j = 0; j < m_stars.size(); ++j) {
            if (i == j || m_stars[j].removing)
                continue;

            qreal distance = qAbs(m_stars[i].x - m_stars[j].x);

            if (width() > 0)
                distance = qMin(distance, qAbs(width() - distance));

            nearestDistance = qMin(nearestDistance, distance);
        }

        if (nearestDistance < bestDistance) {
            bestDistance = nearestDistance;
            bestIndex = i;
        }
    }

    return bestIndex;
}

void StarfallRenderer::initializeStar(
    Star &star,
    bool distributeVertically
)
{
    star.x = randomBetween(-4.0, width() + 4.0);

    if (distributeVertically) {
        const qreal spawnBottom = m_barY > 0
            ? qMin(m_barY, height())
            : height() * 0.78;

        star.y = randomBetween(
            -height() * 0.12,
            qMax<qreal>(0.0, spawnBottom)
        );
    } else {
        star.y = randomBetween(-130.0, -12.0);
    }

    star.size = randomBetween(2.1, 4.8);
    star.speed = randomBetween(95.0, 185.0);
    star.rotation = randomBetween(-Pi, Pi);
    star.rotationSpeed = randomBetween(-1.4, 1.4);
    star.phase = randomBetween(0.0, 2.0 * Pi);
    star.fivePoint = QRandomGenerator::global()->bounded(5) == 0;
}

void StarfallRenderer::spawnImpact(qreal x, qreal y, qreal size)
{
    const int count = 7 + QRandomGenerator::global()->bounded(3);

    for (int i = 0; i < count; ++i) {
        const qreal direction = randomBetween(-Pi + 0.16, -0.16);
        const qreal speed = randomBetween(75.0, 170.0);

        Spark spark;
        spark.x = x + randomBetween(-1.5, 1.5);
        spark.y = y + randomBetween(-1.5, 1.5);
        spark.vx = std::cos(direction) * speed;
        spark.vy = std::sin(direction) * speed;
        spark.lifetime = randomBetween(0.28, 0.66);
        spark.life = spark.lifetime;
        spark.size = randomBetween(0.9, 1.9) * qMax<qreal>(0.7, size / 3.5);

        m_sparks.push_back(spark);
    }

    Flash flash;
    flash.x = x;
    flash.y = y;
    flash.lifetime = 0.28;
    flash.life = flash.lifetime;
    flash.size = size * 2.7;

    m_flashes.push_back(flash);

    if (m_sparks.size() > 420)
        m_sparks.remove(0, m_sparks.size() - 420);

    if (m_flashes.size() > 48)
        m_flashes.remove(0, m_flashes.size() - 48);
}

bool StarfallRenderer::touchesBar(qreal x, qreal y, qreal starRadius) const
{
    if (m_barWidth <= 0 || m_barHeight <= 0)
        return false;

    const qreal radius = qBound(
        0.0,
        m_barRadius,
        qMin(m_barWidth, m_barHeight) * 0.5
    );

    const qreal left = m_barX + radius;
    const qreal right = m_barX + m_barWidth - radius;
    const qreal top = m_barY + radius;
    const qreal bottom = m_barY + m_barHeight - radius;

    const qreal closestX = qBound(left, x, right);
    const qreal closestY = qBound(top, y, bottom);

    const qreal dx = x - closestX;
    const qreal dy = y - closestY;
    const qreal collisionRadius = radius + qMax<qreal>(0.0, starRadius);

    return dx * dx + dy * dy <= collisionRadius * collisionRadius;
}

void StarfallRenderer::resetEffect()
{
    m_stars.clear();
    m_sparks.clear();
    m_flashes.clear();

    rebuildStars();
    update();
}

void StarfallRenderer::advance()
{
    if (!m_frameClock.isValid())
        m_frameClock.start();

    const qreal delta = qBound<qreal>(
        0.0,
        m_frameClock.restart() / 1000.0,
        0.05
    );

    if (delta <= 0)
        return;

    const qreal angleRadians = qDegreesToRadians(m_angle);
    const qreal directionX = std::sin(angleRadians);
    const qreal directionY = std::cos(angleRadians);

    for (int i = m_stars.size() - 1; i >= 0; --i) {
        Star &star = m_stars[i];

        if (star.removing) {
            star.opacity = qMax<qreal>(0.0, star.opacity - delta * 4.0);

            if (star.opacity <= 0.0) {
                m_stars.removeAt(i);
                continue;
            }
        } else {
            star.opacity = qMin<qreal>(1.0, star.opacity + delta * 4.0);
        }

        const qreal oldX = star.x;
        const qreal oldY = star.y;

        star.x += directionX * star.speed * delta;
        star.y += directionY * star.speed * delta;
        star.rotation += star.rotationSpeed * delta;
        star.phase += delta * 4.0;

        if (m_breakOnBar && !star.removing && m_barWidth > 0 && m_barHeight > 0) {
            const qreal dx = star.x - oldX;
            const qreal dy = star.y - oldY;
            const qreal distance = std::sqrt(dx * dx + dy * dy);
            const qreal sampleStep = qMax<qreal>(1.0, star.size * 0.5);
            const int sampleCount = qMax(1, qCeil(distance / sampleStep));

            bool hit = false;
            qreal impactX = star.x;
            qreal impactY = star.y;

            for (int sample = 0; sample <= sampleCount; ++sample) {
                const qreal progress = static_cast<qreal>(sample) / sampleCount;
                const qreal sampleX = oldX + dx * progress;
                const qreal sampleY = oldY + dy * progress;

                if (touchesBar(sampleX, sampleY, star.size)) {
                    hit = true;
                    impactX = sampleX;
                    impactY = sampleY;
                    break;
                }
            }

            if (hit) {
                spawnImpact(impactX, impactY, star.size);
                initializeStar(star, false);
                continue;
            }
        }

        const qreal horizontalRange = width() + star.size * 2.0;

        if (star.x < -star.size)
            star.x += horizontalRange;
        else if (star.x > width() + star.size)
            star.x -= horizontalRange;

        if (star.y - star.size > height())
            initializeStar(star, false);
    }

    for (int i = m_sparks.size() - 1; i >= 0; --i) {
        Spark &spark = m_sparks[i];

        spark.life -= delta;
        spark.vy += 210.0 * delta;
        spark.vx *= std::pow(0.985, delta * 60.0);
        spark.vy *= std::pow(0.99, delta * 60.0);
        spark.x += spark.vx * delta;
        spark.y += spark.vy * delta;

        if (spark.life <= 0)
            m_sparks.removeAt(i);
    }

    for (int i = m_flashes.size() - 1; i >= 0; --i) {
        m_flashes[i].life -= delta;

        if (m_flashes[i].life <= 0)
            m_flashes.removeAt(i);
    }

    update();
}

QSGNode *StarfallRenderer::updatePaintNode(
    QSGNode *oldNode,
    UpdatePaintNodeData *
)
{
    auto *root = static_cast<StarfallRootNode *>(oldNode);

    if (!root) {
        root = new StarfallRootNode;

        auto *geometryNode = new StarfallGeometryNode;

        auto *geometry = new QSGGeometry(
            QSGGeometry::defaultAttributes_ColoredPoint2D(),
            0
        );

        geometry->setDrawingMode(QSGGeometry::DrawTriangles);
        geometry->setVertexDataPattern(QSGGeometry::StreamPattern);

        geometryNode->setGeometry(geometry);
        geometryNode->setFlag(QSGNode::OwnsGeometry);

        auto *material = new QSGVertexColorMaterial;
        material->setFlag(QSGMaterial::Blending, true);

        geometryNode->setMaterial(material);
        geometryNode->setFlag(QSGNode::OwnsMaterial);

        root->geometry = geometryNode;
        root->appendChildNode(geometryNode);
    }

    QVector<RenderVertex> vertices;
    vertices.reserve(
        m_stars.size() * 160
        + m_sparks.size() * 90
        + m_flashes.size() * 180
    );

    for (const Star &star : m_stars) {
        const qreal twinkle = 0.76 + 0.24 * std::sin(star.phase);
        const qreal alpha = qBound<qreal>(0.0, twinkle * star.opacity, 1.0);

        const QPointF center(star.x, star.y);

        const VertexColor body = effectColor(
            qRound(255.0 * alpha),
            m_darkStars
        );

        const VertexColor glow = effectColor(
            qRound(110.0 * alpha),
            m_darkStars
        );

        appendGlowCircle(
            vertices,
            center,
            star.size * 3.4,
            glow
        );

        appendStarShape(
            vertices,
            center,
            star.size,
            star.rotation,
            star.fivePoint,
            body
        );

        appendGlowCircle(
            vertices,
            center,
            star.size * 0.55,
            withAlpha(body, 0.7),
            16
        );
    }

    for (const Spark &spark : m_sparks) {
        const qreal lifeRatio = qBound(
            0.0,
            spark.life / qMax<qreal>(0.001, spark.lifetime),
            1.0
        );

        const qreal speed = std::sqrt(
            spark.vx * spark.vx + spark.vy * spark.vy
        );

        const QPointF center(spark.x, spark.y);

        const qreal trailLength = qBound<qreal>(
            2.0,
            speed * 0.024,
            6.0
        );

        const QPointF tail(
            spark.x - spark.vx / qMax<qreal>(1.0, speed) * trailLength,
            spark.y - spark.vy / qMax<qreal>(1.0, speed) * trailLength
        );

        const VertexColor body = effectColor(
            qRound(240.0 * lifeRatio),
            m_darkStars
        );

        const VertexColor glow = effectColor(
            qRound(90.0 * lifeRatio),
            m_darkStars
        );

        appendGlowCircle(
            vertices,
            center,
            spark.size * 2.0,
            glow,
            16
        );

        appendSegment(
            vertices,
            tail,
            center,
            qMax<qreal>(0.6, spark.size * 0.8),
            transparentWhite(),
            body
        );
    }

    for (const Flash &flash : m_flashes) {
        const qreal lifeRatio = qBound(
            0.0,
            flash.life / qMax<qreal>(0.001, flash.lifetime),
            1.0
        );

        const qreal progress = 1.0 - lifeRatio;
        const QPointF center(flash.x, flash.y);

        const VertexColor ringColor = effectColor(
            qRound(170.0 * lifeRatio),
            m_darkStars
        );

        appendGlowCircle(
            vertices,
            center,
            flash.size * (0.7 + progress * 0.7),
            withAlpha(ringColor, lifeRatio),
            20
        );

        appendRing(
            vertices,
            center,
            flash.size * (0.25 + progress * 1.8),
            qMax<qreal>(0.7, flash.size * 0.09 * lifeRatio),
            ringColor
        );
    }

    uploadGeometry(root->geometry, vertices);

    return root;
}