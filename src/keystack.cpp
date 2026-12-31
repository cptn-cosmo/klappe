// SPDX-License-Identifier: GPL-3.0-or-later

#include "keystack.h"

#include <QFontDatabase>
#include <QPainter>

#include <KLocalizedString>

#include <cmath>
#include <cstring>

#include "klappeconfig.h"

using namespace Qt::StringLiterals;

namespace
{
constexpr qsizetype MaximumEntries = 5;
constexpr qsizetype MaximumText = 24;
constexpr int64_t Lifetime = 2'000'000'000;
constexpr int64_t MoveDuration = 220'000'000;

KeyStack::Animation animation(const QString &name)
{
    return name == "none"_L1 ? KeyStack::None : name == "slide"_L1 ? KeyStack::Slide : name == "scale"_L1 ? KeyStack::Scale : KeyStack::Fade;
}
}

KeyStack::Style KeyStack::Style::fromConfig()
{
    const QString position = KlappeConfig::keysPosition();
    const QString horizontal = position.section(u'-', 0, 0);
    const QString vertical = position.section(u'-', 1);
    Style style;
    style.position = horizontal == "start"_L1 ? Qt::AlignLeft : horizontal == "end"_L1 ? Qt::AlignRight : Qt::AlignHCenter;
    style.position |= vertical == "start"_L1 ? Qt::AlignTop : vertical == "center"_L1 ? Qt::AlignVCenter : Qt::AlignBottom;
    style.vertical = KlappeConfig::keysStack() == "vertical"_L1;
    style.fromEnd = KlappeConfig::keysFrom() != "start"_L1;
    style.appear = animation(KlappeConfig::keysAppear());
    style.disappear = animation(KlappeConfig::keysDisappear());
    return style;
}

KeyStack::KeyStack(Overlay::Data *data, const Style &style)
    : m_data(data)
    , m_style(style)
{
}

void KeyStack::add(const KeyPress &press, int64_t now)
{
    if (m_data->videoHeight == 0)
        return; // Not recording yet.

    Entry *last = m_entries.isEmpty() ? nullptr : &m_entries.last();
    const bool continues = last && last->typed && press.typed;
    const bool repeats = last && !press.typed && !last->typed && last->keys == press.keys;
    if (!continues && !repeats) {
        m_entries.append({.keys = press.keys, .typed = press.typed, .expires = now + Lifetime, .size = {}});
        show(m_entries.last());
        arrange(now, &m_entries.last());
    } else {
        if (continues)
            last->keys.first() = QString(last->keys.first() + press.keys.first()).right(MaximumText);
        else
            ++last->repeats;
        last->expires = now + Lifetime;
        // The changed picture goes into another sprite, as this one may be in use right now.
        const int old = last->sprite;
        const Overlay::Motion motion = m_data->sprites[old].motion;
        show(*last);
        move(last->sprite, motion);
        move(old, {});
        arrange(now, nullptr);
    }
}

int64_t KeyStack::update(int64_t now)
{
    bool removed = false;
    while (!m_entries.isEmpty() && m_entries.first().expires <= now) {
        remove(0, now);
        removed = true;
    }
    if (removed)
        arrange(now, nullptr);
    return m_entries.isEmpty() ? 0 : m_entries.first().expires;
}

QImage KeyStack::render(const Entry &entry) const
{
    const double unit = std::min<uint32_t>(m_data->videoWidth, m_data->videoHeight) * 0.055;
    const double height = std::clamp(std::round(unit), 16.0, double(Overlay::MaxHeight - 4));
    const double spacing = std::round(height * 0.12);

    QFont font = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    font.setPixelSize(int(height * 0.5));
    font.setWeight(QFont::DemiBold);
    font.setHintingPreference(QFont::PreferNoHinting);
    const QFontMetricsF metrics(font);

    QStringList caps = entry.keys;
    if (entry.typed)
        caps.first().replace(u' ', QChar::Nbsp);
    if (entry.repeats > 1)
        caps << i18nc("@info how often a key was pressed", "×%1", entry.repeats);

    // A pixel of room on each side for smooth edges.
    QList<QRectF> rects;
    double x = 1;
    for (const QString &cap : std::as_const(caps)) {
        const double width = std::ceil(std::max(height, metrics.horizontalAdvance(cap) + height * 0.5));
        rects << QRectF(x, 1, width, height);
        x += width + spacing;
    }
    const int width = std::min(int(x - spacing + 1), int(Overlay::MaxWidth));

    QImage image(width, int(height) + 2, QImage::Format_RGBA8888_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setFont(font);
    const double line = std::max(1.0, height / 40);
    for (qsizetype i = 0; i < caps.size(); ++i) {
        const bool count = entry.repeats > 1 && i == caps.size() - 1;
        // The same in every color scheme, to stay readable on any video.
        painter.setBrush(QColor(26, 26, 31, 225));
        painter.setPen(count ? QPen(Qt::NoPen) : QPen(QColor(255, 255, 255, 80), line));
        painter.drawRoundedRect(rects.at(i).adjusted(line / 2, line / 2, -line / 2, -line / 2), height * 0.18, height * 0.18);
        painter.setPen(Qt::white);
        painter.drawText(rects.at(i), Qt::AlignCenter, caps.at(i));
    }
    return image;
}

void KeyStack::show(Entry &entry)
{
    const QImage image = render(entry);
    entry.size = image.size();
    entry.sprite = m_nextSprite;
    m_nextSprite = (m_nextSprite + 1) % Overlay::SpriteCount;

    move(entry.sprite, {});
    Overlay::Sprite &sprite = m_data->sprites[entry.sprite];
    const size_t line = size_t(image.width()) * 4;
    for (int y = 0; y < image.height(); ++y)
        std::memcpy(m_data->pixels[entry.sprite] + size_t(y) * line, image.constScanLine(y), line);
    sprite.width = uint32_t(image.width());
    sprite.height = uint32_t(image.height());
    sprite.image.store(++m_image, std::memory_order_release);
}

void KeyStack::arrange(int64_t now, const Entry *added)
{
    const QSizeF video(m_data->videoWidth, m_data->videoHeight);
    const double unit = std::min(video.width(), video.height()) * 0.055;
    const double margin = unit * 0.7;
    const double spacing = unit * (m_style.vertical ? 0.2 : 0.4);
    const double available = (m_style.vertical ? video.height() : video.width()) - 2 * margin;
    const auto length = [this](const Entry &entry) {
        return m_style.vertical ? entry.size.height() : entry.size.width();
    };
    const auto total = [&] {
        double sum = spacing * double(m_entries.size() - 1);
        for (const Entry &entry : std::as_const(m_entries))
            sum += length(entry);
        return sum;
    };
    const int addedSprite = added ? added->sprite : -1;
    while (m_entries.size() > MaximumEntries || (m_entries.size() > 1 && total() > available))
        remove(0, now);

    // The top left corner of something that is aligned within the video.
    const auto align = [margin](double outer, double inner, bool start, bool end) {
        return start ? margin : end ? outer - margin - inner : (outer - inner) / 2;
    };
    const auto alignX = [&](double width) {
        return align(video.width(), width, m_style.position & Qt::AlignLeft, m_style.position & Qt::AlignRight);
    };
    const auto alignY = [&](double height) {
        return align(video.height(), height, m_style.position & Qt::AlignTop, m_style.position & Qt::AlignBottom);
    };

    double along = m_style.vertical ? alignY(total()) : alignX(total());
    for (qsizetype i = 0; i < m_entries.size(); ++i) {
        const Entry &entry = m_entries.at(m_style.fromEnd ? i : m_entries.size() - 1 - i);
        const QPointF corner = m_style.vertical ? QPointF(alignX(entry.size.width()), along) : QPointF(along, alignY(entry.size.height()));
        along += length(entry) + spacing;

        const QPointF center = corner + QPointF(entry.size.width() / 2, entry.size.height() / 2);
        const Overlay::State target{float(center.x()), float(center.y()), 1, 1};
        Overlay::Motion motion{.from = target, .to = target, .start = now, .duration = MoveDuration};
        if (entry.sprite == addedSprite) {
            const QPointF offset = slideOffset(entry, true);
            switch (m_style.appear) {
            case None:
                motion.duration = 0;
                break;
            case Slide:
                motion.from.x += float(offset.x());
                motion.from.y += float(offset.y());
                [[fallthrough]];
            case Fade:
                motion.from.opacity = 0;
                break;
            case Scale:
                motion.from.scale = 0.4f;
                motion.from.opacity = 0;
                break;
            }
        } else {
            motion.from = m_data->sprites[entry.sprite].motion.at(now);
            if (m_style.appear == None)
                motion.duration = 0;
        }
        move(entry.sprite, motion);
    }
}

void KeyStack::remove(qsizetype index, int64_t now)
{
    const Entry entry = m_entries.takeAt(index);
    const Overlay::State from = m_data->sprites[entry.sprite].motion.at(now);
    Overlay::Motion motion{.from = from, .to = from, .start = now, .duration = MoveDuration};
    motion.to.opacity = 0;
    const QPointF offset = slideOffset(entry, false);
    switch (m_style.disappear) {
    case None:
        motion.duration = 0;
        break;
    case Slide:
        motion.to.x += float(offset.x());
        motion.to.y += float(offset.y());
        break;
    case Fade:
        break;
    case Scale:
        motion.to.scale = 0.4f;
        break;
    }
    move(entry.sprite, motion);
}

QPointF KeyStack::slideOffset(const Entry &entry, bool entering) const
{
    // Everything travels in one direction: in where new presses join, out at the other side.
    const double distance = m_style.vertical ? entry.size.height() * 1.5 : std::min(entry.size.width(), entry.size.height() * 3);
    const double signedDistance = m_style.fromEnd == entering ? distance : -distance;
    return m_style.vertical ? QPointF(0, signedDistance) : QPointF(signedDistance, 0);
}

void KeyStack::move(int index, const Overlay::Motion &motion)
{
    Overlay::Sprite &sprite = m_data->sprites[index];
    sprite.sequence.fetch_add(1, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    sprite.motion = motion;
    sprite.sequence.fetch_add(1, std::memory_order_release);
    m_data->revision.fetch_add(1, std::memory_order_release);
}
