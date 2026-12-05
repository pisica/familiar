#include "core/NoteStore.h"
#include "ui/PageEditor.h"

#include <QApplication>
#include <QClipboard>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBrowser>
#include <QTextFrame>
#include <QTextTable>

using namespace Qt::StringLiterals;
using familiar::NoteStore;
using familiar::ui::PageEditor;

namespace {

QPushButton *button(const PageEditor &page, const QString &text)
{
    for (QPushButton *b : page.findChildren<QPushButton *>()) {
        if (b->text() == text)
            return b;
    }
    return nullptr;
}

QTextTable *firstTable(QTextDocument *document)
{
    for (QTextFrame *frame : document->rootFrame()->childFrames()) {
        if (auto *table = qobject_cast<QTextTable *>(frame))
            return table;
    }
    return nullptr;
}

void setClipboard(const QString &html, const QString &text)
{
    auto *data = new QMimeData;
    if (!html.isEmpty())
        data->setHtml(html);
    data->setText(text);
    QApplication::clipboard()->setMimeData(data);
}

} // namespace

class TestPageEditor : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_notes = std::make_unique<NoteStore>(m_dir->path());
        m_page = std::make_unique<PageEditor>(*m_notes);
        m_editor = m_page->findChild<QPlainTextEdit *>();
        QVERIFY(m_editor);
        m_viewer = m_page->findChild<QTextBrowser *>();
        QVERIFY(m_viewer);
        m_stack = m_page->findChild<QStackedWidget *>();
        QVERIFY(m_stack);
    }

    void cleanup()
    {
        m_page.reset();
        m_notes.reset();
        m_dir.reset();
    }

    void pagesOpenInView()
    {
        openPage(u"# dorian\n\nKnight Enchanter\n"_s);
        QVERIFY(m_page->isViewing());
        QCOMPARE(m_stack->currentWidget(), m_viewer);
        QVERIFY(m_viewer->toPlainText().contains(u"Knight Enchanter"_s));
    }

    void viewDrawsTables()
    {
        openPage(u"# dorian\n\n| Order | Skill |\n| --- | --- |\n| 1 | Spirit Blade |\n"_s);
        QTextTable *table = firstTable(m_viewer->document());
        QVERIFY(table);
        QCOMPARE(table->rows(), 2);
        QCOMPARE(table->columns(), 2);
        QCOMPARE(table->format().border(), 1.0);
    }

    void buttonSwitchesBetweenViewAndEdit()
    {
        openPage(u"# dorian\n"_s);
        QPushButton *edit = button(*m_page, u"Edit"_s);
        QVERIFY(edit);
        edit->click();
        QVERIFY(!m_page->isViewing());
        QCOMPARE(m_stack->currentWidget(), m_editor);
        QCOMPARE(edit->text(), u"View"_s);
        edit->click();
        QVERIFY(m_page->isViewing());
        QCOMPARE(edit->text(), u"Edit"_s);
    }

    void switchingToViewSavesAndShowsEdits()
    {
        openPage(u"# dorian\n"_s);
        m_page->setViewing(false);
        m_editor->moveCursor(QTextCursor::End);
        m_editor->insertPlainText(u"\n- Spirit Blade first\n"_s);
        m_page->setViewing(true);
        QVERIFY(m_notes->readPage(m_context, m_slug).contains(u"Spirit Blade first"_s));
        QVERIFY(m_viewer->toPlainText().contains(u"Spirit Blade first"_s));
    }

    void viewFollowsChangesOnDisk()
    {
        openPage(u"# dorian\n"_s);
        QVERIFY(m_notes->writePage(m_context, m_slug, u"# dorian\n\nQuick note\n"_s));
        m_page->reloadFromDisk();
        QVERIFY(m_viewer->toPlainText().contains(u"Quick note"_s));
    }

    void searchHighlightsMatchesInBothModes()
    {
        openPage(u"# dorian\n\nSpirit Blade, then spirit blade again\n"_s);
        m_page->setSearchText(u"spirit"_s);
        QCOMPARE(m_viewer->extraSelections().size(), 2);
        QCOMPARE(m_editor->extraSelections().size(), 2);
        QCOMPARE(m_viewer->textCursor().selectedText(), u"Spirit"_s); // scrolled to the first
        m_page->setViewing(false);
        QCOMPARE(m_editor->extraSelections().size(), 2);
        m_page->setSearchText({});
        QVERIFY(m_viewer->extraSelections().isEmpty());
        QVERIFY(m_editor->extraSelections().isEmpty());
    }

    void highlightsLookThroughMarkdownMarks()
    {
        openPage(u"# dorian\n\n**Spirit** Blade first\n"_s);
        m_page->setSearchText(u"spirit blade"_s);
        QCOMPARE(m_viewer->extraSelections().size(), 1);
        QCOMPARE(m_viewer->extraSelections().first().cursor.selectedText(), u"Spirit Blade"_s);
        QCOMPARE(m_editor->extraSelections().size(), 1);
        QCOMPARE(m_editor->extraSelections().first().cursor.selectedText(),
                 u"Spirit** Blade"_s); // from the first letter, so the opening ** stays plain
    }

    void openingAPageReturnsToView()
    {
        openPage(u"# dorian\n"_s);
        m_page->setViewing(false);
        m_page->openPage(m_slug);
        QVERIFY(m_page->isViewing());
    }

    void pasteConvertsHtml()
    {
        setClipboard(u"<h2>Stats</h2><ul><li>Crit</li><li>Attack</li></ul>"_s,
                     u"StatsCritAttack"_s);
        m_editor->paste();
        QCOMPARE(m_editor->toPlainText(), u"## Stats\n\n- Crit\n- Attack"_s);
    }

    void pasteTidiesPlainText()
    {
        setClipboard({}, u"a\tb\nc\td"_s);
        m_editor->paste();
        QCOMPARE(m_editor->toPlainText(), u"| a | b |\n| --- | --- |\n| c | d |"_s);
    }

    void ctrlShiftVPastesPlainText()
    {
        setClipboard(u"<ul><li>Crit</li></ul>"_s, u"Crit\tx"_s);
        QTest::keyClick(m_editor, Qt::Key_V, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(m_editor->toPlainText(), u"Crit\tx"_s);
    }

    void copyIsPlainTextOnly()
    {
        m_editor->setPlainText(u"- one\n- two"_s);
        m_editor->selectAll();
        m_editor->copy();
        const QMimeData *data = QApplication::clipboard()->mimeData();
        QVERIFY(!data->hasHtml());
        QCOMPARE(data->text(), u"- one\n- two"_s);
    }

private:
    void openPage(const QString &text)
    {
        const auto context = m_notes->createContext(u"Game"_s);
        QVERIFY(context);
        m_context = *context;
        const auto slug = m_notes->createPage(m_context, u"dorian"_s);
        QVERIFY(slug);
        m_slug = *slug;
        QVERIFY(m_notes->writePage(m_context, m_slug, text));
        m_page->setContext(m_context);
        m_page->openPage(m_slug);
    }

    std::unique_ptr<QTemporaryDir> m_dir;
    QString m_context;
    QString m_slug;
    QTextBrowser *m_viewer = nullptr;
    QStackedWidget *m_stack = nullptr;
    std::unique_ptr<NoteStore> m_notes;
    std::unique_ptr<PageEditor> m_page;
    QPlainTextEdit *m_editor = nullptr;
};

QTEST_MAIN(TestPageEditor)
#include "tst_pageeditor.moc"
