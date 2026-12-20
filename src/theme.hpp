#pragma once

#include "utils.hpp"

#include <chartplus/kernel/theme.hpp>
#include <chartplus/render/draw_commands.hpp>
#include <wx/button.h>
#include <wx/clipbrd.h>
#include <wx/dcbuffer.h>
#include <wx/dialog.h>
#include <wx/graphics.h>
#include <wx/hyperlink.h>
#include <wx/panel.h>
#include <wx/scrolwin.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/statbmp.h>
#include <wx/stattext.h>
#include <wx/wx.h>

#ifdef SYSMON_HAVE_GTK3
#include <gtk/gtk.h>
#endif

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sysmon::theme {

// ============================================================================
// Magpiny's Design Language (MDL v1.0) — Spatial & Geometry Tokens (DIPs)
// Strict 4px spatial grid, concentric radii, hue-tinted neutrals (no #000/#FFF)
// ============================================================================
namespace space {
inline constexpr int k0 = 0;
inline constexpr int k1 = 4;
inline constexpr int k2 = 8;
inline constexpr int k3 = 12;
inline constexpr int k4 = 16;
inline constexpr int k5 = 20;
inline constexpr int k6 = 24;
inline constexpr int k8 = 32;
}  // namespace space

namespace radius {
inline constexpr int kXs = 4;
inline constexpr int kSm = 7;
inline constexpr int kMd = 12;
inline constexpr int kLg = 16;
}  // namespace radius

enum class ThemeId : std::size_t {
    NordicSlate = 0,
    WarmAtelier = 1,
    BotanicalSage = 2,
    ObsidianAmber = 3,
    TwilightPlum = 4,
};

inline constexpr std::array<std::string_view, 5> kThemeNames = {
    "Nordic Slate",
    "Warm Atelier",
    "Botanical Sage",
    "Obsidian & Amber",
    "Twilight Plum",
};

struct Palette {
    wxColour sidebar_bg;
    wxColour sidebar_hover;
    wxColour sidebar_active;
    wxColour sidebar_footer;
    wxColour canvas_bg;
    wxColour card_bg;
    wxColour surface_elev;
    wxColour card_border;
    wxColour row_alt;
    wxColour text_primary;
    wxColour text_secondary;
    wxColour text_muted;
    wxColour text_on_navy;
    wxColour text_on_accent;
    wxColour accent;
    wxColour accent_hover;
    wxColour accent_soft;
    wxColour destructive;
    chartplus::kernel::ThemePreset chart_preset;
    chartplus::render::ColorRgba chart_track;
    bool is_dark{false};
};

// Hue-tinted neutral palettes from MDL v1.0 (zero pure #000000 or #FFFFFF)
inline const std::array<Palette, 5> kLightPalettes = {{
    // 0: Nordic Slate (215 deg cool slate)
    {
        .sidebar_bg = wxColour(248, 250, 252),     // #F8FAFC
        .sidebar_hover = wxColour(236, 241, 248),  // #ECF1F8
        .sidebar_active = wxColour(223, 234, 252), // #DFEAFC
        .sidebar_footer = wxColour(241, 245, 250), // #F1F5FA
        .canvas_bg = wxColour(243, 246, 250),      // #F3F6FA
        .card_bg = wxColour(251, 252, 254),        // #FBFCFE (tinted white)
        .surface_elev = wxColour(248, 250, 252),   // #F8FAFC
        .card_border = wxColour(218, 226, 238),    // #DAE2EE
        .row_alt = wxColour(245, 248, 252),        // #F5F8FC
        .text_primary = wxColour(20, 28, 43),      // #141C2B
        .text_secondary = wxColour(54, 67, 89),    // #364359
        .text_muted = wxColour(91, 104, 126),      // #5B687E
        .text_on_navy = wxColour(20, 28, 43),      // #141C2B
        .text_on_accent = wxColour(248, 250, 253), // #F8FAFD
        .accent = wxColour(37, 99, 235),           // #2563EB
        .accent_hover = wxColour(29, 78, 216),     // #1D4ED8
        .accent_soft = wxColour(59, 130, 246),     // #3B82F6
        .destructive = wxColour(220, 38, 38),      // #DC2626
        .chart_preset = chartplus::kernel::ThemePreset::CLINICAL_LIGHT,
        .chart_track = chartplus::render::ColorRgba::Rgb(218U, 226U, 238U),
        .is_dark = false,
    },
    // 1: Warm Atelier (28 deg warm umber)
    {
        .sidebar_bg = wxColour(250, 246, 242),     // #FAF6F2
        .sidebar_hover = wxColour(242, 235, 228),  // #F2EBE4
        .sidebar_active = wxColour(244, 226, 216), // #F4E2D8
        .sidebar_footer = wxColour(245, 239, 233), // #F5EFE9
        .canvas_bg = wxColour(247, 243, 238),      // #F7F3EE
        .card_bg = wxColour(255, 253, 251),        // #FFFDFB
        .surface_elev = wxColour(250, 246, 242),   // #FAF6F2
        .card_border = wxColour(228, 220, 211),    // #E4DCD3
        .row_alt = wxColour(249, 245, 240),        // #F9F5F0
        .text_primary = wxColour(36, 28, 23),      // #241C17
        .text_secondary = wxColour(78, 65, 56),    // #4E4138
        .text_muted = wxColour(116, 102, 92),      // #74665C
        .text_on_navy = wxColour(36, 28, 23),
        .text_on_accent = wxColour(255, 252, 249),
        .accent = wxColour(168, 88, 52),           // #A85834
        .accent_hover = wxColour(143, 72, 40),     // #8F4828
        .accent_soft = wxColour(194, 111, 74),
        .destructive = wxColour(220, 38, 38),
        .chart_preset = chartplus::kernel::ThemePreset::CLINICAL_LIGHT,
        .chart_track = chartplus::render::ColorRgba::Rgb(228U, 220U, 211U),
        .is_dark = false,
    },
    // 2: Botanical Sage (145 deg eucalyptus)
    {
        .sidebar_bg = wxColour(245, 249, 246),     // #F5F9F6
        .sidebar_hover = wxColour(234, 242, 236),
        .sidebar_active = wxColour(216, 236, 224),
        .sidebar_footer = wxColour(238, 245, 240),
        .canvas_bg = wxColour(242, 246, 243),      // #F2F6F3
        .card_bg = wxColour(251, 253, 251),        // #FBFDFB
        .surface_elev = wxColour(245, 249, 246),   // #F5F9F6
        .card_border = wxColour(214, 225, 218),    // #D6E1DA
        .row_alt = wxColour(244, 248, 245),
        .text_primary = wxColour(22, 35, 28),      // #16231C
        .text_secondary = wxColour(53, 74, 62),
        .text_muted = wxColour(88, 109, 97),       // #586D61
        .text_on_navy = wxColour(22, 35, 28),
        .text_on_accent = wxColour(249, 252, 250),
        .accent = wxColour(42, 111, 82),           // #2A6F52
        .accent_hover = wxColour(33, 89, 65),      // #215941
        .accent_soft = wxColour(61, 145, 108),
        .destructive = wxColour(220, 38, 38),
        .chart_preset = chartplus::kernel::ThemePreset::CLINICAL_LIGHT,
        .chart_track = chartplus::render::ColorRgba::Rgb(214U, 225U, 218U),
        .is_dark = false,
    },
    // 3: Obsidian & Amber (warm stone light companion)
    {
        .sidebar_bg = wxColour(248, 247, 244),
        .sidebar_hover = wxColour(239, 236, 230),
        .sidebar_active = wxColour(248, 235, 206),
        .sidebar_footer = wxColour(242, 240, 235),
        .canvas_bg = wxColour(245, 244, 240),
        .card_bg = wxColour(253, 252, 250),
        .surface_elev = wxColour(248, 247, 244),
        .card_border = wxColour(224, 221, 213),
        .row_alt = wxColour(247, 246, 242),
        .text_primary = wxColour(28, 27, 25),
        .text_secondary = wxColour(74, 71, 65),
        .text_muted = wxColour(108, 104, 96),
        .text_on_navy = wxColour(28, 27, 25),
        .text_on_accent = wxColour(253, 252, 249),
        .accent = wxColour(180, 118, 6),           // #B47606
        .accent_hover = wxColour(150, 98, 4),
        .accent_soft = wxColour(217, 149, 14),
        .destructive = wxColour(220, 38, 38),
        .chart_preset = chartplus::kernel::ThemePreset::CLINICAL_LIGHT,
        .chart_track = chartplus::render::ColorRgba::Rgb(224U, 221U, 213U),
        .is_dark = false,
    },
    // 4: Twilight Plum (265 deg deep dusk)
    {
        .sidebar_bg = wxColour(250, 248, 252),     // #FAF8FC
        .sidebar_hover = wxColour(240, 236, 247),
        .sidebar_active = wxColour(234, 224, 252),
        .sidebar_footer = wxColour(243, 240, 248),
        .canvas_bg = wxColour(246, 244, 249),      // #F6F4F9
        .card_bg = wxColour(253, 252, 254),        // #FDFCFE
        .surface_elev = wxColour(250, 248, 252),   // #FAF8FC
        .card_border = wxColour(225, 219, 233),    // #E1DBE9
        .row_alt = wxColour(248, 246, 251),
        .text_primary = wxColour(28, 24, 38),      // #1C1826
        .text_secondary = wxColour(70, 62, 86),
        .text_muted = wxColour(102, 94, 120),      // #665E78
        .text_on_navy = wxColour(28, 24, 38),
        .text_on_accent = wxColour(252, 250, 254),
        .accent = wxColour(124, 58, 237),          // #7C3AED
        .accent_hover = wxColour(109, 40, 217),    // #6D28D9
        .accent_soft = wxColour(139, 92, 246),
        .destructive = wxColour(220, 38, 38),
        .chart_preset = chartplus::kernel::ThemePreset::CLINICAL_LIGHT,
        .chart_track = chartplus::render::ColorRgba::Rgb(225U, 219U, 233U),
        .is_dark = false,
    },
}};

inline const std::array<Palette, 5> kDarkPalettes = {{
    // 0: Nordic Slate Dark (215 deg cool slate)
    {
        .sidebar_bg = wxColour(21, 27, 38),        // #151B26
        .sidebar_hover = wxColour(30, 39, 54),     // #1E2736
        .sidebar_active = wxColour(34, 49, 76),    // #22314C
        .sidebar_footer = wxColour(29, 37, 51),    // #1D2533
        .canvas_bg = wxColour(17, 21, 30),         // #11151E
        .card_bg = wxColour(25, 32, 45),           // #19202D
        .surface_elev = wxColour(34, 43, 59),      // #222B3B
        .card_border = wxColour(43, 53, 72),       // #2B3548
        .row_alt = wxColour(29, 37, 52),           // #1D2534
        .text_primary = wxColour(238, 242, 248),   // #EEF2F8
        .text_secondary = wxColour(194, 205, 222), // #C2CDDE
        .text_muted = wxColour(141, 155, 178),     // #8D9BB2
        .text_on_navy = wxColour(238, 242, 248),   // #EEF2F8
        .text_on_accent = wxColour(15, 22, 36),    // #0F1624
        .accent = wxColour(82, 139, 255),          // #528BFF
        .accent_hover = wxColour(107, 158, 255),   // #6B9EFF
        .accent_soft = wxColour(125, 173, 255),    // #7DADFF
        .destructive = wxColour(239, 68, 68),      // #EF4444
        .chart_preset = chartplus::kernel::ThemePreset::MIDNIGHT_PRO,
        .chart_track = chartplus::render::ColorRgba::Rgb(43U, 53U, 72U),
        .is_dark = true,
    },
    // 1: Warm Atelier Dark (28 deg warm umber)
    {
        .sidebar_bg = wxColour(30, 25, 22),        // #1E1916
        .sidebar_hover = wxColour(42, 35, 31),
        .sidebar_active = wxColour(62, 44, 36),
        .sidebar_footer = wxColour(40, 34, 30),
        .canvas_bg = wxColour(25, 21, 19),         // #191513
        .card_bg = wxColour(35, 30, 27),           // #231E1B
        .surface_elev = wxColour(45, 38, 34),      // #2D2622
        .card_border = wxColour(57, 48, 43),       // #39302B
        .row_alt = wxColour(40, 34, 30),
        .text_primary = wxColour(243, 237, 231),   // #F3EDE7
        .text_secondary = wxColour(206, 195, 186),
        .text_muted = wxColour(164, 150, 140),     // #A4968C
        .text_on_navy = wxColour(243, 237, 231),
        .text_on_accent = wxColour(28, 17, 11),
        .accent = wxColour(216, 132, 91),          // #D8845B
        .accent_hover = wxColour(226, 151, 114),   // #E29772
        .accent_soft = wxColour(235, 172, 138),
        .destructive = wxColour(239, 68, 68),
        .chart_preset = chartplus::kernel::ThemePreset::MIDNIGHT_PRO,
        .chart_track = chartplus::render::ColorRgba::Rgb(57U, 48U, 43U),
        .is_dark = true,
    },
    // 2: Botanical Sage Dark (145 deg eucalyptus)
    {
        .sidebar_bg = wxColour(22, 30, 25),
        .sidebar_hover = wxColour(32, 43, 36),
        .sidebar_active = wxColour(33, 59, 46),
        .sidebar_footer = wxColour(30, 41, 35),
        .canvas_bg = wxColour(18, 24, 21),         // #121815
        .card_bg = wxColour(26, 35, 30),           // #1A231E
        .surface_elev = wxColour(35, 47, 40),      // #232F28
        .card_border = wxColour(43, 56, 49),       // #2B3831
        .row_alt = wxColour(30, 41, 35),
        .text_primary = wxColour(234, 241, 236),   // #EAF1EC
        .text_secondary = wxColour(188, 206, 195),
        .text_muted = wxColour(140, 161, 148),     // #8CA194
        .text_on_navy = wxColour(234, 241, 236),
        .text_on_accent = wxColour(12, 26, 19),
        .accent = wxColour(80, 184, 138),          // #50B88A
        .accent_hover = wxColour(104, 199, 157),   // #68C79D
        .accent_soft = wxColour(126, 212, 174),
        .destructive = wxColour(239, 68, 68),
        .chart_preset = chartplus::kernel::ThemePreset::MIDNIGHT_PRO,
        .chart_track = chartplus::render::ColorRgba::Rgb(43U, 56U, 49U),
        .is_dark = true,
    },
    // 3: Obsidian & Amber Dark (Signature Studio Pro)
    {
        .sidebar_bg = wxColour(24, 24, 28),
        .sidebar_hover = wxColour(34, 34, 40),
        .sidebar_active = wxColour(54, 45, 28),
        .sidebar_footer = wxColour(33, 33, 39),
        .canvas_bg = wxColour(19, 19, 21),         // #131315
        .card_bg = wxColour(28, 28, 32),           // #1C1C20
        .surface_elev = wxColour(37, 37, 43),      // #25252B
        .card_border = wxColour(47, 47, 55),       // #2F2F37
        .row_alt = wxColour(33, 33, 38),
        .text_primary = wxColour(244, 244, 246),   // #F4F4F6
        .text_secondary = wxColour(198, 198, 206),
        .text_muted = wxColour(142, 142, 154),     // #8E8E9A
        .text_on_navy = wxColour(244, 244, 246),
        .text_on_accent = wxColour(22, 18, 10),
        .accent = wxColour(229, 160, 13),          // #E5A00D
        .accent_hover = wxColour(245, 179, 36),    // #F5B324
        .accent_soft = wxColour(250, 198, 72),
        .destructive = wxColour(239, 68, 68),
        .chart_preset = chartplus::kernel::ThemePreset::MIDNIGHT_PRO,
        .chart_track = chartplus::render::ColorRgba::Rgb(47U, 47U, 55U),
        .is_dark = true,
    },
    // 4: Twilight Plum Dark (265 deg deep dusk)
    {
        .sidebar_bg = wxColour(26, 23, 33),
        .sidebar_hover = wxColour(37, 33, 47),
        .sidebar_active = wxColour(51, 41, 74),
        .sidebar_footer = wxColour(35, 31, 45),
        .canvas_bg = wxColour(21, 19, 27),         // #15131B
        .card_bg = wxColour(30, 27, 38),           // #1E1B26
        .surface_elev = wxColour(40, 36, 51),      // #282433
        .card_border = wxColour(52, 47, 66),       // #342F42
        .row_alt = wxColour(35, 31, 45),
        .text_primary = wxColour(240, 237, 247),   // #F0EDF7
        .text_secondary = wxColour(198, 192, 214),
        .text_muted = wxColour(153, 144, 173),     // #9990AD
        .text_on_navy = wxColour(240, 237, 247),
        .text_on_accent = wxColour(20, 14, 34),
        .accent = wxColour(167, 139, 250),         // #A78BFA
        .accent_hover = wxColour(185, 163, 252),   // #B9A3FC
        .accent_soft = wxColour(196, 181, 253),
        .destructive = wxColour(239, 68, 68),
        .chart_preset = chartplus::kernel::ThemePreset::MIDNIGHT_PRO,
        .chart_track = chartplus::render::ColorRgba::Rgb(52U, 47U, 66U),
        .is_dark = true,
    },
}};

inline bool g_dark_mode = false;
inline ThemeId g_theme_id = ThemeId::NordicSlate;

inline void ApplyGtkTheme();

inline void InitFromSystemTheme() {
    g_dark_mode = wxSystemSettings::GetAppearance().IsDark();
    ApplyGtkTheme();
}

[[nodiscard]] inline bool IsDarkMode() noexcept {
    return g_dark_mode;
}

inline void SetDarkMode(bool dark) noexcept {
    g_dark_mode = dark;
    ApplyGtkTheme();
}

[[nodiscard]] inline ThemeId CurrentThemeId() noexcept {
    return g_theme_id;
}

inline void SetThemeId(ThemeId id) noexcept {
    g_theme_id = id;
    ApplyGtkTheme();
}

[[nodiscard]] inline const Palette &Current() noexcept {
    const std::size_t idx = std::min<std::size_t>(static_cast<std::size_t>(g_theme_id), 4U);
    return g_dark_mode ? kDarkPalettes[idx] : kLightPalettes[idx];
}

// ============================================================================
// MDL Native GTK3 CSS Engine (Buttons, Search, Choice, Headers, Pill Scrollbars)
// ============================================================================
inline std::string ToHex(const wxColour &c) {
    return std::format("#{:02X}{:02X}{:02X}", c.Red(), c.Green(), c.Blue());
}

inline void ApplyGtkTheme() {
#ifdef SYSMON_HAVE_GTK3
    GdkScreen *screen = gdk_screen_get_default();
    if (!screen) {
        return;
    }
    static GtkCssProvider *provider = nullptr;
    if (!provider) {
        provider = gtk_css_provider_new();
        gtk_style_context_add_provider_for_screen(screen, GTK_STYLE_PROVIDER(provider),
                                                  GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    }

    const auto &p = Current();
    std::string css = std::format(
        "@define-color mdl_canvas {};\n"
        "@define-color mdl_surface {};\n"
        "@define-color mdl_elev {};\n"
        "@define-color mdl_border {};\n"
        "@define-color mdl_text {};\n"
        "@define-color mdl_muted {};\n"
        "@define-color mdl_accent {};\n"
        "@define-color mdl_accent_hover {};\n"
        "@define-color mdl_on_accent {};\n"
        "@define-color mdl_destructive {};\n",
        ToHex(p.canvas_bg), ToHex(p.card_bg), ToHex(p.surface_elev), ToHex(p.card_border),
        ToHex(p.text_primary), ToHex(p.text_muted), ToHex(p.accent), ToHex(p.accent_hover),
        ToHex(p.text_on_accent), ToHex(p.destructive));

    css += R"css(
window, dialog {
    background-color: @mdl_canvas;
    color: @mdl_text;
}
menubar {
    background-color: @mdl_surface;
    color: @mdl_text;
    border-bottom: 1px solid @mdl_border;
    padding: 2px 6px;
}
menubar > menuitem {
    padding: 4px 10px;
    border-radius: 6px;
}
menubar > menuitem:hover {
    background-color: mix(@mdl_surface, @mdl_text, 0.06);
}
menu {
    background-color: @mdl_elev;
    color: @mdl_text;
    border: 1px solid @mdl_border;
    border-radius: 10px;
    padding: 4px;
}
menu menuitem {
    border-radius: 6px;
    padding: 6px 12px;
}
menu menuitem:hover {
    background-color: mix(@mdl_elev, @mdl_accent, 0.18);
    color: @mdl_text;
}
button {
    background-image: none;
    background-color: @mdl_surface;
    color: @mdl_text;
    border: 1px solid @mdl_border;
    border-radius: 7px;
    box-shadow: none;
    outline: none;
    text-shadow: none;
    min-height: 30px;
    padding: 0 14px;
    transition: background-color 120ms ease-out, border-color 120ms ease-out;
}
button label {
    color: inherit;
}
button:hover {
    background-color: mix(@mdl_surface, @mdl_text, 0.06);
    border-color: mix(@mdl_border, @mdl_text, 0.14);
}
button:active {
    background-color: mix(@mdl_surface, @mdl_text, 0.12);
}
button:disabled {
    opacity: 0.42;
}
button:focus,
button:focus-visible {
    outline: none;
    box-shadow: none;
}
button.suggested-action {
    background-color: @mdl_accent;
    border: none;
    color: @mdl_on_accent;
}
button.suggested-action:hover {
    background-color: @mdl_accent_hover;
    border: none;
}
button.destructive-action {
    background-color: transparent;
    border: 1px solid alpha(@mdl_destructive, 0.45);
    color: @mdl_destructive;
}
button.destructive-action:hover {
    background-color: alpha(@mdl_destructive, 0.12);
    border-color: @mdl_destructive;
}
button.link,
button.link:hover,
button.link:active,
button.link:focus,
button.link:visited,
link,
link:focus {
    background-image: none;
    background-color: transparent;
    border: none;
    box-shadow: none;
    outline: none;
    padding: 0;
    min-height: 0;
    min-width: 0;
}
entry {
    background-image: none;
    background-color: @mdl_surface;
    color: @mdl_text;
    border: 1px solid @mdl_border;
    border-radius: 7px;
    box-shadow: none;
    outline: none;
    min-height: 32px;
    padding: 0 12px;
    caret-color: @mdl_accent;
}
entry:focus {
    border-color: @mdl_accent;
    box-shadow: none;
    outline: none;
}
entry selection {
    background-color: @mdl_accent;
    color: @mdl_on_accent;
}
combobox button.combo {
    background-image: none;
    background-color: @mdl_surface;
    color: @mdl_text;
    border: 1px solid @mdl_border;
    border-radius: 7px;
    min-height: 32px;
    padding: 0 12px;
}
checkbutton check {
    border-radius: 4px;
    border: 1px solid @mdl_border;
    background-color: @mdl_surface;
    min-width: 16px;
    min-height: 16px;
}
checkbutton check:checked {
    background-color: @mdl_accent;
    border-color: @mdl_accent;
    color: @mdl_on_accent;
}
treeview.view {
    background-color: @mdl_surface;
    color: @mdl_text;
}
treeview.view:selected {
    background-color: alpha(@mdl_accent, 0.22);
    color: @mdl_text;
}
treeview.view header button {
    background-image: none;
    background-color: @mdl_elev;
    color: @mdl_muted;
    border: none;
    border-bottom: 1px solid @mdl_border;
    border-right: 1px solid alpha(@mdl_border, 0.5);
    border-radius: 0;
    min-height: 28px;
    padding: 4px 10px;
    font-weight: 600;
}
treeview.view header button:hover {
    background-color: mix(@mdl_elev, @mdl_text, 0.05);
    color: @mdl_text;
}
scrollbar, scrollbar trough {
    background-color: transparent;
    border: none;
}
scrollbar slider {
    background-color: alpha(@mdl_text, 0.20);
    border-radius: 9999px;
    min-width: 6px;
    min-height: 6px;
    margin: 2px;
}
scrollbar slider:hover {
    background-color: alpha(@mdl_text, 0.40);
    min-width: 8px;
    min-height: 8px;
}
)css";

    gtk_css_provider_load_from_data(provider, css.c_str(), -1, nullptr);
#endif
}

inline void StylePrimaryButton(wxButton *btn) {
#ifdef SYSMON_HAVE_GTK3
    if (btn && btn->GetHandle()) {
        GtkStyleContext *ctx = gtk_widget_get_style_context(GTK_WIDGET(btn->GetHandle()));
        gtk_style_context_add_class(ctx, "suggested-action");
    }
#else
    (void)btn;
#endif
}

inline void StyleDestructiveButton(wxButton *btn) {
#ifdef SYSMON_HAVE_GTK3
    if (btn && btn->GetHandle()) {
        GtkStyleContext *ctx = gtk_widget_get_style_context(GTK_WIDGET(btn->GetHandle()));
        gtk_style_context_add_class(ctx, "destructive-action");
    }
#else
    (void)btn;
#endif
}

// ============================================================================
// Vibrant, Harmonious ChartPlus Data-Viz Colors
// ============================================================================
inline constexpr chartplus::render::ColorRgba kChartCpu =
    chartplus::render::ColorRgba::Rgb(37U, 99U, 235U);     // #2563EB Sapphire
inline constexpr chartplus::render::ColorRgba kChartRamUsed =
    chartplus::render::ColorRgba::Rgb(16U, 185U, 129U);    // #10B981 Emerald
inline constexpr chartplus::render::ColorRgba kChartRamCached =
    chartplus::render::ColorRgba::Rgb(56U, 189U, 248U);    // #38BDF8 Sky
inline constexpr chartplus::render::ColorRgba kChartDiskUsed =
    chartplus::render::ColorRgba::Rgb(245U, 158U, 11U);    // #F59E0B Amber
inline constexpr chartplus::render::ColorRgba kChartBattery =
    chartplus::render::ColorRgba::Rgb(16U, 185U, 129U);    // #10B981 Emerald

[[nodiscard]] inline constexpr chartplus::render::ColorRgba BatteryChargeColor(int pct) noexcept {
    if (pct >= 75) {
        return chartplus::render::ColorRgba::Rgb(16U, 185U, 129U);   // #10B981 Emerald Green
    }
    if (pct >= 30) {
        return chartplus::render::ColorRgba::Rgb(249U, 115U, 22U);   // #F97316 Vibrant Orange
    }
    return chartplus::render::ColorRgba::Rgb(239U, 68U, 68U);        // #EF4444 Bright Red
}

[[nodiscard]] inline constexpr chartplus::render::ColorRgba BatteryHealthColor(int pct) noexcept {
    if (pct >= 75) {
        return chartplus::render::ColorRgba::Rgb(34U, 197U, 94U);    // #22C55E Vivid Green
    }
    if (pct >= 30) {
        return chartplus::render::ColorRgba::Rgb(245U, 158U, 11U);   // #F59E0B Amber Orange
    }
    return chartplus::render::ColorRgba::Rgb(220U, 38U, 38U);        // #DC2626 Crimson Red
}

inline constexpr chartplus::render::ColorRgba kChartNetDown =
    chartplus::render::ColorRgba::Rgb(6U, 182U, 212U);     // #06B6D4 Cyan
inline constexpr chartplus::render::ColorRgba kChartNetUp =
    chartplus::render::ColorRgba::Rgb(139U, 92U, 246U);    // #8B5CF6 Violet
inline constexpr chartplus::render::ColorRgba kChartStorage =
    chartplus::render::ColorRgba::Rgb(20U, 184U, 166U);    // #14B8A6 Teal
inline constexpr chartplus::render::ColorRgba kChartCores =
    chartplus::render::ColorRgba::Rgb(59U, 130U, 246U);    // #3B82F6 Vivid Blue

inline constexpr std::array<chartplus::render::ColorRgba, 10> kSunburstPalette = {
    chartplus::render::ColorRgba::Rgb(37U, 99U, 235U),     // Sapphire
    chartplus::render::ColorRgba::Rgb(20U, 184U, 166U),    // Teal
    chartplus::render::ColorRgba::Rgb(245U, 158U, 11U),    // Amber
    chartplus::render::ColorRgba::Rgb(244U, 63U, 94U),     // Coral Rose
    chartplus::render::ColorRgba::Rgb(139U, 92U, 246U),    // Violet
    chartplus::render::ColorRgba::Rgb(16U, 185U, 129U),    // Emerald
    chartplus::render::ColorRgba::Rgb(14U, 165U, 233U),    // Ocean Sky
    chartplus::render::ColorRgba::Rgb(99U, 102U, 241U),    // Indigo
    chartplus::render::ColorRgba::Rgb(236U, 72U, 153U),    // Magenta
    chartplus::render::ColorRgba::Rgb(6U, 182U, 212U),     // Cyan
};

// ============================================================================
// MDL v1.0 Typography Scale
// ============================================================================
inline wxFont FontTitle(int pt = 18) {
    return wxFont(wxFontInfo(pt).Weight(wxFONTWEIGHT_SEMIBOLD).Family(wxFONTFAMILY_SWISS));
}

inline wxFont FontSection(int pt = 12) {
    return wxFont(wxFontInfo(pt).Weight(wxFONTWEIGHT_SEMIBOLD).Family(wxFONTFAMILY_SWISS));
}

inline wxFont FontBody(int pt = 10) {
    return wxFont(wxFontInfo(pt).Family(wxFONTFAMILY_SWISS));
}

inline wxFont FontCaption(int pt = 9) {
    return wxFont(wxFontInfo(pt).Family(wxFONTFAMILY_SWISS));
}

inline wxFont FontMono(int pt = 10) {
    return wxFont(wxFontInfo(pt).Family(wxFONTFAMILY_TELETYPE));
}

// ============================================================================
// MDL v1.0 Elevated Surface Card (12px radius, 1px hairline + Dark Specular Rim)
// ============================================================================
class HigCardPanel : public wxPanel {
public:
    explicit HigCardPanel(wxWindow *parent, const wxString &title = wxEmptyString,
                          const wxString &subtitle = wxEmptyString)
        : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE) {
        SetBackgroundStyle(wxBG_STYLE_PAINT);

        m_outer = new wxBoxSizer(wxVERTICAL);
        const int pad = FromDIP(space::k4);
        if (!title.IsEmpty()) {
            auto *header = new wxBoxSizer(wxVERTICAL);
            m_title_lbl = new wxStaticText(this, wxID_ANY, wxEmptyString);
            m_title_lbl->SetLabelText(title);
            m_title_lbl->SetFont(FontSection(12));
            header->Add(m_title_lbl, 0, wxEXPAND);

            if (!subtitle.IsEmpty()) {
                m_sub_lbl = new wxStaticText(this, wxID_ANY, wxEmptyString);
                m_sub_lbl->SetLabelText(subtitle);
                m_sub_lbl->SetFont(FontCaption(9));
                header->Add(m_sub_lbl, 0, wxTOP, FromDIP(space::k1));
            }
            m_outer->Add(header, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, pad);
            m_outer->AddSpacer(FromDIP(space::k2));
        }

        m_body = new wxBoxSizer(wxVERTICAL);
        m_outer->Add(m_body, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, pad);
        SetSizer(m_outer);

        ApplyTheme();
        Bind(wxEVT_PAINT, &HigCardPanel::OnPaint, this);
    }

    [[nodiscard]] wxBoxSizer *Body() const noexcept { return m_body; }

    void ApplyTheme() {
        const auto &p = Current();
        SetBackgroundColour(p.card_bg);
        if (m_title_lbl) {
            m_title_lbl->SetForegroundColour(p.text_primary);
        }
        if (m_sub_lbl) {
            m_sub_lbl->SetForegroundColour(p.text_muted);
        }
        Refresh(false);
    }

private:
    void OnPaint(wxPaintEvent &) {
        wxAutoBufferedPaintDC dc(this);
        const auto &p = Current();
        const wxSize sz = GetClientSize();
        dc.SetBrush(wxBrush(p.canvas_bg));
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.DrawRectangle(0, 0, sz.GetWidth(), sz.GetHeight());

        std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
        if (!gc) {
            return;
        }
        gc->SetAntialiasMode(wxANTIALIAS_DEFAULT);

        const double r = static_cast<double>(FromDIP(radius::kMd));
        const double w = std::max(0.0, static_cast<double>(sz.GetWidth()) - 1.0);
        const double h = std::max(0.0, static_cast<double>(sz.GetHeight()) - 1.0);

        gc->SetBrush(wxBrush(p.card_bg));
        gc->SetPen(wxPen(p.card_border, 1));
        gc->DrawRoundedRectangle(0.5, 0.5, w, h, r);

        // MDL v1.0 Specular Top Rim Highlight on dark elevated surfaces (7% white)
        if (p.is_dark && w > 2.0 * r) {
            gc->SetPen(wxPen(wxColour(255, 255, 255, 18), 1));
            gc->StrokeLine(r, 1.5, w - r, 1.5);
        }
    }

    wxBoxSizer *m_outer{nullptr};
    wxBoxSizer *m_body{nullptr};
    wxStaticText *m_title_lbl{nullptr};
    wxStaticText *m_sub_lbl{nullptr};
};

// MDL v1.0 Page Header (20px SemiBold Title + Muted Subtitle on 4px grid)
class HigPageHeader final : public wxPanel {
public:
    HigPageHeader(wxWindow *parent, const wxString &title, const wxString &subtitle)
        : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE) {
        auto *sizer = new wxBoxSizer(wxVERTICAL);
        m_title = new wxStaticText(this, wxID_ANY, wxEmptyString);
        m_title->SetLabelText(title);
        m_title->SetFont(FontTitle(18));
        sizer->Add(m_title, 0, wxBOTTOM, FromDIP(space::k1));

        m_subtitle = new wxStaticText(this, wxID_ANY, wxEmptyString);
        m_subtitle->SetLabelText(subtitle);
        m_subtitle->SetFont(FontBody(10));
        sizer->Add(m_subtitle, 0);

        SetSizer(sizer);
        ApplyTheme();
    }

    void ApplyTheme() {
        const auto &p = Current();
        SetBackgroundColour(p.canvas_bg);
        m_title->SetForegroundColour(p.text_primary);
        m_subtitle->SetForegroundColour(p.text_muted);
        Refresh(false);
    }

private:
    wxStaticText *m_title{nullptr};
    wxStaticText *m_subtitle{nullptr};
};

// ============================================================================
// MDL v1.0 Branded Detail Dialog (Concentric Cards + Actionable Microcopy)
// ============================================================================
struct DetailRow {
    wxString label;
    wxString value;
    bool is_url{false};
};

struct DetailBlock {
    wxString heading;
    wxString body;
    bool monospace{false};
};

inline void ShowDetailDialog(wxWindow *parent, const wxString &window_title,
                             const wxString &heading, const wxString &subtitle,
                             const std::vector<DetailRow> &rows,
                             const std::vector<DetailBlock> &blocks,
                             const wxBitmap &custom_logo = wxNullBitmap) {
    const auto &pal = Current();

    wxDialog dlg(parent, wxID_ANY, window_title, wxDefaultPosition, wxSize(560, 520),
                 wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
    dlg.SetMinSize(wxSize(460, 380));
    dlg.SetBackgroundColour(pal.canvas_bg);
    if (wxIconBundle bundle = utils::LoadAppIconBundle(); !bundle.IsEmpty()) {
        dlg.SetIcons(bundle);
    }

    auto *root = new wxBoxSizer(wxVERTICAL);

    // Centered Branded Header
    auto *hero = new wxBoxSizer(wxVERTICAL);
    wxBitmap logo = custom_logo;
    if (!logo.IsOk()) {
        const wxString icon_path = utils::FindAppIconPath();
        if (!icon_path.IsEmpty()) {
            logo = utils::LoadCircularBitmap(icon_path, 64);
        }
    }
    if (logo.IsOk()) {
        auto *logo_bmp = new wxStaticBitmap(&dlg, wxID_ANY, logo);
        hero->Add(logo_bmp, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, dlg.FromDIP(space::k3));
    }

    auto *title_lbl = new wxStaticText(&dlg, wxID_ANY, wxEmptyString);
    title_lbl->SetLabelText(heading);
    title_lbl->SetFont(FontTitle(15));
    title_lbl->SetForegroundColour(pal.text_primary);
    hero->Add(title_lbl, 0, wxALIGN_CENTER_HORIZONTAL);

    if (!subtitle.IsEmpty()) {
        auto *sub_lbl = new wxStaticText(&dlg, wxID_ANY, wxEmptyString);
        sub_lbl->SetLabelText(subtitle);
        sub_lbl->SetFont(FontCaption(9));
        sub_lbl->SetForegroundColour(pal.accent);
        hero->Add(sub_lbl, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, dlg.FromDIP(space::k1));
    }
    root->Add(hero, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, dlg.FromDIP(space::k6));
    root->AddSpacer(dlg.FromDIP(space::k4));

    // Scrollable Content Area
    auto *scroll = new wxScrolledWindow(&dlg, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                        wxVSCROLL | wxBORDER_NONE);
    scroll->SetBackgroundColour(pal.canvas_bg);
    scroll->SetScrollRate(0, 16);
    auto *scroll_sizer = new wxBoxSizer(wxVERTICAL);

    if (!rows.empty()) {
        auto *meta_card = new HigCardPanel(scroll);
        auto *grid = new wxFlexGridSizer(2, dlg.FromDIP(space::k2), dlg.FromDIP(space::k4));
        grid->AddGrowableCol(1, 1);

        for (const auto &row : rows) {
            if (row.value.IsEmpty()) {
                continue;
            }
            auto *k = new wxStaticText(meta_card, wxID_ANY, wxEmptyString);
            k->SetLabelText(row.label);
            k->SetFont(FontSection(10));
            k->SetForegroundColour(pal.text_muted);
            grid->Add(k, 0, wxALIGN_TOP);

            if (row.is_url &&
                (row.value.StartsWith("http://") || row.value.StartsWith("https://"))) {
                auto *link = new wxHyperlinkCtrl(meta_card, wxID_ANY, row.value, row.value);
                link->SetFont(FontBody(10));
                link->SetBackgroundColour(pal.card_bg);
                link->SetNormalColour(pal.accent);
                link->SetHoverColour(pal.accent_hover);
                link->SetVisitedColour(pal.accent);
                grid->Add(link, 1, wxEXPAND);
            } else {
                auto *v = new wxStaticText(meta_card, wxID_ANY, wxEmptyString);
                v->SetLabelText(row.value);
                v->SetFont(FontBody(10));
                v->SetForegroundColour(pal.text_primary);
                v->Wrap(340);
                grid->Add(v, 1, wxEXPAND);
            }
        }
        meta_card->Body()->Add(grid, 0, wxEXPAND | wxTOP, dlg.FromDIP(space::k3));
        scroll_sizer->Add(meta_card, 0, wxEXPAND | wxBOTTOM, dlg.FromDIP(space::k3));
    }

    for (const auto &blk : blocks) {
        if (blk.body.IsEmpty()) {
            continue;
        }
        auto *blk_card = new HigCardPanel(scroll, blk.heading);
        auto *txt = new wxStaticText(blk_card, wxID_ANY, wxEmptyString);
        txt->SetLabelText(blk.body);
        txt->SetFont(blk.monospace ? FontMono(9) : FontBody(10));
        txt->SetForegroundColour(pal.text_secondary);
        txt->Wrap(470);
        blk_card->Body()->Add(txt, 0, wxEXPAND);
        scroll_sizer->Add(blk_card, 0, wxEXPAND | wxBOTTOM, dlg.FromDIP(space::k3));
    }

    scroll->SetSizer(scroll_sizer);
    root->Add(scroll, 1, wxEXPAND | wxLEFT | wxRIGHT, dlg.FromDIP(space::k5));

    // Bottom Action Row (MDL: Secondary Copy details + Single Primary Close)
    auto *actions = new wxBoxSizer(wxHORIZONTAL);
    auto *btn_copy = new wxButton(&dlg, wxID_ANY, "Copy details");
    btn_copy->SetFont(FontBody(10));
    btn_copy->Bind(wxEVT_BUTTON, [btn_copy, heading, rows, blocks](wxCommandEvent &) {
        wxString plain;
        plain << heading << "\n";
        for (const auto &r : rows) {
            if (!r.value.IsEmpty()) {
                plain << r.label << ": " << r.value << "\n";
            }
        }
        for (const auto &b : blocks) {
            if (!b.body.IsEmpty()) {
                plain << "\n" << b.heading << ":\n" << b.body << "\n";
            }
        }
        if (wxTheClipboard->Open()) {
            wxTheClipboard->SetData(new wxTextDataObject(plain));
            wxTheClipboard->Close();
            btn_copy->SetLabel("Copied");
        }
    });

    auto *btn_close = new wxButton(&dlg, wxID_OK, "Close");
    btn_close->SetFont(FontSection(10));
    btn_close->SetDefault();
    StylePrimaryButton(btn_close);

    actions->Add(btn_copy, 0, wxALIGN_CENTER_VERTICAL);
    actions->AddStretchSpacer(1);
    actions->Add(btn_close, 0, wxALIGN_CENTER_VERTICAL);
    root->Add(actions, 0, wxEXPAND | wxALL, dlg.FromDIP(space::k4));

    dlg.SetSizer(root);
    dlg.SetEscapeId(wxID_OK);
    dlg.Layout();
    dlg.CentreOnParent();
    dlg.ShowModal();
}

}  // namespace sysmon::theme
