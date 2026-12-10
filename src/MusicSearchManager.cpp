#include "MusicSearchManager.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QCryptographicHash>
#include <QUrl>

MusicSearchManager::MusicSearchManager(QObject *parent)
    : QObject(parent) {
    connect(&m_process, &QProcess::readyReadStandardOutput,
            this, &MusicSearchManager::readStandardOutput);

    connect(&m_process, &QProcess::readyReadStandardError,
            this, &MusicSearchManager::readStandardError);

    connect(&m_process,
            qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            this,
            &MusicSearchManager::processFinished);

    connect(&m_process, &QProcess::errorOccurred,
            this, &MusicSearchManager::processError);

    QDir().mkpath(previewCacheDirectory());
}

QVariantList MusicSearchManager::results() const {
    return m_results;
}

bool MusicSearchManager::searching() const {
    return m_searching;
}

bool MusicSearchManager::downloading() const {
    return m_downloading;
}

bool MusicSearchManager::previewing() const {
    return m_previewing;
}

QString MusicSearchManager::previewingUrl() const {
    return m_previewingUrl;
}

QString MusicSearchManager::previewingPath() const {
    return m_previewingPath;
}

int MusicSearchManager::downloadProgress() const {
    return m_downloadProgress;
}

QString MusicSearchManager::error() const {
    return m_error;
}

QString MusicSearchManager::status() const {
    return m_status;
}

void MusicSearchManager::setSearching(bool value) {
    if (m_searching == value)
        return;

    m_searching = value;
    emit searchingChanged();
}

void MusicSearchManager::setDownloading(bool value) {
    if (m_downloading == value)
        return;

    m_downloading = value;
    emit downloadingChanged();
}

void MusicSearchManager::setPreviewing(bool value) {
    if (m_previewing == value)
        return;

    m_previewing = value;
    emit previewingChanged();
}

void MusicSearchManager::setPreviewingUrl(const QString &value) {
    if (m_previewingUrl == value)
        return;

    m_previewingUrl = value;
    emit previewingUrlChanged();
}

void MusicSearchManager::setPreviewingPath(const QString &value) {
    if (m_previewingPath == value)
        return;

    m_previewingPath = value;
    emit previewingPathChanged();
}

void MusicSearchManager::setDownloadProgress(int value) {
    value = qBound(0, value, 100);

    if (m_downloadProgress == value)
        return;

    m_downloadProgress = value;
    emit downloadProgressChanged();
}

void MusicSearchManager::setError(const QString &value) {
    if (m_error == value)
        return;

    m_error = value;
    emit errorChanged();
}

void MusicSearchManager::setStatus(const QString &value) {
    if (m_status == value)
        return;

    m_status = value;
    emit statusChanged();
}

QString MusicSearchManager::previewCacheDirectory() const {
    QString path = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);

    if (path.isEmpty())
        path = QDir::tempPath() + QStringLiteral("/kute");

    path += QStringLiteral("/previews");
    QDir().mkpath(path);

    return path;
}

QString MusicSearchManager::findCachedPreview(const QString &baseName) const {
    QDir directory(previewCacheDirectory());

    const QFileInfoList files = directory.entryInfoList(
        {baseName + QStringLiteral(".*")},
        QDir::Files,
        QDir::Time
    );

    for (const QFileInfo &file : files) {
        if (file.suffix() == QStringLiteral("part") ||
            file.suffix() == QStringLiteral("ytdl"))
            continue;

        if (file.size() > 0)
            return file.absoluteFilePath();
    }

    return {};
}

void MusicSearchManager::startProcess(
    const QStringList &arguments,
    Operation operation
) {
    if (m_process.state() != QProcess::NotRunning) {
        m_operation = Operation::None;
        m_process.kill();
        m_process.waitForFinished(1000);
    }

    m_standardOutput.clear();
    m_standardError.clear();

    const QString executable = QStandardPaths::findExecutable(
        QStringLiteral("yt-dlp")
    );

    if (executable.isEmpty()) {
        m_operation = Operation::None;
        setError(QStringLiteral("yt-dlp was not found."));
        setSearching(false);
        setDownloading(false);
        setPreviewing(false);
        setPreviewingUrl({});
        setPreviewingPath({});
        return;
    }

    m_operation = operation;
    m_process.setProgram(executable);
    m_process.setArguments(arguments);
    m_process.start();
}

void MusicSearchManager::search(const QString &query) {
    const QString term = query.trimmed();

    if (term.isEmpty() || m_downloading)
        return;

    if (m_operation == Operation::Preview && !m_previewing)
        stopPreview();

    if (m_operation == Operation::Search)
        setSearching(false);

    setError({});
    setStatus(QStringLiteral("Searching…"));
    setSearching(true);

    m_results.clear();
    emit resultsChanged();

    startProcess({
        QStringLiteral("--ignore-errors"),
        QStringLiteral("--no-warnings"),
        QStringLiteral("--flat-playlist"),
        QStringLiteral("--dump-single-json"),
        QStringLiteral("--skip-download"),
        QStringLiteral("ytsearch20:") + term
    }, Operation::Search);
}

QVariantList MusicSearchManager::parseSearchResults(const QByteArray &data) const {
    QVariantList found;

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);

    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return found;

    const QJsonArray entries = document.object()
        .value(QStringLiteral("entries")).toArray();

    static const QRegularExpression videoIdPattern(
        QStringLiteral("^[A-Za-z0-9_-]{11}$")
    );

    for (const QJsonValue &value : entries) {
        const QJsonObject item = value.toObject();

        const QString id = item.value(QStringLiteral("id")).toString();
        const QString title = item.value(QStringLiteral("title")).toString();

        if (!videoIdPattern.match(id).hasMatch() || title.isEmpty())
            continue;

        QVariantMap result;

        result.insert(
            QStringLiteral("identifier"),
            QStringLiteral("https://www.youtube.com/watch?v=") + id
        );

        result.insert(QStringLiteral("title"), title);

        QString creator = item.value(QStringLiteral("artist")).toString();

        if (creator.isEmpty())
            creator = item.value(QStringLiteral("uploader")).toString();

        if (creator.isEmpty())
            creator = item.value(QStringLiteral("channel")).toString();

        result.insert(QStringLiteral("creator"), creator);

        result.insert(
            QStringLiteral("duration"),
            item.value(QStringLiteral("duration")).toInt()
        );

        result.insert(
            QStringLiteral("thumbnail"),
            QStringLiteral("https://i.ytimg.com/vi/%1/mqdefault.jpg").arg(id)
        );

        found.append(result);
    }

    return found;
}

void MusicSearchManager::preview(const QString &identifier) {
    if (identifier.trimmed().isEmpty() || m_downloading)
        return;

    if (m_previewingUrl == identifier &&
        (m_previewing || m_operation == Operation::Preview)) {
        stopPreview();
        return;
    }

    if (m_operation == Operation::Preview)
        stopPreview();

    if (m_previewing)
        stopPreview();

    m_previewTitle = QStringLiteral("YouTube");
    m_previewArtist.clear();
    m_previewThumbnail.clear();
    m_previewDurationMs = 0;

    for (const QVariant &entry : m_results) {
        const QVariantMap item = entry.toMap();

        if (item.value(QStringLiteral("identifier")).toString() != identifier)
            continue;

        m_previewTitle = item.value(QStringLiteral("title")).toString();
        m_previewArtist = item.value(QStringLiteral("creator")).toString();
        m_previewThumbnail = item.value(QStringLiteral("thumbnail")).toString();
        m_previewDurationMs = item.value(QStringLiteral("duration")).toLongLong() * 1000;
        break;
    }

    const QString hash = QString::fromLatin1(
        QCryptographicHash::hash(
            identifier.toUtf8(),
            QCryptographicHash::Sha256
        ).toHex().left(20)
    );

    m_previewCacheBasePath = hash;

    setPreviewing(false);
    setPreviewingUrl(identifier);
    setPreviewingPath({});
    setError({});
    setStatus(QStringLiteral("Preparing preview…"));

    const QString cachedPath = findCachedPreview(hash);

    if (!cachedPath.isEmpty()) {
        emitPreviewReady(cachedPath);
        return;
    }

    const QString outputTemplate = QDir(previewCacheDirectory())
        .filePath(hash + QStringLiteral(".%(ext)s"));

    startProcess({
        QStringLiteral("--ignore-errors"),
        QStringLiteral("--no-playlist"),
        QStringLiteral("--newline"),
        QStringLiteral("--progress"),
        QStringLiteral("-f"),
        QStringLiteral("bestaudio[ext=m4a]/bestaudio"),
        QStringLiteral("-o"),
        outputTemplate,
        QStringLiteral("--print"),
        QStringLiteral("after_move:filepath"),
        identifier
    }, Operation::Preview);
}

void MusicSearchManager::emitPreviewReady(const QString &path) {
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        setError(QStringLiteral("The downloaded preview file could not be found."));
        setStatus({});
        setPreviewing(false);
        setPreviewingUrl({});
        setPreviewingPath({});
        return;
    }

    setPreviewingPath(path);
    setPreviewing(true);
    setStatus(QStringLiteral("Playing preview"));

    emit previewReady(
        path,
        m_previewTitle,
        m_previewArtist,
        m_previewThumbnail,
        m_previewDurationMs
    );
}

void MusicSearchManager::stopPreview() {
    if (m_operation == Operation::Preview) {
        m_operation = Operation::None;

        if (m_process.state() != QProcess::NotRunning) {
            m_process.kill();
            m_process.waitForFinished(1000);
        }
    }

    if (m_previewing)
        emit previewStopRequested();

    setPreviewing(false);
    setPreviewingUrl({});
    setPreviewingPath({});
    setStatus({});
}

void MusicSearchManager::clearPreviewState() {
    setPreviewing(false);
    setPreviewingUrl({});
    setPreviewingPath({});
}

void MusicSearchManager::download(
    const QString &identifier,
    const QString &title,
    const QString &destinationFolder
) {
    Q_UNUSED(title)

    if (identifier.trimmed().isEmpty() || m_downloading)
        return;

    if (m_operation == Operation::Preview && !m_previewing)
        stopPreview();

    QString folder = destinationFolder.trimmed();

    if (folder.isEmpty())
        folder = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);

    QDir directory(folder);

    if (!directory.exists() && !directory.mkpath(QStringLiteral("."))) {
        setError(QStringLiteral("Could not create the destination directory."));
        return;
    }

    m_destinationFolder = directory.absolutePath();

    setError({});
    setStatus(QStringLiteral("Starting download…"));
    setDownloadProgress(0);
    setDownloading(true);

    startProcess({
        QStringLiteral("--ignore-errors"),
        QStringLiteral("--no-warnings"),
        QStringLiteral("--no-playlist"),
        QStringLiteral("--newline"),
        QStringLiteral("--progress"),
        QStringLiteral("--embed-metadata"),
        QStringLiteral("--embed-thumbnail"),
        QStringLiteral("--parse-metadata"),
        QStringLiteral("%(uploader|)s:%(meta_artist)s"),
        QStringLiteral("-f"),
        QStringLiteral("bestaudio[ext=m4a]/bestaudio[ext=mp3]"),
        QStringLiteral("-P"),
        m_destinationFolder,
        QStringLiteral("-o"),
        QStringLiteral("%(title)s - %(artist,uploader)s.%(ext)s"),
        QStringLiteral("--print"),
        QStringLiteral("after_move:filepath"),
        identifier
    }, Operation::Download);
}

void MusicSearchManager::cancelDownload() {
    if (m_operation != Operation::Download)
        return;

    m_operation = Operation::None;

    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(1000);
    }

    setDownloading(false);
    setDownloadProgress(0);
    setStatus(QStringLiteral("Download cancelled"));
}

void MusicSearchManager::readStandardOutput() {
    m_standardOutput.append(m_process.readAllStandardOutput());
}

void MusicSearchManager::readStandardError() {
    m_standardError.append(m_process.readAllStandardError());

    if (m_operation != Operation::Download &&
        m_operation != Operation::Preview)
        return;

    static const QRegularExpression expression(
        QStringLiteral(R"(([0-9]+(?:\.[0-9]+)?)%)")
    );

    const QString output = QString::fromUtf8(m_standardError);
    auto iterator = expression.globalMatch(output);

    int progress = -1;

    while (iterator.hasNext())
        progress = qRound(iterator.next().captured(1).toDouble());

    if (progress < 0)
        return;

    if (m_operation == Operation::Download) {
        setDownloadProgress(progress);
        setStatus(QStringLiteral("Downloading… %1%").arg(progress));
    } else {
        setStatus(QStringLiteral("Preparing preview… %1%").arg(progress));
    }
}

void MusicSearchManager::processFinished(
    int exitCode,
    QProcess::ExitStatus exitStatus
) {
    readStandardOutput();
    readStandardError();

    const Operation operation = m_operation;
    m_operation = Operation::None;

    if (operation == Operation::None)
        return;

    if (operation == Operation::Search) {
        finishSearch(m_standardOutput, exitCode);
        return;
    }

    if (operation == Operation::Preview) {
        if (exitStatus != QProcess::NormalExit)
            exitCode = -1;

        finishPreview(m_standardOutput, exitCode);
        return;
    }

    if (operation == Operation::Download) {
        if (exitStatus != QProcess::NormalExit)
            exitCode = -1;

        finishDownload(m_standardOutput, m_standardError, exitCode);
    }
}

void MusicSearchManager::processError(QProcess::ProcessError error) {
    if (error != QProcess::FailedToStart)
        return;

    const Operation operation = m_operation;
    m_operation = Operation::None;

    setError(QStringLiteral("Could not start yt-dlp. Check that it is installed."));
    setStatus({});

    if (operation == Operation::Search)
        setSearching(false);

    if (operation == Operation::Download)
        setDownloading(false);

    if (operation == Operation::Preview) {
        setPreviewing(false);
        setPreviewingUrl({});
        setPreviewingPath({});
    }
}

void MusicSearchManager::finishSearch(const QByteArray &output, int exitCode) {
    setSearching(false);

    if (exitCode != 0) {
        setError(QString::fromUtf8(m_standardError).trimmed());

        if (m_error.isEmpty())
            setError(QStringLiteral("Search failed."));

        setStatus({});
        return;
    }

    m_results = parseSearchResults(output);
    emit resultsChanged();

    setStatus(
        m_results.isEmpty()
            ? QStringLiteral("No video results found")
            : QStringLiteral("%1 results").arg(m_results.size())
    );
}

void MusicSearchManager::finishPreview(const QByteArray &output, int exitCode) {
    QString path;

    const QStringList lines = QString::fromUtf8(output)
        .split(QRegularExpression(QStringLiteral("[\r\n]+")),
               Qt::SkipEmptyParts);

    for (auto iterator = lines.crbegin(); iterator != lines.crend(); ++iterator) {
        const QString candidate = iterator->trimmed();

        if (QFileInfo(candidate).isFile()) {
            path = QFileInfo(candidate).absoluteFilePath();
            break;
        }
    }

    if (path.isEmpty())
        path = findCachedPreview(m_previewCacheBasePath);

    if (exitCode != 0 || path.isEmpty()) {
        QString message = QString::fromUtf8(m_standardError).trimmed();

        if (message.isEmpty())
            message = QStringLiteral("Could not download the audio preview.");

        setError(message);
        setStatus({});
        setPreviewing(false);
        setPreviewingUrl({});
        setPreviewingPath({});
        return;
    }

    emitPreviewReady(path);
}

void MusicSearchManager::finishDownload(
    const QByteArray &output,
    const QByteArray &errorOutput,
    int exitCode
) {
    if (exitCode != 0) {
        setDownloading(false);
        setError(QString::fromUtf8(errorOutput).trimmed());

        if (m_error.isEmpty())
            setError(QStringLiteral("Download failed."));

        setStatus({});
        return;
    }

    const QStringList lines = QString::fromUtf8(output)
        .split(QRegularExpression(QStringLiteral("[\r\n]+")),
               Qt::SkipEmptyParts);

    QString path;

    for (auto iterator = lines.crbegin(); iterator != lines.crend(); ++iterator) {
        const QString candidate = iterator->trimmed();

        if (candidate.isEmpty())
            continue;

        QFileInfo info(candidate);

        if (!info.isAbsolute())
            info = QFileInfo(QDir(m_destinationFolder).filePath(candidate));

        if (info.exists() && info.isFile()) {
            path = info.absoluteFilePath();
            break;
        }
    }

    setDownloading(false);

    if (path.isEmpty()) {
        setError(QStringLiteral("Download finished, but the output file could not be located."));
        setStatus({});
        return;
    }

    setDownloadProgress(100);
    setStatus(QStringLiteral("Download complete"));
    emit downloadFinished(path);
}