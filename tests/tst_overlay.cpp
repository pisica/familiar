#include "core/NoteStore.h"
#include "ui/Overlay.h"

#include <QApplication>
#include <QCheckBox>
#include <QLabel>
#include <QMouseEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;
using familiar::NowItem;
using familiar::ui::Overlay;

namespace {

// Longer than the overlay's delay between a tick and reporting it.
constexpr int kPastTickDelayMs = 600;

QLabel *labelNextTo(const QCheckBox *box)
{
    return box->parentWidget()->findChild<QLabel *>();
}

QList<NowItem> manyItems(int count, const QString &text)
{
    QList<NowItem> items;
    for (int i = 0; i < count; ++i)
        items << NowItem{.line = i, .done = false, .text = text};
    return items;
}

// Drags from the overlay's bottom-right corner by `delta`, like a user would.
void dragCorner(Overlay &overlay, QPoint delta)
{
    QWidget *grip = overlay.childAt(overlay.width() - 3, overlay.height() - 3);
    QVERIFY(grip);
    const QPoint local(grip->width() / 2, grip->height() / 2);
    const QPoint start = grip->mapToGlobal(local);
    const auto send = [&](QEvent::Type type, QPoint global, Qt::MouseButtons buttons) {
        QMouseEvent event(type, grip->mapFromGlobal(global), global, global, Qt::LeftButton,
                          buttons, Qt::NoModifier);
        QApplication::sendEvent(grip, &event);
    };
    send(QEvent::MouseButtonPress, start, Qt::LeftButton);
    send(QEvent::MouseMove, start + delta, Qt::LeftButton);
    send(QEvent::MouseButtonRelease, start + delta, Qt::NoButton);
}

} // namespace

class TestOverlay : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        m_overlay = std::make_unique<Overlay>();
        m_overlay->setContextName(u"Game"_s);
        m_overlay->setItems({NowItem{.line = 2, .done = false, .text = u"Talk to Varric"_s}});
        m_box = m_overlay->findChild<QCheckBox *>();
        QVERIFY(m_box);
    }

    void cleanup() { m_overlay.reset(); }

    void tickIsReportedAfterTheDelay()
    {
        QSignalSpy checked(m_overlay.get(), &Overlay::itemChecked);
        m_box->setChecked(true);
        QVERIFY(labelNextTo(m_box)->font().strikeOut());
        QCOMPARE(checked.size(), 0); // not straight away
        QTRY_COMPARE_WITH_TIMEOUT(checked.size(), 1, kPastTickDelayMs);
        QCOMPARE(checked[0][0].toString(), u"Game"_s);
        QCOMPARE(checked[0][1].value<NowItem>().line, 2);
    }

    void untickingBeforeTheDelayKeepsTheItem()
    {
        QSignalSpy checked(m_overlay.get(), &Overlay::itemChecked);
        m_box->setChecked(true);
        m_box->setChecked(false);
        QVERIFY(!labelNextTo(m_box)->font().strikeOut());
        QTest::qWait(kPastTickDelayMs);
        QCOMPARE(checked.size(), 0);
    }

    void longItemsWrapToTheWidth()
    {
        m_overlay->resize(Overlay::kMinimumSize.width(), 400);
        m_overlay->setItems({NowItem{.line = 0, .done = false, .text = u"Short"_s},
                             NowItem{.line = 1,
                                     .done = false,
                                     .text = u"Find the last astrarium in the Hinterlands, "
                                             "near the Crossroads and the river ford"_s}});
        m_overlay->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_overlay.get()));
        const QList<QCheckBox *> boxes = visibleBoxes();
        QCOMPARE(boxes.size(), 2);
        QLabel *shortLabel = labelNextTo(boxes[0]);
        QLabel *longLabel = labelNextTo(boxes[1]);
        QVERIFY(longLabel->height() >= 2 * shortLabel->height()); // two lines or more, all shown
        QVERIFY(longLabel->geometry().right() < longLabel->parentWidget()->width());
        QVERIFY(!scrollBar()->isVisible());
    }

    void tooManyItemsScroll()
    {
        m_overlay->setItems(manyItems(30, u"Saving dragon bone"_s));
        m_overlay->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_overlay.get()));
        QCOMPARE(m_overlay->size(), Overlay::kDefaultSize); // doesn't grow with its items
        QTRY_VERIFY(scrollBar()->isVisible());
        QVERIFY(scrollBar()->maximum() > 0);

        m_overlay->resize(Overlay::kDefaultSize.width(), 1000);
        QTRY_VERIFY(!scrollBar()->isVisible()); // they all fit now
    }

    void dragTheCornerToResize()
    {
        m_overlay->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_overlay.get()));
        QSignalSpy resized(m_overlay.get(), &Overlay::resized);
        dragCorner(*m_overlay, {60, 40});
        const QSize bigger = Overlay::kDefaultSize + QSize(60, 40);
        QCOMPARE(m_overlay->size(), bigger);
        QCOMPARE(resized.size(), 1);
        QCOMPARE(resized[0][0].toSize(), bigger);

        dragCorner(*m_overlay, {-1000, -1000});
        QCOMPARE(m_overlay->size(), Overlay::kMinimumSize); // never smaller
    }

    void tickingAgainReportsOnce()
    {
        QSignalSpy checked(m_overlay.get(), &Overlay::itemChecked);
        m_box->setChecked(true);
        m_box->setChecked(false);
        m_box->setChecked(true);
        QTest::qWait(kPastTickDelayMs);
        QCOMPARE(checked.size(), 1);
    }

private:
    QList<QCheckBox *> visibleBoxes() const
    {
        QList<QCheckBox *> result;
        for (QCheckBox *box : m_overlay->findChildren<QCheckBox *>()) {
            if (box->isVisibleTo(m_overlay.get()))
                result << box;
        }
        return result;
    }

    QScrollBar *scrollBar() const
    {
        return m_overlay->findChild<QScrollArea *>()->verticalScrollBar();
    }

    std::unique_ptr<Overlay> m_overlay;
    QCheckBox *m_box = nullptr;
};

QTEST_MAIN(TestOverlay)
#include "tst_overlay.moc"
