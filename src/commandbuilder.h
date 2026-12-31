// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QDateTime>
#include <QString>
#include <QStringList>

class KlappeConfig;

/** The facts about this machine that influence the command line. */
struct CommandContext {
    QString primaryScreen;
    QStringList codecs;
    QString gpuVendor;
    QString socketPath;
    QDateTime now;
    /** The plugin that draws clicks and keys. Empty when it cannot be used. */
    QString overlayPlugin;
};

struct Command {
    QStringList arguments;
    /** The file being recorded. Empty for replays and streams. */
    QString outputFile;
    /** Handed over in the environment, so that it does not show up in process lists. */
    QString authToken;
    /** Whether the overlay plugin is part of the arguments. */
    bool usesOverlay = false;
    /** Why the settings cannot be used, or empty when they can. */
    QString error;

    /** Shell-quoted command for display, with the stream key masked. */
    QString preview(const QString &streamKey) const;
};

/** Whether a point on the screen can be found in the video. Not so if the user picks something in the portal. */
bool canLocateClicks(const KlappeConfig &config);

/** Translates the settings into gpu-screen-recorder arguments. */
Command buildCommand(const KlappeConfig &config, const CommandContext &context);
