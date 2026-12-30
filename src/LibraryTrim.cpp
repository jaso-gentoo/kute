#include "Library.h"

#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSaveFile>
#include <QUrl>
#include <QUuid>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <utility>

namespace {

constexpr int kSampleRate = 8000;

void startFfmpeg(QObject *owner,
                 const QStringList &args,
                 std::function<void(bool, const QByteArray &, const QString &)> done) {
    auto *process = new QProcess(owner);

    QObject::connect(process, &QProcess::finished, owner,
                     [process, done](int code, QProcess::ExitStatus status) {
        const QByteArray output = process->readAllStandardOutput();
        const QString error = QString::fromUtf8(
            process->readAllStandardError()
        ).trimmed();

        done(status == QProcess::NormalExit && code == 0, output, error);
        process->deleteLater();
    });

    QObject::connect(process, &QProcess::errorOccurred, owner,
                     [process, done](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;

        done(false, {}, QStringLiteral("ffmpeg not found"));
        process->deleteLater();
    });

    process->start(QStringLiteral("ffmpeg"), args);
}

bool replaceFile(const QString &sourcePath,
                 const QString &destinationPath,
                 QString &error) {
    QFile source(sourcePath);

    if (!source.open(QIODevice::ReadOnly)) {
        error = source.errorString();
        return false;
    }

    QSaveFile destination(destinationPath);

    if (!destination.open(QIODevice::WriteOnly)) {
        error = destination.errorString();
        return false;
    }

    constexpr qint64 chunkSize = 1024 * 1024;

    while (!source.atEnd()) {
        const QByteArray chunk = source.read(chunkSize);

        if (chunk.isEmpty()) {
            if (source.error() != QFileDevice::NoError)
                error = source.errorString();
            break;
        }

        if (destination.write(chunk) != chunk.size()) {
            error = destination.errorString();
            break;
        }
    }

    source.close();

    if (!error.isEmpty()) {
        destination.cancelWriting();
        return false;
    }

    if (!destination.commit()) {
        error = destination.errorString();
        destination.cancelWriting();
        return false;
    }

    return true;
}

}

void Library::loadWaveform(const QString &path, int bars) {
    if (bars <= 0) {
        emit waveformReady(path, {}, 0);
        return;
    }

    const QStringList args{
        "-v", "error",
        "-i", path,
        "-map", "0:a:0",
        "-ac", "1",
        "-ar", QString::number(kSampleRate),
        "-f", "s16le",
        "-"
    };

    startFfmpeg(this, args,
                [this, path, bars](bool ok,
                                   const QByteArray &data,
                                   const QString &) {
        const qsizetype samples = data.size() / 2;

        if (!ok || samples == 0) {
            emit waveformReady(path, {}, 0);
            return;
        }

        QList<double> squares(bars, 0.0);
        QList<qsizetype> counts(bars, 0);
        QList<double> levels(bars, 0.0);

        double loudest = 0.0;

        for (qsizetype i = 0; i < samples; ++i) {
            qint16 value = 0;
            std::memcpy(&value, data.constData() + i * 2, 2);

            const int bar = std::min(
                bars - 1,
                int(i * bars / samples)
            );

            const double sample = double(value);
            squares[bar] += sample * sample;
            counts[bar]++;
        }

        for (int i = 0; i < bars; ++i) {
            if (counts[i] <= 0)
                continue;

            levels[i] = std::sqrt(squares[i] / double(counts[i]));
            loudest = std::max(loudest, levels[i]);
        }

        QVariantList result;
        result.reserve(bars);

        for (double level : std::as_const(levels)) {
            const double normalized = loudest > 0.0
                ? std::clamp(level / loudest, 0.0, 1.0)
                : 0.0;

            result.append(std::pow(normalized, 1.45));
        }

        emit waveformReady(
            path,
            result,
            samples * 1000 / kSampleRate
        );
    });
}

void Library::trimTrack(const QString &path,
                        qint64 startMs,
                        qint64 endMs) {
    const QFileInfo info(path);

    if (!info.exists() || !info.isFile()
            || startMs < 0 || endMs <= startMs) {
        emit trimFinished(false, QStringLiteral("Invalid trim range"));
        return;
    }

    const QString ext = info.suffix().toLower();

    const QString temporaryPath =
        info.absolutePath()
        + "/"
        + info.completeBaseName()
        + ".trim-"
        + QUuid::createUuid().toString(QUuid::WithoutBraces)
        + "."
        + info.suffix();

    const double durationSeconds =
        double(endMs - startMs) / 1000.0;

    QStringList args{
        "-v", "error",
        "-y",
        "-ss", QString::number(startMs / 1000.0, 'f', 3),
        "-i", path,
        "-t", QString::number(durationSeconds, 'f', 3),
        "-map", "0:a"
    };

    if (ext == "mp3" || ext == "m4a" || ext == "flac")
        args << "-map" << "0:v?";

    args << "-c" << "copy";

    if (ext == "flac")
        args << "-c:a" << "flac";

    args << "-map_metadata" << "0" << temporaryPath;

    startFfmpeg(this, args,
                [this, path, temporaryPath](bool ok,
                                            const QByteArray &,
                                            const QString &error) {
        if (!ok) {
            QFile::remove(temporaryPath);

            emit trimFinished(
                false,
                error.isEmpty()
                    ? QStringLiteral("Could not trim file")
                    : error
            );
            return;
        }

        const bool isCurrent = m_currentTrack.path == path;

        if (isCurrent) {
            m_player->stop();
            m_player->setSource(QUrl());

            m_intentPlaying = false;
            m_pendingPlay = false;
        }

        QString replaceError;

        if (!replaceFile(temporaryPath, path, replaceError)) {
            QFile::remove(temporaryPath);

            if (isCurrent)
                m_player->setSource(QUrl::fromLocalFile(path));

            emit trimFinished(
                false,
                replaceError.isEmpty()
                    ? QStringLiteral("Could not overwrite original file")
                    : replaceError
            );
            return;
        }

        QFile::remove(temporaryPath);

        m_metaCache.remove(path);
        m_metaCacheDirty = true;
        scheduleMetaCacheSave();

        Track updated = loadOrParseTrack(path);

        for (Track &track : m_allTracks) {
            if (track.path == path) {
                track = updated;
                break;
            }
        }

        for (int i = 0; i < m_tracks.count(); ++i) {
            const Track *track = m_tracks.at(i);

            if (track && track->path == path) {
                m_tracks.updateTrack(i, updated);
                break;
            }
        }

        if (isCurrent) {
            m_currentTrack = updated;
            m_player->setSource(QUrl::fromLocalFile(path));
            emit currentChanged();
        }

        if (!m_activePlaylistId.isEmpty())
            rebuildPlaylistTracks();

        emit trimFinished(true, QString());
    });
}