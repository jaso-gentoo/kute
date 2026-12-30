
#pragma once

#include <QObject>
#include <QAbstractListModel>
#include <QVariantList>
#include <QVariantMap>
#include <QProcess>
#include <QStringList>
#include <QByteArray>
#include <QNetworkAccessManager>

class QNetworkReply;

class SearchResultsModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Roles {
        IdentifierRole = Qt::UserRole + 1,
        TitleRole,
        CreatorRole,
        DurationRole,
        ThumbnailRole,
        ThumbnailWidthRole,
        ThumbnailHeightRole
    };

    explicit SearchResultsModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const;
    QVariantList items() const;
    QVariantMap itemAt(int index) const;

    void clear();
    void replace(const QVariantList &items);
    void append(const QVariantList &items);

signals:
    void countChanged();

private:
    QVariantList m_items;
};

class MusicSearchManager : public QObject {
    Q_OBJECT

    Q_PROPERTY(SearchResultsModel* results READ results CONSTANT)
    Q_PROPERTY(bool searching READ searching NOTIFY searchingChanged)
    Q_PROPERTY(bool downloading READ downloading NOTIFY downloadingChanged)
    Q_PROPERTY(bool previewing READ previewing NOTIFY previewingChanged)
    Q_PROPERTY(QString previewingUrl READ previewingUrl NOTIFY previewingUrlChanged)
    Q_PROPERTY(QString previewingPath READ previewingPath NOTIFY previewingPathChanged)
    Q_PROPERTY(int downloadProgress READ downloadProgress NOTIFY downloadProgressChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool hasMoreResults READ hasMoreResults NOTIFY hasMoreResultsChanged)
    Q_PROPERTY(int searchSource READ searchSource WRITE setSearchSource NOTIFY searchSourceChanged)

public:
    explicit MusicSearchManager(QObject *parent = nullptr);
    ~MusicSearchManager() override;

    enum Source { Music, Video, Both };

    int searchSource() const;
    void setSearchSource(int source);

    SearchResultsModel *results() const;
    bool searching() const;
    bool downloading() const;
    bool previewing() const;
    QString previewingUrl() const;
    QString previewingPath() const;
    int downloadProgress() const;
    QString error() const;
    QString status() const;
    bool hasMoreResults() const;

    Q_INVOKABLE void search(const QString &query);
    Q_INVOKABLE void loadMoreResults();
    Q_INVOKABLE void preview(const QString &identifier);
    Q_INVOKABLE void stopPreview();
    Q_INVOKABLE void clearPreviewState();
    Q_INVOKABLE void download(const QString &identifier, const QString &title, const QString &destinationFolder);
    Q_INVOKABLE void cancelDownload();
    Q_INVOKABLE void downloadCover(const QString &identifier, const QString &thumbnail, const QString &title, const QString &destinationFolder);

signals:
    void searchingChanged();
    void downloadingChanged();
    void previewingChanged();
    void previewingUrlChanged();
    void previewingPathChanged();
    void downloadProgressChanged();
    void errorChanged();
    void statusChanged();
    void hasMoreResultsChanged();
    void searchSourceChanged();
    void previewReady(const QString &path, const QString &title, const QString &artist, const QString &thumbnail, qint64 durationMs);
    void previewStopRequested();
    void downloadFinished(const QString &path);

private:
    enum class Operation {
        None,
        Search,
        SearchMore,
        Preview,
        Download
    };

    static constexpr int SearchPageSize = 50;

    void fetchCover(QStringList urls, const QString &title);
    void setSearching(bool value);
    void setDownloading(bool value);
    void setPreviewing(bool value);
    void setPreviewingUrl(const QString &value);
    void setPreviewingPath(const QString &value);
    void setDownloadProgress(int value);
    void setError(const QString &value);
    void setStatus(const QString &value);
    void setHasMoreResults(bool value);

    void startProcess(const QStringList &arguments, Operation operation);
    void readStandardOutput();
    void readStandardError();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void processError(QProcess::ProcessError error);
    void schedulePendingSearchResume();

    void requestSongs(bool append);
    void sendSearchRequest(int kind, bool append);
    void cancelSearch();
    void finishSearch(const QVariantList &page, const QString &failure, bool append);
    void finishPreview(const QByteArray &output, int exitCode);
    void finishDownload(const QByteArray &output, const QByteArray &errorOutput, int exitCode);
    void emitPreviewReady(const QString &path);

    QVariantList parseSearchResults(const QByteArray &data, int kind, QString &continuation) const;
    QString previewCacheDirectory() const;
    QString findCachedPreview(const QString &baseName) const;

    QProcess m_process;
    QNetworkAccessManager m_network;
    QList<QNetworkReply *> m_replies;
    QString m_continuations[2];
    QVariantList m_pages[2];
    QString m_searchFailure;
    int m_source = Music;
    SearchResultsModel m_results;

    QByteArray m_standardOutput;
    QByteArray m_standardError;

    QString m_previewingUrl;
    QString m_previewingPath;
    QString m_previewCacheBasePath;
    QString m_previewTitle;
    QString m_previewArtist;
    QString m_previewThumbnail;
    QString m_error;
    QString m_status;
    QString m_destinationFolder;
    QString m_searchQuery;
    QString m_coverFolder;

    Operation m_operation = Operation::None;

    bool m_searching = false;
    bool m_downloading = false;
    bool m_previewing = false;
    bool m_hasMoreResults = false;
    bool m_loadingMore = false;
    bool m_resumeLoadingMore = false;

    int m_downloadProgress = 0;
    int m_searchOffset = 0;

    qint64 m_previewDurationMs = 0;
};
