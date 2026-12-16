#include <QApplication>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QtGlobal>

#include "AppHelper.h"
#include "LibraryManager.h"
#include "ThemeManager.h"
#include "ThumbnailProvider.h"

class TestCore : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName(QStringLiteral("Quasar"));
        QCoreApplication::setApplicationName(QStringLiteral("quasar-video"));
        QVERIFY(m_sandboxData.isValid());
        qputenv("XDG_DATA_HOME", m_sandboxData.path().toUtf8());
    }

    void testParseBadgeAndTitle() {
        auto r1 = LibraryManager::parseBadgeAndTitle(QStringLiteral("Шаг 2 – Презентация курса Stepik"), false);
        QCOMPARE(r1.first, QStringLiteral("02"));
        QCOMPARE(r1.second, QStringLiteral("Презентация курса"));

        auto r2 = LibraryManager::parseBadgeAndTitle(QStringLiteral("Lesson 03: Joins & Unions"), false);
        QCOMPARE(r2.first, QStringLiteral("03"));
        QCOMPARE(r2.second, QStringLiteral("Joins & Unions"));

        auto r3 = LibraryManager::parseBadgeAndTitle(QStringLiteral("第3课 变量"), false);
        QCOMPARE(r3.first, QStringLiteral("03"));
        QCOMPARE(r3.second, QStringLiteral("变量"));

        auto r4 = LibraryManager::parseBadgeAndTitle(QStringLiteral("Lección 4: Variables"), false);
        QCOMPARE(r4.first, QStringLiteral("04"));
        QCOMPARE(r4.second, QStringLiteral("Variables"));

        auto r5 = LibraryManager::parseBadgeAndTitle(QStringLiteral("Windows 10 Setup"), false);
        QCOMPARE(r5.first, QString());
        QCOMPARE(r5.second, QStringLiteral("Windows 10 Setup"));

        auto f1 = LibraryManager::parseBadgeAndTitle(QStringLiteral("10. Advanced SQL"), true);
        QCOMPARE(f1.first, QStringLiteral("10"));
        QCOMPARE(f1.second, QStringLiteral("Advanced SQL"));
    }

    void testSupportedExtensions() {
        QVERIFY(LibraryManager::isSupportedVideoFile(QStringLiteral("lesson.mp4"), true));
        QVERIFY(LibraryManager::isSupportedVideoFile(QStringLiteral("LESSON.MP4"), true));
        QVERIFY(!LibraryManager::isSupportedVideoFile(QStringLiteral("lesson.mkv"), true));
        QVERIFY(!LibraryManager::isSupportedVideoFile(QStringLiteral("notes.html"), true));

        QVERIFY(LibraryManager::isSupportedVideoFile(QStringLiteral("lesson.mkv"), false));
        QVERIFY(LibraryManager::isSupportedVideoFile(QStringLiteral("clip.webm"), false));
        QVERIFY(!LibraryManager::isSupportedVideoFile(QStringLiteral("slides.pdf"), false));
    }

    void testLibraryTreeSortingPruningAndState() {
        QTemporaryDir courseDir;
        QVERIFY(courseDir.isValid());
        const QString root = courseDir.path();

        auto touch = [](const QString &p) {
            QDir().mkpath(QFileInfo(p).absolutePath());
            QFile f(p);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("dummy");
        };

        // Out-of-order sections + clutter + empty folder + symlink cycle
        touch(root + QStringLiteral("/10. Final/Lesson 1 - Wrapup.mp4"));
        touch(root + QStringLiteral("/2. Core/Шаг 10 – Итог.mp4"));
        touch(root + QStringLiteral("/2. Core/Шаг 2 – Начало.MP4"));
        touch(root + QStringLiteral("/1. Intro/01 Intro.mp4"));
        touch(root + QStringLiteral("/1. Intro/notes.html"));
        touch(root + QStringLiteral("/1. Intro/slides.pdf"));
        touch(root + QStringLiteral("/EmptyNotesOnly/readme.html"));
        QFile::link(root, root + QStringLiteral("/2. Core/loop_back"));

        LibraryManager lib;
        QSignalSpy scanDone(&lib, &LibraryManager::libraryChanged);
        lib.openFolder(root);
        QVERIFY(scanDone.wait(4000));

        QCOMPARE(lib.totalVideos(), 4);
        QCOMPARE(lib.watchedVideos(), 0);
        // Should auto-select 1. Intro/01 Intro.mp4 first (index 0)
        QCOMPARE(lib.currentVideoIndex(), 0);
        QVERIFY(lib.currentVideoPath().endsWith(QStringLiteral("/1. Intro/01 Intro.mp4")));

        // Step across folder boundary into 2. Core -> Шаг 2 (before Шаг 10 via natural sort!)
        lib.nextVideo();
        QCOMPARE(lib.currentVideoIndex(), 1);
        QVERIFY(lib.currentVideoPath().endsWith(QStringLiteral("/2. Core/Шаг 2 – Начало.MP4")));

        lib.nextVideo();
        QCOMPARE(lib.currentVideoIndex(), 2);
        QVERIFY(lib.currentVideoPath().endsWith(QStringLiteral("/2. Core/Шаг 10 – Итог.mp4")));

        lib.nextVideo();
        QCOMPARE(lib.currentVideoIndex(), 3);
        QVERIFY(lib.currentVideoPath().endsWith(QStringLiteral("/10. Final/Lesson 1 - Wrapup.mp4")));
        QVERIFY(!lib.hasNext());

        // Progress auto-watched threshold (>= 92%)
        const QString cur = lib.currentVideoPath();
        lib.updateProgress(cur, 95.0, 100.0);
        QCOMPARE(lib.watchedVideos(), 1);

        // Search & unwatched filter
        lib.setSearchQuery(QStringLiteral("Wrapup"));
        QCOMPARE(lib.model()->rowCount(), 2); // folder "10. Final" + video "Lesson 1 - Wrapup"
        lib.setUnwatchedOnly(true);
        QCOMPARE(lib.model()->rowCount(), 0);

        lib.setUnwatchedOnly(false);
        lib.setSearchQuery(QString());
        lib.saveState();
        QVERIFY(QFileInfo::exists(m_sandboxData.path() + QStringLiteral("/Quasar/quasar-video/state.json")));
    }

    void testHelpersAndThumbDecoding() {
        AppHelper helper;
        QCOMPARE(helper.formatTime(65), QStringLiteral("1:05"));
        QCOMPARE(helper.formatTime(3661), QStringLiteral("1:01:01"));
        QCOMPARE(helper.formatRemaining(10, 75), QStringLiteral("−1:05"));
        QCOMPARE(helper.formatHumanDuration(3660), QStringLiteral("1h 1m"));

        const QString tricky = QStringLiteral("/tmp/Курс #1 [2026]/Урок (1)?.mp4");
        const QString encoded = helper.encodePathForThumb(tricky);
        QVERIFY(!encoded.contains(QLatin1Char('/')));
        QVERIFY(!encoded.contains(QLatin1Char('#')));
        QVERIFY(!encoded.contains(QLatin1Char('?')));

        ThumbnailProvider thumbs;
        {
            // Early cancellation & drop while background task runs must never crash
            QScopedPointer<QQuickImageResponse> resp(
                thumbs.requestImageResponse(encoded + QStringLiteral("/12"), QSize(160, 90)));
            QVERIFY(resp != nullptr);
            resp->cancel();
        }
        QTest::qWait(50);
    }

    void testThemeFallbackDefaults() {
        ThemeManager theme;
        QVERIFY(theme.bgCanvas().isValid());
        QVERIFY(theme.accent().isValid());
        QVERIFY(theme.textPrimary().lightnessF() > 0.8);
    }

private:
    QTemporaryDir m_sandboxData;
};

QTEST_MAIN(TestCore)
#include "test_core.moc"
