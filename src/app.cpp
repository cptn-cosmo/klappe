// SPDX-License-Identifier: GPL-3.0-or-later

#include "app.h"

#include <QAction>
#include <QClipboard>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMenu>
#include <QMetaProperty>
#include <QProcess>
#include <QUrl>
#include <QWindow>

#include <KGlobalAccel>
#include <KIO/OpenFileManagerWindowJob>
#include <KIO/OpenUrlJob>
#include <KLocalizedString>
#include <KNotification>
#include <KStatusNotifierItem>

#include "capabilities.h"
#include "commandbuilder.h"
#include "klappeconfig.h"
#include "recorder.h"

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

App::App(Capabilities *capabilities, Recorder *recorder, QObject *parent)
    : QObject(parent)
    , m_recorder(recorder)
{
    // Settings apply immediately, so write them shortly after each change.
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(500ms);
    connect(&m_saveTimer, &QTimer::timeout, this, [] {
        KlappeConfig::self()->save();
    });
    connect(this, &App::configChanged, &m_saveTimer, qOverload<>(&QTimer::start));

    const QMetaObject *meta = KlappeConfig::self()->metaObject();
    const QMetaMethod changed = QMetaMethod::fromSignal(&App::configChanged);
    for (int i = meta->propertyOffset(); i < meta->propertyCount(); ++i) {
        if (meta->property(i).hasNotifySignal())
            connect(KlappeConfig::self(), meta->property(i).notifySignal(), this, changed);
    }
    connect(capabilities, &Capabilities::changed, this, &App::configChanged);

    connect(recorder, &Recorder::fileSaved, this, &App::notifySaved);
    connect(recorder, &Recorder::failed, this, &App::notifyFailed);
    connect(recorder, &Recorder::stateChanged, this, [this] {
        if (m_quitting && !m_recorder->isActive()) {
            // Let the final “saved” notification go out first.
            QTimer::singleShot(0, qApp, [] {
                QCoreApplication::exit();
            });
            return;
        }
        updateActions();
        updateTray();
    });

    setupActions();
    updateActions();
}

void App::setupActions()
{
    // Global shortcuts are registered without default keys, so that nothing gets grabbed unasked.
    const auto add = [this](const QString &name, const QString &text, const QString &icon) {
        auto *action = new QAction(QIcon::fromTheme(icon), text, this);
        action->setObjectName(name);
        KGlobalAccel::self()->setDefaultShortcut(action, {});
        KGlobalAccel::self()->setShortcut(action, {});
        return action;
    };
    m_toggleAction = add(u"toggle"_s, i18n("Start/Stop Recording"), u"media-record"_s);
    m_pauseAction = add(u"pause"_s, i18n("Pause/Resume Recording"), u"media-playback-pause"_s);
    m_saveReplayAction = add(u"save-replay"_s, i18n("Save Replay"), u"document-save"_s);
    connect(m_toggleAction, &QAction::triggered, m_recorder, &Recorder::toggle);
    connect(m_pauseAction, &QAction::triggered, m_recorder, &Recorder::togglePause);
    connect(m_saveReplayAction, &QAction::triggered, m_recorder, [this] {
        m_recorder->saveReplay();
    });
}

void App::setWindow(QWindow *window)
{
    m_window = window;
    connect(window, &QWindow::visibleChanged, this, &App::updateTray);
}

void App::updateActions()
{
    // The actions stay enabled, as disabled ones would ignore their global shortcut.
    const bool active = m_recorder->isActive();
    m_toggleAction->setText(active ? i18n("Stop") : i18n("Start"));
    m_toggleAction->setIcon(QIcon::fromTheme(active ? u"media-playback-stop"_s : u"media-record"_s));
    const bool paused = m_recorder->state() == Recorder::Paused;
    m_pauseAction->setText(paused ? i18n("Resume") : i18n("Pause"));
    m_pauseAction->setIcon(QIcon::fromTheme(paused ? u"media-playback-start"_s : u"media-playback-pause"_s));
    m_pauseAction->setVisible(active && m_recorder->mode() == "record"_L1);
    m_saveReplayAction->setVisible(active && m_recorder->mode() == "replay"_L1);
}

void App::updateTray()
{
    // Shown while recording, and while the window is hidden so that there is a way back.
    const bool wanted = m_recorder->isActive() || (m_window && !m_window->isVisible());
    if (!wanted) {
        delete m_tray;
        m_tray = nullptr;
        return;
    }
    if (!m_tray) {
        m_tray = new KStatusNotifierItem(u"klappe"_s, this);
        m_tray->setCategory(KStatusNotifierItem::ApplicationStatus);
        m_tray->setStatus(KStatusNotifierItem::Active);
        m_tray->setTitle(i18n("Klappe"));
        m_tray->setStandardActionsEnabled(false);
        m_tray->setAssociatedWindow(m_window);
        auto *menu = new QMenu;
        menu->addActions({m_toggleAction, m_pauseAction, m_saveReplayAction});
        menu->addSeparator();
        connect(menu->addAction(QIcon::fromTheme(u"application-exit"_s), i18n("Quit")), &QAction::triggered, this, &App::quit);
        m_tray->setContextMenu(menu);
    }
    QString status;
    switch (m_recorder->state()) {
    case Recorder::Idle:
        status = i18n("Not recording");
        break;
    case Recorder::Starting:
        status = i18n("Starting…");
        break;
    case Recorder::Running:
        status = m_recorder->mode() == "replay"_L1 ? i18n("Replay is running") : m_recorder->mode() == "stream"_L1 ? i18n("Streaming") : i18n("Recording");
        break;
    case Recorder::Paused:
        status = i18n("Paused");
        break;
    case Recorder::Stopping:
        status = i18n("Finishing…");
        break;
    }
    const QString icon = m_recorder->state() == Recorder::Paused ? u"media-playback-pause"_s
        : m_recorder->isActive()                                 ? u"media-record"_s
                                                                 : u"org.kde.klappe"_s;
    m_tray->setIconByName(icon);
    m_tray->setToolTip(icon, i18n("Klappe"), status);
}

int App::customizedCount() const
{
    int count = 0;
    const auto items = KlappeConfig::self()->items();
    for (const KConfigSkeletonItem *item : items) {
        if (item->group() == "Advanced"_L1 && !item->isDefault())
            ++count;
    }
    return count;
}

void App::resetAdvanced()
{
    auto *config = KlappeConfig::self();
    const auto items = config->items();
    for (KConfigSkeletonItem *item : items) {
        if (item->group() != "Advanced"_L1 || item->isDefault())
            continue;
        item->swapDefault();
        const QVariant value = item->property();
        item->swapDefault();
        // Through the property, so that the UI hears about it.
        config->QObject::setProperty(item->name().toUtf8().constData(), value);
    }
}

QString App::commandPreview() const
{
    return m_recorder->command().preview(KlappeConfig::streamKey());
}

void App::openFile(const QString &path)
{
    auto *job = new KIO::OpenUrlJob(QUrl::fromLocalFile(path));
    job->start();
}

void App::showInFolder(const QString &path)
{
    KIO::highlightInFileManager({QUrl::fromLocalFile(path)});
}

void App::copy(const QString &text)
{
    QGuiApplication::clipboard()->setText(text);
}

void App::configureShortcuts()
{
    if (!QProcess::startDetached(u"systemsettings"_s, {u"kcm_keys"_s}))
        QProcess::startDetached(u"kcmshell6"_s, {u"kcm_keys"_s});
}

void App::quit()
{
    if (m_recorder->isActive()) {
        m_quitting = true;
        m_recorder->stop();
    } else {
        // Not quit(), which would ask the window to close and end up here again.
        QCoreApplication::exit();
    }
}

void App::notifySaved(const QString &path)
{
    auto *notification = new KNotification(u"saved"_s);
    notification->setTitle(i18n("Recording saved"));
    notification->setText(QFileInfo(path).fileName().toHtmlEscaped());
    notification->setUrls({QUrl::fromLocalFile(path)});
    connect(notification->addDefaultAction(i18n("Open")), &KNotificationAction::activated, this, [this, path] {
        openFile(path);
    });
    connect(notification->addAction(i18n("Show in Folder")), &KNotificationAction::activated, this, [this, path] {
        showInFolder(path);
    });
    notification->sendEvent();
}

void App::notifyFailed(const QString &message)
{
    if (m_window && m_window->isActive())
        return; // Already visible in the window.
    KNotification::event(u"failed"_s, i18n("Recording problem"), message.toHtmlEscaped());
}
