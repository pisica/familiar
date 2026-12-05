#include "core/NoteStore.h"
#include "ui/PagesPanel.h"

#include <QLineEdit>
#include <QListWidget>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;
using familiar::NoteStore;
using familiar::ui::PagesPanel;

namespace {

QStringList rows(const QListWidget *list)
{
    QStringList result;
    for (int row = 0; row < list->count(); ++row)
        result << list->item(row)->text().section(u"   "_s, 0, 0);
    return result;
}

} // namespace

class TestPagesPanel : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_notes = std::make_unique<NoteStore>(m_dir->path());
        m_context = *m_notes->createContext(u"Game"_s);
        QVERIFY(m_notes->createPage(m_context, u"dorian"_s));
        QVERIFY(m_notes->createPage(m_context, u"builds"_s));
        QVERIFY(m_notes->writePage(m_context, u"dorian"_s, u"# dorian\n\nSpirit Blade\n"_s));
        m_panel = std::make_unique<PagesPanel>(*m_notes);
        m_panel->setContext(m_context);
        m_search = m_panel->findChild<QLineEdit *>();
        m_list = m_panel->findChild<QListWidget *>();
        QVERIFY(m_search);
        QVERIFY(m_list);
    }

    void cleanup()
    {
        m_panel.reset();
        m_notes.reset();
        m_dir.reset();
    }

    void searchListsOnlyMatchingPages()
    {
        QCOMPARE(m_list->count(), 3);
        QSignalSpy changed(m_panel.get(), &PagesPanel::searchChanged);
        m_search->setText(u"spirit"_s);
        QCOMPARE(rows(m_list), QStringList{u"#dorian"_s});
        QVERIFY(m_list->item(0)->text().contains(u"Spirit Blade"_s)); // the snippet
        QCOMPARE(changed.last().first().toString(), u"spirit"_s);
    }

    void noMatchesSaysSo()
    {
        m_search->setText(u"nothing like this"_s);
        QCOMPARE(m_list->count(), 1);
        QCOMPARE(m_list->item(0)->flags(), Qt::NoItemFlags);
    }

    void clickingAResultOpensThePage()
    {
        QSignalSpy selected(m_panel.get(), &PagesPanel::pageSelected);
        m_search->setText(u"spirit"_s);
        m_list->setCurrentRow(0);
        QCOMPARE(selected.last().first().toString(), u"dorian"_s);
    }

    void clearingTheSearchShowsAllPages()
    {
        m_search->setText(u"spirit"_s);
        m_search->clear();
        QCOMPARE(m_list->count(), 3);
    }

    void switchingGameClearsTheSearch()
    {
        m_search->setText(u"spirit"_s);
        m_panel->setContext(m_context);
        QVERIFY(m_search->text().isEmpty());
    }

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<NoteStore> m_notes;
    std::unique_ptr<PagesPanel> m_panel;
    QString m_context;
    QLineEdit *m_search = nullptr;
    QListWidget *m_list = nullptr;
};

QTEST_MAIN(TestPagesPanel)
#include "tst_pagespanel.moc"
