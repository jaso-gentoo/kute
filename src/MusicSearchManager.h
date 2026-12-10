#pragma once

#include <QObject>
#include <QVariantList>
#include <QProcess>
#include <QStringList>

class MusicSearchManager : public QObject {
    Q_OBJECT

    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
    Q_PROPERTY(bool searching READ searching NOTIFY searchingChanged)
    Q_PROPERTY(bool downloading READ downloading NOTIFY downloadingChanged)
    Q_PROPERTY(bool previewing READ previewing NOTIFY previewingChanged)
    Q_PROPERTY(QString previewingUrl READ previewingUrl NOTIFY previewingUrlChanged)
    Q_PROPERTY(QString previewingPath READ previewingPath NOTIFY previewingPathChanged)
    Q_PROPERTY(int downloadProgress READ downloadProgress NOTIFY downloadProgressChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)

public:
    explicit MusicSearchManager(QObject *parent = nullptr);

    QVariantList results() const;
    bool searching() const;
    bool downloading() const;
    bool previewing() const;
    QString previewingUrl() const;
    QString previewingPath() const;
    int downloadProgress() const;
    QString error() const;
    QString status() const;

    Q_INVOKABLE void search(const QString &query);
    Q_INVOKABLE void preview(const QString &identifier);
    Q_INVOKABLE void stopPreview();
    Q_INVOKABLE void clearPreviewState();
    Q_INVOKABLE void download(const QString &identifier, const QString &title, const QString &destinationFolder);
    Q_INVOKABLE void cancelDownload();

signals:
    void resultsChanged();
    void searchingChanged();
    void downloadingChanged();
    void previewingChanged();
    void previewingUrlChanged();
    void previewingPathChanged();
    void downloadProgressChanged();
    void errorChanged();
    void statusChanged();
    void previewReady(const QString &path, const QString &title, const QString &artist, const QString &thumbnail, qint64 durationMs);
    void previewStopRequested();
    void downloadFinished(const QString &path);

private:
    enum class Operation {
        None,
        Search,
        Preview,
        Download
    };

    void setSearching(bool value);
    void setDownloading(bool value);
    void setPreviewing(bool value);
    void setPreviewingUrl(const QString &value);
    void setPreviewingPath(const QString &value);
    void setDownloadProgress(int value);
    void setError(const QString &value);
    void setStatus(const QString &value);

    void startProcess(const QStringList &arguments, Operation operation);
    void readStandardOutput();
    void readStandardError();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void processError(QProcess::ProcessError error);

    void finishSearch(const QByteArray &output, int exitCode);
    void finishPreview(const QByteArray &output, int exitCode);
    void finishDownload(const QByteArray &output, const QByteArray &errorOutput, int exitCode);
    void emitPreviewReady(const QString &path);

    QVariantList parseSearchResults(const QByteArray &data) const;
    QString previewCacheDirectory() const;
    QString findCachedPreview(const QString &baseName) const;

    QProcess m_process;

    QVariantList m_results;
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

    Operation m_operation = Operation::None;

    bool m_searching = false;
    bool m_downloading = false;
    bool m_previewing = false;

    int m_downloadProgress = 0;
    qint64 m_previewDurationMs = 0;
};