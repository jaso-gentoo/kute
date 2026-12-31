#pragma once

#include <QElapsedTimer>
#include <QQuickItem>
#include <QTimer>
#include <QVector>
#include <QtQml/qqmlregistration.h>

class QSGNode;

class SnowfallRenderer : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(qreal barX READ barX WRITE setBarX NOTIFY barGeometryChanged)
    Q_PROPERTY(qreal barY READ barY WRITE setBarY NOTIFY barGeometryChanged)
    Q_PROPERTY(qreal barWidth READ barWidth WRITE setBarWidth NOTIFY barGeometryChanged)
    Q_PROPERTY(qreal barHeight READ barHeight WRITE setBarHeight NOTIFY barGeometryChanged)
    Q_PROPERTY(qreal barRadius READ barRadius WRITE setBarRadius NOTIFY barGeometryChanged)
    Q_PROPERTY(bool reduceFpsWhenUnfocused READ reduceFpsWhenUnfocused WRITE setReduceFpsWhenUnfocused NOTIFY reduceFpsWhenUnfocusedChanged)
    Q_PROPERTY(bool windowActive READ windowActive WRITE setWindowActive NOTIFY windowActiveChanged)
    Q_PROPERTY(bool darkSnow READ darkSnow WRITE setDarkSnow NOTIFY darkSnowChanged)

public:
    explicit SnowfallRenderer(QQuickItem *parent = nullptr);

    qreal barX() const;
    qreal barY() const;
    qreal barWidth() const;
    qreal barHeight() const;
    qreal barRadius() const;
    bool reduceFpsWhenUnfocused() const;
    bool windowActive() const;
    bool darkSnow() const;

    void setBarX(qreal value);
    void setBarY(qreal value);
    void setBarWidth(qreal value);
    void setBarHeight(qreal value);
    void setBarRadius(qreal value);
    void setReduceFpsWhenUnfocused(bool value);
    void setWindowActive(bool value);
    void setDarkSnow(bool value);

    Q_INVOKABLE void clearSnow();

signals:
    void barGeometryChanged();
    void reduceFpsWhenUnfocusedChanged();
    void windowActiveChanged();
    void darkSnowChanged();

protected:
    void componentComplete() override;
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *data) override;

private:
    struct Flake {
        qreal x = 0;
        qreal y = 0;
        qreal radius = 1;
        qreal alpha = 0.5;
        qreal speed = 40;
        qreal drift = 0;
        qreal sway = 1;
        qreal phase = 0;
        qreal age = 0;
        qreal opacity = 1;
        qreal fadeInDuration = 0;
    };

    struct Clump {
        qreal x = 0;
        qreal y = 0;
        qreal fallY = 0;
        qreal vx = 0;
        qreal vy = 65;
        qreal rotation = 0;
        qreal rotationSpeed = 0;
        qreal top = 0;
        qreal bottom = 0;
        qreal boundsRadius = 0;

        QVector<qreal> xOffsets;
        QVector<qreal> topOffsets;
        QVector<qreal> bottomOffsets;
    };

    void updateTimerState();
    void updateTimerInterval();
    void handleSizeChanged();
    void advance();
    void resizeProfile();
    void spawnFlake();
    void spawnFlakeAt(qreal x, qreal y, bool fadeIn);
    void addSnow(qreal x, qreal amount);
    void releaseClump(int center);
    int findReleaseCenter() const;

    qreal cornerOffset(qreal localX) const;
    qreal groundAt(qreal x) const;
    qreal profilePosition(qreal x) const;
    qreal depthAt(qreal x) const;
    qreal surfaceAt(qreal x) const;
    qreal profileX(int index) const;
    qreal spawnRate() const;

    QTimer m_timer;
    QElapsedTimer m_frameClock;

    QVector<Flake> m_flakes;
    QVector<Clump> m_clumps;
    QVector<qreal> m_depthProfile;

    qreal m_barX = 0;
    qreal m_barY = 0;
    qreal m_barWidth = 0;
    qreal m_barHeight = 0;
    qreal m_barRadius = 0;

    qreal m_previousWidth = 0;
    qreal m_previousHeight = 0;
    qreal m_resizeSpawnAccumulator = 0;

    qreal m_spawnAccumulator = 0;
    qreal m_releaseCooldown = 0;

    bool m_reduceFpsWhenUnfocused = true;
    bool m_windowActive = true;
    bool m_darkSnow = false;
    bool m_componentComplete = false;

    static constexpr qreal CellSize = 4.0;
    static constexpr qreal MaxDepth = 10.0;
};