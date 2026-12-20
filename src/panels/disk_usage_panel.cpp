#include "panels/disk_usage_panel.hpp"

#include "utils.hpp"

#include <wx/clipbrd.h>
#include <wx/dcbuffer.h>
#include <wx/dirdlg.h>
#include <wx/graphics.h>
#include <wx/menu.h>
#include <wx/sizer.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <numbers>
#include <unordered_map>
#include <unordered_set>

namespace sysmon::panels {

namespace {

enum {
    ID_DU_SCAN_FOLDER = wxID_HIGHEST + 500,
    ID_DU_OPEN_FM,
    ID_DU_COPY_PATH,
};

constexpr double kTwoPi = 2.0 * std::numbers::pi;
constexpr double kStartAngle = -std::numbers::pi * 0.5;

wxColour ToWxColor(const chartplus::render::ColorRgba &c) {
    return wxColour(c.m_red, c.m_green, c.m_blue);
}

wxColour LightenColor(const wxColour &c, double factor) {
    auto blend = [factor](unsigned char ch) -> unsigned char {
        const double v = static_cast<double>(ch) + (255.0 - static_cast<double>(ch)) * factor;
        return static_cast<unsigned char>(std::clamp(std::round(v), 0.0, 255.0));
    };
    return wxColour(blend(c.Red()), blend(c.Green()), blend(c.Blue()));
}

wxColour ContrastTextColor(const wxColour &bg) {
    const double luma = 0.299 * bg.Red() + 0.587 * bg.Green() + 0.114 * bg.Blue();
    return (luma > 148.0) ? wxColour(15, 23, 42) : wxColour(248, 250, 252);
}

// Wraps a name into up to `max_lines` lines fitting within `max_width`, ellipsizing if needed.
std::vector<wxString> WrapAndFitText(wxGraphicsContext *gc, const wxString &text, double max_width,
                                     int max_lines) {
    std::vector<wxString> lines;
    if (text.IsEmpty() || max_width <= 8.0 || max_lines <= 0) {
        return lines;
    }

    auto text_w = [&](const wxString &s) -> double {
        double w = 0.0, h = 0.0;
        gc->GetTextExtent(s, &w, &h);
        return w;
    };

    auto ellipsize = [&](const wxString &s) -> wxString {
        if (text_w(s) <= max_width) {
            return s;
        }
        const wxString dots = "...";
        if (text_w(dots) > max_width) {
            return {};
        }
        std::size_t lo = 0;
        std::size_t hi = s.Length();
        while (lo < hi) {
            const std::size_t mid = (lo + hi + 1) / 2;
            if (text_w(s.Left(mid) + dots) <= max_width) {
                lo = mid;
            } else {
                hi = mid - 1;
            }
        }
        return lo > 0 ? (s.Left(lo) + dots) : wxString{};
    };

    if (text_w(text) <= max_width || max_lines == 1) {
        wxString fit = ellipsize(text);
        if (!fit.IsEmpty()) {
            lines.push_back(std::move(fit));
        }
        return lines;
    }

    // Split naturally at spaces, hyphens, underscores, or dots when wrapping across lines
    wxString remaining = text;
    while (!remaining.IsEmpty() && static_cast<int>(lines.size()) < max_lines) {
        if (static_cast<int>(lines.size()) == max_lines - 1) {
            wxString fit = ellipsize(remaining);
            if (!fit.IsEmpty()) {
                lines.push_back(std::move(fit));
            }
            break;
        }
        if (text_w(remaining) <= max_width) {
            lines.push_back(remaining);
            break;
        }

        // Binary search max prefix that fits
        std::size_t lo = 1;
        std::size_t hi = remaining.Length();
        while (lo < hi) {
            const std::size_t mid = (lo + hi + 1) / 2;
            if (text_w(remaining.Left(mid)) <= max_width) {
                lo = mid;
            } else {
                hi = mid - 1;
            }
        }
        std::size_t split_at = lo;
        // Prefer breaking at a delimiter near the end of the fitting prefix
        for (std::size_t k = split_at; k > 1 && k + 6 >= split_at; --k) {
            const wxUniChar ch = remaining[k - 1];
            if (ch == ' ' || ch == '-' || ch == '_' || ch == '.' || ch == '/') {
                split_at = k;
                break;
            }
        }
        wxString part = remaining.Left(split_at).Trim(true);
        if (!part.IsEmpty()) {
            lines.push_back(part);
        }
        remaining = remaining.Mid(split_at).Trim(false);
    }
    return lines;
}

}  // namespace

// ============================================================================
// Interactive, Responsive Multi-Ring Sunburst Widget
// ============================================================================
class InteractiveSunburstCtrl final : public wxPanel {
public:
    struct SelectionInfo {
        wxString name;
        wxString full_path;
        wxString breadcrumb;
        std::uint64_t size_bytes{0};
        double share_pct{0.0};
        bool is_dir{false};
        bool is_root{true};
    };

    InteractiveSunburstCtrl(wxWindow *parent, std::function<void(const SelectionInfo &)> on_select,
                            std::function<void(const std::string &)> on_drill_down,
                            std::function<void()> on_go_up)
        : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxSize(360, 340), wxBORDER_NONE),
          m_on_select(std::move(on_select)),
          m_on_drill_down(std::move(on_drill_down)),
          m_on_go_up(std::move(on_go_up)) {
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        SetMinSize(wxSize(260, 260));

        Bind(wxEVT_PAINT, &InteractiveSunburstCtrl::OnPaint, this);
        Bind(wxEVT_SIZE, [this](wxSizeEvent &evt) {
            evt.Skip();
            Refresh(false);
        });
        Bind(wxEVT_MOTION, &InteractiveSunburstCtrl::OnMouseMove, this);
        Bind(wxEVT_LEAVE_WINDOW, &InteractiveSunburstCtrl::OnMouseLeave, this);
        Bind(wxEVT_LEFT_DOWN, &InteractiveSunburstCtrl::OnLeftDown, this);
        Bind(wxEVT_LEFT_DCLICK, &InteractiveSunburstCtrl::OnLeftDoubleClick, this);
    }

    void SetScanResult(const telemetry::DiskUsageScanResult &result) {
        m_root_path = result.root_path;
        m_scanned_bytes = result.scanned_bytes;
        m_permission_denied = result.permission_denied;
        m_nodes = result.sunburst_nodes;
        m_hovered_idx = -1;
        m_selected_idx = -1;
        RebuildArcs();
        EmitSelection(-1);
        Refresh(false);
    }

    void ApplyTheme() { Refresh(false); }

private:
    struct ArcSegment {
        std::string id;
        std::string parent_id;
        std::string name;
        std::string full_path;
        wxString breadcrumb;
        std::uint64_t size_bytes{0};
        double share_pct{0.0};
        int depth{0};
        bool is_dir{true};
        double start_rad{0.0};
        double sweep_rad{0.0};
        wxColour color;
    };

    struct LayoutGeom {
        double cx{0.0};
        double cy{0.0};
        double inner_r{0.0};
        double outer_r{0.0};
        double ring_gap{2.5};
        double ring_thickness{24.0};
        int ring_count{1};
        double legend_bottom{0.0};
    };

    void RebuildArcs() {
        m_arcs.clear();
        m_legend.clear();
        m_max_depth = 0;

        if (m_nodes.empty() || m_scanned_bytes == 0) {
            return;
        }

        // Index nodes and children by parent_id
        std::unordered_map<std::string, std::size_t> id_to_idx;
        std::unordered_map<std::string, std::vector<std::size_t>> children_by_parent;
        std::vector<std::size_t> roots;

        for (std::size_t i = 0; i < m_nodes.size(); ++i) {
            id_to_idx[m_nodes[i].id] = i;
            if (m_nodes[i].parent_id.empty()) {
                roots.push_back(i);
            } else {
                children_by_parent[m_nodes[i].parent_id].push_back(i);
            }
            m_max_depth = std::max(m_max_depth, m_nodes[i].depth);
        }

        const double grand_total = static_cast<double>(m_scanned_bytes);
        const wxString root_short = wxString::FromUTF8(m_root_path);

        std::function<void(std::size_t, double, double, const wxColour &, const wxString &)>
            add_subtree = [&](std::size_t idx, double start_rad, double sweep_rad,
                              const wxColour &branch_col, const wxString &crumb_prefix) {
                const auto &n = m_nodes[idx];
                if (n.size_bytes == 0 || sweep_rad <= 1e-4) {
                    return;
                }

                const wxString node_name = wxString::FromUTF8(n.name);
                const wxString sep = wxString::FromUTF8("  \xE2\x80\xBA  ");
                const wxString crumb = crumb_prefix.IsEmpty() ? node_name : (crumb_prefix + sep + node_name);

                wxColour fill = branch_col;
                if (n.depth == 1) {
                    fill = LightenColor(branch_col, 0.18);
                } else if (n.depth >= 2) {
                    fill = LightenColor(branch_col, 0.34);
                }

                ArcSegment seg;
                seg.id = n.id;
                seg.parent_id = n.parent_id;
                seg.name = n.name;
                seg.full_path = n.full_path;
                seg.breadcrumb = crumb;
                seg.size_bytes = n.size_bytes;
                seg.share_pct = (static_cast<double>(n.size_bytes) / grand_total) * 100.0;
                seg.depth = n.depth;
                seg.is_dir = n.is_dir;
                seg.start_rad = start_rad;
                seg.sweep_rad = sweep_rad;
                seg.color = fill;
                m_arcs.push_back(std::move(seg));

                auto it = children_by_parent.find(n.id);
                if (it == children_by_parent.end() || it->second.empty()) {
                    return;
                }

                double child_sum = 0.0;
                for (std::size_t cidx : it->second) {
                    child_sum += static_cast<double>(m_nodes[cidx].size_bytes);
                }
                const double denom = std::max(static_cast<double>(n.size_bytes), child_sum);
                if (denom <= 0.0) {
                    return;
                }

                double cursor = start_rad;
                for (std::size_t cidx : it->second) {
                    const double c_val = static_cast<double>(m_nodes[cidx].size_bytes);
                    const double c_sweep = sweep_rad * (c_val / denom);
                    add_subtree(cidx, cursor, c_sweep, branch_col, crumb);
                    cursor += c_sweep;
                }
            };

        double root_sum = 0.0;
        for (std::size_t ridx : roots) {
            root_sum += static_cast<double>(m_nodes[ridx].size_bytes);
        }
        const double root_denom = root_sum > 0.0 ? root_sum : grand_total;

        double cursor = kStartAngle;
        for (std::size_t i = 0; i < roots.size(); ++i) {
            const auto &rn = m_nodes[roots[i]];
            const wxColour branch_col =
                ToWxColor(theme::kSunburstPalette[i % theme::kSunburstPalette.size()]);
            const double sweep = kTwoPi * (static_cast<double>(rn.size_bytes) / root_denom);

            m_legend.push_back({wxString::FromUTF8(rn.name) + " (" +
                                    utils::FormatBytes(rn.size_bytes) + ")",
                                branch_col});

            add_subtree(roots[i], cursor, sweep, branch_col, root_short);
            cursor += sweep;
        }
    }

    LayoutGeom ComputeGeometry(const wxSize &sz) const {
        LayoutGeom g;
        const double w = static_cast<double>(sz.GetWidth());
        const double h = static_cast<double>(sz.GetHeight());

        // Reserve space at top for compact legend pills
        const double legend_h = m_legend.empty() ? 8.0 : (w < 460.0 ? 52.0 : 38.0);
        g.legend_bottom = legend_h;

        const double avail_w = std::max(80.0, w - 24.0);
        const double avail_h = std::max(80.0, h - legend_h - 18.0);
        g.cx = w * 0.5;
        g.cy = legend_h + avail_h * 0.5;
        g.outer_r = std::max(36.0, std::min(avail_w, avail_h) * 0.47);
        g.inner_r = g.outer_r * 0.26;
        g.ring_count = std::clamp(m_max_depth + 1, 1, 3);
        g.ring_gap = std::clamp(g.outer_r * 0.012, 1.5, 3.0);
        const double total_gaps = g.ring_gap * static_cast<double>(g.ring_count - 1);
        g.ring_thickness =
            std::max(14.0, (g.outer_r - g.inner_r - total_gaps) / static_cast<double>(g.ring_count));
        return g;
    }

    int HitTest(const wxPoint &pt, bool &hit_center) const {
        hit_center = false;
        const LayoutGeom g = ComputeGeometry(GetClientSize());
        const double dx = static_cast<double>(pt.x) - g.cx;
        const double dy = static_cast<double>(pt.y) - g.cy;
        const double dist = std::hypot(dx, dy);

        if (dist <= g.inner_r) {
            hit_center = true;
            return -1;
        }
        if (dist > g.outer_r + 6.0) {
            return -1;
        }

        double ang = std::atan2(dy, dx);
        while (ang < kStartAngle) {
            ang += kTwoPi;
        }
        while (ang >= kStartAngle + kTwoPi) {
            ang -= kTwoPi;
        }

        for (std::size_t i = 0; i < m_arcs.size(); ++i) {
            const auto &seg = m_arcs[i];
            const double r_in =
                g.inner_r + static_cast<double>(seg.depth) * (g.ring_thickness + g.ring_gap);
            const double r_out = r_in + g.ring_thickness;
            if (dist >= r_in && dist <= r_out && ang >= seg.start_rad &&
                ang <= seg.start_rad + seg.sweep_rad) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    void EmitSelection(int idx) {
        if (!m_on_select) {
            return;
        }
        SelectionInfo info;
        if (idx >= 0 && static_cast<std::size_t>(idx) < m_arcs.size()) {
            const auto &seg = m_arcs[static_cast<std::size_t>(idx)];
            info.name = wxString::FromUTF8(seg.name);
            info.full_path = wxString::FromUTF8(seg.full_path);
            info.breadcrumb = seg.breadcrumb;
            info.size_bytes = seg.size_bytes;
            info.share_pct = seg.share_pct;
            info.is_dir = seg.is_dir;
            info.is_root = false;
        } else {
            info.name = wxString::FromUTF8(m_root_path);
            info.full_path = wxString::FromUTF8(m_root_path);
            info.breadcrumb = wxString::FromUTF8(m_root_path);
            info.size_bytes = m_scanned_bytes;
            info.share_pct = 100.0;
            info.is_dir = true;
            info.is_root = true;
        }
        m_on_select(info);
    }

    void OnMouseMove(wxMouseEvent &evt) {
        bool hit_center = false;
        const int idx = HitTest(evt.GetPosition(), hit_center);
        if (idx != m_hovered_idx) {
            m_hovered_idx = idx;
            SetCursor((idx >= 0 || hit_center) ? wxCursor(wxCURSOR_HAND) : wxNullCursor);
            // If user hasn't clicked/locked a slice yet, preview hovered slice in live readout
            if (m_selected_idx < 0) {
                EmitSelection(m_hovered_idx);
            }
            Refresh(false);
        }
    }

    void OnMouseLeave(wxMouseEvent &) {
        if (m_hovered_idx != -1) {
            m_hovered_idx = -1;
            SetCursor(wxNullCursor);
            if (m_selected_idx < 0) {
                EmitSelection(-1);
            }
            Refresh(false);
        }
    }

    void OnLeftDown(wxMouseEvent &evt) {
        bool hit_center = false;
        const int idx = HitTest(evt.GetPosition(), hit_center);
        if (hit_center) {
            m_selected_idx = -1;
            EmitSelection(-1);
            Refresh(false);
            return;
        }
        m_selected_idx = idx;
        EmitSelection(m_selected_idx);
        Refresh(false);
    }

    void OnLeftDoubleClick(wxMouseEvent &evt) {
        bool hit_center = false;
        const int idx = HitTest(evt.GetPosition(), hit_center);
        if (hit_center) {
            if (m_on_go_up) {
                m_on_go_up();
            }
            return;
        }
        if (idx >= 0 && static_cast<std::size_t>(idx) < m_arcs.size()) {
            const auto &seg = m_arcs[static_cast<std::size_t>(idx)];
            if (seg.is_dir && !seg.full_path.empty() && seg.full_path != m_root_path &&
                m_on_drill_down) {
                m_on_drill_down(seg.full_path);
            }
        }
    }

    void OnPaint(wxPaintEvent &) {
        wxAutoBufferedPaintDC dc(this);
        const auto &pal = theme::Current();
        const wxSize sz = GetClientSize();

        dc.SetBrush(wxBrush(pal.card_bg));
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.DrawRectangle(0, 0, sz.GetWidth(), sz.GetHeight());

        auto *gc = wxGraphicsContext::Create(dc);
        if (!gc) {
            return;
        }
        gc->SetAntialiasMode(wxANTIALIAS_DEFAULT);

        const LayoutGeom g = ComputeGeometry(sz);

        // 1. Top Legend Strip (responsive wrapping)
        if (!m_legend.empty()) {
            const double leg_pt = std::clamp(sz.GetWidth() / 72.0, 8.0, 10.0);
            gc->SetFont(wxFont(wxFontInfo(static_cast<int>(std::round(leg_pt)))
                                   .Family(wxFONTFAMILY_SWISS)),
                        pal.text_secondary);
            double lx = 10.0;
            double ly = 6.0;
            const double max_x = static_cast<double>(sz.GetWidth()) - 10.0;
            for (const auto &[label, col] : m_legend) {
                double tw = 0.0, th = 0.0;
                gc->GetTextExtent(label, &tw, &th);
                const double item_w = 14.0 + tw + 14.0;
                if (lx + item_w > max_x && lx > 10.0) {
                    lx = 10.0;
                    ly += th + 6.0;
                }
                if (ly + th > g.legend_bottom + 4.0) {
                    break;
                }
                gc->SetBrush(wxBrush(col));
                gc->SetPen(*wxTRANSPARENT_PEN);
                gc->DrawRoundedRectangle(lx, ly + (th - 9.0) * 0.5, 9.0, 9.0, 2.5);
                gc->DrawText(label, lx + 13.0, ly);
                lx += item_w;
            }
        }

        // Empty / Permission Denied state
        if (m_arcs.empty()) {
            gc->SetBrush(wxBrush(pal.row_alt));
            gc->SetPen(wxPen(pal.card_border, 1.5));
            gc->DrawEllipse(g.cx - g.outer_r * 0.7, g.cy - g.outer_r * 0.7, g.outer_r * 1.4,
                            g.outer_r * 1.4);

            gc->SetFont(theme::FontSection(11), pal.text_muted);
            const wxString msg =
                m_permission_denied ? "Permission Denied" : "Empty Directory (0 B)";
            double tw = 0.0, th = 0.0;
            gc->GetTextExtent(msg, &tw, &th);
            gc->DrawText(msg, g.cx - tw * 0.5, g.cy - th * 0.5);
            delete gc;
            return;
        }

        // Responsive base font size that scales smoothly with chart radius
        const double base_font_pt = std::clamp(g.outer_r / 20.5, 8.0, 14.0);
        const int active_idx = (m_selected_idx >= 0) ? m_selected_idx : m_hovered_idx;

        // 2. Draw all concentric arc sectors
        for (std::size_t i = 0; i < m_arcs.size(); ++i) {
            const auto &seg = m_arcs[i];
            const bool is_selected = (static_cast<int>(i) == m_selected_idx);
            const bool is_hovered = (static_cast<int>(i) == m_hovered_idx);
            const double pop = is_selected ? 4.5 : (is_hovered ? 2.5 : 0.0);

            const double r_in =
                g.inner_r + static_cast<double>(seg.depth) * (g.ring_thickness + g.ring_gap);
            const double r_out = r_in + g.ring_thickness + pop;

            const double pad_rad = std::min(0.012, seg.sweep_rad * 0.16);
            const double a0 = seg.start_rad + pad_rad * 0.5;
            const double a1 = seg.start_rad + seg.sweep_rad - pad_rad * 0.5;
            if (a1 <= a0) {
                continue;
            }

            wxGraphicsPath path = gc->CreatePath();
            path.AddArc(g.cx, g.cy, r_out, a0, a1, true);
            path.AddArc(g.cx, g.cy, r_in, a1, a0, false);
            path.CloseSubpath();

            // Dim non-selected slices subtly when a slice is clicked/focused
            wxColour fill = seg.color;
            if (active_idx >= 0 && !is_selected && !is_hovered) {
                fill = wxColour(fill.Red(), fill.Green(), fill.Blue(), 195);
            }
            gc->SetBrush(wxBrush(fill));
            if (is_selected) {
                gc->SetPen(wxPen(pal.text_primary, 2.5));
            } else if (is_hovered) {
                gc->SetPen(wxPen(pal.accent_soft, 2.0));
            } else {
                gc->SetPen(wxPen(pal.card_bg, 1.3));
            }
            gc->DrawPath(path);

            // 3. Legible, responsive, wrapped label fitted cleanly inside the arc sector
            const double mid_r = 0.5 * (r_in + r_out);
            const double draw_sweep = a1 - a0;
            const double chord_w =
                2.0 * mid_r * std::sin(std::min(draw_sweep * 0.44, 1.15)) - 10.0;
            const double arc_w = mid_r * draw_sweep - 10.0;
            const double avail_w = std::min(std::min(chord_w, arc_w), g.outer_r * 0.72);
            const double avail_h = (r_out - r_in) - 8.0;

            if (avail_w >= 28.0 && avail_h >= 15.0) {
                const double mid_a = 0.5 * (a0 + a1);
                const double tx = g.cx + mid_r * std::cos(mid_a);
                const double ty = g.cy + mid_r * std::sin(mid_a);

                const double depth_scale = (seg.depth == 0) ? 1.0 : (seg.depth == 1 ? 0.92 : 0.86);
                const int font_pt =
                    std::clamp(static_cast<int>(std::round(base_font_pt * depth_scale)), 8, 14);
                const wxFont label_font(
                    wxFontInfo(font_pt).Bold().Family(wxFONTFAMILY_SWISS));
                const wxColour txt_col = ContrastTextColor(seg.color);
                gc->SetFont(label_font, txt_col);

                double sample_w = 0.0, line_h = 0.0;
                gc->GetTextExtent("Ag", &sample_w, &line_h);
                const int total_lines = std::clamp(static_cast<int>(avail_h / (line_h + 1.5)), 1, 3);

                const wxString size_str = utils::FormatBytes(seg.size_bytes);
                const bool show_size_line = (total_lines >= 2);
                const int name_max_lines = show_size_line ? (total_lines - 1) : 1;

                auto lines = WrapAndFitText(gc, wxString::FromUTF8(seg.name), avail_w, name_max_lines);
                if (!lines.empty()) {
                    if (show_size_line) {
                        double sw = 0.0, sh = 0.0;
                        gc->GetTextExtent(size_str, &sw, &sh);
                        if (sw <= avail_w) {
                            lines.push_back(size_str);
                        }
                    }

                    const double block_h =
                        static_cast<double>(lines.size()) * line_h +
                        static_cast<double>(lines.size() - 1) * 1.5;
                    double cur_y = ty - block_h * 0.5;

                    for (std::size_t li = 0; li < lines.size(); ++li) {
                        const bool is_size_row = show_size_line && (li == lines.size() - 1) &&
                                                 (lines[li] == size_str);
                        if (is_size_row) {
                            wxFont sub_font(wxFontInfo(std::max(7, font_pt - 1))
                                                .Family(wxFONTFAMILY_SWISS));
                            gc->SetFont(sub_font, txt_col);
                        } else {
                            gc->SetFont(label_font, txt_col);
                        }
                        double lw = 0.0, lh = 0.0;
                        gc->GetTextExtent(lines[li], &lw, &lh);
                        gc->DrawText(lines[li], tx - lw * 0.5, cur_y);
                        cur_y += line_h + 1.5;
                    }
                }
            }
        }

        // 4. Center Hub Readout (shows clicked/hovered slice or total scanned)
        gc->SetBrush(wxBrush(pal.card_bg));
        gc->SetPen(wxPen(pal.card_border, 1.5));
        gc->DrawEllipse(g.cx - g.inner_r, g.cy - g.inner_r, g.inner_r * 2.0, g.inner_r * 2.0);

        wxString center_title;
        wxString center_size;
        wxString center_sub;
        if (active_idx >= 0 && static_cast<std::size_t>(active_idx) < m_arcs.size()) {
            const auto &seg = m_arcs[static_cast<std::size_t>(active_idx)];
            center_title = wxString::FromUTF8(seg.name);
            center_size = utils::FormatBytes(seg.size_bytes);
            center_sub = wxString::Format("%.1f%%", seg.share_pct);
        } else {
            center_title = "Total";
            center_size = utils::FormatBytes(m_scanned_bytes);
            center_sub = "Click slice";
        }

        const double hub_w = g.inner_r * 1.65;
        const int size_pt = std::clamp(static_cast<int>(std::round(g.inner_r / 4.2)), 8, 15);
        const int sub_pt = std::clamp(size_pt - 2, 7, 11);

        gc->SetFont(wxFont(wxFontInfo(sub_pt).Bold().Family(wxFONTFAMILY_SWISS)), pal.text_muted);
        auto title_lines = WrapAndFitText(gc, center_title, hub_w, 1);
        const wxString fit_title = title_lines.empty() ? wxString("") : title_lines[0];
        double tw1 = 0.0, th1 = 0.0;
        gc->GetTextExtent(fit_title, &tw1, &th1);

        gc->SetFont(wxFont(wxFontInfo(size_pt).Bold().Family(wxFONTFAMILY_SWISS)), pal.text_primary);
        double tw2 = 0.0, th2 = 0.0;
        gc->GetTextExtent(center_size, &tw2, &th2);

        gc->SetFont(wxFont(wxFontInfo(sub_pt).Family(wxFONTFAMILY_SWISS)), pal.accent);
        double tw3 = 0.0, th3 = 0.0;
        gc->GetTextExtent(center_sub, &tw3, &th3);

        const double total_h = th1 + th2 + th3 + 4.0;
        double cy_txt = g.cy - total_h * 0.5;

        gc->SetFont(wxFont(wxFontInfo(sub_pt).Bold().Family(wxFONTFAMILY_SWISS)), pal.text_muted);
        gc->DrawText(fit_title, g.cx - tw1 * 0.5, cy_txt);
        cy_txt += th1 + 2.0;

        gc->SetFont(wxFont(wxFontInfo(size_pt).Bold().Family(wxFONTFAMILY_SWISS)), pal.text_primary);
        gc->DrawText(center_size, g.cx - tw2 * 0.5, cy_txt);
        cy_txt += th2 + 2.0;

        gc->SetFont(wxFont(wxFontInfo(sub_pt).Family(wxFONTFAMILY_SWISS)), pal.accent);
        gc->DrawText(center_sub, g.cx - tw3 * 0.5, cy_txt);

        delete gc;
    }

    std::function<void(const SelectionInfo &)> m_on_select;
    std::function<void(const std::string &)> m_on_drill_down;
    std::function<void()> m_on_go_up;

    std::string m_root_path;
    std::uint64_t m_scanned_bytes{0};
    bool m_permission_denied{false};
    int m_max_depth{0};
    int m_hovered_idx{-1};
    int m_selected_idx{-1};

    std::vector<telemetry::DiskUsageNode> m_nodes;
    std::vector<ArcSegment> m_arcs;
    std::vector<std::pair<wxString, wxColour>> m_legend;
};

// ============================================================================
// DiskUsagePanel
// ============================================================================
DiskUsagePanel::DiskUsagePanel(wxWindow *parent) : wxPanel(parent, wxID_ANY) {
    BuildUi();
    ApplyTheme();
    PopulateMounts();

    if (!m_choice_paths.empty()) {
        StartScan(m_choice_paths[0]);
    } else {
        StartScan("/");
    }
}

DiskUsagePanel::~DiskUsagePanel() {
    CancelActiveScan();
    if (m_worker.joinable()) {
        m_worker.join();
    }
}

void DiskUsagePanel::BuildUi() {
    auto *root = new wxBoxSizer(wxVERTICAL);

    // Header
    auto *header_row = new wxBoxSizer(wxHORIZONTAL);
    m_header = new theme::HigPageHeader(
        this, "Disk Usage",
        "Interactive visual map of storage distribution across drives and folders");
    header_row->Add(m_header, 1, wxALIGN_CENTER_VERTICAL);
    m_status_lbl = new wxStaticText(this, wxID_ANY, "Ready");
    m_status_lbl->SetFont(theme::FontSection(11));
    header_row->Add(m_status_lbl, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 16);
    root->Add(header_row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 24);
    root->AddSpacer(14);

    // Toolbar
    auto *toolbar = new wxBoxSizer(wxHORIZONTAL);
    m_mount_lbl = new wxStaticText(this, wxID_ANY, "Partition");
    m_mount_lbl->SetFont(theme::FontBody(10));
    toolbar->Add(m_mount_lbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(8));

    m_mount_choice = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxSize(FromDIP(280), -1));
    m_mount_choice->SetFont(theme::FontBody(10));
    m_mount_choice->Bind(wxEVT_CHOICE, &DiskUsagePanel::OnMountSelected, this);
    toolbar->Add(m_mount_choice, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(12));

    auto *btn_browse = new wxButton(this, wxID_ANY, "Browse folder");
    btn_browse->SetFont(theme::FontBody(10));
    btn_browse->Bind(wxEVT_BUTTON, &DiskUsagePanel::OnBrowseFolder, this);
    toolbar->Add(btn_browse, 0, wxRIGHT, FromDIP(8));

    m_btn_up = new wxButton(this, wxID_ANY, "Up");
    m_btn_up->SetFont(theme::FontBody(10));
    m_btn_up->Bind(wxEVT_BUTTON, &DiskUsagePanel::OnUpFolder, this);
    toolbar->Add(m_btn_up, 0, wxRIGHT, FromDIP(8));

    m_btn_rescan = new wxButton(this, wxID_ANY, "Rescan");
    m_btn_rescan->SetFont(theme::FontBody(10));
    theme::StylePrimaryButton(m_btn_rescan);
    m_btn_rescan->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { RefreshNow(); });
    toolbar->Add(m_btn_rescan, 0, wxRIGHT, FromDIP(8));

    m_btn_cancel = new wxButton(this, wxID_ANY, "Cancel");
    m_btn_cancel->SetFont(theme::FontBody(10));
    theme::StyleDestructiveButton(m_btn_cancel);
    m_btn_cancel->Enable(false);
    m_btn_cancel->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { CancelActiveScan(); });
    toolbar->Add(m_btn_cancel, 0);

    root->Add(toolbar, 0, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(24));
    root->AddSpacer(FromDIP(16));

    // Responsive Split: Left Interactive Sunburst Card (60%) + Right Breakdown Card (40%)
    auto *split = new wxBoxSizer(wxHORIZONTAL);

    m_chart_card = new theme::HigCardPanel(
        this, "Storage Distribution Sunburst",
        "Click any ring to inspect its path  |  Double-click a folder to zoom in");

    m_sunburst_ctrl = new InteractiveSunburstCtrl(
        m_chart_card,
        [this](const InteractiveSunburstCtrl::SelectionInfo &info) {
            if (!m_selection_lbl) {
                return;
            }
            if (info.is_root) {
                m_selection_lbl->SetLabel(wxString::Format(
                    "Viewing: %s   (%s total - click any ring to inspect)",
                    info.full_path, utils::FormatBytes(info.size_bytes)));
            } else {
                wxString text = info.breadcrumb + "   |   " +
                                utils::FormatBytes(info.size_bytes) +
                                wxString::Format(" (%.1f%%)", info.share_pct);
                if (info.is_dir) {
                    text += "   |   Double-click to open";
                }
                m_selection_lbl->SetLabel(text);
            }
            m_chart_card->Layout();
        },
        [this](const std::string &path) { StartScan(path); },
        [this]() {
            wxCommandEvent dummy;
            OnUpFolder(dummy);
        });

    m_chart_card->Body()->Add(m_sunburst_ctrl, 1, wxEXPAND);

    m_selection_lbl = new wxStaticText(
        m_chart_card, wxID_ANY, "Click or hover any ring to inspect folder path and size");
    m_selection_lbl->SetFont(theme::FontSection(10));
    m_chart_card->Body()->Add(m_selection_lbl, 0, wxEXPAND | wxTOP, 8);

    split->Add(m_chart_card, 3, wxEXPAND | wxRIGHT, 14);

    m_list_card = new theme::HigCardPanel(
        this, "Directory Breakdown", "Double-click any folder to drill down into its Sunburst");
    m_kpi_lbl = new wxStaticText(m_list_card, wxID_ANY, "Scanning...");
    m_kpi_lbl->SetFont(theme::FontBody(10));
    m_list_card->Body()->Add(m_kpi_lbl, 0, wxEXPAND | wxBOTTOM, 10);

    m_list = new wxListCtrl(m_list_card, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                            wxLC_REPORT | wxLC_SINGLE_SEL | wxLC_HRULES | wxBORDER_NONE);
    m_list->SetFont(theme::FontBody(10));
    m_list->InsertColumn(0, "Folder / File", wxLIST_FORMAT_LEFT, 175);
    m_list->InsertColumn(1, "Size", wxLIST_FORMAT_RIGHT, 90);
    m_list->InsertColumn(2, "Share", wxLIST_FORMAT_RIGHT, 70);
    m_list->InsertColumn(3, "Items", wxLIST_FORMAT_RIGHT, 70);

    m_list->Bind(wxEVT_LIST_ITEM_ACTIVATED, &DiskUsagePanel::OnItemActivated, this);
    m_list->Bind(wxEVT_CONTEXT_MENU, &DiskUsagePanel::OnContextMenu, this);

    m_list_card->Body()->Add(m_list, 1, wxEXPAND);
    split->Add(m_list_card, 2, wxEXPAND);

    root->Add(split, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 24);
    SetSizer(root);
}

void DiskUsagePanel::ApplyTheme() {
    const auto &p = theme::Current();
    SetBackgroundColour(p.canvas_bg);
    if (m_header) m_header->ApplyTheme();
    if (m_chart_card) m_chart_card->ApplyTheme();
    if (m_list_card) m_list_card->ApplyTheme();
    if (m_mount_lbl) m_mount_lbl->SetForegroundColour(p.text_secondary);
    if (m_status_lbl) m_status_lbl->SetForegroundColour(p.accent);
    if (m_kpi_lbl) m_kpi_lbl->SetForegroundColour(p.text_secondary);
    if (m_selection_lbl) m_selection_lbl->SetForegroundColour(p.accent);
    if (m_sunburst_ctrl) m_sunburst_ctrl->ApplyTheme();
    RepaintListTheme();
    Refresh(true);
}

void DiskUsagePanel::RepaintListTheme() {
    if (!m_list) return;
    const auto &p = theme::Current();
    m_list->SetBackgroundColour(p.card_bg);
    m_list->SetForegroundColour(p.text_primary);
    const long count = m_list->GetItemCount();
    for (long i = 0; i < count; ++i) {
        m_list->SetItemTextColour(i, p.text_primary);
        m_list->SetItemBackgroundColour(i, (i % 2 == 1) ? p.row_alt : p.card_bg);
    }
}

void DiskUsagePanel::PopulateMounts() {
    m_mounts = telemetry::ReadRealMounts();
    m_mount_choice->Clear();
    m_choice_paths.clear();

    if (const char *home = std::getenv("HOME"); home && *home) {
        std::error_code ec;
        if (std::filesystem::is_directory(home, ec)) {
            m_mount_choice->Append(wxString::Format("Home (%s)", wxString::FromUTF8(home)));
            m_choice_paths.emplace_back(home);
        }
    }

    for (const auto &m : m_mounts) {
        wxString label = wxString::Format("%s  [%s - %s / %s (%.0f%%)]",
                                          wxString::FromUTF8(m.mount_point),
                                          wxString::FromUTF8(m.fs_type),
                                          utils::FormatBytes(m.used_bytes),
                                          utils::FormatBytes(m.total_bytes), m.used_pct);
        m_mount_choice->Append(label);
        m_choice_paths.push_back(m.mount_point);
    }

    int sel = 0;
    if (!m_current_path.empty()) {
        for (std::size_t i = 0; i < m_choice_paths.size(); ++i) {
            if (m_choice_paths[i] == m_current_path) {
                sel = static_cast<int>(i);
                break;
            }
        }
    }
    if (!m_choice_paths.empty()) {
        m_mount_choice->SetSelection(sel);
    }
}

void DiskUsagePanel::RefreshNow() {
    PopulateMounts();
    if (!m_current_path.empty()) {
        StartScan(m_current_path);
    }
}

void DiskUsagePanel::CancelActiveScan() {
    m_cancel_flag.store(true, std::memory_order_relaxed);
}

void DiskUsagePanel::StartScan(const std::string &path) {
    CancelActiveScan();
    if (m_worker.joinable()) {
        m_worker.join();
    }

    m_current_path = path;
    m_cancel_flag.store(false, std::memory_order_relaxed);
    const std::uint64_t gen = m_scan_gen.fetch_add(1, std::memory_order_relaxed) + 1;

    m_status_lbl->SetLabel("Scanning " + wxString::FromUTF8(path) + "...");
    m_btn_cancel->Enable(true);
    m_btn_up->Enable(path != "/");

    m_worker = std::jthread([this, path, gen]() {
        const auto t0 = std::chrono::steady_clock::now();
        auto result = telemetry::ScanDiskUsage(path, m_cancel_flag);
        const auto t1 = std::chrono::steady_clock::now();
        const double elapsed_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        CallAfter([this, gen, res = std::move(result), elapsed_ms]() mutable {
            ApplyScanResult(gen, std::move(res), elapsed_ms);
        });
    });
}

void DiskUsagePanel::ApplyScanResult(std::uint64_t gen, telemetry::DiskUsageScanResult result,
                                     double elapsed_ms) {
    if (gen != m_scan_gen.load(std::memory_order_relaxed)) {
        return;
    }

    m_btn_cancel->Enable(false);
    m_current_children = result.direct_children;

    wxString kpi;
    kpi << "Path: " << wxString::FromUTF8(result.root_path) << "\n"
        << "Scanned: " << utils::FormatBytes(result.scanned_bytes)
        << "   |   Items: "
        << wxString::Format("%llu", static_cast<unsigned long long>(result.total_items)) << "\n"
        << "Partition Free: " << utils::FormatBytes(result.fs_free_bytes) << " / "
        << utils::FormatBytes(result.fs_total_bytes);
    m_kpi_lbl->SetLabel(kpi);

    if (result.permission_denied) {
        m_status_lbl->SetLabel("Permission denied");
    } else if (result.cancelled) {
        m_status_lbl->SetLabel("Scan cancelled");
    } else {
        const wxString dur = elapsed_ms >= 1000.0
                                 ? wxString::Format("%.2f s", elapsed_ms / 1000.0)
                                 : wxString::Format("%.0f ms", elapsed_ms);
        m_status_lbl->SetLabel(
            wxString::Format("Scanned %s in %s", utils::FormatBytes(result.scanned_bytes), dur));
    }

    if (m_sunburst_ctrl) {
        m_sunburst_ctrl->SetScanResult(result);
    }

    const auto &pal = theme::Current();
    m_list->Freeze();
    m_list->DeleteAllItems();
    if (m_current_children.empty()) {
        const wxString notice = result.permission_denied
                                    ? "Permission denied (cannot read folder)"
                                    : "Empty folder (0 B)";
        const long row = m_list->InsertItem(0, notice);
        m_list->SetItem(row, 1, "0 B");
        m_list->SetItem(row, 2, "0.0%");
        m_list->SetItem(row, 3, "0");
        m_list->SetItemTextColour(row, pal.text_muted);
        m_list->SetItemBackgroundColour(row, pal.card_bg);
    } else {
        const double denom =
            result.scanned_bytes > 0 ? static_cast<double>(result.scanned_bytes) : 1.0;
        for (std::size_t i = 0; i < m_current_children.size(); ++i) {
            const auto &c = m_current_children[i];
            const wxString display_name = wxString::FromUTF8(c.name) + (c.is_dir ? "/" : "");
            const long row = m_list->InsertItem(static_cast<long>(i), display_name);
            m_list->SetItem(row, 1, utils::FormatBytes(c.size_bytes));
            const double pct = (static_cast<double>(c.size_bytes) / denom) * 100.0;
            m_list->SetItem(row, 2, wxString::Format("%.1f%%", pct));
            m_list->SetItem(row, 3,
                            wxString::Format("%llu", static_cast<unsigned long long>(c.item_count)));
            m_list->SetItemTextColour(row, pal.text_primary);
            m_list->SetItemBackgroundColour(row, (i % 2 == 1) ? pal.row_alt : pal.card_bg);
        }
    }
    m_list->Thaw();
}

void DiskUsagePanel::OnMountSelected(wxCommandEvent &) {
    const int sel = m_mount_choice->GetSelection();
    if (sel >= 0 && static_cast<std::size_t>(sel) < m_choice_paths.size()) {
        StartScan(m_choice_paths[static_cast<std::size_t>(sel)]);
    }
}

void DiskUsagePanel::OnBrowseFolder(wxCommandEvent &) {
    wxDirDialog dlg(this, "Choose Directory to Analyze", wxString::FromUTF8(m_current_path),
                    wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);
    if (dlg.ShowModal() == wxID_OK) {
        StartScan(dlg.GetPath().ToStdString());
    }
}

void DiskUsagePanel::OnUpFolder(wxCommandEvent &) {
    std::filesystem::path p(m_current_path);
    if (p.has_parent_path() && p.parent_path() != p) {
        StartScan(p.parent_path().string());
    }
}

void DiskUsagePanel::OnItemActivated(wxListEvent &evt) {
    const long idx = evt.GetIndex();
    if (idx < 0 || static_cast<std::size_t>(idx) >= m_current_children.size()) {
        return;
    }
    const auto &node = m_current_children[static_cast<std::size_t>(idx)];
    if (node.is_dir && !node.full_path.empty()) {
        StartScan(node.full_path);
    }
}

void DiskUsagePanel::OnContextMenu(wxContextMenuEvent &) {
    const long sel = m_list->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
    if (sel < 0 || static_cast<std::size_t>(sel) >= m_current_children.size()) {
        return;
    }
    const auto &node = m_current_children[static_cast<std::size_t>(sel)];

    wxMenu menu;
    if (node.is_dir) {
        menu.Append(ID_DU_SCAN_FOLDER, "Scan This Folder");
    }
    menu.Append(ID_DU_OPEN_FM, "Open in File Manager");
    menu.Append(ID_DU_COPY_PATH, "Copy Full Path");

    menu.Bind(wxEVT_MENU,
              [this, path = node.full_path](wxCommandEvent &) { StartScan(path); },
              ID_DU_SCAN_FOLDER);
    menu.Bind(wxEVT_MENU,
              [path = node.full_path](wxCommandEvent &) {
                  wxLaunchDefaultApplication(wxString::FromUTF8(path));
              },
              ID_DU_OPEN_FM);
    menu.Bind(wxEVT_MENU,
              [path = node.full_path](wxCommandEvent &) {
                  if (wxTheClipboard->Open()) {
                      wxTheClipboard->SetData(new wxTextDataObject(wxString::FromUTF8(path)));
                      wxTheClipboard->Close();
                  }
              },
              ID_DU_COPY_PATH);

    PopupMenu(&menu);
}

}  // namespace sysmon::panels
