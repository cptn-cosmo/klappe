// SPDX-License-Identifier: GPL-3.0-or-later

#include "overlays.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QScreen>

#include <new>
#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client-protocol.h>

#include "commandbuilder.h"
#include "klappeconfig.h"
#include "recorder.h"

using namespace Qt::StringLiterals;

namespace
{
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
    , m_permitted(InputWatcher::isPermitted())
    , m_clicksSupported(PointerTracker::isSupported())
{
    connect(recorder, &Recorder::overlayRequested, this, &Overlays::prepare);
    connect(recorder, &Recorder::stateChanged, this, &Overlays::update);
    const auto *config = KlappeConfig::self();
    connect(config, &KlappeConfig::sourceChanged, this, &Overlays::clicksLocatableChanged);
    connect(config, &KlappeConfig::customSourceChanged, this, &Overlays::clicksLocatableChanged);

    m_keyTimer.setSingleShot(true);
    connect(&m_keyTimer, &QTimer::timeout, this, &Overlays::updateKeys);
    connect(&m_input, &InputWatcher::pressed, this, [this](const KeyPress &press) {
        if (!m_keys || (!press.shortcut && KlappeConfig::showKeys() != "all"_L1))
            return;
        m_keys->add(press, Overlay::now());
        updateKeys();
    });
    connect(&m_input, &InputWatcher::clicked, this, &Overlays::addClick);
}

Overlays::~Overlays()
{
    release();
    if (m_keyboard)
        wl_keyboard_destroy(m_keyboard);
}

bool Overlays::clicksLocatable() const
{
    return canLocateClicks(*KlappeConfig::self());
}

QPointF Overlays::toVideo(QPointF point, const QRectF &captured, QSizeF video)
{
    const QSizeF picture = captured.size().scaled(video, Qt::KeepAspectRatio);
    const double x = (video.width() - picture.width()) / 2 + (point.x() - captured.x()) / captured.width() * picture.width();
    const double y = (video.height() - picture.height()) / 2 + (point.y() - captured.y()) / captured.height() * picture.height();
    return {x / video.width(), y / video.height()};
}

QRectF Overlays::capturedArea()
{
    const QString source = KlappeConfig::source();
    if (source == "region"_L1) {
        static const QRegularExpression region(uR"(^(\d+)x(\d+)\+(-?\d+)\+(-?\d+)$)"_s);
        const auto match = region.match(KlappeConfig::region());
        return QRectF(match.captured(3).toInt(), match.captured(4).toInt(), match.captured(1).toInt(), match.captured(2).toInt());
    }
    if (source == "primary"_L1)
        return QGuiApplication::primaryScreen()->geometry();
    const auto screens = QGuiApplication::screens();
    for (const QScreen *screen : screens) {
        if (screen->name() == source)
            return screen->geometry();
    }
    return {};
}

void Overlays::prepare(const QString &path)
{
    release();
    m_file.setFileName(path);
    // Pressed keys are nobody else's business.
    if (!m_file.open(QIODevice::ReadWrite | QIODevice::Truncate, QFile::ReadOwner | QFile::WriteOwner) || !m_file.resize(sizeof(Overlay::Data))) {
        release();
        return;
    }
    uchar *memory = m_file.map(0, sizeof(Overlay::Data));
    if (!memory) {
        release();
        return;
    }
    // The file starts out as zeros, which is a valid state of everything in it.
    m_data = std::launder(reinterpret_cast<Overlay::Data *>(memory));
    m_data->version = Overlay::Version;
    m_captured = canLocateClicks(*KlappeConfig::self()) ? capturedArea() : QRectF();
}

void Overlays::release()
{
    m_input.stop();
    m_pointer.stop();
    m_keyTimer.stop();
    m_keys.reset();
    m_data = nullptr;
    m_file.close(); // Unmaps too.
    if (!m_file.fileName().isEmpty())
        m_file.remove();
}

void Overlays::update()
{
    if (!m_recorder->isActive()) {
        release();
        return;
    }
    if (m_data && m_recorder->state() == Recorder::Running) {
        const bool clicks = KlappeConfig::showClicks() && m_clicksSupported && !m_captured.isEmpty();
        const bool keys = KlappeConfig::showKeys() != "off"_L1;
        if (clicks)
            m_pointer.start();
        if (keys) {
            followKeyboardLayout();
            if (!m_keys)
                m_keys = std::make_unique<KeyStack>(m_data, KeyStack::Style::fromConfig());
        }
        m_input.start(keys, clicks);
    } else {
        // Nothing is read during a pause. What is still shown goes away as usual.
        m_input.stop();
        m_pointer.stop();
    }
}

void Overlays::updateKeys()
{
    if (!m_keys)
        return;
    const int64_t now = Overlay::now();
    if (const int64_t next = m_keys->update(now))
        m_keyTimer.start(std::chrono::milliseconds((next - now) / 1'000'000 + 1));
}

void Overlays::addClick(int button)
{
    const auto position = m_pointer.position();
    const QSizeF video(m_data->videoWidth, m_data->videoHeight);
    if (!position || video.isEmpty() || !m_captured.contains(*position))
        return;
    const QPointF point = toVideo(*position, m_captured, video);
    Overlay::Click &click = m_data->clicks[m_data->clickIndex.fetch_add(1) % Overlay::ClickCount];
    click.time.store(0);
    click.x = float(point.x());
    click.y = float(point.y());
    click.button = uint32_t(button);
    click.time.store(Overlay::now(), std::memory_order_release);
    m_data->revision.fetch_add(1, std::memory_order_release);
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
    wl_keyboard_add_listener(m_keyboard, &KeyboardListener, &m_input.decoder());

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
    m_input.decoder().setLayout(index);
}
