// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QFile>
#include <QObject>
#include <QRectF>
#include <QTimer>

#include <memory>

#include "inputwatcher.h"
#include "keystack.h"
#include "pointertracker.h"

class Recorder;
struct wl_keyboard;

/**
 * Puts mouse clicks and key presses into the video, but not on the screen.
 *
 * They are drawn by a plugin in gpu-screen-recorder, see plugin/overlay.cpp.
 */
class Overlays : public QObject
{
    Q_OBJECT
    /** Whether input devices may be read, which everything here depends on. */
    Q_PROPERTY(bool permitted READ isPermitted CONSTANT)
    Q_PROPERTY(bool clicksSupported READ clicksSupported CONSTANT)
    /** Whether it is known where on the screen the chosen source is. */
    Q_PROPERTY(bool clicksLocatable READ clicksLocatable NOTIFY clicksLocatableChanged)

public:
    explicit Overlays(Recorder *recorder, QObject *parent = nullptr);
    ~Overlays() override;

    bool isPermitted() const { return m_permitted; }
    bool clicksSupported() const { return m_clicksSupported; }
    bool clicksLocatable() const;

    /** Where a point on the screen ends up in the video, from 0 to 1. The picture is centered if its shape differs. */
    static QPointF toVideo(QPointF point, const QRectF &captured, QSizeF video);

Q_SIGNALS:
    void clicksLocatableChanged();

private:
    void prepare(const QString &path);
    void update();
    void updateKeys();
    void addClick(int button);
    void followKeyboardLayout();
    void release();
    static QRectF capturedArea();

    Recorder *const m_recorder;
    InputWatcher m_input;
    PointerTracker m_pointer;
    QFile m_file;
    Overlay::Data *m_data = nullptr;
    std::unique_ptr<KeyStack> m_keys;
    QTimer m_keyTimer;
    QRectF m_captured;
    wl_keyboard *m_keyboard = nullptr;
    bool m_permitted = false;
    bool m_clicksSupported = false;

private Q_SLOTS:
    void setLayout(uint index);
};
