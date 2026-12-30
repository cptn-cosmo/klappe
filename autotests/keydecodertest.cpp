// SPDX-License-Identifier: GPL-3.0-or-later

#include <QTest>

#include <linux/input-event-codes.h>
#include <xkbcommon/xkbcommon.h>

#include "keydecoder.h"

using namespace Qt::StringLiterals;

class KeyDecoderTest : public QObject
{
    Q_OBJECT

    static QByteArray keymap(const char *layouts)
    {
        xkb_context *context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
        const xkb_rule_names names{.rules = "evdev", .model = "pc105", .layout = layouts, .variant = "", .options = ""};
        xkb_keymap *map = xkb_keymap_new_from_names(context, &names, XKB_KEYMAP_COMPILE_NO_FLAGS);
        char *text = xkb_keymap_get_as_string(map, XKB_KEYMAP_FORMAT_TEXT_V1);
        const QByteArray result(text);
        free(text);
        xkb_keymap_unref(map);
        xkb_context_unref(context);
        return result;
    }

    // Holds all but the last key, taps that one, and returns what it reported.
    static KeyPress chord(KeyDecoder &decoder, const QList<uint> &codes)
    {
        KeyPress result;
        for (const uint code : codes) {
            if (const auto press = decoder.press(code))
                result = *press;
        }
        for (auto it = codes.crbegin(); it != codes.crend(); ++it) {
            if (const auto press = decoder.release(*it))
                result = *press;
        }
        return result;
    }

private Q_SLOTS:
    void names_data()
    {
        QTest::addColumn<QList<uint>>("codes");
        QTest::addColumn<QString>("keys");
        QTest::addColumn<bool>("typed");
        QTest::addColumn<bool>("shortcut");

        QTest::newRow("letter") << QList<uint>{KEY_A} << u"a"_s << true << false;
        QTest::newRow("capital") << QList<uint>{KEY_LEFTSHIFT, KEY_A} << u"A"_s << true << false;
        QTest::newRow("symbol") << QList<uint>{KEY_LEFTSHIFT, KEY_1} << u"!"_s << true << false;
        QTest::newRow("space") << QList<uint>{KEY_SPACE} << u" "_s << true << false;
        QTest::newRow("ctrl") << QList<uint>{KEY_LEFTCTRL, KEY_C} << u"Ctrl+C"_s << false << true;
        QTest::newRow("ctrl shift digit") << QList<uint>{KEY_LEFTSHIFT, KEY_LEFTCTRL, KEY_1} << u"Ctrl+Shift+1"_s << false << true;
        QTest::newRow("meta space") << QList<uint>{KEY_LEFTMETA, KEY_SPACE} << u"Meta+Space"_s << false << true;
        QTest::newRow("alt tab") << QList<uint>{KEY_LEFTALT, KEY_LEFTSHIFT, KEY_TAB} << u"Alt+Shift+Tab"_s << false << true;
        QTest::newRow("function key") << QList<uint>{KEY_F5} << u"F5"_s << false << true;
        QTest::newRow("enter") << QList<uint>{KEY_ENTER} << u"Enter"_s << false << false;
        QTest::newRow("shift arrow") << QList<uint>{KEY_LEFTSHIFT, KEY_LEFT} << u"Shift+←"_s << false << false;
        QTest::newRow("meta alone") << QList<uint>{KEY_LEFTMETA} << u"Meta"_s << false << true;
        QTest::newRow("ctrl alone") << QList<uint>{KEY_LEFTCTRL} << QString() << false << false;
        QTest::newRow("volume") << QList<uint>{KEY_VOLUMEUP} << QString() << false << false;
        QTest::newRow("keypad without num lock") << QList<uint>{KEY_KP1} << u"End"_s << false << false;
    }

    void names()
    {
        QFETCH(QList<uint>, codes);
        KeyDecoder decoder;
        QVERIFY(decoder.setKeymap(keymap("us")));
        const KeyPress press = chord(decoder, codes);
        QTEST(press.keys.join(u'+'), "keys");
        QTEST(press.typed, "typed");
        QTEST(press.shortcut, "shortcut");
        // Nothing stays held.
        QCOMPARE(chord(decoder, {KEY_B}).keys, QStringList{u"b"_s});
    }

    void followsLayout()
    {
        KeyDecoder decoder;
        QVERIFY(decoder.setKeymap(keymap("us,de")));
        QCOMPARE(chord(decoder, {KEY_Y}).keys, QStringList{u"y"_s});
        decoder.setLayout(1);
        QCOMPARE(chord(decoder, {KEY_Y}).keys, QStringList{u"z"_s});
        // AltGr types characters and is no shortcut.
        const KeyPress euro = chord(decoder, {KEY_RIGHTALT, KEY_E});
        QCOMPARE(euro.keys, QStringList{u"€"_s});
        QVERIFY(euro.typed && !euro.shortcut);
        decoder.reset();
        QCOMPARE(chord(decoder, {KEY_Y}).keys, QStringList{u"z"_s});
    }

    void numLock()
    {
        KeyDecoder decoder;
        QVERIFY(decoder.setKeymap(keymap("us")));
        chord(decoder, {KEY_NUMLOCK});
        QCOMPARE(chord(decoder, {KEY_KP1}).keys, QStringList{u"1"_s});
        QCOMPARE(chord(decoder, {KEY_LEFTCTRL, KEY_KP1}).keys, (QStringList{u"Ctrl"_s, u"1"_s}));
    }

    void rejectsBadKeymap()
    {
        KeyDecoder decoder;
        QVERIFY(decoder.setKeymap(keymap("de")));
        QVERIFY(!decoder.setKeymap("nonsense"));
        QCOMPARE(chord(decoder, {KEY_Y}).keys, QStringList{u"z"_s});
    }
};

QTEST_GUILESS_MAIN(KeyDecoderTest)
#include "keydecodertest.moc"
