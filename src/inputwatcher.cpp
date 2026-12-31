// SPDX-License-Identifier: GPL-3.0-or-later

#include "inputwatcher.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSocketNotifier>

#include <cerrno>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace
{
QString inputDirectory()
{
    return u"/dev/input"_s;
}

QStringList eventDevices()
{
    const QDir directory(inputDirectory());
    QStringList paths;
    const QStringList names = directory.entryList({u"event*"_s}, QDir::System);
    for (const QString &name : names)
        paths << directory.filePath(name);
    return paths;
}

template<size_t Size>
bool testBit(const unsigned char (&bits)[Size], uint bit)
{
    return bits[bit / 8] & (1 << (bit % 8));
}

bool isWanted(int fd, bool keyboards, bool mice)
{
    unsigned char keys[KEY_MAX / 8 + 1] = {};
    if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keys)), keys) < 0)
        return false;
    // Leaves out power buttons and gamepads, but not number pads.
    return (keyboards && (testBit(keys, KEY_A) || testBit(keys, KEY_KP1))) || (mice && testBit(keys, BTN_LEFT));
}
}

InputWatcher::InputWatcher(QObject *parent)
    : QObject(parent)
{
    // New devices only become readable a moment after they appear.
    m_scanTimer.setSingleShot(true);
    m_scanTimer.setInterval(500ms);
    connect(&m_scanTimer, &QTimer::timeout, this, &InputWatcher::scan);
    connect(&m_directory, &QFileSystemWatcher::directoryChanged, &m_scanTimer, qOverload<>(&QTimer::start));
}

InputWatcher::~InputWatcher()
{
    stop();
}

bool InputWatcher::isPermitted()
{
    // Everyone may read some devices, like game controllers, so one is not enough.
    const QStringList paths = eventDevices();
    return !paths.isEmpty() && std::ranges::all_of(paths, [](const QString &path) {
        return QFileInfo(path).isReadable();
    });
}

void InputWatcher::start(bool keys, bool clicks)
{
    if (m_running || !(keys || clicks))
        return;
    m_running = true;
    m_wantKeys = keys;
    m_wantClicks = clicks;
    m_decoder.reset();
    m_directory.addPath(inputDirectory());
    scan();

    // Pick up locks that are already on, as the light of any keyboard tells.
    unsigned char leds[LED_MAX / 8 + 1] = {};
    for (const Device &device : std::as_const(m_devices)) {
        unsigned char lit[sizeof(leds)] = {};
        if (ioctl(device.fd, EVIOCGLED(sizeof(lit)), lit) < 0)
            continue;
        for (size_t i = 0; i < sizeof(leds); ++i)
            leds[i] |= lit[i];
    }
    for (const auto &[led, key] : {std::pair{LED_NUML, KEY_NUMLOCK}, std::pair{LED_CAPSL, KEY_CAPSLOCK}}) {
        if (testBit(leds, led)) {
            m_decoder.press(key);
            m_decoder.release(key);
        }
    }
}

void InputWatcher::stop()
{
    if (!m_running)
        return;
    m_running = false;
    m_scanTimer.stop();
    m_directory.removePath(inputDirectory());
    const QStringList paths = m_devices.keys();
    for (const QString &path : paths)
        close(path);
    m_decoder.reset();
}

void InputWatcher::scan()
{
    const QStringList paths = eventDevices();
    for (const QString &path : paths) {
        if (!m_devices.contains(path))
            open(path);
    }
}

void InputWatcher::open(const QString &path)
{
    const int fd = ::open(QFile::encodeName(path).constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return;
    if (!isWanted(fd, m_wantKeys, m_wantClicks)) {
        ::close(fd);
        return;
    }
    auto *notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
    connect(notifier, &QSocketNotifier::activated, this, [this, path, fd] {
        read(path, fd);
    });
    m_devices.insert(path, {fd, notifier});
}

void InputWatcher::close(const QString &path)
{
    const Device device = m_devices.take(path);
    device.notifier->setEnabled(false);
    device.notifier->deleteLater(); // May be what called us.
    ::close(device.fd);
}

void InputWatcher::read(const QString &path, int fd)
{
    input_event events[64];
    const ssize_t size = ::read(fd, events, sizeof(events));
    if (size <= 0) {
        if (size == 0 || (errno != EAGAIN && errno != EINTR)) {
            close(path); // Unplugged, possibly with keys held.
            m_decoder.reset();
        }
        return;
    }
    for (size_t i = 0; i < size_t(size) / sizeof(input_event); ++i) {
        const input_event &event = events[i];
        if (event.type != EV_KEY)
            continue;
        if (event.code >= BTN_MISC && event.code < KEY_OK) {
            if (m_wantClicks && event.value == 1 && event.code >= BTN_LEFT && event.code <= BTN_TASK)
                Q_EMIT clicked(event.code == BTN_LEFT ? 0 : event.code == BTN_RIGHT ? 1 : 2);
            continue;
        }
        if (!m_wantKeys)
            continue;
        std::optional<KeyPress> press;
        if (event.value == 1)
            press = m_decoder.press(event.code);
        else if (event.value == 0)
            press = m_decoder.release(event.code);
        // Anything else is a held key repeating.
        if (press)
            Q_EMIT pressed(*press);
    }
}
