#include "core/NoteStore.h"
#include "ui/Overlay.h"

#include <QCheckBox>
#include <QLabel>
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
    std::unique_ptr<Overlay> m_overlay;
    QCheckBox *m_box = nullptr;
};

QTEST_MAIN(TestOverlay)
#include "tst_overlay.moc"
