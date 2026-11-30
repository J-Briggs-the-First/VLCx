#include "platform/AndroidSupport.h"

QString AndroidSupport::folderPath(const QUrl &url)
{
    if (url.isLocalFile())
        return url.toLocalFile();
    if (url.scheme() != QLatin1String("content") || url.host() != QLatin1String("com.android.externalstorage.documents"))
        return url.toString();
    // /tree/<volume>:<path inside it>, possibly followed by /document/… for a file inside the folder.
    const QString path = url.path(QUrl::FullyDecoded);
    if (!path.startsWith(QLatin1String("/tree/")))
        return url.toString();
    QString id = path.mid(6);
    id = id.section(QLatin1String("/document/"), 0, 0);
    const QString volume = id.section(QLatin1Char(':'), 0, 0);
    const QString inside = id.section(QLatin1Char(':'), 1);
    if (volume.isEmpty())
        return url.toString();
    const QString base = volume == QLatin1String("primary") ? QStringLiteral("/storage/emulated/0") : QStringLiteral("/storage/") + volume;
    return inside.isEmpty() ? base : base + QLatin1Char('/') + inside;
}

#if defined(Q_OS_ANDROID)
#include <QCoreApplication>
#include <QFile>
#include <QJniEnvironment>
#include <QJniObject>
#include <QStringList>
#include <unistd.h>

namespace {
QJniObject activity()
{
    return QJniObject(QNativeInterface::QAndroidApplication::context());
}

int g_lastFd = -1;   // the descriptor handed to libVLC for the previous content:// item
}

void AndroidSupport::prepare()
{
    QJniEnvironment env;
    QJniObject::callStaticMethod<void>("java/lang/System", "loadLibrary", "(Ljava/lang/String;)V",
                                       QJniObject::fromString(QStringLiteral("vlc")).object<jstring>());
    if (env.checkAndClearExceptions())
        qWarning("VLCx: System.loadLibrary(\"vlc\") failed; libVLC's Android parts may not find Java");

    const QStringList wanted = QNativeInterface::QAndroidApplication::sdkVersion() >= 33
        ? QStringList { QStringLiteral("android.permission.READ_MEDIA_AUDIO"), QStringLiteral("android.permission.READ_MEDIA_VIDEO") }
        : QStringList { QStringLiteral("android.permission.READ_EXTERNAL_STORAGE") };
    QJniObject act = activity();
    if (!act.isValid())
        return;
    QStringList missing;
    for (const QString &p : wanted) {
        const jint granted = act.callMethod<jint>("checkSelfPermission", "(Ljava/lang/String;)I",
                                                  QJniObject::fromString(p).object<jstring>());
        if (granted != 0)   // PackageManager.PERMISSION_GRANTED
            missing << p;
    }
    if (missing.isEmpty())
        return;
    jobjectArray array = env->NewObjectArray(jsize(missing.size()), env.findClass("java/lang/String"), nullptr);
    for (int i = 0; i < missing.size(); ++i)
        env->SetObjectArrayElement(array, i, QJniObject::fromString(missing.at(i)).object<jstring>());
    act.callMethod<void>("requestPermissions", "([Ljava/lang/String;I)V", array, jint(1));
    env.checkAndClearExceptions();
    env->DeleteLocalRef(array);
}

QList<QUrl> AndroidSupport::launchUrls()
{
    QJniObject act = activity();
    if (!act.isValid())
        return {};
    const QJniObject intent = act.callObjectMethod("getIntent", "()Landroid/content/Intent;");
    if (!intent.isValid())
        return {};
    const QJniObject data = intent.callObjectMethod("getDataString", "()Ljava/lang/String;");
    const QString text = data.isValid() ? data.toString() : QString();
    if (text.isEmpty())
        return {};
    return { QUrl(text) };
}

QByteArray AndroidSupport::mrl(const QUrl &url)
{
    if (url.scheme() != QLatin1String("content"))
        return url.toEncoded();
    QFile file(url.toString());   // Qt opens content:// addresses through Android's ContentResolver
    if (!file.open(QIODevice::ReadOnly) || file.handle() < 0)
        return url.toEncoded();
    const int fd = ::dup(file.handle());
    if (fd < 0)
        return url.toEncoded();
    // libVLC makes its own copy of the descriptor when it opens it, so the previous one can go now.
    if (g_lastFd >= 0)
        ::close(g_lastFd);
    g_lastFd = fd;
    return "fd://" + QByteArray::number(fd);
}

#else

void AndroidSupport::prepare() {}
QList<QUrl> AndroidSupport::launchUrls() { return {}; }
QByteArray AndroidSupport::mrl(const QUrl &url) { return url.toEncoded(); }

#endif
