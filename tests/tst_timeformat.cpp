#include "util/TimeFormat.h"

#include <QtTest>

class TestTimeFormat : public QObject {
    Q_OBJECT

private slots:
    void formats_data()
    {
        QTest::addColumn<qint64>("ms");
        QTest::addColumn<QString>("expected");
        QTest::newRow("zero") << qint64(0) << QStringLiteral("00:00:00");
        QTest::newRow("figma current") << qint64(130'000) << QStringLiteral("00:02:10");
        QTest::newRow("figma length") << qint64(1'540'000) << QStringLiteral("00:25:40");
        QTest::newRow("sub-second truncates") << qint64(59'999) << QStringLiteral("00:00:59");
        QTest::newRow("hours") << qint64(3'723'000) << QStringLiteral("01:02:03");
        QTest::newRow("unknown") << qint64(-1) << QStringLiteral("--:--:--");
    }

    void formats()
    {
        QFETCH(qint64, ms);
        QFETCH(QString, expected);
        QCOMPARE(vlcx::formatTime(ms), expected);
    }
};

QTEST_GUILESS_MAIN(TestTimeFormat)
#include "tst_timeformat.moc"
