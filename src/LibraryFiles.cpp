#include "Library.h"
#include "LibraryInternal.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QFile>
#include <QImage>
#include <QImageWriter>
#include <QPainter>
#include <QPainterPath>
#include <QCryptographicHash>
#include <QUrl>
#include <QEventLoop>
#include <QTimer>
#include <QMetaObject>
#include <QPointer>
#include <QThread>
#include <QUuid>
#include <QByteArray>
#include <QIODevice>

#include <algorithm>
#include <limits>
#include <memory>
#include <utility>

#include <taglib/fileref.h>
#include <taglib/tiostream.h>
#include <taglib/tbytevector.h>
#include <taglib/tag.h>
#include <taglib/audioproperties.h>
#include <taglib/mpegfile.h>
#include <taglib/id3v2tag.h>
#include <taglib/attachedpictureframe.h>
#include <taglib/flacfile.h>
#include <taglib/flacpicture.h>
#include <taglib/unsynchronizedlyricsframe.h>
#include <taglib/textidentificationframe.h>
#include <taglib/xiphcomment.h>
#include <taglib/mp4file.h>
#include <taglib/mp4tag.h>
#include <taglib/mp4item.h>
#include <taglib/mp4coverart.h>

namespace {

template <typename Class, typename Return, typename A0, typename A1, typename A2>
auto tagLibInsertTypes(Return (Class::*)(A0, A1, A2)) -> std::pair<A1, A2>;

template <typename Class, typename Return, typename A0, typename A1>
auto tagLibRemoveBlockTypes(Return (Class::*)(A0, A1)) -> std::pair<A0, A1>;

using TagLibInsertTypes =
    decltype(tagLibInsertTypes(&TagLib::IOStream::insert));

using TagLibRemoveBlockTypes =
    decltype(tagLibRemoveBlockTypes(&TagLib::IOStream::removeBlock));

class QFileTagLibStream : public TagLib::IOStream {
public:
    explicit QFileTagLibStream(const QString &path, bool writable = false)
        : m_file(path) {
        QString name = QFileInfo(path).fileName();

        if (name.isEmpty())
            name = QStringLiteral("audio.mp3");

        m_name = name.toUtf8();

        if (writable && m_file.open(QIODevice::ReadWrite)) {
            m_writable = true;
        } else if (!m_file.open(QIODevice::ReadOnly)) {
            m_file.close();
        }
    }

    TagLib::FileName name() const override {
        return m_name.constData();
    }

    TagLib::ByteVector readBlock(size_t length) override {
        if (!m_file.isOpen())
            return {};

        const size_t maxLength =
            static_cast<size_t>(std::numeric_limits<unsigned int>::max());

        const size_t actualLength = std::min(length, maxLength);
        const QByteArray data = m_file.read(static_cast<qint64>(actualLength));

        return TagLib::ByteVector(
            data.constData(),
            static_cast<unsigned int>(data.size())
        );
    }

    void writeBlock(const TagLib::ByteVector &data) override {
        if (!ensureWritable())
            return;

        m_file.write(data.data(), static_cast<qint64>(data.size()));
    }

    void insert(const TagLib::ByteVector &data,
                TagLibInsertTypes::first_type start,
                TagLibInsertTypes::second_type replace = 0) override {
        if (!ensureWritable())
            return;

        const qint64 oldSize = m_file.size();
        const qint64 position = qBound<qint64>(
            0,
            static_cast<qint64>(start),
            oldSize
        );

        const qint64 replaceLength = qBound<qint64>(
            0,
            static_cast<qint64>(replace),
            oldSize - position
        );

        if (!m_file.seek(position + replaceLength))
            return;

        const QByteArray tail = m_file.readAll();

        if (!m_file.seek(position))
            return;

        const qint64 dataSize = static_cast<qint64>(data.size());

        if (m_file.write(data.data(), dataSize) != dataSize)
            return;

        if (!tail.isEmpty() && m_file.write(tail) != tail.size())
            return;

        m_file.resize(position + dataSize + tail.size());
    }

    void removeBlock(TagLibRemoveBlockTypes::first_type start = 0,
                     TagLibRemoveBlockTypes::second_type length = 0) override {
        if (!ensureWritable())
            return;

        const qint64 oldSize = m_file.size();
        const qint64 position = qBound<qint64>(
            0,
            static_cast<qint64>(start),
            oldSize
        );

        const qint64 removeLength = qBound<qint64>(
            0,
            static_cast<qint64>(length),
            oldSize - position
        );

        if (!m_file.seek(position + removeLength))
            return;

        const QByteArray tail = m_file.readAll();

        if (!m_file.seek(position))
            return;

        if (!tail.isEmpty() && m_file.write(tail) != tail.size())
            return;

        m_file.resize(position + tail.size());
    }

    bool readOnly() const override {
        return !m_file.isOpen() || !m_writable;
    }

    bool isOpen() const override {
        return m_file.isOpen();
    }

    void seek(long offset, Position position = Beginning) override {
        if (!m_file.isOpen())
            return;

        qint64 base = 0;

        if (position == Current)
            base = m_file.pos();
        else if (position == End)
            base = m_file.size();

        const qint64 target = base + static_cast<qint64>(offset);

        if (target >= 0)
            m_file.seek(target);
    }

    void clear() override {
        if (m_file.isOpen())
            m_file.seek(0);
    }

    long tell() const override {
        if (!m_file.isOpen())
            return 0;

        return static_cast<long>(m_file.pos());
    }

    long length() override {
        if (!m_file.isOpen())
            return 0;

        return static_cast<long>(m_file.size());
    }

    void truncate(long length) override {
        if (!ensureWritable())
            return;

        if (length >= 0)
            m_file.resize(static_cast<qint64>(length));
    }

private:
    bool ensureWritable() {
        if (!m_file.isOpen())
            return false;

        if (m_writable)
            return true;

        const qint64 oldPosition = m_file.pos();
        m_file.close();

        if (m_file.open(QIODevice::ReadWrite)) {
            m_writable = true;
            m_file.seek(oldPosition);
            return true;
        }

        if (m_file.open(QIODevice::ReadOnly))
            m_file.seek(qBound<qint64>(0, oldPosition, m_file.size()));

        return false;
    }

    QFile m_file;
    QByteArray m_name;
    bool m_writable = false;
};

class OpenedTagLibFile {
public:
    explicit OpenedTagLibFile(const QString &path, bool writable = false) {
        if (QUrl(path).scheme() == QStringLiteral("content")) {
            m_stream = std::make_unique<QFileTagLibStream>(
                path,
                writable
            );

            if (m_stream->isOpen())
                m_file = TagLib::FileRef(m_stream.get());
        } else {
            m_file = makeFileRef(path);
        }
    }

    TagLib::FileRef &ref() {
        return m_file;
    }

private:
    std::unique_ptr<QFileTagLibStream> m_stream;
    TagLib::FileRef m_file;
};

bool unloadPlayerSource(QMediaPlayer *player, int timeoutMs = 3000) {
    if (!player)
        return false;

    player->stop();

    if (player->mediaStatus() == QMediaPlayer::NoMedia &&
        player->source().isEmpty() &&
        !player->sourceDevice()) {
        return true;
    }

    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);

    const QMetaObject::Connection statusConnection =
        QObject::connect(
            player,
            &QMediaPlayer::mediaStatusChanged,
            &loop,
            [&loop](QMediaPlayer::MediaStatus status) {
                if (status == QMediaPlayer::NoMedia)
                    loop.quit();
            }
        );

    const QMetaObject::Connection timeoutConnection =
        QObject::connect(
            &timer,
            &QTimer::timeout,
            &loop,
            &QEventLoop::quit
        );

    player->setSource(QUrl());

    if (player->mediaStatus() != QMediaPlayer::NoMedia) {
        timer.start(timeoutMs);
        loop.exec();
    }

    QObject::disconnect(statusConnection);
    QObject::disconnect(timeoutConnection);

    const auto devices = player->findChildren<QFile *>(
        QStringLiteral("kuteContentSource")
    );

    for (QFile *device : devices) {
        device->close();
        delete device;
    }

    return player->mediaStatus() == QMediaPlayer::NoMedia;
}

QString createSquareCoverFile(const QString &sourcePath,
                              qreal left,
                              qreal top,
                              qreal size,
                              const QString &outputPath) {
    if (sourcePath.isEmpty() || outputPath.isEmpty())
        return QString();

    QImage source;
    if (!source.load(sourcePath))
        return QString();

    if (source.isNull() || source.width() <= 0 || source.height() <= 0)
        return QString();

    const qreal maxCropSize = qreal(qMin(source.width(), source.height()));
    const qreal cropSize = qBound<qreal>(1.0, size, maxCropSize);
    const qreal maxLeft = qreal(source.width()) - cropSize;
    const qreal maxTop = qreal(source.height()) - cropSize;
    const qreal cropLeft = qBound<qreal>(0.0, left, maxLeft);
    const qreal cropTop = qBound<qreal>(0.0, top, maxTop);

    QImage result(1024, 1024, QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);

    QPainter painter(&result);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.drawImage(
        QRectF(0, 0, 1024, 1024),
        source,
        QRectF(cropLeft, cropTop, cropSize, cropSize)
    );
    painter.end();

    if (!QDir().mkpath(QFileInfo(outputPath).absolutePath()))
        return QString();

    QFile::remove(outputPath);

    QImageWriter writer(outputPath, "png");
    writer.setCompression(1);

    if (!writer.write(result)) {
        QFile::remove(outputPath);
        return QString();
    }

    return outputPath;
}

}

void Library::extractImages(const QString &filePath,
                            QString &coverOut,
                            QString &thumbOut) const {
    const QString hash = QString::fromLatin1(
        QCryptographicHash::hash(
            filePath.toUtf8(),
            QCryptographicHash::Md5
        ).toHex()
    );

    const QString coverPath = coverCacheDir() + "/" + hash + ".jpg";
    const QString thumbPath = thumbCacheDir() + "/" + hash + ".png";

    if (QFile::exists(coverPath) && QFile::exists(thumbPath)) {
        coverOut = coverPath;
        thumbOut = thumbPath;
        return;
    }

    QByteArray data;

    {
        StderrSilencer silencer;
        OpenedTagLibFile opened(filePath);
        TagLib::FileRef &f = opened.ref();

        if (f.isNull() || !f.file())
            return;

        TagLib::File *file = f.file();

        if (auto *mpeg = dynamic_cast<TagLib::MPEG::File *>(file)) {
            if (auto *tag = mpeg->ID3v2Tag()) {
                const auto list = tag->frameList("APIC");

                if (!list.isEmpty()) {
                    if (auto *pic = dynamic_cast<TagLib::ID3v2::AttachedPictureFrame *>(list.front())) {
                        data = QByteArray(
                            pic->picture().data(),
                            pic->picture().size()
                        );
                    }
                }
            }
        } else if (auto *flac = dynamic_cast<TagLib::FLAC::File *>(file)) {
            const auto pics = flac->pictureList();

            if (!pics.isEmpty()) {
                const auto *pic = pics.front();
                data = QByteArray(
                    pic->data().data(),
                    pic->data().size()
                );
            }
        } else if (auto *mp4 = dynamic_cast<TagLib::MP4::File *>(file)) {
            if (mp4->tag()) {
                const auto covers =
                    mp4->tag()->item("covr").toCoverArtList();

                if (!covers.isEmpty()) {
                    const auto &pic = covers.front();
                    data = QByteArray(
                        pic.data().data(),
                        pic.data().size()
                    );
                }
            }
        }
    }

    if (data.isEmpty())
        return;

    QImage src;
    if (!src.loadFromData(data))
        return;

    if (!QFile::exists(coverPath)) {
        QImage cover = (src.width() > 500 || src.height() > 500)
            ? src.scaled(
                500,
                500,
                Qt::KeepAspectRatio,
                Qt::SmoothTransformation
            )
            : src;

        if (cover.save(coverPath, "JPEG", 88))
            coverOut = coverPath;
    } else {
        coverOut = coverPath;
    }

    if (!QFile::exists(thumbPath)) {
        const int sz = 256;

        QImage t = src.scaled(
            sz,
            sz,
            Qt::KeepAspectRatioByExpanding,
            Qt::SmoothTransformation
        );

        const int x = (t.width() - sz) / 2;
        const int y = (t.height() - sz) / 2;
        t = t.copy(x, y, sz, sz);

        QImage rounded(sz, sz, QImage::Format_ARGB32);
        rounded.fill(Qt::transparent);

        QPainter p(&rounded);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);

        QPainterPath path;
        path.addRoundedRect(0, 0, sz, sz, 44, 44);
        p.setClipPath(path);
        p.drawImage(0, 0, t);
        p.end();

        if (rounded.save(thumbPath, "PNG"))
            thumbOut = thumbPath;
    } else {
        thumbOut = thumbPath;
    }
}

QString Library::metaCachePath() const {
    return kuteConfigDir() + "/meta_cache.json";
}

void Library::loadMetaCache() {
    m_metaCache.clear();

    QFile f(metaCachePath());
    if (!f.open(QIODevice::ReadOnly))
        return;

    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);

    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return;

    const QJsonObject files = doc.object().value("files").toObject();

    for (auto it = files.begin(); it != files.end(); ++it) {
        const QJsonObject o = it.value().toObject();

        CachedMeta c;
        c.mtime = qint64(o.value("mtime").toDouble());
        c.size = qint64(o.value("size").toDouble());
        c.title = o.value("title").toString();
        c.artist = o.value("artist").toString();
        c.album = o.value("album").toString();
        c.durationMs = qint64(o.value("durationMs").toDouble());
        c.bitrate = o.value("bitrate").toInt();
        c.sampleRate = o.value("sampleRate").toInt();
        c.channels = o.value("channels").toInt();
        c.year = o.value("year").toInt();

        m_metaCache.insert(it.key(), c);
    }
}

void Library::saveMetaCache() {
    if (!m_metaCacheDirty)
        return;

    m_metaCacheDirty = false;

    QJsonObject files;

    for (auto it = m_metaCache.begin(); it != m_metaCache.end(); ++it) {
        QJsonObject o;
        o["mtime"] = double(it->mtime);
        o["size"] = double(it->size);
        o["title"] = it->title;
        o["artist"] = it->artist;
        o["album"] = it->album;
        o["durationMs"] = double(it->durationMs);
        o["bitrate"] = it->bitrate;
        o["sampleRate"] = it->sampleRate;
        o["channels"] = it->channels;
        o["year"] = it->year;

        files[it.key()] = o;
    }

    QJsonObject root;
    root["version"] = 1;
    root["files"] = files;

    QDir().mkpath(QFileInfo(metaCachePath()).absolutePath());

    QFile f(metaCachePath());

    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    }
}

void Library::scheduleMetaCacheSave() {
    if (m_metaSaveTimer)
        m_metaSaveTimer->start();
}

void Library::updateFolderWatcher() {
    if (!m_folderWatcher)
        return;

    const QStringList oldDirs = m_folderWatcher->directories();

    if (!oldDirs.isEmpty())
        m_folderWatcher->removePaths(oldDirs);

    if (QUrl(m_folder).scheme() == QStringLiteral("content"))
        return;

    if (m_folder.isEmpty() || !QDir(m_folder).exists())
        return;

    QStringList dirs;
    dirs.append(m_folder);

    QDirIterator dit(
        m_folder,
        QDir::Dirs | QDir::NoDotAndDotDot,
        QDirIterator::Subdirectories
    );

    while (dit.hasNext())
        dirs.append(dit.next());

    if (!dirs.isEmpty())
        m_folderWatcher->addPaths(dirs);
}

Track Library::loadOrParseTrack(const QString &path) {
    Track t;
    t.path = path;

    const QFileInfo info(path);

    t.fileSize = info.size();
    t.format = info.suffix().toUpper();

    const qint64 mtime = info.lastModified().toMSecsSinceEpoch();

    auto it = m_metaCache.find(path);

    if (it != m_metaCache.end() &&
        it->mtime == mtime &&
        it->size == t.fileSize) {
        const CachedMeta &c = it.value();

        t.title = c.title;
        t.artist = c.artist;
        t.album = c.album;
        t.durationMs = c.durationMs;
        t.bitrate = c.bitrate;
        t.sampleRate = c.sampleRate;
        t.channels = c.channels;
        t.year = c.year;

        extractImages(path, t.cover, t.thumb);
        return t;
    }

    {
        StderrSilencer silencer;

        OpenedTagLibFile opened(path);
        TagLib::FileRef &f = opened.ref();

        if (!f.isNull() && f.tag()) {
            TagLib::Tag *tag = f.tag();

            const QString tagTitle =
                QString::fromUtf8(tag->title().to8Bit(true).c_str());

            const QString tagArtist =
                QString::fromUtf8(tag->artist().to8Bit(true).c_str());

            const QString tagAlbum =
                QString::fromUtf8(tag->album().to8Bit(true).c_str());

            t.title = tagTitle.isEmpty()
                ? info.completeBaseName()
                : tagTitle.trimmed();

            t.artist = tagArtist.isEmpty()
                ? QStringLiteral("Unknown Artist")
                : tagArtist.trimmed();

            t.album = tagAlbum.isEmpty()
                ? QStringLiteral("Unknown Album")
                : tagAlbum.trimmed();

            t.year = tag->year();

            if (f.audioProperties()) {
                t.durationMs =
                    f.audioProperties()->lengthInMilliseconds();

                t.bitrate = f.audioProperties()->bitrate();
                t.sampleRate = f.audioProperties()->sampleRate();
                t.channels = f.audioProperties()->channels();
            }
        } else {
            t.title = info.completeBaseName();
            t.artist = QStringLiteral("Unknown Artist");
            t.album = QStringLiteral("Unknown Album");
        }
    }

    CachedMeta c;
    c.mtime = mtime;
    c.size = t.fileSize;
    c.title = t.title;
    c.artist = t.artist;
    c.album = t.album;
    c.durationMs = t.durationMs;
    c.bitrate = t.bitrate;
    c.sampleRate = t.sampleRate;
    c.channels = t.channels;
    c.year = t.year;

    m_metaCache.insert(path, c);
    m_metaCacheDirty = true;
    scheduleMetaCacheSave();

    extractImages(path, t.cover, t.thumb);
    return t;
}

void Library::loadFolder(const QString &path) {
    QString localPath = path;

    if (localPath.startsWith("file://"))
        localPath = QUrl(localPath).toLocalFile();

    if (localPath.isEmpty() || !QDir(localPath).exists())
        return;

    const QStringList filters = {
        "*.mp3", "*.flac", "*.ogg", "*.opus",
        "*.wav", "*.m4a", "*.aac"
    };

    m_allTracks.clear();

    QDirIterator it(
        localPath,
        filters,
        QDir::Files,
        QDirIterator::Subdirectories
    );

    while (it.hasNext()) {
        const QString filePath = it.next();
        m_allTracks.append(loadOrParseTrack(filePath));
    }

    m_player->stop();
    m_pendingPlay = false;
    m_playRetries = 0;

    m_folder = localPath;
    m_currentIndex = -1;
    m_currentTrack = Track();
    m_intentPlaying = false;

    m_filterArtist.clear();
    m_filterAlbum.clear();
    m_filterText.clear();
    m_searchQuery.clear();

    m_editMode = false;
    m_showOnlyLiked = false;

    const bool hadActivePlaylist = !m_activePlaylistId.isEmpty();

    m_playlists.clear();
    m_activePlaylistId.clear();
    m_playbackPlaylistId.clear();
    m_playlistTracks.clear();

    if (m_playlistsProxy)
        m_playlistsProxy->setFilterFixedString(QString());

    migrateLegacyPlaylists();
    migrateLegacyPlaylistOrder();
    migrateLegacyLiked();

    m_likedPaths.clear();
    loadLiked();

    m_likedRevision++;
    emit likedChanged();

    m_customOrder.clear();
    loadPlaylistOrder();

    loadPlaylists();

    rebuildArtists();
    rebuildAlbums();
    sortAndApply(false);

    m_searchResults.clear();

    if (hadActivePlaylist)
        emit activePlaylistChanged();

    m_settings->setValue("library/folder", localPath);

    updateFolderWatcher();

    emit folderChanged();
    emit trackCountChanged();
    emit currentChanged();
    emit filterArtistChanged();
    emit filterAlbumChanged();
    emit filterTextChanged();
    emit searchQueryChanged();
    emit editModeChanged();
    emit showOnlyLikedChanged();

    schedulePresence();
}

void Library::applyFileRename(const QString &oldPath,
                              const QString &newPath) {
    bool customChanged = false;

    for (QString &p : m_customOrder) {
        if (p == oldPath) {
            p = newPath;
            customChanged = true;
        }
    }

    if (customChanged)
        savePlaylistOrderNow();

    bool playlistsDirty = false;

    for (Playlist &pl : m_playlists) {
        for (QString &t : pl.tracks) {
            if (t == oldPath) {
                t = newPath;
                playlistsDirty = true;
            }
        }
    }

    if (playlistsDirty) {
        savePlaylists();
        refreshPlaylistModel();
        emit playlistsChanged();
    }

    if (m_likedPaths.contains(oldPath)) {
        m_likedPaths.remove(oldPath);
        m_likedPaths.insert(newPath);
        m_likedRevision++;

        emit likedChanged();

        if (m_likedSaveTimer)
            m_likedSaveTimer->start();
    }

    auto metaIt = m_metaCache.find(oldPath);

    if (metaIt != m_metaCache.end()) {
        CachedMeta c = metaIt.value();
        m_metaCache.erase(metaIt);
        m_metaCache.insert(newPath, c);

        m_metaCacheDirty = true;
        scheduleMetaCacheSave();
    }

    auto offsetIt = m_lrcOffsets.find(oldPath);

    if (offsetIt != m_lrcOffsets.end()) {
        const double off = offsetIt.value();

        m_lrcOffsets.remove(oldPath);
        m_lrcOffsets.insert(newPath, off);

        m_offsetRevision++;
        emit offsetRevisionChanged();

        if (m_offsetSaveTimer)
            m_offsetSaveTimer->start();
    }

    const QString oldHash = QString::fromLatin1(
        QCryptographicHash::hash(
            oldPath.toUtf8(),
            QCryptographicHash::Md5
        ).toHex()
    );

    QFile::remove(coverCacheDir() + "/" + oldHash + ".jpg");
    QFile::remove(thumbCacheDir() + "/" + oldHash + ".png");

    for (Track &t : m_allTracks) {
        if (t.path == oldPath) {
            t.path = newPath;
            t.cover.clear();
            t.thumb.clear();

            extractImages(newPath, t.cover, t.thumb);
            break;
        }
    }

    if (m_currentTrack.path == oldPath) {
        m_currentTrack.path = newPath;
        m_currentTrack.cover.clear();
        m_currentTrack.thumb.clear();

        extractImages(
            newPath,
            m_currentTrack.cover,
            m_currentTrack.thumb
        );
    }

    if (!m_activePlaylistId.isEmpty())
        rebuildPlaylistTracks();

    m_coverVersion++;
    emit coverVersionChanged();
    emit currentChanged();
}

bool Library::saveMetadata(int index,
                           const QString &title,
                           const QString &artist,
                           const QString &album,
                           const QString &coverSourcePath,
                           const QString &newFileName) {
    if (index < 0 || index >= m_tracks.count())
        return false;

    const Track *oldPtr = m_tracks.at(index);

    if (!oldPtr)
        return false;

    const Track old = *oldPtr;
    QString path = old.path;

    const bool wasCurrent = (index == m_currentIndex);
    const bool wasPlaying = isPlaying();
    const qint64 savedPos = wasCurrent ? m_player->position() : 0;

    const QString finalAlbum = album.isEmpty()
        ? QStringLiteral("Unknown Album")
        : album;

    const QString trimmedName = newFileName.trimmed();
    bool playerUnloaded = false;

    if (!trimmedName.isEmpty()) {
        const QString oldBase = QFileInfo(path).fileName();

        if (trimmedName != oldBase) {
            if (trimmedName.contains(QChar(0x2F)) ||
                trimmedName.contains(QChar(0x5C)) ||
                trimmedName.contains(QChar(0x3A))) {
                qWarning() << "saveMetadata: invalid chars in new filename";
                return false;
            }

            QString newName = trimmedName;

            if (!newName.contains(QChar(0x2E))) {
                const QString suffix = QFileInfo(path).suffix();

                if (!suffix.isEmpty())
                    newName += "." + suffix;
            }

            const QString newPath =
                QFileInfo(path).absolutePath() + "/" + newName;

            if (QFile::exists(newPath)) {
                qWarning() << "saveMetadata: rename target exists" << newPath;
                return false;
            }

            if (wasCurrent) {
                if (!unloadPlayerSource(m_player)) {
                    qWarning() << "saveMetadata: cannot unload current media before rename";
                    restorePlayer(path, savedPos, wasPlaying);
                    return false;
                }

                playerUnloaded = true;
                m_intentPlaying = false;
                m_pendingPlay = false;
            }

            if (!QFile::rename(path, newPath)) {
                qWarning() << "saveMetadata: rename failed"
                           << path << "->" << newPath;

                if (wasCurrent)
                    restorePlayer(path, savedPos, wasPlaying);

                return false;
            }

            applyFileRename(path, newPath);
            path = newPath;

            Track copy = old;
            copy.path = path;

            m_tracks.updateTrack(index, copy);
        }
    }

    if (wasCurrent && !playerUnloaded) {
        if (!unloadPlayerSource(m_player)) {
            qWarning() << "saveMetadata: cannot unload current media before writing tags";
            restorePlayer(path, savedPos, wasPlaying);
            return false;
        }

        playerUnloaded = true;
        m_intentPlaying = false;
        m_pendingPlay = false;
    }

    const QString normalizedCover = normalizeLocalPath(coverSourcePath);
    const bool wantCover = !normalizedCover.isEmpty();

    bool ok = false;

    {
        StderrSilencer silencer;

        OpenedTagLibFile opened(path, true);
        TagLib::FileRef &fr = opened.ref();

        if (fr.isNull() || !fr.file()) {
            qWarning() << "saveMetadata: cannot open file" << path;

            if (wasCurrent)
                restorePlayer(path, savedPos, wasPlaying);

            return false;
        }

        TagLib::File *file = fr.file();

        if (auto *mpeg = dynamic_cast<TagLib::MPEG::File *>(file)) {
            TagLib::ID3v2::Tag *tag = mpeg->ID3v2Tag(true);

            if (!title.isEmpty())
                tag->setTitle(toTaglib(title));

            if (!artist.isEmpty())
                tag->setArtist(toTaglib(artist));

            tag->setAlbum(toTaglib(finalAlbum));

            if (wantCover) {
                QFile img(normalizedCover);

                if (img.open(QIODevice::ReadOnly)) {
                    const QByteArray data = img.readAll();

                    QString mime = "image/jpeg";

                    if (normalizedCover.endsWith(".png", Qt::CaseInsensitive))
                        mime = "image/png";
                    else if (normalizedCover.endsWith(".webp", Qt::CaseInsensitive))
                        mime = "image/webp";

                    tag->removeFrames("APIC");

                    auto *frame =
                        new TagLib::ID3v2::AttachedPictureFrame;

                    frame->setMimeType(mime.toStdString());

                    frame->setType(
                        TagLib::ID3v2::AttachedPictureFrame::FrontCover
                    );

                    frame->setPicture(
                        TagLib::ByteVector(
                            data.constData(),
                            static_cast<unsigned int>(data.size())
                        )
                    );

                    tag->addFrame(frame);
                }
            }

            ok = mpeg->save();
        } else if (auto *flac = dynamic_cast<TagLib::FLAC::File *>(file)) {
            if (flac->tag()) {
                if (!title.isEmpty())
                    flac->tag()->setTitle(toTaglib(title));

                if (!artist.isEmpty())
                    flac->tag()->setArtist(toTaglib(artist));

                flac->tag()->setAlbum(toTaglib(finalAlbum));
            }

            if (wantCover) {
                QFile img(normalizedCover);

                if (img.open(QIODevice::ReadOnly)) {
                    const QByteArray data = img.readAll();

                    QString mime = "image/jpeg";

                    if (normalizedCover.endsWith(".png", Qt::CaseInsensitive))
                        mime = "image/png";

                    flac->removePictures();

                    auto *pic = new TagLib::FLAC::Picture;

                    pic->setMimeType(mime.toStdString());
                    pic->setType(TagLib::FLAC::Picture::FrontCover);

                    pic->setData(
                        TagLib::ByteVector(
                            data.constData(),
                            static_cast<unsigned int>(data.size())
                        )
                    );

                    flac->addPicture(pic);
                }
            }

            ok = flac->save();
        } else if (auto *mp4 = dynamic_cast<TagLib::MP4::File *>(file)) {
            TagLib::MP4::Tag *tag = mp4->tag();

            if (!tag) {
                if (wasCurrent)
                    restorePlayer(path, savedPos, wasPlaying);

                return false;
            }

            if (!title.isEmpty())
                tag->setTitle(toTaglib(title));

            if (!artist.isEmpty())
                tag->setArtist(toTaglib(artist));

            tag->setAlbum(toTaglib(finalAlbum));

            if (wantCover) {
                QFile img(normalizedCover);

                if (img.open(QIODevice::ReadOnly)) {
                    const QByteArray data = img.readAll();

                    TagLib::MP4::CoverArt::Format format =
                        TagLib::MP4::CoverArt::JPEG;

                    if (normalizedCover.endsWith(".png", Qt::CaseInsensitive))
                        format = TagLib::MP4::CoverArt::PNG;
                    else if (normalizedCover.endsWith(".gif", Qt::CaseInsensitive))
                        format = TagLib::MP4::CoverArt::GIF;
                    else if (normalizedCover.endsWith(".bmp", Qt::CaseInsensitive))
                        format = TagLib::MP4::CoverArt::BMP;

                    TagLib::MP4::CoverArtList covers;

                    covers.append(
                        TagLib::MP4::CoverArt(
                            format,
                            TagLib::ByteVector(
                                data.constData(),
                                static_cast<unsigned int>(data.size())
                            )
                        )
                    );

                    tag->setItem("covr", TagLib::MP4::Item(covers));
                }
            }

            ok = mp4->save();
        } else {
            TagLib::Tag *tag = file->tag();

            if (!tag) {
                if (wasCurrent)
                    restorePlayer(path, savedPos, wasPlaying);

                return false;
            }

            if (!title.isEmpty())
                tag->setTitle(toTaglib(title));

            if (!artist.isEmpty())
                tag->setArtist(toTaglib(artist));

            tag->setAlbum(toTaglib(finalAlbum));
            ok = file->save();
        }
    }

    if (!ok) {
        qWarning() << "saveMetadata: TagLib save() failed for" << path;

        if (wasCurrent)
            restorePlayer(path, savedPos, wasPlaying);

        return false;
    }

    const QString hash = QString::fromLatin1(
        QCryptographicHash::hash(
            path.toUtf8(),
            QCryptographicHash::Md5
        ).toHex()
    );

    if (wantCover) {
        QFile::remove(coverCacheDir() + "/" + hash + ".jpg");
        QFile::remove(thumbCacheDir() + "/" + hash + ".png");
    }

    Track updated = old;
    updated.path = path;

    if (!title.isEmpty())
        updated.title = title;

    if (!artist.isEmpty())
        updated.artist = artist;

    updated.album = finalAlbum;

    QString newCover;
    QString newThumb;

    extractImages(path, newCover, newThumb);

    updated.cover = newCover;
    updated.thumb = newThumb;

    {
        const QFileInfo fi(path);

        CachedMeta c;
        c.mtime = fi.lastModified().toMSecsSinceEpoch();
        c.size = fi.size();
        c.title = updated.title;
        c.artist = updated.artist;
        c.album = updated.album;
        c.durationMs = updated.durationMs;
        c.bitrate = updated.bitrate;
        c.sampleRate = updated.sampleRate;
        c.channels = updated.channels;
        c.year = updated.year;

        m_metaCache.insert(path, c);
        scheduleMetaCacheSave();
    }

    for (auto &t : m_allTracks) {
        if (t.path == path) {
            t = updated;
            break;
        }
    }

    m_tracks.updateTrack(index, updated);

    if (wasCurrent)
        m_currentTrack = updated;

    if (!m_activePlaylistId.isEmpty())
        rebuildPlaylistTracks();

    if (wasCurrent)
        restorePlayer(path, savedPos, wasPlaying);

    rebuildArtists();
    rebuildAlbums();

    emit currentChanged();

    if (wantCover) {
        m_coverVersion++;
        emit coverVersionChanged();
    }

    return true;
}

QString Library::createSquareCover(const QString &sourcePath,
                                   qreal left,
                                   qreal top,
                                   qreal size) {
    const QString normalizedPath = normalizeLocalPath(sourcePath);

    if (normalizedPath.isEmpty())
        return QString();

    const QString outputPath = coverCacheDir()
        + "/crop-selection-"
        + QUuid::createUuid().toString(QUuid::WithoutBraces)
        + ".png";

    return createSquareCoverFile(
        normalizedPath,
        left,
        top,
        size,
        outputPath
    );
}

void Library::createSquareCoverAsync(const QString &sourcePath,
                                     qreal left,
                                     qreal top,
                                     qreal size,
                                     int requestId) {
    const QString normalizedPath = normalizeLocalPath(sourcePath);

    const QString outputPath = coverCacheDir()
        + "/crop-selection-"
        + QUuid::createUuid().toString(QUuid::WithoutBraces)
        + ".png";

    QPointer<Library> self(this);

    QThread *worker = QThread::create(
        [self, normalizedPath, left, top, size, outputPath, requestId]() {
            const QString result = createSquareCoverFile(
                normalizedPath,
                left,
                top,
                size,
                outputPath
            );

            if (!self) {
                if (!result.isEmpty())
                    QFile::remove(result);

                return;
            }

            const bool queued = QMetaObject::invokeMethod(
                self.data(),
                [self, requestId, result]() {
                    if (self) {
                        emit self->squareCoverCreated(requestId, result);
                    } else if (!result.isEmpty()) {
                        QFile::remove(result);
                    }
                },
                Qt::QueuedConnection
            );

            if (!queued && !result.isEmpty())
                QFile::remove(result);
        }
    );

    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

void Library::discardSquareCover(const QString &path) {
    const QString normalizedPath = normalizeLocalPath(path);

    if (normalizedPath.isEmpty())
        return;

    const QFileInfo info(normalizedPath);

    if (!info.exists() || !info.isFile() || info.isSymLink())
        return;

    if (!info.fileName().startsWith("crop-selection-") ||
        info.suffix().compare("png", Qt::CaseInsensitive) != 0) {
        return;
    }

    const QString cacheDirectory =
        QDir::cleanPath(QFileInfo(coverCacheDir()).absoluteFilePath());

    const QString targetDirectory =
        QDir::cleanPath(info.absolutePath());

    if (targetDirectory != cacheDirectory)
        return;

    QFile::remove(normalizedPath);
}

bool Library::removeCurrentCover() {
    if (m_currentTrack.path.isEmpty())
        return false;

    const QString path = m_currentTrack.path;

    const bool wasPlaying = isPlaying();
    const qint64 savedPos = m_player->position();

    if (!unloadPlayerSource(m_player)) {
        qWarning() << "removeCurrentCover: cannot unload current media";
        restorePlayer(path, savedPos, wasPlaying);
        return false;
    }

    m_intentPlaying = false;
    m_pendingPlay = false;

    bool ok = false;

    {
        StderrSilencer silencer;

        OpenedTagLibFile opened(path, true);
        TagLib::FileRef &fr = opened.ref();

        if (!fr.isNull() && fr.file()) {
            TagLib::File *file = fr.file();

            if (auto *mpeg = dynamic_cast<TagLib::MPEG::File *>(file)) {
                if (auto *tag = mpeg->ID3v2Tag()) {
                    tag->removeFrames("APIC");
                    ok = mpeg->save();
                }
            } else if (auto *flac = dynamic_cast<TagLib::FLAC::File *>(file)) {
                flac->removePictures();
                ok = flac->save();
            } else if (auto *mp4 = dynamic_cast<TagLib::MP4::File *>(file)) {
                if (auto *tag = mp4->tag()) {
                    tag->removeItem("covr");
                    ok = mp4->save();
                }
            }
        }
    }

    if (!ok) {
        qWarning() << "removeCurrentCover: failed for" << path;
        restorePlayer(path, savedPos, wasPlaying);
        return false;
    }

    const QString hash = QString::fromLatin1(
        QCryptographicHash::hash(
            path.toUtf8(),
            QCryptographicHash::Md5
        ).toHex()
    );

    QFile::remove(coverCacheDir() + "/" + hash + ".jpg");
    QFile::remove(thumbCacheDir() + "/" + hash + ".png");

    for (auto &t : m_allTracks) {
        if (t.path == path) {
            t.cover.clear();
            t.thumb.clear();
            break;
        }
    }

    for (int i = 0; i < m_tracks.count(); ++i) {
        const Track *tt = m_tracks.at(i);

        if (tt && tt->path == path) {
            Track copy = *tt;
            copy.cover.clear();
            copy.thumb.clear();

            m_tracks.updateTrack(i, copy);
            break;
        }
    }

    m_currentTrack.cover.clear();
    m_currentTrack.thumb.clear();

    if (!m_activePlaylistId.isEmpty())
        rebuildPlaylistTracks();

    m_coverVersion++;
    emit coverVersionChanged();
    emit currentChanged();

    restorePlayer(path, savedPos, wasPlaying);
    return true;
}

bool Library::saveCoverTo(const QString &destPath) {
    if (m_currentTrack.path.isEmpty())
        return false;

    QString local = normalizeLocalPath(destPath);

    if (local.isEmpty())
        return false;

    QByteArray data;

    {
        StderrSilencer silencer;

        OpenedTagLibFile opened(m_currentTrack.path);
        TagLib::FileRef &f = opened.ref();

        if (!f.isNull() && f.file()) {
            TagLib::File *file = f.file();

            if (auto *mpeg = dynamic_cast<TagLib::MPEG::File *>(file)) {
                if (auto *tag = mpeg->ID3v2Tag()) {
                    const auto list = tag->frameList("APIC");

                    if (!list.isEmpty()) {
                        if (auto *pic = dynamic_cast<TagLib::ID3v2::AttachedPictureFrame *>(list.front())) {
                            data = QByteArray(
                                pic->picture().data(),
                                pic->picture().size()
                            );
                        }
                    }
                }
            } else if (auto *flac = dynamic_cast<TagLib::FLAC::File *>(file)) {
                const auto pics = flac->pictureList();

                if (!pics.isEmpty()) {
                    const auto *pic = pics.front();

                    data = QByteArray(
                        pic->data().data(),
                        pic->data().size()
                    );
                }
            } else if (auto *mp4 = dynamic_cast<TagLib::MP4::File *>(file)) {
                if (mp4->tag()) {
                    const auto covers =
                        mp4->tag()->item("covr").toCoverArtList();

                    if (!covers.isEmpty()) {
                        const auto &pic = covers.front();

                        data = QByteArray(
                            pic.data().data(),
                            pic.data().size()
                        );
                    }
                }
            }
        }
    }

    if (data.isEmpty())
        return false;

    if (QFile::exists(local))
        QFile::remove(local);

    QFile out(local);

    if (!out.open(QIODevice::WriteOnly))
        return false;

    out.write(data);
    return true;
}

QString Library::readTextFromTags(const QString &path) const {
    StderrSilencer silencer;

    OpenedTagLibFile opened(path);
    TagLib::FileRef &fr = opened.ref();

    if (fr.isNull() || !fr.file())
        return QString();

    TagLib::File *file = fr.file();

    if (auto *mpeg = dynamic_cast<TagLib::MPEG::File *>(file)) {
        if (auto *tag = mpeg->ID3v2Tag()) {
            const auto usltList = tag->frameList("USLT");

            if (!usltList.isEmpty()) {
                if (auto *frame = dynamic_cast<TagLib::ID3v2::UnsynchronizedLyricsFrame *>(usltList.front())) {
                    const QString s = QString::fromUtf8(
                        frame->text().to8Bit(true).c_str()
                    );

                    if (!s.trimmed().isEmpty())
                        return s;
                }
            }

            const auto txxxList = tag->frameList("TXXX");

            for (const auto &f : txxxList) {
                if (auto *frame = dynamic_cast<TagLib::ID3v2::UserTextIdentificationFrame *>(f)) {
                    const QString desc = QString::fromUtf8(
                        frame->description().to8Bit(true).c_str()
                    ).toLower();

                    if (desc.contains("lyric") || desc.contains("text")) {
                        const auto fields = frame->fieldList();

                        for (const auto &field : fields) {
                            const QString s = QString::fromUtf8(
                                field.to8Bit(true).c_str()
                            );

                            if (s.trimmed().isEmpty())
                                continue;

                            if (s.toLower() == desc)
                                continue;

                            if (s.contains('\n') || s.length() > 60)
                                return s;
                        }
                    }
                }
            }
        }
    } else if (auto *flac = dynamic_cast<TagLib::FLAC::File *>(file)) {
        if (auto *xc = flac->xiphComment()) {
            const auto map = xc->fieldListMap();

            for (auto it = map.begin(); it != map.end(); ++it) {
                const QString key = QString::fromUtf8(
                    it->first.to8Bit(true).c_str()
                ).toLower();

                if (key.contains("lyric") || key == "text") {
                    if (!it->second.isEmpty()) {
                        const QString s = QString::fromUtf8(
                            it->second.front().to8Bit(true).c_str()
                        );

                        if (!s.trimmed().isEmpty())
                            return s;
                    }
                }
            }
        }
    }

    return QString();
}

bool Library::writeTextToTags(const QString &path,
                              const QString &content) {
    const bool isCurrentTrack = (path == m_currentTrack.path);
    const bool wasPlaying = isCurrentTrack && isPlaying();
    const qint64 savedPos = isCurrentTrack ? m_player->position() : 0;

    if (isCurrentTrack) {
        if (!unloadPlayerSource(m_player)) {
            qWarning() << "writeTextToTags: cannot unload current media";
            restorePlayer(path, savedPos, wasPlaying);
            return false;
        }

        m_intentPlaying = false;
        m_pendingPlay = false;
    }

    bool ok = false;

    {
        StderrSilencer silencer;

        OpenedTagLibFile opened(path, true);
        TagLib::FileRef &fr = opened.ref();

        if (!fr.isNull() && fr.file()) {
            TagLib::File *file = fr.file();

            if (auto *mpeg = dynamic_cast<TagLib::MPEG::File *>(file)) {
                TagLib::ID3v2::Tag *tag = mpeg->ID3v2Tag(true);

                if (tag) {
                    tag->removeFrames("USLT");
                    tag->removeFrames("TXXX");

                    if (!content.trimmed().isEmpty()) {
                        auto *frame =
                            new TagLib::ID3v2::UnsynchronizedLyricsFrame;

                        frame->setLanguage("eng");
                        frame->setDescription("");
                        frame->setText(toTaglib(content));

                        tag->addFrame(frame);
                    }

                    ok = mpeg->save();
                }
            } else if (auto *flac = dynamic_cast<TagLib::FLAC::File *>(file)) {
                if (flac->xiphComment()) {
                    auto *xc = flac->xiphComment();

                    xc->removeFields("LYRICS");
                    xc->removeFields("UNSYNCEDLYRICS");
                    xc->removeFields("TEXT");

                    if (!content.trimmed().isEmpty()) {
                        xc->addField("LYRICS", toTaglib(content), true);
                    }

                    ok = flac->save();
                }
            } else {
                TagLib::Tag *tag = file->tag();

                if (tag) {
                    if (content.trimmed().isEmpty())
                        tag->setComment("");
                    else
                        tag->setComment(toTaglib(content));

                    ok = file->save();
                }
            }
        }
    }

    if (isCurrentTrack)
        restorePlayer(path, savedPos, wasPlaying);

    if (!ok)
        qWarning() << "writeTextToTags: TagLib save() failed for" << path;

    return ok;
}

QString Library::loadTrackText(int index, bool preferLrc) {
    if (index < 0 || index >= m_tracks.count())
        return QString();

    const Track *t = m_tracks.at(index);

    if (!t)
        return QString();

    if (preferLrc) {
        const QString lrc = lyricsPath(*t, true);

        if (QFile::exists(lrc)) {
            QFile f(lrc);

            if (f.open(QIODevice::ReadOnly)) {
                const QString s = QString::fromUtf8(f.readAll());

                if (!s.trimmed().isEmpty())
                    return s;
            }
        }

        return QString();
    }

    return readTextFromTags(t->path);
}

bool Library::saveTrackText(int index,
                            const QString &content,
                            bool isLrc) {
    if (index < 0 || index >= m_tracks.count())
        return false;

    const Track *t = m_tracks.at(index);

    if (!t)
        return false;

    if (isLrc) {
        const QString path = lyricsPath(*t, true);

        QFile f(path);

        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return false;

        f.write(content.toUtf8());
        f.close();

        return true;
    }

    return writeTextToTags(t->path, content);
}

void Library::refreshLibrary() {
    if (m_folder.isEmpty())
        return;

    emit refreshStarted();

    const QString curPath = m_currentTrack.path;
    const bool wasPlaying = isPlaying();
    const qint64 curPos = m_player->position();
    const bool wasCurrent = !curPath.isEmpty();

    const QStringList filters = {
        "*.mp3", "*.flac", "*.ogg", "*.opus",
        "*.wav", "*.m4a", "*.aac"
    };

    QSet<QString> existingPaths;
    existingPaths.reserve(m_allTracks.size());

    for (const Track &t : m_allTracks)
        existingPaths.insert(t.path);

    QSet<QString> foundPaths;
    int addedCount = 0;

    QDirIterator it(
        m_folder,
        filters,
        QDir::Files,
        QDirIterator::Subdirectories
    );

    while (it.hasNext()) {
        const QString filePath = it.next();

        foundPaths.insert(filePath);

        if (existingPaths.contains(filePath))
            continue;

        m_allTracks.append(loadOrParseTrack(filePath));
        addedCount++;
    }

    int removedCount = 0;
    bool currentRemoved = false;

    QList<Track> filtered;
    filtered.reserve(m_allTracks.size());

    for (const Track &t : m_allTracks) {
        if (foundPaths.contains(t.path)) {
            filtered.append(t);
        } else {
            if (t.path == curPath)
                currentRemoved = true;

            removedCount++;
        }
    }

    m_allTracks = std::move(filtered);

    updateFolderWatcher();

    if (addedCount == 0 && removedCount == 0) {
        emit refreshFinished();
        return;
    }

    rebuildArtists();
    rebuildAlbums();

    if (wasCurrent && currentRemoved) {
        m_player->stop();
        m_intentPlaying = false;
        m_pendingPlay = false;
        m_currentTrack = Track();
        m_currentIndex = -1;

        emit currentChanged();
    }

    sortAndApply(addedCount + removedCount <= 60);

    if (wasCurrent && !currentRemoved) {
        refreshCurrentIndexFromPath(curPath);

        if (wasPlaying && !isPlaying())
            restorePlayer(curPath, curPos, true);
    }

    if (!m_activePlaylistId.isEmpty())
        rebuildPlaylistTracks();

    emit trackCountChanged();
    emit currentChanged();
    emit refreshFinished();
}

bool Library::deleteCurrentTrackFile() {
    if (m_currentIndex < 0 || m_currentTrack.path.isEmpty())
        return false;

    const QString path = m_currentTrack.path;
    const qint64 savedPos = m_player->position();

    const bool wasPlaying =
        m_player->playbackState() == QMediaPlayer::PlayingState;

    if (!unloadPlayerSource(m_player)) {
        restorePlayer(path, savedPos, wasPlaying);
        return false;
    }

    m_intentPlaying = false;
    m_pendingPlay = false;

    if (!QFile::remove(path)) {
        restorePlayer(path, savedPos, wasPlaying);
        return false;
    }

    m_currentTrack = Track{};
    m_currentIndex = -1;
    m_playbackPlaylistId.clear();

    refreshLibrary();

    emit currentChanged();

    return true;
}