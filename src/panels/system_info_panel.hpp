#pragma once

#include "responsive_chart_view.hpp"
#include "telemetry.hpp"
#include "theme.hpp"

#include <chartplus/kernel/chart_bar_graph.hpp>
#include <chartplus/kernel/chart_pie.hpp>
#include <wx/panel.h>
#include <wx/scrolwin.h>
#include <wx/statbmp.h>
#include <wx/stattext.h>
#include <wx/timer.h>

#include <memory>
#include <vector>

namespace sysmon::panels {

class SystemInfoPanel final : public wxPanel {
public:
    explicit SystemInfoPanel(wxWindow *parent);
    ~SystemInfoPanel() override;

    void RefreshNow();
    void ApplyTheme();

    [[nodiscard]] double LastCpuPct() const noexcept { return m_last_cpu_pct; }
    [[nodiscard]] double LastMemPct() const noexcept { return m_last_mem_pct; }

private:
    void BuildUi();
    void UpdateFastMetrics(bool force_ui = false);
    void UpdatePowerMetrics(bool query_upower = false);
    void UpdateDiskMetrics();
    void UpdateOsStaticInfo();

    telemetry::CpuSampler m_cpu_sampler;
    double m_last_cpu_pct{0.0};
    double m_last_mem_pct{0.0};
    bool m_power_upower_probed{false};

    wxScrolledWindow *m_scroll{nullptr};
    theme::HigPageHeader *m_header{nullptr};
    std::vector<theme::HigCardPanel *> m_cards;

    // Charts (viewport-responsive font scaling)
    ResponsiveChartView *m_cpu_ctrl{nullptr};
    std::shared_ptr<chartplus::kernel::ChartPie> m_cpu_chart;

    ResponsiveChartView *m_mem_ctrl{nullptr};
    std::shared_ptr<chartplus::kernel::ChartPie> m_mem_chart;

    ResponsiveChartView *m_disk_ctrl{nullptr};
    std::shared_ptr<chartplus::kernel::ChartPie> m_disk_chart;

    ResponsiveChartView *m_bat_ctrl{nullptr};
    std::shared_ptr<chartplus::kernel::ChartBarGraph> m_bat_chart;

    // Labels & OS Logo Showcase
    wxStaticText *m_cpu_detail{nullptr};
    wxStaticText *m_mem_detail{nullptr};
    wxStaticText *m_disk_detail{nullptr};
    wxStaticText *m_os_detail{nullptr};
    wxStaticText *m_uptime_detail{nullptr};
    wxPanel *m_os_logo_panel{nullptr};
    wxBitmap m_os_logo_hires;
    wxString m_os_badge_caption;
    wxStaticText *m_bat_detail{nullptr};

    // Timers
    wxTimer m_fast_timer;
    wxTimer m_power_timer;
    wxTimer m_disk_timer;
};

}  // namespace sysmon::panels
