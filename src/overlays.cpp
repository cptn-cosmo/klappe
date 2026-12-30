// SPDX-License-Identifier: GPL-3.0-or-later

#include "overlays.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QGuiApplication>

#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client-protocol.h>

#include "klappeconfig.h"
#include "recorder.h"

using namespace Qt::StringLiterals;

namespace
{
constexpr int DBusTimeout = 1000;

QVariant callEffects(const QString &method)
{
    QDBusMessage message = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Effects"_s, u"org.kde.kwin.Effects"_s, method);
    message << u"mouseclick"_s;
    return QDBusConnection::sessionBus().call(message, QDBus::Block, DBusTimeout).arguments().value(0);
}

// A loaded effect still waits for its shortcut to be pressed.
void toggleEffect()
{
    QDBusMessage message =
        QDBusMessage::createMethodCall(u"org.kde.kglobalaccel"_s, u"/component/kwin"_s, u"org.kde.kglobalaccel.Component"_s, u"invokeShortcut"_s);
    message << u"ToggleMouseClick"_s;
    QDBusConnection::sessionBus().call(message, QDBus::Block, DBusTimeout);
}

QDBusMessage layoutCall(const QString &method)
{
    return QDBusMessage::createMethodCall(u"org.kde.keyboard"_s, u"/Layouts"_s, u"org.kde.KeyboardLayouts"_s, method);
}

// The compositor hands its keymap to everyone who asks for a keyboard.
void onKeymap(void *data, wl_keyboard *, uint32_t format, int32_t fd, uint32_t size)
{
    if (format == WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 && size > 0) {
        void *map = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
        if (map != MAP_FAILED) {
            const char *text = static_cast<const char *>(map);
            static_cast<KeyDecoder *>(data)->setKeymap(QByteArray(text, qstrnlen(text, size)));
            munmap(map, size);
        }
    }
    close(fd);
}

constexpr wl_keyboard_listener KeyboardListener{
    .keymap = onKeymap,
    .enter = [](void *, wl_keyboard *, uint32_t, wl_surface *, wl_array *) {},
    .leave = [](void *, wl_keyboard *, uint32_t, wl_surface *) {},
    .key = [](void *, wl_keyboard *, uint32_t, uint32_t, uint32_t, uint32_t) {},
    .modifiers = [](void *, wl_keyboard *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) {},
    .repeat_info = [](void *, wl_keyboard *, int32_t, int32_t) {},
};
}

Overlays::Overlays(Recorder *recorder, QObject *parent)
    : QObject(parent)
    , m_recorder(recorder)
    , m_clicksSupported(callEffects(u"isEffectSupported"_s).toBool())
    , m_keysPermitted(KeyWatcher::isPermitted())
{
    connect(recorder, &Recorder::stateChanged, this, &Overlays::update);
    const auto *config = KlappeConfig::self();
    connect(config, &KlappeConfig::sourceChanged, this, &Overlays::visibleInSourceChanged);
    connect(config, &KlappeConfig::customSourceChanged, this, &Overlays::visibleInSourceChanged);
    connect(&m_keys, &KeyWatcher::pressed, this, [this](const KeyPress &press) {
        if (press.shortcut || KlappeConfig::showKeys() == "all"_L1)
            Q_EMIT keyPressed(press.keys, press.typed);
    });
}

Overlays::~Overlays()
{
    setShowingClicks(false);
    if (m_keyboard)
        wl_keyboard_destroy(m_keyboard);
}

bool Overlays::visibleInSource() const
{
    if (!KlappeConfig::customSource().trimmed().isEmpty())
        return true; // Could be anything.
    const QString source = KlappeConfig::source();
    return !source.startsWith("/dev/"_L1) && source != "window"_L1 && source != "focused"_L1;
}

void Overlays::update()
{
    const bool wanted = m_recorder->state() == Recorder::Running && visibleInSource();
    setShowingClicks(wanted && m_clicksSupported && KlappeConfig::showClicks());
    setShowingKeys(wanted && m_keysPermitted && KlappeConfig::showKeys() != "off"_L1);
}

void Overlays::setShowingClicks(bool show)
{
    if (m_showingClicks == show)
        return;
    m_showingClicks = show;
    if (show) {
        m_effectLoaded = !callEffects(u"isEffectLoaded"_s).toBool() && callEffects(u"loadEffect"_s).toBool();
        m_effectToggled = callEffects(u"supportInformation"_s).toString().contains("enabled: false"_L1);
        if (m_effectToggled)
            toggleEffect();
    } else if (m_effectLoaded) {
        callEffects(u"unloadEffect"_s);
    } else if (m_effectToggled) {
        toggleEffect();
    }
}

void Overlays::setShowingKeys(bool show)
{
    if (m_showingKeys == show)
        return;
    m_showingKeys = show;
    if (show) {
        followKeyboardLayout();
        m_keys.start();
    } else {
        m_keys.stop();
    }
    Q_EMIT showingKeysChanged();
}

void Overlays::followKeyboardLayout()
{
    if (m_keyboard)
        return;
    auto *wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    // Qt has a keyboard whenever the seat does; asking without one is a protocol error.
    if (!wayland || !wayland->seat() || !wayland->keyboard())
        return;
    m_keyboard = wl_seat_get_keyboard(wayland->seat());
    wl_keyboard_add_listener(m_keyboard, &KeyboardListener, &m_keys.decoder());

    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.connect(u"org.kde.keyboard"_s, u"/Layouts"_s, u"org.kde.KeyboardLayouts"_s, u"layoutChanged"_s, this, SLOT(setLayout(uint)));
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(layoutCall(u"getLayout"_s)), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        if (const QDBusPendingReply<uint> reply = *watcher; !reply.isError())
            setLayout(reply.value());
        watcher->deleteLater();
    });
}

void Overlays::setLayout(uint index)
{
    m_keys.decoder().setLayout(index);
}
