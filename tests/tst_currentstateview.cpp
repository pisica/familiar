#include "core/NoteStore.h"
#include "ui/CurrentStateView.h"
#include "ui/PageEditor.h"

#include <QCheckBox>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

using namespace Qt::StringLiterals;
using familiar::NoteStore;
using familiar::ui::CurrentStateView;
using familiar::ui::PageEditor;

class TestCurrentStateView : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_notes = std::make_unique<NoteStore>(m_dir->path());
        m_context = *m_notes->createContext(u"Game"_s);
        m_view = std::make_unique<CurrentStateView>(*m_notes);
    }

    void cleanup()
    {
        m_view.reset();
        m_notes.reset();
        m_dir.reset();
    }

    void showsItemsCrossingOutDoneOnes()
    {
        open(u"# Now\n\n- [ ] Saving dragon bone\n- [x] Talk to Varric\n"_s);
        QCOMPARE(boxes().size(), 2);
        QVERIFY(!boxes()[0]->isChecked());
        QVERIFY(boxes()[1]->isChecked());
        QCOMPARE(edits()[0]->text(), u"Saving dragon bone"_s);
        QVERIFY(!edits()[0]->font().strikeOut());
        QVERIFY(edits()[1]->font().strikeOut());
        QVERIFY(!notice()->isVisible());
    }

    void noticeCountsLinesItCannotShow()
    {
        open(u"# Now\n\n- [ ] item\nfree text\n## Heading\n"_s);
        QCOMPARE(boxes().size(), 1);
        QVERIFY(notice()->isVisible());
        QVERIFY(notice()->text().contains(u": 2."_s));
        // Kept as they are when items change.
        boxes()[0]->click();
        QCOMPARE(fileText(), u"# Now\n\n- [x] item\nfree text\n## Heading\n"_s);
    }

    void tickAndUntick()
    {
        open(u"# Now\n\n- [ ] one\n- [ ] two\n"_s);
        boxes()[1]->click();
        QCOMPARE(fileText(), u"# Now\n\n- [ ] one\n- [x] two\n"_s);
        QVERIFY(edits()[1]->font().strikeOut());
        boxes()[1]->click();
        QCOMPARE(fileText(), u"# Now\n\n- [ ] one\n- [ ] two\n"_s);
        QVERIFY(!edits()[1]->font().strikeOut());
    }

    void editTextWithEnter()
    {
        open(u"# Now\n\n- [x] Saving dragn bone\n"_s);
        QLineEdit *edit = edits()[0];
        startEditing(edit);
        edit->selectAll();
        QTest::keyClicks(edit, u"Saving dragon bone"_s);
        QTest::keyClick(edit, Qt::Key_Return);
        QCOMPARE(fileText(), u"# Now\n\n- [x] Saving dragon bone\n"_s);
        QVERIFY(!edit->hasFocus());

        // A second edit of the same item works too (its text was picked up).
        startEditing(edit);
        QTest::keyClicks(edit, u"!"_s);
        QTest::keyClick(edit, Qt::Key_Return);
        QCOMPARE(fileText(), u"# Now\n\n- [x] Saving dragon bone!\n"_s);
    }

    void escapeCancelsAnEdit()
    {
        open(u"# Now\n\n- [ ] one\n"_s);
        QLineEdit *edit = edits()[0];
        startEditing(edit);
        QTest::keyClicks(edit, u" typo"_s);
        QTest::keyClick(edit, Qt::Key_Escape);
        QCOMPARE(edit->text(), u"one"_s);
        QVERIFY(!edit->hasFocus());
        QCOMPARE(fileText(), u"# Now\n\n- [ ] one\n"_s);
    }

    void emptyTextIsRefused()
    {
        open(u"# Now\n\n- [ ] one\n"_s);
        QLineEdit *edit = edits()[0];
        startEditing(edit);
        edit->selectAll();
        QTest::keyClick(edit, Qt::Key_Delete);
        QTest::keyClick(edit, Qt::Key_Return);
        QCOMPARE(fileText(), u"# Now\n\n- [ ] one\n"_s);
        QCOMPARE(edits()[0]->text(), u"one"_s);
    }

    void deleteAnItem()
    {
        open(u"# Now\n\n- [ ] one\n- [x] two\n"_s);
        deleteButtons()[0]->click();
        QCOMPARE(fileText(), u"# Now\n\n- [x] two\n"_s);
        QTRY_COMPARE(boxes().size(), 1); // the old rows go at the next event loop pass
        QCOMPARE(edits()[0]->text(), u"two"_s);
    }

    void addAnItem()
    {
        open(u"# Now\n\n- [ ] one\n"_s);
        QLineEdit *add = addField();
        startEditing(add);
        QTest::keyClicks(add, u"Ask #dorian about the amulet"_s);
        QTest::keyClick(add, Qt::Key_Return);
        QCOMPARE(fileText(), u"# Now\n\n- [ ] one\n- [ ] Ask #dorian about the amulet\n"_s);
        QVERIFY(add->text().isEmpty());
        QTRY_COMPARE(boxes().size(), 2);
    }

    void reloadKeepsTheTextBeingEdited()
    {
        open(u"# Now\n\n- [ ] one\n- [ ] two\n"_s);
        QLineEdit *edit = edits()[0];
        startEditing(edit);
        QTest::keyClicks(edit, u" more"_s);

        // Ticked elsewhere (the overlay): shown at once, the edit is kept.
        QVERIFY(m_notes->setItemDone(m_context, m_notes->currentState(m_context)[1], true));
        m_view->reload();
        QVERIFY(boxes()[1]->isChecked());
        QCOMPARE(edit->text(), u"one more"_s);

        // A quick note adds an item: the list is rebuilt once the edit ends.
        QVERIFY(m_notes->addNote(m_context, u"three"_s));
        m_view->reload();
        QCOMPARE(edit->text(), u"one more"_s);
        QTest::keyClick(edit, Qt::Key_Return);
        QCOMPARE(fileText(), u"# Now\n\n- [ ] one more\n- [x] two\n- [ ] three\n"_s);
        QTRY_COMPARE(boxes().size(), 3);
    }

    void searchHighlightsMatchingItems()
    {
        open(u"# Now\n\n- [ ] Saving **dragon** bone\n- [ ] Talk to Varric\n"_s);
        m_view->setSearchText(u"dragon bone"_s);
        QVERIFY(edits()[0]->parentWidget()->autoFillBackground());
        QVERIFY(!edits()[1]->parentWidget()->autoFillBackground());
        m_view->setSearchText({});
        QVERIFY(!edits()[0]->parentWidget()->autoFillBackground());
    }

    void pageEditorShowsTheChecklistWithoutEditMode()
    {
        QVERIFY(m_notes->writePage(m_context, NoteStore::kCurrentStateSlug,
                                   u"# Now\n\n- [ ] one\n"_s));
        QVERIFY(m_notes->addNote(m_context, u"#dorian Knight Enchanter"_s));
        PageEditor page(*m_notes);
        page.show();
        page.setContext(m_context);
        auto *stack = page.findChild<QStackedWidget *>();
        auto *checklist = page.findChild<CurrentStateView *>();
        QPushButton *mode = nullptr;
        for (QPushButton *b : page.findChildren<QPushButton *>()) {
            if (b->text() == u"Edit"_s)
                mode = b;
        }
        QVERIFY(mode);

        page.openPage(NoteStore::kCurrentStateSlug);
        QCOMPARE(stack->currentWidget(), checklist);
        QVERIFY(!mode->isVisible());
        page.setViewing(false); // no Edit mode for it
        QCOMPARE(stack->currentWidget(), checklist);

        page.openPage(u"dorian"_s);
        QVERIFY(stack->currentWidget() != checklist);
        QVERIFY(mode->isVisible());
    }

private:
    void open(const QString &text)
    {
        QVERIFY(m_notes->writePage(m_context, NoteStore::kCurrentStateSlug, text));
        m_view->setContext(m_context);
        m_view->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_view.get()));
    }

    static void startEditing(QLineEdit *edit)
    {
        edit->window()->activateWindow();
        edit->setFocus();
        QTRY_VERIFY(edit->hasFocus());
        edit->end(false);
    }

    QString fileText() const
    {
        QFile file(m_notes->currentStateFile(m_context));
        if (!file.open(QIODevice::ReadOnly))
            return {};
        return QString::fromUtf8(file.readAll());
    }

    // Rows still shown (old ones are hidden before they are deleted).
    template<typename T> QList<T *> visible() const
    {
        QList<T *> result;
        for (T *widget : m_view->findChildren<T *>()) {
            if (widget->parentWidget()->isVisibleTo(m_view.get()))
                result << widget;
        }
        return result;
    }

    QList<QCheckBox *> boxes() const { return visible<QCheckBox>(); }

    QList<QLineEdit *> edits() const
    {
        QList<QLineEdit *> result = visible<QLineEdit>();
        result.removeAll(addField());
        return result;
    }

    QList<QToolButton *> deleteButtons() const
    {
        QList<QToolButton *> result;
        for (QToolButton *button : visible<QToolButton>()) {
            if (button->text() == u"✕"_s)
                result << button;
        }
        return result;
    }

    QLineEdit *addField() const
    {
        for (QLineEdit *edit : m_view->findChildren<QLineEdit *>()) {
            if (!edit->placeholderText().isEmpty())
                return edit;
        }
        return nullptr;
    }

    QLabel *notice() const { return m_view->findChildren<QLabel *>().first(); }

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<NoteStore> m_notes;
    std::unique_ptr<CurrentStateView> m_view;
    QString m_context;
};

QTEST_MAIN(TestCurrentStateView)
#include "tst_currentstateview.moc"
