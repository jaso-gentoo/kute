#include "Library.h"

#include <QFile>
#include <QFileInfo>
#include <QProcess>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace {

constexpr int kSampleRate = 8000;

void startFfmpeg(QObject *owner, const QStringList &args,
                 std::function<void(bool, const QByteArray &, const QString &)> done) {
    auto *process = new QProcess(owner);

    QObject::connect(process, &QProcess::finished, owner,
                     [process, done](int code, QProcess::ExitStatus status) {
        done(status == QProcess::NormalExit && code == 0,
             process->readAllStandardOutput(),
             QString::fromUtf8(process->readAllStandardError()).trimmed());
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

}

void Library::loadWaveform(const QString &path, int bars) {
    const QStringList args{"-v", "error", "-i", path, "-map", "0:a:0",
                           "-ac", "1", "-ar", QString::number(kSampleRate),
                           "-f", "s16le", "-"};

    startFfmpeg(this, args, [this, path, bars](bool ok, const QByteArray &data, const QString &) {
        const qsizetype samples = data.size() / 2;

        if (!ok || samples == 0 || bars <= 0) {
            emit waveformReady(path, {}, 0);
            return;
        }

        QList<double> peaks(bars, 0.0);
        double loudest = 1.0;

        for (qsizetype i = 0; i < samples; ++i) {
            qint16 value;
            std::memcpy(&value, data.constData() + i * 2, 2);
            const int bar = int(i * bars / samples);
            peaks[bar] = std::max(peaks[bar], double(std::abs(int(value))));
            loudest = std::max(loudest, peaks[bar]);
        }

        QVariantList result;
        for (double peak : std::as_const(peaks))
            result.append(std::sqrt(peak / loudest));

        emit waveformReady(path, result, samples * 1000 / kSampleRate);
    });
}

void Library::trimTrack(const QString &path, qint64 startMs, qint64 endMs) {
    const QFileInfo info(path);
    const QString ext = info.suffix().toLower();
    const QString base = info.absolutePath() + "/" + info.completeBaseName() + " (trimmed";

    QString out = base + ")." + info.suffix();
    for (int i = 2; QFileInfo::exists(out); ++i)
        out = base + " " + QString::number(i) + ")." + info.suffix();

    QStringList args{"-v", "error", "-n",
                     "-ss", QString::number(startMs / 1000.0, 'f', 3),
                     "-to", QString::number(endMs / 1000.0, 'f', 3),
                     "-i", path, "-map", "0:a"};

    if (ext == "mp3" || ext == "m4a" || ext == "flac")
        args << "-map" << "0:v?";

    args << "-c" << "copy";
    if (ext == "flac")
        args << "-c:a" << "flac";
    args << "-map_metadata" << "0" << out;

    startFfmpeg(this, args, [this, out](bool ok, const QByteArray &, const QString &error) {
        if (ok)
            refreshLibrary();
        else
            QFile::remove(out);

        emit trimFinished(ok, error);
    });
}
