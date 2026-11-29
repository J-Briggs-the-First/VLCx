#include "library/SeekPreview.h"

#include "engine/VlcPlayer.h"
#include "library/Thumbnailer.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>

namespace {
constexpr int kFrameWidth = 192;   // the preview above the bar is 192 px wide
constexpr int kMaxFailures = 3;    // frames that can't be read: stop trying for this item
}

SeekPreview::SeekPreview(QObject *parent)
    : QObject(parent)
{
}

SeekPreview::~SeekPreview() = default;

QString SeekPreview::cacheRoot()
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/seek-previews");
}

int SeekPreview::slotsFor(qint64 lengthMs)
{
    if (lengthMs <= 0)
        return 0;
    return int(std::clamp<qint64>(qint64(std::llround(lengthMs / 15000.0)), 24, 200));
}

qint64 SeekPreview::slotTime(int slot, int total, qint64 lengthMs)
{
    if (total <= 0)
        return 0;
    return qint64((slot + 0.5) * double(lengthMs) / total);
}

QVector<int> SeekPreview::coarseToFine(int total)
{
    // Van der Corput order (1/2, 1/4, 3/4, 1/8, 3/8 …): each new frame lands in the middle of the
    // largest gap left, so the first few already cover the whole bar.
    QVector<int> order;
    if (total <= 0)
        return order;
    QVector<bool> taken(total, false);
    for (int n = 1; order.size() < total && n < total * 8; ++n) {
        double f = 0, denom = 1;
        for (int k = n; k > 0; k /= 2) {
            denom *= 2;
            f += (k & 1) / denom;
        }
        const int i = std::min(total - 1, int(f * total));
        if (!taken[i]) {
            taken[i] = true;
            order.append(i);
        }
    }
    for (int i = 0; i < total; ++i)
        if (!taken[i])
            order.append(i);
    return order;
}

void SeekPreview::setSource(const QUrl &url)
{
    if (url == m_source)
        return;
    m_source = url;
    restart();
    emit sourceChanged();
}

void SeekPreview::setLength(qint64 ms)
{
    if (ms == m_length)
        return;
    m_length = ms;
    restart();
    emit sourceChanged();
}

void SeekPreview::setEnabled(bool on)
{
    if (on == m_enabled)
        return;
    m_enabled = on;
    restart();
    emit enabledChanged();
}

void SeekPreview::restart()
{
    if (m_grabber)
        m_grabber->clearQueue();
    m_ready.clear();
    m_asked.clear();
    m_readyCount = 0;
    m_failures = 0;
    m_path.clear();
    m_available = false;

    const QString file = m_source.isLocalFile() ? m_source.toLocalFile() : QString();
    const QFileInfo info(file);
    const int total = slotsFor(m_length);
    if (m_enabled && total > 0 && info.isFile() && VlcPlayer::mediaKind(info.fileName()) != QLatin1String("audio")) {
        m_path = info.absoluteFilePath();
        m_available = true;
        const QByteArray key = (m_path + QLatin1Char('|') + QString::number(info.size()) + QLatin1Char('|')
                                + QString::number(info.lastModified().toMSecsSinceEpoch())).toUtf8();
        m_dir = cacheRoot() + QLatin1Char('/') + QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha1).toHex());
        m_ready.fill(false, total);
        m_asked.fill(false, total);
        for (int i = 0; i < total; ++i) {
            if (QFileInfo::exists(frameFile(i))) {
                m_ready[i] = m_asked[i] = true;
                ++m_readyCount;
            }
        }
        queueAll();
    }
    ++m_revision;
    emit framesChanged();
}

QString SeekPreview::frameFile(int slot) const
{
    return m_dir + QStringLiteral("/%1-%2.jpg").arg(m_ready.size()).arg(slot);
}

void SeekPreview::queueAll()
{
    if (m_path.isEmpty() || m_readyCount == m_ready.size())
        return;
    if (!m_grabber) {
        m_grabber = new Thumbnailer(this);
        m_grabber->setTimeoutMs(6000);
        connect(m_grabber, &Thumbnailer::finished, this,
                [this](const QString &path, const QString &image, const QVariantMap &) { onFinished(path, image); });
    }
    QDir().mkpath(m_dir);
    const int total = int(m_ready.size());
    for (int i : coarseToFine(total)) {
        if (m_asked[i])
            continue;
        m_asked[i] = true;
        m_grabber->requestFrame(m_path, slotTime(i, total, m_length), frameFile(i), kFrameWidth);
    }
}

void SeekPreview::onFinished(const QString &path, const QString &image)
{
    if (path != m_path)
        return;   // a job from the previous item
    if (image.isEmpty()) {
        if (++m_failures >= kMaxFailures && m_readyCount == 0) {
            m_grabber->clearQueue();
            m_available = false;
            ++m_revision;
            emit framesChanged();
        }
        return;
    }
    const int total = int(m_ready.size());
    for (int i = 0; i < total; ++i) {
        if (!m_ready[i] && frameFile(i) == image) {
            m_ready[i] = true;
            ++m_readyCount;
            ++m_revision;
            emit framesChanged();
            return;
        }
    }
}

QString SeekPreview::frameAt(qint64 ms)
{
    const int total = int(m_ready.size());
    if (!m_available || total == 0 || m_length <= 0)
        return {};
    const int want = std::clamp(int(double(ms) / m_length * total), 0, total - 1);
    if (!m_ready[want] && m_grabber)   // the frame under the pointer goes first
        m_grabber->requestFrame(m_path, slotTime(want, total, m_length), frameFile(want), kFrameWidth, true);
    for (int d = 0; d < total; ++d) {
        for (int i : { want - d, want + d }) {
            if (i >= 0 && i < total && m_ready[i])
                return QUrl::fromLocalFile(frameFile(i)).toString();
        }
    }
    return {};
}
