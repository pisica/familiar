#include "core/NoteStore.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;
using familiar::AddedNote;
using familiar::NoteStore;
using familiar::NowItem;
using familiar::PageInfo;
using familiar::Result;

namespace {

QString readAll(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

void writeAll(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(bytes);
}

const QString kGame = u"Game"_s;

} // namespace

class TestNoteStore : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> m_dir; // fresh for every test
    std::unique_ptr<NoteStore> m_store;

    QString trashDir() const { return m_dir->path() + u"/.trash"_s; }

private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(m_dir->isValid());
        m_store = std::make_unique<NoteStore>(m_dir->path());
        m_store->setTrashMode(NoteStore::TrashMode::Internal);
        QVERIFY(m_store->createContext(kGame));
    }

    // --- Contexts --------------------------------------------------------------

    void createContextReturnsSanitizedName()
    {
        const Result<QString> created = m_store->createContext(u"Dragon Age: Inquisition"_s);
        QVERIFY(created);
        QCOMPARE(*created, u"Dragon Age Inquisition"_s);
        QVERIFY(m_store->hasContext(*created));
        QVERIFY(!m_store->createContext(u"///"_s));
    }

    void namesMatchIgnoringCase()
    {
        QCOMPARE(m_store->findContext(u"game"_s), kGame);
        QCOMPARE(m_store->findContext(u"  GAME "_s), kGame);
        QVERIFY(!m_store->findContext(u"Other"_s));
        QVERIFY(!m_store->findContext(u"///"_s));

        const Result<QString> duplicate = m_store->createContext(u"GAME"_s);
        QVERIFY(!duplicate);
        QVERIFY(duplicate.error().contains(kGame));
        QCOMPARE(m_store->contexts(), QStringList{kGame});
    }

    void renameAndDeleteContext()
    {
        QVERIFY(m_store->createContext(u"poe"_s));
        QCOMPARE(*m_store->renameContext(u"poe"_s, u"PoE"_s), u"PoE"_s); // case only
        QVERIFY(!m_store->renameContext(u"PoE"_s, kGame));               // taken
        QCOMPARE(*m_store->renameContext(u"PoE"_s, u"Path of Exile"_s), u"Path of Exile"_s);
        QCOMPARE(m_store->contexts(), (QStringList{kGame, u"Path of Exile"_s}));
        QVERIFY(!m_store->renameContext(u"missing"_s, u"x"_s));

        QVERIFY(m_store->deleteContext(kGame));
        QCOMPARE(m_store->contexts(), QStringList{u"Path of Exile"_s});
        QCOMPARE(QDir(trashDir()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size(), 1);
    }

    // --- Quick notes -----------------------------------------------------------

    void untaggedNotesGoToCurrentState()
    {
        const Result<AddedNote> added = m_store->addNote(kGame, u"Farming T15 maps"_s);
        QVERIFY(added);
        QVERIFY(added->wentToCurrentState());
        QVERIFY(m_store->addNote(kGame, u"  Save   for Divine "_s));
        QCOMPARE(readAll(m_store->currentStateFile(kGame)),
                 u"# Now\n\n- [ ] Farming T15 maps\n- [ ] Save for Divine\n"_s);
        QCOMPARE(m_store->openItemCount(kGame), 2);
    }

    void taggedNotesGoToPages()
    {
        Result<AddedNote> added = m_store->addNote(kGame, u"#Dorian Knight Enchanter"_s);
        QVERIFY(added);
        QCOMPARE(added->pages, QStringList{u"Dorian"_s});
        QCOMPARE(added->createdPages, QStringList{u"Dorian"_s});

        // Existing pages match case-insensitively and keep their first title.
        added = m_store->addNote(kGame, u"#dorian #mechanics Spirit Blade scales"_s);
        QVERIFY(added);
        QCOMPARE(added->pages, (QStringList{u"Dorian"_s, u"mechanics"_s}));
        QCOMPARE(added->createdPages, QStringList{u"mechanics"_s});

        QCOMPARE(readAll(m_store->pageFile(kGame, u"dorian"_s)),
                 u"# Dorian\n\n- Knight Enchanter\n- Spirit Blade scales\n"_s);
        QVERIFY(!QFile::exists(m_store->currentStateFile(kGame)));

        const QList<PageInfo> pages = m_store->pages(kGame);
        QCOMPARE(pages.size(), 2);
        QCOMPARE(pages[0].title, u"Dorian"_s);
        QCOMPARE(pages[0].noteCount, 2);
    }

    void appendsOnANewLineToHandEditedFiles()
    {
        writeAll(m_store->pageFile(kGame, u"build"_s), "# Build\n\nhand-written text");
        QVERIFY(m_store->addNote(kGame, u"#build more"_s));
        QCOMPARE(readAll(m_store->pageFile(kGame, u"build"_s)),
                 u"# Build\n\nhand-written text\n- more\n"_s);
    }

    void rejectsEmptyNotesAndMissingContexts()
    {
        QVERIFY(!m_store->addNote(u"missing"_s, u"text"_s));
        QVERIFY(!m_store->addNote(QString(), u"text"_s));
        QVERIFY(!m_store->addNote(kGame, u"#onlytag"_s));
        QVERIFY(!m_store->addNote(kGame, u"   "_s));
    }

    // --- Current state ---------------------------------------------------------

    void tickItems()
    {
        QVERIFY(m_store->addNote(kGame, u"one"_s));
        QVERIFY(m_store->addNote(kGame, u"two"_s));
        QList<NowItem> items = m_store->currentState(kGame);
        QCOMPARE(items.size(), 2);

        QVERIFY(m_store->setItemDone(kGame, items[1], true));
        items = m_store->currentState(kGame);
        QVERIFY(!items[0].done);
        QVERIFY(items[1].done);
        QCOMPARE(m_store->openItemCount(kGame), 1);
    }

    void tickRefusesAnItemThatChanged()
    {
        QVERIFY(m_store->addNote(kGame, u"one"_s));
        NowItem stale = m_store->currentState(kGame).first();
        stale.text = u"something else"_s;
        QVERIFY(!m_store->setItemDone(kGame, stale, true));
        stale.line = 99;
        QVERIFY(!m_store->setItemDone(kGame, stale, true));
    }

    void clearDoneItems()
    {
        QVERIFY(m_store->writePage(
            kGame, NoteStore::kCurrentStateSlug,
            u"# Now\n\n- [x] done one\n- [ ] open\n* [X] done two\nfree text"_s));
        QCOMPARE(*m_store->clearDoneItems(kGame), 2);
        QCOMPARE(readAll(m_store->currentStateFile(kGame)), u"# Now\n\n- [ ] open\nfree text\n"_s);
        QCOMPARE(*m_store->clearDoneItems(kGame), 0);
    }

    // --- Pages -----------------------------------------------------------------

    void createRenameMergeDeletePages()
    {
        QCOMPARE(*m_store->createPage(kGame, u"Builds"_s), u"builds"_s);
        QVERIFY(!m_store->createPage(kGame, u"builds"_s)); // exists, any case
        QVERIFY(!m_store->createPage(kGame, u"2bad"_s));   // not a valid tag
        QVERIFY(m_store->addNote(kGame, u"#builds Spirit Blade first"_s));
        QVERIFY(m_store->addNote(kGame, u"#vivienne Knight Enchanter"_s));

        // A new slug renames the file and its header.
        QCOMPARE(*m_store->renamePage(kGame, u"vivienne"_s, u"Viv"_s), u"viv"_s);
        QVERIFY(!QFile::exists(m_store->pageFile(kGame, u"vivienne"_s)));
        QCOMPARE(readAll(m_store->pageFile(kGame, u"viv"_s)), u"# Viv\n\n- Knight Enchanter\n"_s);
        // Only the title's case changed: same file, new header.
        QCOMPARE(*m_store->renamePage(kGame, u"viv"_s, u"VIV"_s), u"viv"_s);
        QCOMPARE(m_store->pageTitle(kGame, u"viv"_s), u"VIV"_s);
        // Never onto another page.
        const Result<QString> clash = m_store->renamePage(kGame, u"viv"_s, u"builds"_s);
        QVERIFY(!clash);
        QVERIFY(clash.error().contains(u"Merge"_s));

        // Merge appends the notes (not the header) and removes the source.
        QVERIFY(m_store->mergePage(kGame, u"viv"_s, u"builds"_s));
        QVERIFY(!QFile::exists(m_store->pageFile(kGame, u"viv"_s)));
        QCOMPARE(readAll(m_store->pageFile(kGame, u"builds"_s)),
                 u"# Builds\n\n- Spirit Blade first\n- Knight Enchanter\n"_s);

        QVERIFY(m_store->deletePage(kGame, u"builds"_s));
        QVERIFY(m_store->pages(kGame).isEmpty());
        QCOMPARE(QDir(trashDir()).entryList(QDir::Files).size(), 2);
    }

    void currentStateIsProtected()
    {
        const QString now = NoteStore::kCurrentStateSlug;
        QVERIFY(!m_store->deletePage(kGame, now));
        QVERIFY(!m_store->renamePage(kGame, now, u"x"_s));
        QVERIFY(m_store->createPage(kGame, u"x"_s));
        QVERIFY(!m_store->mergePage(kGame, now, u"x"_s));
        QVERIFY(!m_store->mergePage(kGame, u"x"_s, u"x"_s));
        QVERIFY(m_store->pages(kGame).size() == 1); // the current state is not a tag page
    }

    void readAndWritePages()
    {
        QVERIFY(m_store->writePage(kGame, u"notes"_s, u"# Notes\n\nfree text"_s));
        QCOMPARE(m_store->readPage(kGame, u"notes"_s), u"# Notes\n\nfree text\n"_s);
        QCOMPARE(m_store->pageTitle(kGame, u"notes"_s), u"Notes"_s);
        QVERIFY(!m_store->writePage(u"missing"_s, u"notes"_s, u"x"_s));
    }
};

QTEST_GUILESS_MAIN(TestNoteStore)
#include "tst_notestore.moc"
