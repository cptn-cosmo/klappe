// SPDX-License-Identifier: GPL-3.0-or-later

#include "keydecoder.h"

#include <KLocalizedString>

#include <xkbcommon/xkbcommon-keysyms.h>
#include <xkbcommon/xkbcommon.h>

using namespace Qt::StringLiterals;

namespace
{
// X11 key codes, which xkbcommon uses, are shifted by this.
constexpr uint EvdevOffset = 8;

bool isMeta(xkb_keysym_t sym)
{
    return sym == XKB_KEY_Super_L || sym == XKB_KEY_Super_R;
}

bool isModifier(xkb_keysym_t sym)
{
    return (sym >= XKB_KEY_Shift_L && sym <= XKB_KEY_Hyper_R) || (sym >= XKB_KEY_ISO_Lock && sym <= XKB_KEY_ISO_Level5_Lock && sym != XKB_KEY_ISO_Left_Tab)
        || sym == XKB_KEY_Mode_switch || sym == XKB_KEY_Num_Lock;
}

// Keys that produce no character, or an invisible one.
QString specialName(xkb_keysym_t sym)
{
    if (sym >= XKB_KEY_F1 && sym <= XKB_KEY_F35)
        return u"F%1"_s.arg(sym - XKB_KEY_F1 + 1);
    switch (sym) {
    case XKB_KEY_Return:
    case XKB_KEY_KP_Enter:
        return i18nc("@label key", "Enter");
    case XKB_KEY_Escape:
        return i18nc("@label key", "Esc");
    case XKB_KEY_Tab:
    case XKB_KEY_ISO_Left_Tab:
        return i18nc("@label key", "Tab");
    case XKB_KEY_BackSpace:
        return i18nc("@label key", "Backspace");
    case XKB_KEY_Delete:
    case XKB_KEY_KP_Delete:
        return i18nc("@label key", "Del");
    case XKB_KEY_Insert:
    case XKB_KEY_KP_Insert:
        return i18nc("@label key", "Ins");
    case XKB_KEY_Home:
    case XKB_KEY_KP_Home:
        return i18nc("@label key", "Home");
    case XKB_KEY_End:
    case XKB_KEY_KP_End:
        return i18nc("@label key", "End");
    case XKB_KEY_Page_Up:
    case XKB_KEY_KP_Page_Up:
        return i18nc("@label key", "Page Up");
    case XKB_KEY_Page_Down:
    case XKB_KEY_KP_Page_Down:
        return i18nc("@label key", "Page Down");
    case XKB_KEY_Left:
    case XKB_KEY_KP_Left:
        return u"←"_s;
    case XKB_KEY_Up:
    case XKB_KEY_KP_Up:
        return u"↑"_s;
    case XKB_KEY_Right:
    case XKB_KEY_KP_Right:
        return u"→"_s;
    case XKB_KEY_Down:
    case XKB_KEY_KP_Down:
        return u"↓"_s;
    case XKB_KEY_Print:
    case XKB_KEY_Sys_Req:
        return i18nc("@label key", "Print");
    case XKB_KEY_Pause:
    case XKB_KEY_Break:
        return i18nc("@label key", "Pause");
    case XKB_KEY_Menu:
        return i18nc("@label key", "Menu");
    default:
        return {};
    }
}

QString character(xkb_keysym_t sym)
{
    const char32_t c = xkb_keysym_to_utf32(sym);
    return c >= 0x20 && c != 0x7f ? QString::fromUcs4(&c, 1) : QString();
}
}

void KeyDecoder::Deleter::operator()(xkb_context *context) const
{
    xkb_context_unref(context);
}

void KeyDecoder::Deleter::operator()(xkb_keymap *keymap) const
{
    xkb_keymap_unref(keymap);
}

void KeyDecoder::Deleter::operator()(xkb_state *state) const
{
    xkb_state_unref(state);
}

KeyDecoder::KeyDecoder()
    : m_context(xkb_context_new(XKB_CONTEXT_NO_FLAGS))
{
    // The system default, until something better is known.
    if (m_context)
        m_keymap.reset(xkb_keymap_new_from_names(m_context.get(), nullptr, XKB_KEYMAP_COMPILE_NO_FLAGS));
    reset();
}

KeyDecoder::~KeyDecoder() = default;

bool KeyDecoder::setKeymap(const QByteArray &keymap)
{
    if (!m_context)
        return false;
    xkb_keymap *parsed = xkb_keymap_new_from_string(m_context.get(), keymap.constData(), XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS);
    if (!parsed)
        return false;
    m_keymap.reset(parsed);
    reset();
    return true;
}

void KeyDecoder::setLayout(uint index)
{
    m_layout = index;
    if (!m_state)
        return;
    const auto mods = [this](xkb_state_component component) {
        return xkb_state_serialize_mods(m_state.get(), component);
    };
    xkb_state_update_mask(m_state.get(), mods(XKB_STATE_MODS_DEPRESSED), mods(XKB_STATE_MODS_LATCHED), mods(XKB_STATE_MODS_LOCKED), 0, 0, index);
}

void KeyDecoder::reset()
{
    m_onlyMeta = false;
    m_state.reset(m_keymap ? xkb_state_new(m_keymap.get()) : nullptr);
    setLayout(m_layout);
}

std::optional<KeyPress> KeyDecoder::press(uint code)
{
    if (!m_state)
        return {};
    const xkb_keycode_t key = code + EvdevOffset;
    const xkb_keysym_t sym = xkb_state_key_get_one_sym(m_state.get(), key);
    const auto held = [this](const char *modifier) {
        return xkb_state_mod_name_is_active(m_state.get(), modifier, XKB_STATE_MODS_DEPRESSED) > 0;
    };
    const bool meta = held(XKB_MOD_NAME_LOGO);
    const bool ctrl = held(XKB_MOD_NAME_CTRL);
    const bool alt = held(XKB_MOD_NAME_ALT);
    const bool shift = held(XKB_MOD_NAME_SHIFT);
    xkb_state_update_key(m_state.get(), key, XKB_KEY_DOWN);

    m_onlyMeta = isMeta(sym) && !ctrl && !alt && !shift;
    if (isModifier(sym))
        return {};

    KeyPress press;
    const bool combined = meta || ctrl || alt;
    QString name = specialName(sym);
    press.shortcut = combined || (sym >= XKB_KEY_F1 && sym <= XKB_KEY_F35);
    if (name.isEmpty()) {
        name = character(sym);
        press.typed = !combined && !name.isEmpty();
        if (combined) {
            // Ctrl+Shift+1 rather than Ctrl+Shift+!
            const xkb_keysym_t *syms = nullptr;
            const xkb_layout_index_t layout = xkb_state_key_get_layout(m_state.get(), key);
            const bool keypad = sym >= XKB_KEY_KP_Space && sym <= XKB_KEY_KP_9;
            if (!keypad && xkb_keymap_key_get_syms_by_level(m_keymap.get(), key, layout, 0, &syms) == 1) {
                if (const QString base = character(syms[0]); !base.isEmpty())
                    name = base;
            }
            name = name == " "_L1 ? i18nc("@label key", "Space") : name.toUpper();
        }
    }
    if (name.isEmpty())
        return {};

    if (meta)
        press.keys << i18nc("@label key", "Meta");
    if (ctrl)
        press.keys << i18nc("@label key", "Ctrl");
    if (alt)
        press.keys << i18nc("@label key", "Alt");
    if (shift && !press.typed)
        press.keys << i18nc("@label key", "Shift");
    press.keys << name;
    return press;
}

std::optional<KeyPress> KeyDecoder::release(uint code)
{
    if (!m_state)
        return {};
    const xkb_keycode_t key = code + EvdevOffset;
    const bool tapped = m_onlyMeta && isMeta(xkb_state_key_get_one_sym(m_state.get(), key));
    xkb_state_update_key(m_state.get(), key, XKB_KEY_UP);
    if (!tapped)
        return {};
    m_onlyMeta = false;
    return KeyPress{.keys = {i18nc("@label key", "Meta")}, .typed = false, .shortcut = true};
}
