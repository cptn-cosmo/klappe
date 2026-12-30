// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QByteArray>
#include <QStringList>

#include <memory>
#include <optional>

struct xkb_context;
struct xkb_keymap;
struct xkb_state;

/** Something worth showing: one key, or a key together with its modifiers. */
struct KeyPress {
    QStringList keys;
    /** Produced a character, so consecutive ones read as text. */
    bool typed = false;
    /** A function key, or a combination with Ctrl, Alt or Meta. */
    bool shortcut = false;
};

/** Turns kernel key codes into readable names, following the keyboard layout. */
class KeyDecoder
{
public:
    KeyDecoder();
    ~KeyDecoder();

    /** Takes a keymap in the XKB text format. Forgets which keys are held. */
    bool setKeymap(const QByteArray &keymap);
    /** Selects one of the layouts in the keymap. */
    void setLayout(uint index);
    /** Forgets held keys and locks. */
    void reset();

    std::optional<KeyPress> press(uint code);
    std::optional<KeyPress> release(uint code);

private:
    struct Deleter {
        void operator()(xkb_context *context) const;
        void operator()(xkb_keymap *keymap) const;
        void operator()(xkb_state *state) const;
    };

    std::unique_ptr<xkb_context, Deleter> m_context;
    std::unique_ptr<xkb_keymap, Deleter> m_keymap;
    std::unique_ptr<xkb_state, Deleter> m_state;
    uint m_layout = 0;
    // Meta does something on its own, but only if nothing else is pressed meanwhile.
    bool m_onlyMeta = false;
};
