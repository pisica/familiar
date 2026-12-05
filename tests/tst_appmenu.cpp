#include "app/ToolRunner.h"
#include "core/NoteStore.h"
#include "ui/AppMenu.h"

#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using familiar::NoteStore;
using familiar::ToolRunner;
using familiar::ui::AppMenu;

class TestAppMenu : public QObject {
    Q_OBJECT

private slots:
    void entries()
    {
        QTemporaryDir dir;
        NoteStore notes(dir.path());
        ToolRunner runner(dir.path());
        AppMenu menu(notes, runner, [] {
            return AppMenu::State{.context = u"Game"_s, .overlayVisible = true};
        });
        emit menu.aboutToShow(); // builds it
        QStringList shown;
        for (const QAction *action : menu.actions()) {
            if (!action->isSeparator())
                shown << action->text();
        }
        // No quick note, main window, notes folder or settings: offered elsewhere.
        QCOMPARE(shown, QStringList({u"Show overlay"_s, u"Game: Game"_s, u"Running tools"_s,
                                     u"Quit"_s}));
    }
};

QTEST_MAIN(TestAppMenu)
#include "tst_appmenu.moc"
