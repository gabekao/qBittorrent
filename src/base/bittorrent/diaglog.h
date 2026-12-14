/*
 * Diagnostic build only; not part of upstream qBittorrent.
 *
 * Writes libtorrent's session, DHT, connection, tracker and error alerts, a counter snapshot every
 * 10 seconds, a main-thread heartbeat and shutdown progress to <data>/diag/libtorrent.log (rotated at
 * 64 MiB, 8 files kept). Used to find out why the session stops working after the VPN adapter it is
 * bound to is recreated: DHT stays at 0 nodes, no peers connect, and shutdown hangs.
 */

#pragma once

#include <libtorrent/alert.hpp>
#include <libtorrent/fwd.hpp>

#include <QByteArray>
#include <QElapsedTimer>
#include <QFile>
#include <QList>
#include <QString>

namespace BitTorrent
{
    class DiagLog final
    {
    public:
        DiagLog();
        ~DiagLog();

        DiagLog(const DiagLog &) = delete;
        DiagLog &operator=(const DiagLog &) = delete;

        // Added to the session's alert mask.
        static lt::alert_category_t alertCategories();

        void logAlert(const lt::alert *alert);
        void logStats(const lt::session_stats_alert *alert);
        // Called from a main-thread timer: shows the main thread runs, and how long ago libtorrent last
        // answered a stats request.
        void heartbeat();
        // Writes a line and flushes it to disk at once.
        void mark(const QString &message);
        void flush();

    private:
        void write(const QByteArray &text);
        void open();
        void rotate();

        QString m_dir;
        QFile m_file;
        qint64 m_size = 0;
        QList<int> m_statIndices;
        QList<QByteArray> m_statNames;
        QElapsedTimer m_sinceStats;
        QElapsedTimer m_sinceStatsLine;
    };
}
