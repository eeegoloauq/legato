// Disk cache for cover art.
//
// Each cover is stored once per size bucket. File names are hashes of the server's cover id,
// so ids from the server can never form a path.
#pragma once

#include <QHash>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QString>

#include <atomic>
#include <functional>
#include <memory>

class QNetworkReply;

namespace legato {

class SubsonicClient;

class CoverStore : public QObject
{
    Q_OBJECT
public:
    using Cancelled = std::shared_ptr<std::atomic_bool>;
    // Called on a thread-pool thread with the encoded image, or with an error.
    using Done = std::function<void(QByteArray bytes, QString error)>;

    // dir should be specific to one server, because cover ids are only unique per server.
    CoverStore(SubsonicClient *client, QString dir, QObject *parent = nullptr);

    // The server size to ask for when `pixels` are shown. Few buckets keep the cache small.
    static int bucketFor(int pixels);

    // Another server's covers. Aborts in-flight downloads for the previous server so ids never collide.
    void setDirectory(const QString &dir);

    // The cover's file when it is on disk already, else empty. For other programs to show it
    // (MPRIS); the name has no extension, readers go by content.
    QString cachedFile(const QString &id, int size) const;
    // Thread-safe. Reads the cover from disk, or downloads and stores it. `cancelled` may be null.
    // A download that fails on the way (no answer, a 5xx) is asked for again after each of
    // retryDelaysMs, then every againEveryMs while a cover on screen still waits for it.
    void load(const QString &id, int size, Cancelled cancelled, Done done);
    // Thread-safe. Notifies CoverStore that a waiter cancelled, aborting the download if none remain.
    void cancel(const QString &id, int size);

    // Tests shorten both.
    static QList<int> retryDelaysMs;
    static int againEveryMs;

private:
    struct Waiter {
        Cancelled cancelled;
        Done done;
    };
    struct Pending {
        QPointer<QNetworkReply> reply;
        QList<Waiter> waiters;
        // Retries made so far.
        int attempt = 0;
    };

    QString pathFor(const QString &id, int size) const;
    std::pair<QString, int> pathAndGeneration(const QString &id, int size) const;
    // GUI thread only, all four.
    void download(const QString &id, int size, int generation, Waiter waiter);
    void request(const QString &id, int size, int generation);
    bool retryLater(const QString &id, int size, int generation);
    void dropCancelled(const QString &key);

    SubsonicClient *m_client;
    mutable QMutex m_dirLock;
    QString m_dir;
    int m_generation = 0;
    QHash<QString, Pending> m_pending;
};

} // namespace legato
