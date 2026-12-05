// Moving the notes: they must always be complete in at least one place.
#include "app/DataFolder.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;
using familiar::FolderContents;

namespace {

void write(const QString &path, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(content);
}

QByteArray read(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

} // namespace

class TestDataFolder : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_tmp;
    QString m_from;

    [[nodiscard]] QString path(const QString &name) const { return m_tmp->filePath(name); }

private slots:
    // A data folder like a real one: games with pages, a game with no pages
    // yet, the trash, a name with spaces and accents.
    void init()
    {
        m_tmp = std::make_unique<QTemporaryDir>();
        QVERIFY(m_tmp->isValid());
        m_from = path(u"from"_s);
        write(m_from + u"/contexts/Path of Exile/_now.md"_s, "- [ ] Find the vendor\n");
        write(m_from + u"/contexts/Path of Exile/builds.md"_s, "# Builds\n");
        write(m_from + u"/contexts/Café Débutant/notes.md"_s, "été\n");
        QVERIFY(QDir().mkpath(m_from + u"/contexts/Empty game"_s));
        write(m_from + u"/.trash/old page.md"_s, "deleted\n");
    }

    void cleanup()
    {
        QFile::setPermissions(m_from + u"/contexts/Path of Exile/builds.md"_s,
                              QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        m_tmp.reset();
    }

    void movesEverything()
    {
        const QString to = path(u"to"_s);
        QVERIFY(familiar::copyDataFolder(m_from, to));
        QVERIFY(familiar::removeCopiedDataFolder(m_from, to));

        QVERIFY(!QFileInfo::exists(m_from));
        QCOMPARE(read(to + u"/contexts/Path of Exile/_now.md"_s), "- [ ] Find the vendor\n");
        QCOMPARE(read(to + u"/contexts/Path of Exile/builds.md"_s), "# Builds\n");
        QCOMPARE(read(to + u"/contexts/Café Débutant/notes.md"_s), "été\n");
        QVERIFY(QFileInfo(to + u"/contexts/Empty game"_s).isDir());
        QCOMPARE(read(to + u"/.trash/old page.md"_s), "deleted\n");
    }

    void intoAnExistingEmptyFolder()
    {
        const QString to = path(u"empty"_s);
        QVERIFY(QDir().mkpath(to));
        QVERIFY(familiar::copyDataFolder(m_from, to));
        QCOMPARE(read(to + u"/contexts/Path of Exile/builds.md"_s), "# Builds\n");
    }

    // A file that can't be copied: nothing is moved, and no half copy is left.
    void failedCopyChangesNothing()
    {
        const QString to = path(u"to"_s);
        QVERIFY(QFile::setPermissions(m_from + u"/contexts/Path of Exile/builds.md"_s,
                                      QFileDevice::WriteOwner));
        QVERIFY(!familiar::copyDataFolder(m_from, to));
        QVERIFY(!QFileInfo::exists(to));
        QCOMPARE(read(m_from + u"/contexts/Path of Exile/_now.md"_s), "- [ ] Find the vendor\n");

        const QString empty = path(u"empty"_s);
        QVERIFY(QDir().mkpath(empty));
        QVERIFY(!familiar::copyDataFolder(m_from, empty));
        QVERIFY(QDir(empty).exists());
        QVERIFY(QDir(empty).isEmpty(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot));
    }

    // Something in the destination is never overwritten.
    void neverCopiesOverOtherFiles()
    {
        const QString to = path(u"busy"_s);
        write(to + u"/contexts/Path of Exile/_now.md"_s, "someone else's\n");
        QVERIFY(!familiar::copyDataFolder(m_from, to));
        QCOMPARE(read(to + u"/contexts/Path of Exile/_now.md"_s), "someone else's\n");
    }

    void refusesToCopyIntoItself()
    {
        QVERIFY(!familiar::copyDataFolder(m_from, m_from + u"/inside"_s));
        QVERIFY(!QFileInfo::exists(m_from + u"/inside"_s));
        QVERIFY(!familiar::copyDataFolder(m_from, m_from));
        QVERIFY(!familiar::copyDataFolder(m_from, m_tmp->path()));
    }

    // A note that changed after the copy, or has no copy, stays where it is.
    void removesOnlyWhatWasCopiedIntact()
    {
        const QString to = path(u"to"_s);
        QVERIFY(familiar::copyDataFolder(m_from, to));
        write(m_from + u"/contexts/Path of Exile/builds.md"_s, "# Builds, edited since\n");
        write(m_from + u"/contexts/Path of Exile/new.md"_s, "new\n");

        QVERIFY(!familiar::removeCopiedDataFolder(m_from, to));
        QCOMPARE(read(m_from + u"/contexts/Path of Exile/builds.md"_s), "# Builds, edited since\n");
        QCOMPARE(read(m_from + u"/contexts/Path of Exile/new.md"_s), "new\n");
        QVERIFY(!QFileInfo::exists(m_from + u"/contexts/Path of Exile/_now.md"_s));
        QVERIFY(!QFileInfo::exists(m_from + u"/contexts/Café Débutant"_s));
    }

    void choosingAFolder()
    {
        QCOMPARE(familiar::folderContents(m_from), FolderContents::Familiar);
        QCOMPARE(familiar::dataFolderIn(m_from), m_from); // use the notes there

        const QString empty = path(u"empty"_s);
        QVERIFY(QDir().mkpath(empty));
        QCOMPARE(familiar::folderContents(empty), FolderContents::Nothing);
        QCOMPARE(familiar::dataFolderIn(empty), empty);

        const QString documents = path(u"Documents"_s);
        write(documents + u"/letter.txt"_s, "dear\n");
        QCOMPARE(familiar::folderContents(documents), FolderContents::Other);
        QCOMPARE(familiar::dataFolderIn(documents), documents + u"/Familiar"_s);
    }
};

QTEST_GUILESS_MAIN(TestDataFolder)
#include "tst_datafolder.moc"
