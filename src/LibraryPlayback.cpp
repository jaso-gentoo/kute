#include "Library.h"
#include "LibraryInternal.h"

#include <QUrl>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QThread>
#include <QMetaObject>
#include <QDebug>
#include <memory>

namespace {

void clearContentSourceDevices(QMediaPlayer *player) {
    if (!player)
        return;

    const auto devices = player->findChildren<QFile *>(
        QStringLiteral("kuteContentSource")
    );

    for (QFile *device : devices) {
        device->close();
        delete device;
    }
}

bool setLibraryPlayerSource(Library *library, const QString &path) {
    if (!library || !library->player() || path.isEmpty())
        return false;

    QMediaPlayer *player = library->player();

    player->stop();
    player->setSource(QUrl());
    clearContentSourceDevices(player);

    const QUrl url(path);

    if (url.scheme() == QStringLiteral("content")) {
        auto *device = new QFile(path, player);
        device->setObjectName(QStringLiteral("kuteContentSource"));

        if (!device->open(QIODevice::ReadOnly)) {
            qWarning() << "Kute: cannot open Android content URI:"
                       << path << device->errorString();
            delete device;
            return false;
        }

        player->setSourceDevice(device, url);
        return true;
    }

    if (url.scheme() == QStringLiteral("file")) {
        player->setSource(url);
        return true;
    }

    if (url.scheme().isEmpty()) {
        player->setSource(QUrl::fromLocalFile(path));
        return true;
    }

    player->setSource(url);
    return true;
}

}

void Library::restorePlayer(const QString &path,
                            qint64 savedPos,
                            bool wasPlaying) {
    if (!setLibraryPlayerSource(this, path))
        return;

    if (savedPos <= 0 && !wasPlaying)
        return;

    auto applyPosition = [this, savedPos, wasPlaying]() {
        if (savedPos > 0)
            m_player->setPosition(savedPos);

        if (wasPlaying) {
            m_intentPlaying = true;
            m_player->play();
            schedulePresence();
        }
    };

    const auto st = m_player->mediaStatus();

    if (st == QMediaPlayer::LoadedMedia ||
        st == QMediaPlayer::BufferedMedia) {
        applyPosition();
        return;
    }

    auto conn = std::make_shared<QMetaObject::Connection>();

    *conn = connect(
        m_player,
        &QMediaPlayer::mediaStatusChanged,
        this,
        [this, conn, applyPosition](QMediaPlayer::MediaStatus st) {
            if (st == QMediaPlayer::LoadedMedia ||
                st == QMediaPlayer::BufferedMedia) {
                QObject::disconnect(*conn);
                applyPosition();
            } else if (st == QMediaPlayer::EndOfMedia ||
                       st == QMediaPlayer::InvalidMedia ||
                       st == QMediaPlayer::NoMedia) {
                QObject::disconnect(*conn);
            }
        }
    );
}

void Library::startTrack(const Track &t) {
    m_currentTrack = t;
    m_intentPlaying = true;

    if (!setLibraryPlayerSource(this, t.path)) {
        m_intentPlaying = false;
        emit currentChanged();
        return;
    }

#ifdef Q_OS_WIN
    m_pendingPlay = true;
    m_playRetries = 0;
    m_expectedDuration = t.durationMs;
#else
    m_pendingPlay = false;
    m_playRetries = 0;
    m_expectedDuration = 0;
    m_player->play();
#endif

    emit currentChanged();
    schedulePresence();
}

void Library::playIndex(int index) {
    m_playbackPlaylistId.clear();
    playFromModel(&m_tracks, index);
}

void Library::playExternalTrack(
    const QString &path,
    const QString &title,
    const QString &artist,
    const QString &thumbnail,
    qint64 durationMs
) {
    if (path.isEmpty() || !QFileInfo::exists(path))
        return;

    m_currentTrack = Track{};
    m_currentTrack.path = path;
    m_currentTrack.title = title;
    m_currentTrack.artist = artist;
    m_currentTrack.album = QStringLiteral("YouTube");
    m_currentTrack.cover = thumbnail;
    m_currentTrack.thumb = thumbnail;
    m_currentTrack.durationMs = durationMs;
    m_currentTrack.format = QFileInfo(path).suffix().toUpper();
    m_currentTrack.fileSize = QFileInfo(path).size();

    m_currentIndex = -1;
    m_playbackPlaylistId.clear();
    m_intentPlaying = true;
    m_pendingPlay = false;
    m_playRetries = 0;
    m_expectedDuration = durationMs;

    if (!setLibraryPlayerSource(this, path)) {
        m_intentPlaying = false;
        emit currentChanged();
        return;
    }

#ifdef Q_OS_WIN
    m_pendingPlay = true;
#else
    m_player->play();
#endif

    emit currentChanged();
    schedulePresence();
}

void Library::togglePlayPause() {
    const auto state = m_player->playbackState();

    if (state == QMediaPlayer::PlayingState) {
        m_intentPlaying = false;
        m_pendingPlay = false;
        m_player->pause();
    } else if (state == QMediaPlayer::PausedState) {
        m_intentPlaying = true;
        m_player->play();
    } else if (!m_currentTrack.path.isEmpty()) {
        m_intentPlaying = true;
        m_player->play();
    } else {
        TrackModel *model = currentPlaybackModel();

        if (model && model->count() > 0)
            playFromModel(model, m_currentIndex >= 0 ? m_currentIndex : 0);
    }
}

void Library::next() {
    TrackModel *model = currentPlaybackModel();

    if (!model || model->count() == 0)
        return;

    if (m_currentIndex < 0) {
        playFromModel(model, 0);
        return;
    }

    playFromModel(model, (m_currentIndex + 1) % model->count());
}

void Library::prev() {
    TrackModel *model = currentPlaybackModel();

    if (!model || model->count() == 0)
        return;

    if (m_currentIndex < 0) {
        playFromModel(model, 0);
        return;
    }

    playFromModel(
        model,
        (m_currentIndex - 1 + model->count()) % model->count()
    );
}

void Library::seek(qint64 pos) {
    m_player->setPosition(pos);
    schedulePresence();
}

void Library::cycleRepeat() {
    m_repeatMode = (m_repeatMode + 1) % 3;
    m_settings->setValue("player/repeatMode", m_repeatMode);
    emit repeatModeChanged();
}