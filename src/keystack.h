// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QImage>
#include <QList>
#include <QStringList>

#include "keydecoder.h"
#include "overlaydata.h"

/** Arranges the latest key presses in the video and lets them come and go. */
class KeyStack
{
public:
    enum Animation {
        None,
        Fade,
        Slide,
        Scale,
    };
    struct Style {
        Qt::Alignment position = Qt::AlignHCenter | Qt::AlignBottom;
        bool vertical = false;
        /** New presses join at the right or the bottom, instead of the left or the top. */
        bool fromEnd = true;
        Animation appear = Fade;
        Animation disappear = Fade;

        static Style fromConfig();
    };

    KeyStack(Overlay::Data *data, const Style &style);

    void add(const KeyPress &press, int64_t now);
    /** Removes what has been shown long enough. Returns when to call this again, or 0. */
    int64_t update(int64_t now);

private:
    struct Entry {
        QStringList keys;
        bool typed = false;
        int repeats = 1;
        int64_t expires = 0;
        int sprite = -1;
        QSizeF size;
    };

    QImage render(const Entry &entry) const;
    void show(Entry &entry);
    void arrange(int64_t now, const Entry *added);
    void remove(qsizetype index, int64_t now);
    QPointF slideOffset(const Entry &entry, bool entering) const;
    void move(int sprite, const Overlay::Motion &motion);

    Overlay::Data *const m_data;
    const Style m_style;
    QList<Entry> m_entries; // Oldest first
    int m_nextSprite = 0;
    uint32_t m_image = 0;
};
