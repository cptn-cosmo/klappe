// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QDBusConnection>
#include <QObject>
#include <QPointF>

#include <optional>

/**
 * Knows where the mouse pointer is, whichever window it is over.
 *
 * Wayland does not tell applications, so a small script in KWin reports it.
 */
class PointerTracker : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.klappe.Pointer")

public:
    explicit PointerTracker(QObject *parent = nullptr);
    ~PointerTracker() override;

    static bool isSupported();

    void start();
    void stop();

    /** In the coordinates of QScreen. Empty while unknown. */
    std::optional<QPointF> position() const;

public Q_SLOTS:
    Q_SCRIPTABLE Q_NOREPLY void moved(const QString &position);

private:
    std::optional<QPointF> m_position;
    bool m_running = false;
};
