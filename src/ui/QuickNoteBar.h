#pragma once

#include <QSet>
#include <QWidget>

class QCompleter;
class QLabel;
class QLineEdit;
class QStringListModel;

namespace familiar::ui {

// The quick-note input that pops up over the game on the hotkey. It shows where
// the note will go (current state or #tag pages) and completes existing tags.
class QuickNoteBar final : public QWidget {
    Q_OBJECT

public:
    explicit QuickNoteBar(QWidget *parent = nullptr);

    void setContextName(const QString &name);
    void setPageTitles(const QStringList &titles); // existing tags, for completion

    // Shows the bar below `anchor` (global coordinates; above it if there is no
    // room), or near the top of the primary screen if `anchor` is empty.
    void popup(const QRect &anchor);

signals:
    void submitted(const QString &text);
    void cancelled(); // Escape: the caller hands focus back to the game
    void focusLost(); // the user clicked elsewhere: focus is already where they want it

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void changeEvent(QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    enum class Outcome { Submit, Cancel, FocusLost };
    void finish(Outcome outcome);

    void updateDestinationHint();
    void updateCompletion();
    void insertCompletion(const QString &completion);
    // Where the word under the cursor starts, and the tag it spells (without '#').
    [[nodiscard]] qsizetype wordStartAtCursor() const;
    [[nodiscard]] QString tagPrefixAtCursor() const;

    QLabel *m_hint = nullptr;
    QLineEdit *m_edit = nullptr;
    QCompleter *m_completer = nullptr;
    QStringListModel *m_tagModel = nullptr;
    QSet<QString> m_existingSlugs;
    QString m_context;
    bool m_finishing = false;
};

} // namespace familiar::ui
