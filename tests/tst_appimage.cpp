// Programs Familiar starts (tools, the browser for links) must not inherit
// the variables the AppImage runtime sets for Familiar alone.
#include "platform/AppImage.h"
#include "platform/MenuEntry.h"

#include <QProcess>
#include <QTest>

using namespace Qt::StringLiterals;

class TestAppImage : public QObject
{
    Q_OBJECT

private slots:
    void startedProgramsDontInheritAppImageVariables();
};

namespace {

// The environment a program started now gets, one NAME=value per line.
QStringList childEnvironment()
{
    QProcess env;
    env.start(u"env"_s, {});
    if (!env.waitForFinished(5000))
        return {};
    return QString::fromLocal8Bit(env.readAllStandardOutput()).split(u'\n', Qt::SkipEmptyParts);
}

bool hasVariable(const QStringList &environment, const QString &name)
{
    return std::ranges::any_of(environment, [&](const QString &line) {
        return line.startsWith(name + u'=');
    });
}

} // namespace

void TestAppImage::startedProgramsDontInheritAppImageVariables()
{
    // As the AppImage runtime sets them.
    const QString appImage = u"/home/someone/Apps/Familiar-0.1.0-x86_64.AppImage"_s;
    qputenv("APPIMAGE", appImage.toLocal8Bit());
    qputenv("APPDIR", "/tmp/.mount_FamiliXXXXXX");
    qputenv("OWD", "/home/someone");
    qputenv("ARGV0", "./Familiar-0.1.0-x86_64.AppImage");
    qputenv("FAMILIAR_TEST_UNRELATED", "kept");

    familiar::platform::leaveAppImageEnvironment();

    const QStringList environment = childEnvironment();
    QVERIFY(!environment.isEmpty());
    for (const QString &name : {u"APPIMAGE"_s, u"APPDIR"_s, u"OWD"_s, u"ARGV0"_s})
        QVERIFY2(!hasVariable(environment, name), qPrintable(name + u" was inherited"_s));
    QVERIFY(hasVariable(environment, u"FAMILIAR_TEST_UNRELATED"_s));

    // Familiar itself still knows which AppImage it was started from.
    QCOMPARE(familiar::platform::appImagePath(), appImage);
    QCOMPARE(familiar::platform::currentProgram(), appImage);
}

QTEST_GUILESS_MAIN(TestAppImage)
#include "tst_appimage.moc"
