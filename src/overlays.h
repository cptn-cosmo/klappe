// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QByteArray>
#include <QObject>
#include <QStringList>

#include "keywatcher.h"

class Recorder;
struct wl_keyboard;

/**
 * Shows mouse clicks and key presses on the screen while it is being recorded.
 *
 * Clicks are animated by an effect that comes with KWin. Keys are drawn by KeyOverlay.qml.
 */
class Overlays : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool clicksSupported READ clicksSupported CONSTANT)
    Q_PROPERTY(bool keysPermitted READ keysPermitted CONSTANT)
    /** Whether the chosen source shows what is on top of the screen. */
    Q_PROPERTY(bool visibleInSource READ visibleInSource NOTIFY visibleInSourceChanged)
    Q_PROPERTY(bool showingKeys READ isShowingKeys NOTIFY showingKeysChanged)

public:
    explicit Overlays(Recorder *recorder, QObject *parent = nullptr);
    ~Overlays() override;

    bool clicksSupported() const { return m_clicksSupported; }
    bool keysPermitted() const { return m_keysPermitted; }
    bool visibleInSource() const;
    bool isShowingKeys() const { return m_showingKeys; }

Q_SIGNALS:
    void visibleInSourceChanged();
    void showingKeysChanged();
    void keyPressed(const QStringList &keys, bool typed);

private:
    void update();
    void setShowingClicks(bool show);
    void setShowingKeys(bool show);
    void followKeyboardLayout();

    Recorder *const m_recorder;
    KeyWatcher m_keys;
    wl_keyboard *m_keyboard = nullptr;
    bool m_clicksSupported = false;
    bool m_keysPermitted = false;
    bool m_showingKeys = false;
    bool m_showingClicks = false;
    // What has to be undone, as the user may have turned the effect on already.
    bool m_effectLoaded = false;
    bool m_effectToggled = false;

private Q_SLOTS:
    void setLayout(uint index);
};
