#pragma once

#include <QElapsedTimer>
#include <QQuickItem>
#include <QTimer>
#include <QVector>
#include <QtQml/qqmlregistration.h>

class QSGNode;

class StarfallRenderer : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(qreal barX READ barX WRITE setBarX NOTIFY barGeometryChanged)
    Q_PROPERTY(qreal barY READ barY WRITE setBarY NOTIFY barGeometryChanged)
    Q_PROPERTY(qreal barWidth READ barWidth WRITE setBarWidth NOTIFY barGeometryChanged)
    Q_PROPERTY(qreal barHeight READ barHeight WRITE setBarHeight NOTIFY barGeometryChanged)
    Q_PROPERTY(qreal barRadius READ barRadius WRITE setBarRadius NOTIFY barGeometryChanged)
    Q_PROPERTY(qreal angle READ angle WRITE setAngle NOTIFY angleChanged)
    Q_PROPERTY(bool breakOnBar READ breakOnBar WRITE setBreakOnBar NOTIFY breakOnBarChanged)
    Q_PROPERTY(bool darkStars READ darkStars WRITE setDarkStars NOTIFY darkStarsChanged)

public:
    explicit StarfallRenderer(QQuickItem *parent = nullptr);

    qreal barX() const;
    qreal barY() const;
    qreal barWidth() const;
    qreal barHeight() const;
    qreal barRadius() const;
    qreal angle() const;
    bool breakOnBar() const;
    bool darkStars() const;

    void setBarX(qreal value);
    void setBarY(qreal value);
    void setBarWidth(qreal value);
    void setBarHeight(qreal value);
    void setBarRadius(qreal value);
    void setAngle(qreal value);
    void setBreakOnBar(bool value);
    void setDarkStars(bool value);

    Q_INVOKABLE void resetEffect();

signals:
    void barGeometryChanged();
    void angleChanged();
    void breakOnBarChanged();
    void darkStarsChanged();

protected:
    void componentComplete() override;
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *data) override;

private:
    struct Star {
        qreal x = 0;
        qreal y = 0;
        qreal size = 1;
        qreal speed = 100;
        qreal rotation = 0;
        qreal rotationSpeed = 0;
        qreal phase = 0;
        qreal opacity = 1;
        bool removing = false;
        bool fivePoint = false;
    };

    struct Spark {
        qreal x = 0;
        qreal y = 0;
        qreal vx = 0;
        qreal vy = 0;
        qreal life = 0;
        qreal lifetime = 0;
        qreal size = 1;
    };

    struct Flash {
        qreal x = 0;
        qreal y = 0;
        qreal life = 0;
        qreal lifetime = 0;
        qreal size = 1;
    };

    void updateTimerState();
    void handleSizeChanged();
    void rebuildStars();
    void adjustPopulation();
    void addStarInLargestGap();
    int starIndexForRemoval() const;
    int calculateTargetStarCount() const;
    void advance();
    void initializeStar(Star &star, bool distributeVertically);
    void spawnImpact(qreal x, qreal y, qreal size);
    bool touchesBar(qreal x, qreal y, qreal starRadius) const;

    QTimer m_timer;
    QTimer m_populationTimer;
    QElapsedTimer m_frameClock;

    QVector<Star> m_stars;
    QVector<Spark> m_sparks;
    QVector<Flash> m_flashes;

    qreal m_barX = 0;
    qreal m_barY = 0;
    qreal m_barWidth = 0;
    qreal m_barHeight = 0;
    qreal m_barRadius = 0;

    qreal m_angle = 15;

    int m_targetStarCount = 0;

    bool m_breakOnBar = true;
    bool m_darkStars = false;
    bool m_componentComplete = false;

    static constexpr qreal MaxAngle = 60.0;
};