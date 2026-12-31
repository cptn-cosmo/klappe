// SPDX-License-Identifier: GPL-3.0-or-later

#include <QStandardPaths>
#include <QTest>

#include "keystack.h"
#include "klappeconfig.h"

using namespace Qt::StringLiterals;

class KeyStackTest : public QObject
{
    Q_OBJECT

    static constexpr int64_t Second = 1'000'000'000;
    static constexpr int64_t Start = 100 * Second;

    std::unique_ptr<Overlay::Data> m_data;

    static KeyPress shortcut(const QString &key) { return {.keys = {u"Ctrl"_s, key}, .typed = false, .shortcut = true}; }
    static KeyPress text(const QString &character) { return {.keys = {character}, .typed = true, .shortcut = false}; }

    struct Shown {
        QRectF rect;
        Overlay::State state;
        uint32_t image;
    };
    // What is visible at a time, in order of appearance.
    QList<Shown> shown(int64_t now) const
    {
        QList<Shown> result;
        for (const Overlay::Sprite &sprite : m_data->sprites) {
            const Overlay::State state = sprite.motion.at(now);
            if (sprite.image == 0 || state.opacity <= 0)
                continue;
            result << Shown{QRectF(state.x - sprite.width / 2.0, state.y - sprite.height / 2.0, sprite.width, sprite.height), state, sprite.image};
        }
        std::ranges::sort(result, {}, &Shown::image);
        return result;
    }

private Q_SLOTS:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
    void init()
    {
        m_data = std::make_unique<Overlay::Data>();
        m_data->videoWidth = 1920;
        m_data->videoHeight = 1080;
    }

    void ignoresKeysBeforeTheVideoStarts()
    {
        m_data->videoHeight = 0;
        KeyStack stack(m_data.get(), {});
        stack.add(shortcut(u"C"_s), Start);
        QVERIFY(shown(Start + Second).isEmpty());
    }

    void positions_data()
    {
        QTest::addColumn<Qt::Alignment>("position");
        for (const Qt::Alignment horizontal : {Qt::AlignLeft, Qt::AlignHCenter, Qt::AlignRight}) {
            for (const Qt::Alignment vertical : {Qt::AlignTop, Qt::AlignVCenter, Qt::AlignBottom})
                QTest::addRow("%x", int(horizontal | vertical)) << (horizontal | vertical);
        }
    }
    void positions()
    {
        QFETCH(Qt::Alignment, position);
        for (const bool vertical : {false, true}) {
            init();
            KeyStack stack(m_data.get(), {.position = position, .vertical = vertical});
            stack.add(shortcut(u"C"_s), Start);
            stack.add(shortcut(u"Page Down"_s), Start);
            const auto now = shown(Start + Second);
            QCOMPARE(now.size(), 2);
            const QRectF all = now[0].rect | now[1].rect;
            QVERIFY(!now[0].rect.intersects(now[1].rect));
            QVERIFY(QRectF(0, 0, 1920, 1080).contains(all));
            if (position & Qt::AlignLeft)
                QVERIFY(all.left() < 60);
            else if (position & Qt::AlignRight)
                QVERIFY(all.right() > 1860);
            else
                QVERIFY(qAbs(all.center().x() - 960) < 1);
            if (position & Qt::AlignTop)
                QVERIFY(all.top() < 60);
            else if (position & Qt::AlignBottom)
                QVERIFY(all.bottom() > 1020);
            else
                QVERIFY(qAbs(all.center().y() - 540) < 1);
        }
    }

    void directions()
    {
        for (const bool vertical : {false, true}) {
            for (const bool fromEnd : {false, true}) {
                init();
                KeyStack stack(m_data.get(), {.vertical = vertical, .fromEnd = fromEnd, .appear = KeyStack::Slide, .disappear = KeyStack::Slide});
                stack.add(shortcut(u"C"_s), Start);
                stack.add(shortcut(u"V"_s), Start + Second);
                const auto along = [vertical](const Shown &item) {
                    return vertical ? item.state.y : item.state.x;
                };
                // The new one is on the chosen side, and came from there.
                const auto entering = shown(Start + Second + Second / 20);
                const auto settled = shown(Start + Second * 3 / 2);
                QCOMPARE(settled.size(), 2);
                QCOMPARE(along(settled[1]) > along(settled[0]), fromEnd);
                QCOMPARE(along(entering[1]) > along(settled[1]), fromEnd);
                // The old one leaves on the other side.
                stack.update(Start + 2 * Second);
                const auto leaving = shown(Start + 2 * Second + Second / 10);
                QCOMPARE(leaving.size(), 2);
                QCOMPARE(along(leaving[0]) < along(settled[0]), fromEnd);
                QCOMPARE(shown(Start + Second * 5 / 2).size(), 1);
            }
        }
    }

    void animations()
    {
        const auto during = [this](KeyStack::Animation appear, KeyStack::Animation disappear, bool leaving) {
            init();
            KeyStack stack(m_data.get(), {.appear = appear, .disappear = disappear});
            stack.add(shortcut(u"C"_s), Start);
            if (leaving)
                stack.update(Start + 2 * Second);
            const auto items = shown(Start + (leaving ? 2 * Second : 0) + Second / 50);
            return items.isEmpty() ? Overlay::State{.opacity = 0} : items.first().state;
        };
        QCOMPARE(during(KeyStack::None, KeyStack::Fade, false).opacity, 1.f);
        QVERIFY(during(KeyStack::Fade, KeyStack::None, false).opacity < 1);
        QCOMPARE(during(KeyStack::Fade, KeyStack::None, false).scale, 1.f);
        QVERIFY(during(KeyStack::Scale, KeyStack::None, false).scale < 1);
        QCOMPARE(during(KeyStack::Fade, KeyStack::None, true).opacity, 0.f);
        QVERIFY(during(KeyStack::None, KeyStack::Fade, true).opacity < 1);
        QVERIFY(during(KeyStack::None, KeyStack::Fade, true).opacity > 0);
        QVERIFY(during(KeyStack::None, KeyStack::Scale, true).scale < 1);
    }

    void joinsTextAndCountsRepeats()
    {
        KeyStack stack(m_data.get(), {});
        stack.add(text(u"h"_s), Start);
        const double single = shown(Start + Second)[0].rect.width();
        for (const QChar c : u"ello world"_s)
            stack.add(text(c), Start + Second);
        auto now = shown(Start + Second + Second / 2);
        QCOMPARE(now.size(), 1);
        QVERIFY(now[0].rect.width() > single);
        stack.add(shortcut(u"Z"_s), Start + Second);
        const double once = shown(Start + Second + Second / 2)[1].rect.width();
        stack.add(shortcut(u"Z"_s), Start + Second);
        now = shown(Start + Second + Second / 2);
        QCOMPARE(now.size(), 2);
        QVERIFY(now[1].rect.width() > once);
    }

    void neverGrowsOutOfTheVideo()
    {
        m_data->videoWidth = 600;
        KeyStack stack(m_data.get(), {});
        for (int i = 0; i < 40; ++i) {
            stack.add(shortcut(u"Key %1"_s.arg(i)), Start + i);
            const auto now = shown(Start + Second);
            QVERIFY(!now.isEmpty() && now.size() <= 5);
            for (const Shown &item : now)
                QVERIFY(QRectF(0, 0, 600, 1080).contains(item.rect));
        }
        QCOMPARE(stack.update(Start + 3 * Second), 0);
        QVERIFY(shown(Start + 4 * Second).isEmpty());
    }

    void readsSettings()
    {
        KlappeConfig::setKeysPosition(u"end-start"_s);
        KlappeConfig::setKeysStack(u"vertical"_s);
        KlappeConfig::setKeysFrom(u"start"_s);
        KlappeConfig::setKeysAppear(u"slide"_s);
        KlappeConfig::setKeysDisappear(u"none"_s);
        const auto style = KeyStack::Style::fromConfig();
        QCOMPARE(style.position, Qt::AlignRight | Qt::AlignTop);
        QVERIFY(style.vertical && !style.fromEnd);
        QCOMPARE(style.appear, KeyStack::Slide);
        QCOMPARE(style.disappear, KeyStack::None);
    }
};

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    KeyStackTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "keystacktest.moc"
