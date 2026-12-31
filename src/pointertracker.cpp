// SPDX-License-Identifier: GPL-3.0-or-later

#include "pointertracker.h"

#include <QCursor>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QGuiApplication>
#include <QTemporaryFile>

using namespace Qt::StringLiterals;

namespace
{
constexpr int DBusTimeout = 1000;
const QString ObjectPath = u"/Pointer"_s;
const QString ScriptName = u"klappe-pointer"_s;

// Reports at most every 8 ms, as mice can move a thousand times per second.
constexpr auto Script = R"(
const timer = new QTimer();
timer.interval = 8;
timer.singleShot = true;
let pending = false;
function report() {
    pending = false;
    const position = workspace.cursorPos;
    callDBus("%1", "/Pointer", "org.kde.klappe.Pointer", "moved", position.x + "," + position.y);
    timer.start();
}
timer.timeout.connect(() => {
    if (pending)
        report();
});
workspace.cursorPosChanged.connect(() => {
    if (timer.active)
        pending = true;
    else
        report();
});
report();
)"_L1;

bool isX11()
{
    return QGuiApplication::platformName() == "xcb"_L1;
}

QDBusMessage callScripting(const QString &path, const QString &interface, const QString &method, const QVariantList &arguments = {})
{
    QDBusMessage message = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, path, interface, method);
    message.setArguments(arguments);
    return QDBusConnection::sessionBus().call(message, QDBus::Block, DBusTimeout);
}

void unloadScript()
{
    callScripting(u"/Scripting"_s, u"org.kde.kwin.Scripting"_s, u"unloadScript"_s, {ScriptName});
}
}

PointerTracker::PointerTracker(QObject *parent)
    : QObject(parent)
{
}

PointerTracker::~PointerTracker()
{
    stop();
}

bool PointerTracker::isSupported()
{
    if (isX11())
        return true;
    const auto *bus = QDBusConnection::sessionBus().interface();
    return bus && bus->isServiceRegistered(u"org.kde.KWin"_s);
}

void PointerTracker::start()
{
    if (m_running)
        return;
    m_running = true;
    if (isX11())
        return;

    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.registerObject(ObjectPath, this, QDBusConnection::ExportScriptableSlots);
    // KWin reads the file while loading.
    QTemporaryFile file;
    if (!file.open())
        return;
    file.write(QString(Script).arg(bus.baseService()).toUtf8());
    file.close();
    unloadScript(); // Left over if this app crashed.
    const QDBusReply<int> id = callScripting(u"/Scripting"_s, u"org.kde.kwin.Scripting"_s, u"loadScript"_s, {file.fileName(), ScriptName});
    if (id.isValid() && id.value() >= 0)
        callScripting(u"/Scripting/Script%1"_s.arg(id.value()), u"org.kde.kwin.Script"_s, u"run"_s);
}

void PointerTracker::stop()
{
    if (!m_running)
        return;
    m_running = false;
    m_position.reset();
    if (isX11())
        return;
    unloadScript();
    QDBusConnection::sessionBus().unregisterObject(ObjectPath);
}

std::optional<QPointF> PointerTracker::position() const
{
    return isX11() ? QPointF(QCursor::pos()) : m_position;
}

void PointerTracker::moved(const QString &position)
{
    m_position = QPointF(position.section(u',', 0, 0).toDouble(), position.section(u',', 1).toDouble());
}
