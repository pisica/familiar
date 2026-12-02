#pragma once

#include "core/Result.h"

#include <QAbstractNativeEventFilter>
#include <QKeySequence>
#include <QList>
#include <QObject>

namespace familiar::platform {

// System-wide hotkeys that fire while another application (the game) has focus.
// Implementations: x11/GlobalHotkeysX11.cpp; stub/GlobalHotkeysStub.cpp elsewhere.
class GlobalHotkeys final : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT

public:
    explicit GlobalHotkeys(QObject *parent = nullptr);
    ~GlobalHotkeys() override;

    GlobalHotkeys(const GlobalHotkeys &) = delete;
    GlobalHotkeys &operator=(const GlobalHotkeys &) = delete;

    // Grabs the first key combination of `sequence`; `activated(id)` reports it.
    // Fails if another application already owns the combination.
    [[nodiscard]] Result<> registerHotkey(int id, const QKeySequence &sequence);
    void unregisterAll();

    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;

signals:
    void activated(int id);

private:
    struct Binding {
        int id = 0;
        quint32 keycode = 0;
        quint32 modifiers = 0;
    };
    QList<Binding> m_bindings;
};

} // namespace familiar::platform
