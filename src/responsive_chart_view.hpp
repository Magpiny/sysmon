#pragma once

#include "theme.hpp"

#include <chartplus/geometry/viewport.hpp>
#include <chartplus/kernel/chart_base.hpp>
#include <chartplus/render/draw_commands.hpp>
#include <chartplus/render/frame_list.hpp>
#include <chartplus/render/i_renderer.hpp>
#include <chartplus/ui/wx/wx_renderer.hpp>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <wx/panel.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace sysmon::panels {

// ============================================================================
// Viewport-Responsive ChartPlus Canvas
// Renders an exact-measured, non-overlapping responsive legend bar above the
// chart and scales ChartPlus text labels dynamically with viewport dimensions.
// ============================================================================
class ResponsiveChartView final : public wxPanel {
public:
    struct LegendItem {
        std::string label;
        chartplus::render::ColorRgba color;
    };

    ResponsiveChartView(wxWindow *parent, wxWindowID id = wxID_ANY,
                        const wxPoint &pos = wxDefaultPosition,
                        const wxSize &size = wxDefaultSize, double font_boost = 1.40,
                        double min_font_pt = 10.0, double max_font_pt = 26.0)
        : wxPanel(parent, id, pos, size, wxBORDER_NONE),
          m_font_boost(font_boost),
          m_min_font_pt(min_font_pt),
          m_max_font_pt(max_font_pt),
          m_frame(chartplus::geometry::Viewport::Create(400.0, 260.0).value()) {
        SetBackgroundStyle(wxBG_STYLE_PAINT);

        Bind(wxEVT_PAINT, &ResponsiveChartView::OnPaint, this);
        Bind(wxEVT_SIZE, [this](wxSizeEvent &evt) {
            evt.Skip();
            Refresh(false);
        });
    }

    void SetChart(std::shared_ptr<chartplus::kernel::IChartBase> chart) {
        m_chart = std::move(chart);
        Refresh(false);
    }

    void SetLegendItems(std::vector<LegendItem> items) {
        m_legend_items = std::move(items);
        Refresh(false);
    }

    void RefreshChart() { Refresh(false); }

private:
    class ScalingRenderer final : public chartplus::render::IRenderer {
    public:
        ScalingRenderer(chartplus::ui::wx::WxRenderer &inner, double font_scale, double min_pt,
                        double max_pt, chartplus::render::ColorRgba card_bg,
                        chartplus::render::ColorRgba primary_text,
                        chartplus::render::ColorRgba secondary_text, double center_y) noexcept
            : m_inner(inner),
              m_font_scale(font_scale),
              m_min_pt(min_pt),
              m_max_pt(max_pt),
              m_card_bg(card_bg),
              m_primary_text(primary_text),
              m_secondary_text(secondary_text),
              m_center_y(center_y) {}

        [[nodiscard]] auto BeginFrame(const chartplus::geometry::Viewport &viewport)
            -> std::expected<void, chartplus::render::RenderError> override {
            return m_inner.BeginFrame(viewport);
        }

        [[nodiscard]] auto EndFrame()
            -> std::expected<void, chartplus::render::RenderError> override {
            return m_inner.EndFrame();
        }

        void Clear(const chartplus::render::ClearCmd &) override {
            chartplus::render::ClearCmd themed{.m_color = m_card_bg};
            m_inner.Clear(themed);
        }

        void SetClip(const chartplus::render::SetClipCmd &cmd) override { m_inner.SetClip(cmd); }
        void ResetClip() override { m_inner.ResetClip(); }
        void DrawLine(const chartplus::render::DrawLineCmd &cmd) override { m_inner.DrawLine(cmd); }
        void DrawRect(const chartplus::render::DrawRectCmd &cmd) override { m_inner.DrawRect(cmd); }
        void DrawCircle(const chartplus::render::DrawCircleCmd &cmd) override {
            m_inner.DrawCircle(cmd);
        }
        void DrawPolyline(std::span<const chartplus::geometry::ScreenPoint> points,
                          const chartplus::render::StrokeStyle &stroke) override {
            m_inner.DrawPolyline(points, stroke);
        }
        void DrawPolygon(std::span<const chartplus::geometry::ScreenPoint> points,
                         const chartplus::render::FillStyle &fill,
                         const chartplus::render::StrokeStyle &stroke) override {
            m_inner.DrawPolygon(points, fill, stroke);
        }
        void DrawArcSector(const chartplus::render::DrawArcSectorCmd &cmd) override {
            m_inner.DrawArcSector(cmd);
        }

        void DrawText(const chartplus::render::DrawTextCmd &cmd, std::string_view label) override {
            chartplus::render::DrawTextCmd scaled = cmd;
            const double orig_pt = cmd.m_font_size_pt;
            scaled.m_font_size_pt = std::clamp(orig_pt * m_font_scale, m_min_pt, m_max_pt);

            // Prevent scaled doughnut center KPI and sublabel from overlapping vertically
            if (cmd.m_align == chartplus::render::TextAlign::CENTER && m_font_scale > 1.05 &&
                std::abs(cmd.m_anchor.m_y_coord - m_center_y) < 32.0) {
                const double extra = (scaled.m_font_size_pt - orig_pt) * 0.55;
                if (cmd.m_anchor.m_y_coord < m_center_y) {
                    scaled.m_anchor.m_y_coord -= extra;
                } else {
                    scaled.m_anchor.m_y_coord += extra;
                }
            }

            // Ensure high-contrast MDL text colors against the active card surface
            if (orig_pt >= 11.0) {
                scaled.m_color = m_primary_text;
            } else {
                scaled.m_color = m_secondary_text;
            }

            m_inner.DrawText(scaled, label);
        }

    private:
        chartplus::ui::wx::WxRenderer &m_inner;
        double m_font_scale{1.0};
        double m_min_pt{10.0};
        double m_max_pt{26.0};
        chartplus::render::ColorRgba m_card_bg{};
        chartplus::render::ColorRgba m_primary_text{};
        chartplus::render::ColorRgba m_secondary_text{};
        double m_center_y{0.0};
    };

    double DrawMeasuredLegend(wxGraphicsContext *gc, double width, double legend_pt) const {
        if (m_legend_items.empty()) {
            return 0.0;
        }
        const auto &pal = theme::Current();
        const wxFont leg_font(
            wxFontInfo(static_cast<int>(std::round(legend_pt))).Family(wxFONTFAMILY_SWISS));
        gc->SetFont(leg_font, pal.text_secondary);

        const double swatch_sz = std::clamp(legend_pt * 0.95, 9.0, 13.0);
        const double swatch_gap = 6.0;
        const double item_gap = 16.0;
        const double margin_x = 8.0;
        const double max_x = std::max(margin_x + 40.0, width - margin_x);

        double sample_w = 0.0;
        double row_h = 0.0;
        gc->GetTextExtent("Ag", &sample_w, &row_h);
        row_h = std::max(row_h, swatch_sz);

        double cur_x = margin_x;
        double cur_y = 4.0;

        for (const auto &item : m_legend_items) {
            const wxString txt = wxString::FromUTF8(item.label);
            double tw = 0.0;
            double th = 0.0;
            gc->GetTextExtent(txt, &tw, &th);
            const double item_w = swatch_sz + swatch_gap + tw;

            if (cur_x > margin_x && cur_x + item_w > max_x) {
                cur_x = margin_x;
                cur_y += row_h + 6.0;
            }

            const wxColour sw_col(item.color.m_red, item.color.m_green, item.color.m_blue);
            gc->SetBrush(wxBrush(sw_col));
            gc->SetPen(*wxTRANSPARENT_PEN);
            gc->DrawRoundedRectangle(cur_x, cur_y + (row_h - swatch_sz) * 0.5, swatch_sz,
                                     swatch_sz, 3.0);

            gc->DrawText(txt, cur_x + swatch_sz + swatch_gap, cur_y + (row_h - th) * 0.5);
            cur_x += item_w + item_gap;
        }

        return cur_y + row_h + 6.0;
    }

    void OnPaint(wxPaintEvent &) {
        wxAutoBufferedPaintDC dc(this);
        const auto &pal = theme::Current();
        const wxSize sz = GetClientSize();

        dc.SetBrush(wxBrush(pal.card_bg));
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.DrawRectangle(0, 0, sz.GetWidth(), sz.GetHeight());

        if (!m_chart || sz.GetWidth() < 32 || sz.GetHeight() < 32) {
            return;
        }

        std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
        if (!gc) {
            return;
        }
        gc->SetAntialiasMode(wxANTIALIAS_DEFAULT);

        // Responsive font scaling driven by live viewport dimensions
        const double min_dim = static_cast<double>(std::min(sz.GetWidth(), sz.GetHeight()));
        const double viewport_factor = std::clamp(min_dim / 210.0, 0.85, 1.75);
        const double legend_pt = std::clamp(std::round(min_dim / 21.0), 9.0, 14.0);

        const double legend_h =
            DrawMeasuredLegend(gc.get(), static_cast<double>(sz.GetWidth()), legend_pt);
        const double chart_h = std::max(32.0, static_cast<double>(sz.GetHeight()) - legend_h);

        const auto vp_res = chartplus::geometry::Viewport::Create(
            static_cast<double>(sz.GetWidth()), chart_h);
        if (!vp_res) {
            return;
        }

        m_frame.Reset(*vp_res);
        if (!m_chart->BuildFrame(*vp_res, m_frame)) {
            return;
        }

        const double font_scale = viewport_factor * m_font_boost;
        const auto card_bg = chartplus::render::ColorRgba::Rgb(
            pal.card_bg.Red(), pal.card_bg.Green(), pal.card_bg.Blue());
        const auto primary_txt = chartplus::render::ColorRgba::Rgb(
            pal.text_primary.Red(), pal.text_primary.Green(), pal.text_primary.Blue());
        const auto secondary_txt = chartplus::render::ColorRgba::Rgb(
            pal.text_secondary.Red(), pal.text_secondary.Green(), pal.text_secondary.Blue());

        gc->PushState();
        if (legend_h > 0.0) {
            gc->Translate(0.0, legend_h);
        }
        m_renderer.AttachContext(gc.get());
        ScalingRenderer adapter(m_renderer, font_scale, m_min_font_pt, m_max_font_pt, card_bg,
                                primary_txt, secondary_txt, chart_h * 0.5);
        (void)m_frame.ReplayTo(adapter);
        m_renderer.DetachContext();
        gc->PopState();
    }

    std::shared_ptr<chartplus::kernel::IChartBase> m_chart;
    std::vector<LegendItem> m_legend_items;
    double m_font_boost{1.40};
    double m_min_font_pt{10.0};
    double m_max_font_pt{26.0};
    chartplus::render::FrameList m_frame;
    chartplus::ui::wx::WxRenderer m_renderer;
};

}  // namespace sysmon::panels
