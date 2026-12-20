#pragma once

#include "responsive_chart_view.hpp"
#include "telemetry.hpp"
#include "theme.hpp"
#include <chartplus/ds/data_point.hpp>
#include <chartplus/kernel/chart_bar_graph.hpp>
#include <chartplus/kernel/chart_line.hpp>
#include <chartplus/ui/wx/chartplus_wx.hpp>
#include <wx/panel.h>
#include <wx/scrolwin.h>
#include <wx/stattext.h>
#include <wx/timer.h>

#include <deque>
#include <memory>
#include <vector>

namespace sysmon::panels {

class MiscPanel final : public wxPanel {
public:
    explicit MiscPanel(wxWindow *parent);
    ~MiscPanel() override;

    void RefreshNow();
    void ApplyTheme();

private:
    void BuildUi();
    void LoadStaticHardware();
    void RebuildStorageChart();
    void UpdateLiveMetrics();

    telemetry::NetworkSampler m_net_sampler;
    telemetry::CpuSampler m_cpu_sampler;
    std::vector<telemetry::StorageDeviceInfo> m_cached_drives;

    std::deque<double> m_rx_history;
    std::deque<double> m_tx_history;

    wxScrolledWindow *m_scroll{nullptr};
    theme::HigPageHeader *m_header{nullptr};
    std::vector<theme::HigCardPanel *> m_cards;

    wxChartPlusCtrl *m_net_ctrl{nullptr};
    std::shared_ptr<chartplus::kernel::ChartLine> m_net_chart;

    ResponsiveChartView *m_storage_ctrl{nullptr};
    std::shared_ptr<chartplus::kernel::ChartBarGraph> m_storage_chart;

    wxChartPlusCtrl *m_cores_ctrl{nullptr};
    std::shared_ptr<chartplus::kernel::ChartBarGraph> m_cores_chart;
    bool m_cores_initialized{false};

    wxStaticText *m_net_detail{nullptr};
    wxStaticText *m_display_detail{nullptr};
    wxStaticText *m_storage_detail{nullptr};
    wxStaticText *m_audio_detail{nullptr};
    wxStaticText *m_mobo_detail{nullptr};
    wxStaticText *m_cpugpu_detail{nullptr};

    wxTimer m_timer;
};

}  // namespace sysmon::panels
