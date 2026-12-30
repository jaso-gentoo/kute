
#include "MusicSearchManager.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QCryptographicHash>
#include <QUrl>
#include <QSet>
#include <QTimer>
#include <QCoreApplication>
#include <QImage>

SearchResultsModel::SearchResultsModel(QObject *parent)
    : QAbstractListModel(parent) {
}

int SearchResultsModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid())
        return 0;

    return m_items.size();
}

QVariant SearchResultsModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size())
        return {};

    const QVariantMap item = m_items.at(index.row()).toMap();

    switch (role) {
    case IdentifierRole:
        return item.value(QStringLiteral("identifier"));
    case TitleRole:
        return item.value(QStringLiteral("title"));
    case CreatorRole:
        return item.value(QStringLiteral("creator"));
    case DurationRole:
        return item.value(QStringLiteral("duration"));
    case ThumbnailRole:
        return item.value(QStringLiteral("thumbnail"));
    case ThumbnailWidthRole:
        return item.value(QStringLiteral("thumbnailWidth"));
    case ThumbnailHeightRole:
        return item.value(QStringLiteral("thumbnailHeight"));
    default:
        return {};
    }
}

QHash<int, QByteArray> SearchResultsModel::roleNames() const {
    return {
        {IdentifierRole, "identifier"},
        {TitleRole, "title"},
        {CreatorRole, "creator"},
        {DurationRole, "duration"},
        {ThumbnailRole, "thumbnail"},
        {ThumbnailWidthRole, "thumbnailWidth"},
        {ThumbnailHeightRole, "thumbnailHeight"}
    };
}

int SearchResultsModel::count() const {
    return m_items.size();
}

QVariantList SearchResultsModel::items() const {
    return m_items;
}

QVariantMap SearchResultsModel::itemAt(int index) const {
    if (index < 0 || index >= m_items.size())
        return {};

    return m_items.at(index).toMap();
}

void SearchResultsModel::clear() {
    if (m_items.isEmpty())
        return;

    beginResetModel();
    m_items.clear();
    endResetModel();

    emit countChanged();
}

void SearchResultsModel::replace(const QVariantList &items) {
    beginResetModel();
    m_items = items;
    endResetModel();

    emit countChanged();
}

void SearchResultsModel::append(const QVariantList &items) {
    if (items.isEmpty())
        return;

    const int first = m_items.size();
    const int last = first + items.size() - 1;

    beginInsertRows(QModelIndex(), first, last);

    for (const QVariant &item : items)
        m_items.append(item);

    endInsertRows();

    emit countChanged();
}

MusicSearchManager::MusicSearchManager(QObject *parent)
    : QObject(parent),
      m_results(this) {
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

    m_source = qBound(int(Music),
                      QSettings().value(QStringLiteral("discover/searchSource"), int(Music)).toInt(),
                      int(Both));
}

MusicSearchManager::~MusicSearchManager() {
    cancelSearch();
    m_process.disconnect(this);

    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(2000);
    }
}

SearchResultsModel *MusicSearchManager::results() const {
    return const_cast<SearchResultsModel *>(&m_results);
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

bool MusicSearchManager::hasMoreResults() const {
    return m_hasMoreResults;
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

void MusicSearchManager::setHasMoreResults(bool value) {
    if (m_hasMoreResults == value)
        return;

    m_hasMoreResults = value;
    emit hasMoreResultsChanged();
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
        if (m_operation == Operation::SearchMore &&
            (operation == Operation::Preview ||
             operation == Operation::Download)) {
            m_loadingMore = false;
            m_resumeLoadingMore = true;
            setSearching(false);
        }

        m_operation = Operation::None;
        m_process.kill();
        m_process.waitForFinished(1000);
    }

    m_standardOutput.clear();
    m_standardError.clear();

    QString executableName = QStringLiteral("yt-dlp");

#ifdef Q_OS_WIN
    executableName += QStringLiteral(".exe");
#endif

    QString executable = QDir(
        QCoreApplication::applicationDirPath()
    ).filePath(executableName);

    if (!QFileInfo(executable).isFile())
        executable = QStandardPaths::findExecutable(executableName);

    if (executable.isEmpty()) {
        m_operation = Operation::None;
        m_loadingMore = false;
        setError(QStringLiteral("yt-dlp was not found."));
        setSearching(false);
        setDownloading(false);
        setPreviewing(false);
        setPreviewingUrl({});
        setPreviewingPath({});
        schedulePendingSearchResume();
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

    m_resumeLoadingMore = false;

    if (m_operation == Operation::Preview && !m_previewing)
        stopPreview();

    m_searchQuery = term;
    m_searchOffset = 0;
    m_loadingMore = false;

    setHasMoreResults(false);
    setError({});
    setStatus(QStringLiteral("Searching…"));
    setSearching(true);

    m_results.clear();

    requestSongs(false);
}

void MusicSearchManager::loadMoreResults() {
    if (!m_hasMoreResults || m_downloading || m_searching || m_loadingMore)
        return;

    m_loadingMore = true;

    setError({});
    setStatus(QStringLiteral("Loading more results…"));
    setSearching(true);

    requestSongs(true);
}

void MusicSearchManager::cancelSearch() {
    for (QNetworkReply *reply : std::as_const(m_replies)) {
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }

    m_replies.clear();
}

int MusicSearchManager::searchSource() const {
    return m_source;
}

void MusicSearchManager::setSearchSource(int source) {
    if (source < Music || source > Both || source == m_source)
        return;

    m_source = source;
    QSettings().setValue(QStringLiteral("discover/searchSource"), source);
    emit searchSourceChanged();

    cancelSearch();
    m_loadingMore = false;
    setSearching(false);
    m_continuations[Music].clear();
    m_continuations[Video].clear();
    setHasMoreResults(false);

    if (!m_searchQuery.isEmpty() && !m_downloading)
        search(m_searchQuery);
}

void MusicSearchManager::requestSongs(bool append) {
    cancelSearch();
    m_searchFailure.clear();

    for (int kind : {Music, Video}) {
        m_pages[kind].clear();

        if (!append)
            m_continuations[kind].clear();

        if (m_source != Both && m_source != kind)
            continue;

        if (append && m_continuations[kind].isEmpty())
            continue;

        sendSearchRequest(kind, append);
    }
}

void MusicSearchManager::sendSearchRequest(int kind, bool append) {
    const bool music = kind == Music;

    const QJsonObject client{
        {QStringLiteral("clientName"), music ? QStringLiteral("WEB_REMIX") : QStringLiteral("WEB")},
        {QStringLiteral("clientVersion"),
         music ? QStringLiteral("1.20260707.12.00") : QStringLiteral("2.20260707.00.00")},
        {QStringLiteral("hl"), QStringLiteral("en")}
    };

    QJsonObject body{
        {QStringLiteral("context"), QJsonObject{{QStringLiteral("client"), client}}}
    };

    if (append) {
        body.insert(QStringLiteral("continuation"), m_continuations[kind]);
    } else {
        body.insert(QStringLiteral("query"), m_searchQuery);
        body.insert(QStringLiteral("params"),
                    music ? QStringLiteral("EgWKAQIIAWoKEAoQAxAEEAkQBQ==")
                          : QStringLiteral("EgIQAfABAQ=="));
    }

    const QString host = music ? QStringLiteral("https://music.youtube.com")
                               : QStringLiteral("https://www.youtube.com");

    QNetworkRequest request(QUrl(host + QStringLiteral("/youtubei/v1/search?prettyPrint=false")));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("Origin", host.toUtf8());
    request.setTransferTimeout(15000);

    QNetworkReply *reply = m_network.post(
        request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    m_replies.append(reply);

    connect(reply, &QNetworkReply::finished, this, [this, reply, kind, append]() {
        reply->deleteLater();
        m_replies.removeOne(reply);

        if (reply->error() == QNetworkReply::NoError)
            m_pages[kind] = parseSearchResults(reply->readAll(), kind, m_continuations[kind]);
        else
            m_searchFailure = reply->errorString();

        if (!m_replies.isEmpty())
            return;

        QVariantList page;
        const qsizetype longest = qMax(m_pages[Music].size(), m_pages[Video].size());

        for (qsizetype i = 0; i < longest; ++i) {
            for (int source : {Music, Video}) {
                if (i < m_pages[source].size())
                    page.append(m_pages[source].at(i));
            }
        }

        finishSearch(page, page.isEmpty() ? m_searchFailure : QString(), append);
    });
}

namespace {

void collect(const QJsonValue &value, const QString &renderer,
             QList<QJsonObject> &items, QString &continuation) {
    if (value.isArray()) {
        for (const QJsonValue &child : value.toArray())
            collect(child, renderer, items, continuation);
        return;
    }

    const QJsonObject object = value.toObject();

    for (auto it = object.begin(); it != object.end(); ++it) {
        if (it.key() == renderer)
            items.append(it.value().toObject());
        else if (it.key() == QLatin1String("nextContinuationData"))
            continuation = it.value().toObject().value(QStringLiteral("continuation")).toString();
        else if (it.key() == QLatin1String("continuationCommand"))
            continuation = it.value().toObject().value(QStringLiteral("token")).toString();
        else
            collect(it.value(), renderer, items, continuation);
    }
}

QJsonArray columnRuns(const QJsonObject &song, int column) {
    return song.value(QStringLiteral("flexColumns")).toArray().at(column).toObject()
        .value(QStringLiteral("musicResponsiveListItemFlexColumnRenderer")).toObject()
        .value(QStringLiteral("text")).toObject()
        .value(QStringLiteral("runs")).toArray();
}

QString firstText(const QJsonObject &object, const QString &key) {
    return object.value(key).toObject().value(QStringLiteral("runs")).toArray()
        .at(0).toObject().value(QStringLiteral("text")).toString();
}

int toSeconds(const QString &text) {
    int seconds = 0;
    for (const QString &part : text.split(QLatin1Char(':')))
        seconds = seconds * 60 + part.toInt();
    return seconds;
}

}

QVariantList MusicSearchManager::parseSearchResults(const QByteArray &data, int kind, QString &continuation) const {
    QVariantList found;
    QList<QJsonObject> songs;

    continuation.clear();
    collect(QJsonDocument::fromJson(data).object(),
            kind == Music ? QStringLiteral("musicResponsiveListItemRenderer")
                          : QStringLiteral("videoRenderer"),
            songs, continuation);

    if (kind == Video) {
        for (const QJsonObject &video : songs) {
            const QString id = video.value(QStringLiteral("videoId")).toString();
            const QString title = firstText(video, QStringLiteral("title"));
            const QString length = video.value(QStringLiteral("lengthText")).toObject()
                .value(QStringLiteral("simpleText")).toString();

            if (id.isEmpty() || title.isEmpty())
                continue;

            found.append(QVariantMap{
                {QStringLiteral("identifier"), QStringLiteral("https://www.youtube.com/watch?v=") + id},
                {QStringLiteral("title"), title},
                {QStringLiteral("creator"), firstText(video, QStringLiteral("ownerText"))},
                {QStringLiteral("duration"), toSeconds(length)},
                {QStringLiteral("thumbnail"),
                 QStringLiteral("https://i.ytimg.com/vi/%1/mqdefault.jpg").arg(id)},
                {QStringLiteral("thumbnailWidth"), 320},
                {QStringLiteral("thumbnailHeight"), 180}
            });
        }

        return found;
    }

    static const QRegularExpression timePattern(QStringLiteral("^(\\d+:)?\\d{1,2}:\\d{2}$"));
    static const QRegularExpression sizePattern(QStringLiteral("=w\\d+-h\\d+"));

    for (const QJsonObject &song : songs) {
        const QString id = song.value(QStringLiteral("playlistItemData")).toObject()
            .value(QStringLiteral("videoId")).toString();
        const QString title = columnRuns(song, 0).at(0).toObject()
            .value(QStringLiteral("text")).toString();

        if (id.isEmpty() || title.isEmpty())
            continue;

        QString artist;
        bool artistDone = false;
        int duration = 0;

        for (const QJsonValue &run : columnRuns(song, 1)) {
            const QString text = run.toObject().value(QStringLiteral("text")).toString();

            if (text.contains(QChar(0x2022)))
                artistDone = true;
            else if (timePattern.match(text).hasMatch()) {
                duration = 0;
                for (const QString &part : text.split(QLatin1Char(':')))
                    duration = duration * 60 + part.toInt();
            } else if (!artistDone)
                artist += text;
        }

        const QJsonArray thumbnails = song.value(QStringLiteral("thumbnail")).toObject()
            .value(QStringLiteral("musicThumbnailRenderer")).toObject()
            .value(QStringLiteral("thumbnail")).toObject()
            .value(QStringLiteral("thumbnails")).toArray();

        QString thumbnail = thumbnails.isEmpty()
            ? QString()
            : thumbnails.last().toObject().value(QStringLiteral("url")).toString();
        thumbnail.replace(sizePattern, QStringLiteral("=w544-h544"));

        found.append(QVariantMap{
            {QStringLiteral("identifier"), QStringLiteral("https://music.youtube.com/watch?v=") + id},
            {QStringLiteral("title"), title},
            {QStringLiteral("creator"), artist},
            {QStringLiteral("duration"), duration},
            {QStringLiteral("thumbnail"), thumbnail},
            {QStringLiteral("thumbnailWidth"), 544},
            {QStringLiteral("thumbnailHeight"), 544}
        });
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

    for (const QVariant &entry : m_results.items()) {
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
        schedulePendingSearchResume();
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

    schedulePendingSearchResume();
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
        QStringLiteral("%(artist,uploader|)s:%(meta_artist)s"),
        QStringLiteral("--convert-thumbnails"),
        QStringLiteral("png"),
        QStringLiteral("--ppa"),
        identifier.startsWith(QStringLiteral("https://music."))
            ? QStringLiteral("ThumbnailsConvertor+ffmpeg_o:-vf crop=ih:ih")
            : QStringLiteral("ThumbnailsConvertor+ffmpeg_o:-vf crop=iw:ih"),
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

    schedulePendingSearchResume();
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

    if (operation == Operation::Search || operation == Operation::SearchMore) {
        m_loadingMore = false;
        setSearching(false);
    }

    if (operation == Operation::Download)
        setDownloading(false);

    if (operation == Operation::Preview) {
        setPreviewing(false);
        setPreviewingUrl({});
        setPreviewingPath({});
    }

    schedulePendingSearchResume();
}

void MusicSearchManager::schedulePendingSearchResume() {
    if (!m_resumeLoadingMore)
        return;

    QTimer::singleShot(0, this, [this]() {
        if (!m_resumeLoadingMore ||
            m_operation != Operation::None ||
            m_downloading ||
            m_searching)
            return;

        m_resumeLoadingMore = false;
        loadMoreResults();
    });
}

void MusicSearchManager::finishSearch(
    const QVariantList &page,
    const QString &failure,
    bool append
) {
    m_loadingMore = false;
    setSearching(false);

    if (!failure.isEmpty()) {
        setError(failure);
        setStatus({});
        return;
    }

    if (append) {
        QSet<QString> existingIds;

        for (const QVariant &entry : m_results.items()) {
            existingIds.insert(
                entry.toMap().value(QStringLiteral("identifier")).toString()
            );
        }

        QVariantList newItems;

        for (const QVariant &entry : page) {
            const QString identifier = entry.toMap()
                .value(QStringLiteral("identifier")).toString();

            if (identifier.isEmpty() || existingIds.contains(identifier))
                continue;

            newItems.append(entry);
            existingIds.insert(identifier);
        }

        m_results.append(newItems);
    } else {
        m_results.replace(page);
    }

    setHasMoreResults(!m_continuations[Music].isEmpty() || !m_continuations[Video].isEmpty());

    if (m_results.count() == 0) {
        setStatus(QStringLiteral("No results found"));
    } else if (m_hasMoreResults) {
        setStatus(QStringLiteral("%1 results · Scroll for more").arg(m_results.count()));
    } else {
        setStatus(QStringLiteral("%1 results").arg(m_results.count()));
    }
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

        schedulePendingSearchResume();
        return;
    }

    emitPreviewReady(path);
    schedulePendingSearchResume();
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
        schedulePendingSearchResume();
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
        schedulePendingSearchResume();
        return;
    }

    setDownloadProgress(100);
    setStatus(QStringLiteral("Download complete"));
    emit downloadFinished(path);

    schedulePendingSearchResume();
}

void MusicSearchManager::downloadCover(const QString &identifier, const QString &thumbnail,
                                       const QString &title, const QString &destinationFolder) {
    m_coverFolder = QUrl(destinationFolder).toLocalFile();

    QStringList urls;

    if (identifier.startsWith(QStringLiteral("https://music."))) {
        QString large = thumbnail;
        large.replace(QStringLiteral("=w544-h544"), QStringLiteral("=w1200-h1200"));
        urls << large << thumbnail;
    } else {
        const QString id = identifier.section(QStringLiteral("v="), 1);
        const QString base = QStringLiteral("https://i.ytimg.com/vi/%1/").arg(id);
        urls << base + QStringLiteral("maxresdefault.jpg")
             << base + QStringLiteral("mqdefault.jpg");
    }

    setError({});
    setStatus(QStringLiteral("Downloading cover…"));
    fetchCover(urls, title);
}

void MusicSearchManager::fetchCover(QStringList urls, const QString &title) {
    QNetworkRequest request{QUrl(urls.takeFirst())};
    request.setTransferTimeout(15000);

    QNetworkReply *reply = m_network.get(request);

    connect(reply, &QNetworkReply::finished, this, [this, reply, urls, title]() {
        reply->deleteLater();

        QImage image;
        if (reply->error() != QNetworkReply::NoError || !image.loadFromData(reply->readAll())) {
            if (!urls.isEmpty()) {
                fetchCover(urls, title);
                return;
            }
            setStatus({});
            setError(QStringLiteral("Could not download the cover."));
            return;
        }

        const int side = qMin(image.width(), image.height());
        image = image.copy((image.width() - side) / 2, (image.height() - side) / 2, side, side);

        if (image.save(m_coverFolder))
            setStatus(QStringLiteral("Cover saved: ") + m_coverFolder);
        else
            setError(QStringLiteral("Could not save the cover."));
    });
}