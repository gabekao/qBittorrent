/*
 * Diagnostic build only; not part of upstream qBittorrent. See diaglog.h.
 */

#include "diaglog.h"

#include <cstddef>
#include <iterator>

#include <libtorrent/alert_types.hpp>
#include <libtorrent/session_stats.hpp>
#include <libtorrent/version.hpp>

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>

#include "base/path.h"
#include "base/profile.h"
#include "base/version.h"

using namespace BitTorrent;

namespace
{
    const qint64 MAX_FILE_SIZE = 64LL * 1024 * 1024;
    const int KEPT_FILES = 8;
    const qint64 STATS_LINE_INTERVAL_MS = 10 * 1000;

    // Counters written every STATS_LINE_INTERVAL_MS. Names libtorrent does not know are skipped.
    const char *const STAT_NAMES[] =
    {
        "dht.dht_nodes",
        "dht.dht_node_cache",
        "dht.dht_messages_in",
        "dht.dht_messages_out",
        "dht.dht_messages_out_dropped",
        "dht.dht_bytes_in",
        "dht.dht_bytes_out",
        "net.on_udp_counter",
        "net.recv_bytes",
        "net.sent_bytes",
        "net.has_incoming_connections",
        "peer.num_peers_connected",
        "peer.num_peers_half_open",
        "peer.connection_attempts",
        "peer.connect_timeouts",
        "peer.error_peers",
        "peer.error_incoming_peers",
        "peer.error_outgoing_peers",
        "peer.connrefused_peers",
        "peer.connreset_peers",
        "peer.timeout_peers",
        "peer.transport_timeout_peers",
        "utp.num_utp_connected",
        "utp.utp_packets_in",
        "utp.utp_packets_out",
        "utp.utp_timeout",
        "tracker.num_queued_tracker_announces"
    };

    QByteArray timestamp()
    {
        return QDateTime::currentDateTime().toString(Qt::ISODateWithMs).toUtf8();
    }

    QString logFilePath(const QString &dir, const int index)
    {
        if (index == 0)
            return dir + QStringLiteral("/libtorrent.log");
        return dir + QStringLiteral("/libtorrent.%1.log").arg(index);
    }
}

DiagLog::DiagLog()
    : m_dir {(specialFolderLocation(SpecialFolder::Data) / Path(QStringLiteral("diag"))).toString()}
{
    static_cast<void>(QDir().mkpath(m_dir));
    open();

    for (const char *name : STAT_NAMES)
    {
        const int index = lt::find_metric_idx(name);
        if (index < 0)
            continue;
        m_statIndices.append(index);
        m_statNames.append(QByteArray(name));
    }

    m_sinceStats.start();
    mark(QStringLiteral("diagnostic log started: qBittorrent %1, libtorrent %2, pid %3, %4 of %5 counters found")
        .arg(QString::fromLatin1(QBT_VERSION), QString::fromLatin1(LIBTORRENT_VERSION)
            , QString::number(QCoreApplication::applicationPid())
            , QString::number(m_statIndices.size()), QString::number(std::size(STAT_NAMES))));
}

DiagLog::~DiagLog()
{
    mark(QStringLiteral("diagnostic log closed"));
    m_file.close();
}

lt::alert_category_t DiagLog::alertCategories()
{
    return lt::alert_category::session_log
        | lt::alert_category::dht_log
        | lt::alert_category::connect
        | lt::alert_category::port_mapping_log
        | lt::alert_category::error
        | lt::alert_category::tracker;
}

void DiagLog::logAlert(const lt::alert *alert)
{
    const int type = alert->type();
    const bool wanted = static_cast<bool>(alert->category() & alertCategories())
        || (type == lt::external_ip_alert::alert_type)
        || (type == lt::listen_succeeded_alert::alert_type)
        || (type == lt::listen_failed_alert::alert_type);
    if (!wanted)
        return;

    QByteArray text;
    if (type == lt::dht_pkt_alert::alert_type)
    {
        // The default message dumps the whole packet; direction, node and size are enough.
        const auto *pkt = static_cast<const lt::dht_pkt_alert *>(alert);
        const lt::udp::endpoint &node = pkt->node;
        text = QByteArray("dht_pkt ")
            + QByteArray((pkt->direction == lt::dht_pkt_alert::incoming) ? "in " : "out ")
            + QByteArray::fromStdString(node.address().to_string())
            + ':' + QByteArray::number(node.port())
            + " len=" + QByteArray::number(static_cast<qlonglong>(pkt->pkt_buf().size()));
    }
    else
    {
        text = QByteArray(alert->what()) + ' ' + QByteArray::fromStdString(alert->message());
    }

    write(timestamp() + ' ' + text + '\n');
}

void DiagLog::logStats(const lt::session_stats_alert *alert)
{
    m_sinceStats.restart();
    if (m_sinceStatsLine.isValid() && (m_sinceStatsLine.elapsed() < STATS_LINE_INTERVAL_MS))
        return;
    m_sinceStatsLine.start();

    const auto counters = alert->counters();
    QByteArray text = timestamp() + " stats";
    for (qsizetype i = 0; i < m_statIndices.size(); ++i)
    {
        const int index = m_statIndices[i];
        if (index >= counters.size())
            continue;
        text += ' ' + m_statNames[i] + '=' + QByteArray::number(static_cast<qlonglong>(counters[index]));
    }
    write(text + '\n');
}

void DiagLog::heartbeat()
{
    write(timestamp() + " heartbeat main_thread=ok last_session_stats_ms_ago="
        + QByteArray::number(m_sinceStats.elapsed()) + '\n');
    flush();
}

void DiagLog::mark(const QString &message)
{
    write(timestamp() + ' ' + message.toUtf8() + '\n');
    flush();
}

void DiagLog::flush()
{
    if (m_file.isOpen())
        static_cast<void>(m_file.flush());
}

void DiagLog::write(const QByteArray &text)
{
    if (!m_file.isOpen())
        return;

    if ((m_size + text.size()) > MAX_FILE_SIZE)
    {
        rotate();
        if (!m_file.isOpen())
            return;
    }

    const qint64 written = m_file.write(text);
    if (written > 0)
        m_size += written;
}

void DiagLog::open()
{
    m_file.setFileName(logFilePath(m_dir, 0));
    if (m_file.open(QIODevice::WriteOnly | QIODevice::Append))
        m_size = m_file.size();
}

void DiagLog::rotate()
{
    m_file.close();
    static_cast<void>(QFile::remove(logFilePath(m_dir, KEPT_FILES - 1)));
    for (int i = KEPT_FILES - 2; i >= 0; --i)
        static_cast<void>(QFile::rename(logFilePath(m_dir, i), logFilePath(m_dir, i + 1)));
    m_size = 0;
    open();
}
