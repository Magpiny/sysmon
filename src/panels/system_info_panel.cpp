#include "panels/system_info_panel.hpp"

#include "utils.hpp"

#include <wx/datetime.h>
#include <wx/sizer.h>

#include <algorithm>
#include <array>
#include <iomanip>
#include <sstream>

namespace sysmon::panels {

namespace {

std::shared_ptr<chartplus::kernel::ChartPie> MakeDoughnutChart(const std::string &center_sub) {
    chartplus::kernel::ChartConfig cfg;
    cfg.m_theme_preset = theme::Current().chart_preset;
    cfg.m_show_legend = false;  // Rendered by ResponsiveChartView with exact text metrics
    cfg.m_show_grid = false;
    cfg.m_highlight_zero_origin = false;

    chartplus::kernel::PieChartOptions opts;
    opts.m_inner_radius_ratio = 0.62;
    opts.m_start_angle_deg = -90.0;
    opts.m_show_slice_labels = false;
    opts.m_show_percentages = false;

    auto chart = std::make_shared<chartplus::kernel::ChartPie>(cfg, opts);
    chart->SetCenterLabels("0.0%", center_sub);
    return chart;
}

std::string FormatPct(double v) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1) << std::clamp(v, 0.0, 100.0) << "%";
    return oss.str();
}

}  // namespace

SystemInfoPanel::SystemInfoPanel(wxWindow *parent)
    : wxPanel(parent, wxID_ANY),
      m_fast_timer(this),
      m_power_timer(this),
      m_disk_timer(this) {
    BuildUi();
    ApplyTheme();

    UpdateOsStaticInfo();
    UpdateFastMetrics(true);
    UpdateDiskMetrics();
    UpdatePowerMetrics(true);

    Bind(wxEVT_TIMER, [this](wxTimerEvent &) { UpdateFastMetrics(false); }, m_fast_timer.GetId());
    Bind(wxEVT_TIMER, [this](wxTimerEvent &) {
        if (IsShownOnScreen()) {
            UpdatePowerMetrics(false);
        }
    }, m_power_timer.GetId());
    Bind(wxEVT_TIMER, [this](wxTimerEvent &) {
        if (IsShownOnScreen()) {
            UpdateDiskMetrics();
        }
    }, m_disk_timer.GetId());

    m_fast_timer.Start(1000);
    m_power_timer.Start(5000);
    m_disk_timer.Start(60000);
}

SystemInfoPanel::~SystemInfoPanel() {
    m_fast_timer.Stop();
    m_power_timer.Stop();
    m_disk_timer.Stop();
}

void SystemInfoPanel::BuildUi() {
    auto *root = new wxBoxSizer(wxVERTICAL);

    m_scroll = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                    wxVSCROLL | wxBORDER_NONE);
    m_scroll->SetScrollRate(0, 18);

    auto *content = new wxBoxSizer(wxVERTICAL);
    m_header = new theme::HigPageHeader(
        m_scroll, "System Information",
        "Live processor, memory, storage, operating system, and power telemetry");
    content->Add(m_header, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 24);
    content->AddSpacer(16);

    // Top Row: 3 Responsive Doughnut Telemetry Cards
    auto *top_row = new wxBoxSizer(wxHORIZONTAL);

    // CPU Card
    auto *cpu_card = new theme::HigCardPanel(m_scroll, "Processor", "Real-time CPU utilization");
    m_cards.push_back(cpu_card);
    m_cpu_chart = MakeDoughnutChart("CPU");
    m_cpu_ctrl = new ResponsiveChartView(cpu_card, wxID_ANY, wxDefaultPosition, wxSize(180, 220),
                                         1.50, 11.0, 28.0);
    m_cpu_ctrl->SetMinSize(wxSize(160, 190));
    m_cpu_ctrl->SetChart(m_cpu_chart);
    m_cpu_detail = new wxStaticText(cpu_card, wxID_ANY, "Sampling CPU...");
    m_cpu_detail->SetFont(theme::FontBody(10));
    cpu_card->Body()->Add(m_cpu_ctrl, 1, wxEXPAND | wxBOTTOM, FromDIP(12));
    cpu_card->Body()->Add(m_cpu_detail, 0, wxEXPAND);
    top_row->Add(cpu_card, 1, wxEXPAND | wxRIGHT, FromDIP(16));

    // Memory Card
    auto *mem_card = new theme::HigCardPanel(m_scroll, "Memory", "Active, cached & swap usage");
    m_cards.push_back(mem_card);
    m_mem_chart = MakeDoughnutChart("RAM");
    m_mem_ctrl = new ResponsiveChartView(mem_card, wxID_ANY, wxDefaultPosition, wxSize(180, 220),
                                         1.50, 11.0, 28.0);
    m_mem_ctrl->SetMinSize(wxSize(160, 190));
    m_mem_ctrl->SetChart(m_mem_chart);
    m_mem_detail = new wxStaticText(mem_card, wxID_ANY, "Reading memory...");
    m_mem_detail->SetFont(theme::FontBody(10));
    mem_card->Body()->Add(m_mem_ctrl, 1, wxEXPAND | wxBOTTOM, FromDIP(12));
    mem_card->Body()->Add(m_mem_detail, 0, wxEXPAND);
    top_row->Add(mem_card, 1, wxEXPAND | wxRIGHT, FromDIP(16));

    // Primary Disk Card
    auto *disk_card =
        new theme::HigCardPanel(m_scroll, "Primary Storage", "Whole drive capacity & usage");
    m_cards.push_back(disk_card);
    m_disk_chart = MakeDoughnutChart("DISK");
    m_disk_ctrl = new ResponsiveChartView(disk_card, wxID_ANY, wxDefaultPosition, wxSize(180, 220),
                                          1.50, 11.0, 28.0);
    m_disk_ctrl->SetMinSize(wxSize(160, 190));
    m_disk_ctrl->SetChart(m_disk_chart);
    m_disk_detail = new wxStaticText(disk_card, wxID_ANY, "Scanning primary disk...");
    m_disk_detail->SetFont(theme::FontBody(10));
    disk_card->Body()->Add(m_disk_ctrl, 1, wxEXPAND | wxBOTTOM, FromDIP(12));
    disk_card->Body()->Add(m_disk_detail, 0, wxEXPAND);
    top_row->Add(disk_card, 1, wxEXPAND);

    content->Add(top_row, 3, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(24));
    content->AddSpacer(FromDIP(16));

    // Bottom Row: OS Card + Battery/Power Card
    auto *bottom_row = new wxBoxSizer(wxHORIZONTAL);

    auto *os_card =
        new theme::HigCardPanel(m_scroll, "Operating System", "Workstation & kernel environment");
    m_cards.push_back(os_card);
    auto *os_row = new wxBoxSizer(wxHORIZONTAL);
    auto *os_text_col = new wxBoxSizer(wxVERTICAL);
    m_os_detail = new wxStaticText(os_card, wxID_ANY, "Loading OS info...");
    m_os_detail->SetFont(theme::FontBody(11));
    m_uptime_detail = new wxStaticText(os_card, wxID_ANY, "");
    m_uptime_detail->SetFont(theme::FontBody(10));
    os_text_col->Add(m_os_detail, 0, wxEXPAND | wxBOTTOM, 12);
    os_text_col->Add(m_uptime_detail, 0, wxEXPAND);
    os_row->Add(os_text_col, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);

    // Responsive OS Logo Showcase filling the right half of the card
    m_os_logo_panel = new wxPanel(os_card, wxID_ANY, wxDefaultPosition, wxSize(220, 200),
                                  wxBORDER_NONE);
    m_os_logo_panel->SetMinSize(wxSize(140, 140));
    m_os_logo_panel->SetBackgroundStyle(wxBG_STYLE_PAINT);
    m_os_logo_panel->Bind(wxEVT_PAINT, [this](wxPaintEvent &) {
        wxAutoBufferedPaintDC dc(m_os_logo_panel);
        const auto &pal = theme::Current();
        const wxSize sz = m_os_logo_panel->GetClientSize();
        dc.SetBrush(wxBrush(pal.card_bg));
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.DrawRectangle(0, 0, sz.GetWidth(), sz.GetHeight());

        if (auto *gc = wxGraphicsContext::Create(dc)) {
            gc->SetAntialiasMode(wxANTIALIAS_DEFAULT);

            const double label_reserve = m_os_badge_caption.IsEmpty() ? 0.0 : 24.0;
            const double avail_w = std::max(40.0, static_cast<double>(sz.GetWidth()) - 12.0);
            const double avail_h =
                std::max(40.0, static_cast<double>(sz.GetHeight()) - label_reserve - 12.0);
            const double target = std::clamp(std::min(avail_w, avail_h) * 0.96, 110.0, 260.0);
            const double cx = sz.GetWidth() * 0.5;
            const double cy = (sz.GetHeight() - label_reserve) * 0.5;

            double drawn_h = target;
            if (m_os_logo_hires.IsOk()) {
                const double bw = static_cast<double>(std::max(1, m_os_logo_hires.GetWidth()));
                const double bh = static_cast<double>(std::max(1, m_os_logo_hires.GetHeight()));
                const double scale = std::min(target / bw, target / bh);
                const double dw = bw * scale;
                const double dh = bh * scale;
                drawn_h = dh;
                gc->DrawBitmap(m_os_logo_hires, cx - dw * 0.5, cy - dh * 0.5, dw, dh);
            }

            if (!m_os_badge_caption.IsEmpty()) {
                gc->SetFont(theme::FontCaption(10), pal.text_muted);
                double tw = 0.0;
                double th = 0.0;
                gc->GetTextExtent(m_os_badge_caption, &tw, &th);
                gc->DrawText(m_os_badge_caption, cx - tw * 0.5, cy + drawn_h * 0.5 + 6.0);
            }
            delete gc;
        }
    });
    os_row->Add(m_os_logo_panel, 1, wxEXPAND | wxLEFT, 8);
    os_card->Body()->Add(os_row, 1, wxEXPAND);
    bottom_row->Add(os_card, 1, wxEXPAND | wxRIGHT, 14);

    auto *bat_card =
        new theme::HigCardPanel(m_scroll, "Battery & Power", "Charge, health & energy telemetry");
    m_cards.push_back(bat_card);
    {
        chartplus::kernel::ChartConfig cfg;
        cfg.m_theme_preset = theme::Current().chart_preset;
        cfg.m_show_legend = false;  // Rendered by ResponsiveChartView with exact text metrics
        cfg.m_show_grid = true;
        cfg.m_x_axis_title = "Percent (%)";
        chartplus::kernel::BarGraphOptions opts;
        opts.m_stack_mode = chartplus::kernel::CategoricalStackMode::STACKED;
        opts.m_show_category_labels = true;
        opts.m_show_value_labels = true;
        opts.m_category_fill_ratio = 0.72;
        m_bat_chart = std::make_shared<chartplus::kernel::ChartBarGraph>(cfg, opts);
    }
    m_bat_ctrl = new ResponsiveChartView(bat_card, wxID_ANY, wxDefaultPosition, wxSize(220, 160),
                                         1.40, 10.5, 22.0);
    m_bat_ctrl->SetMinSize(wxSize(180, 145));
    m_bat_ctrl->SetChart(m_bat_chart);
    m_bat_detail = new wxStaticText(bat_card, wxID_ANY, "Inspecting power supply...");
    m_bat_detail->SetFont(theme::FontBody(10));
    bat_card->Body()->Add(m_bat_ctrl, 1, wxEXPAND | wxBOTTOM, 10);
    bat_card->Body()->Add(m_bat_detail, 0, wxEXPAND);
    bottom_row->Add(bat_card, 1, wxEXPAND);

    content->Add(bottom_row, 2, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 24);

    m_scroll->SetSizer(content);
    root->Add(m_scroll, 1, wxEXPAND);
    SetSizer(root);
}

void SystemInfoPanel::ApplyTheme() {
    const auto &p = theme::Current();
    SetBackgroundColour(p.canvas_bg);
    if (m_scroll) m_scroll->SetBackgroundColour(p.canvas_bg);
    if (m_header) m_header->ApplyTheme();
    for (auto *card : m_cards) {
        if (card) card->ApplyTheme();
    }

    if (m_cpu_detail) m_cpu_detail->SetForegroundColour(p.text_secondary);
    if (m_mem_detail) m_mem_detail->SetForegroundColour(p.text_secondary);
    if (m_disk_detail) m_disk_detail->SetForegroundColour(p.text_secondary);
    if (m_os_detail) m_os_detail->SetForegroundColour(p.text_primary);
    if (m_uptime_detail) m_uptime_detail->SetForegroundColour(p.text_secondary);
    if (m_bat_detail) m_bat_detail->SetForegroundColour(p.text_secondary);

    auto update_chart_theme = [&](auto &chart, ResponsiveChartView *ctrl) {
        if (!chart || !ctrl) return;
        auto cfg = chart->GetConfig();
        cfg.m_theme_preset = p.chart_preset;
        chart->SetConfig(cfg);
        ctrl->RefreshChart();
    };
    update_chart_theme(m_cpu_chart, m_cpu_ctrl);
    update_chart_theme(m_mem_chart, m_mem_ctrl);
    update_chart_theme(m_disk_chart, m_disk_ctrl);
    update_chart_theme(m_bat_chart, m_bat_ctrl);

    UpdateFastMetrics(true);
    UpdateDiskMetrics();
    if (m_os_logo_panel) {
        m_os_logo_panel->Refresh(false);
    }
    Refresh(true);
}

void SystemInfoPanel::RefreshNow() {
    UpdateOsStaticInfo();
    UpdateFastMetrics(true);
    UpdateDiskMetrics();
    UpdatePowerMetrics(true);
}

void SystemInfoPanel::UpdateOsStaticInfo() {
    const auto os = telemetry::ReadOsSnapshot();
    wxString text;
    text << "Distribution:  " << wxString::FromUTF8(os.distro_name) << "\n"
         << "Kernel:        " << wxString::FromUTF8(os.kernel_release) << "\n"
         << "Architecture:  " << wxString::FromUTF8(os.architecture) << "\n"
         << "Desktop Env:   " << wxString::FromUTF8(os.desktop_env) << "\n"
         << "Host / User:   " << wxString::FromUTF8(os.hostname) << "  ("
         << wxString::FromUTF8(os.username) << ")";
    m_os_detail->SetLabel(text);

    m_os_logo_hires = utils::LoadOsLogoBitmap(os.os_id, os.os_logo, os.distro_name, 320);
    m_os_badge_caption =
        wxString::FromUTF8(os.distro_name) + "  |  " + wxString::FromUTF8(os.architecture);
    if (m_os_logo_panel) {
        m_os_logo_panel->Refresh(false);
    }
}

void SystemInfoPanel::UpdateFastMetrics(bool force_ui) {
    const auto &p = theme::Current();

    // 1. Always sample CPU & Memory so the sidebar footer stays live
    const auto cpu = m_cpu_sampler.Sample();
    m_last_cpu_pct = cpu.total_usage_pct;

    const auto mem = telemetry::ReadMemorySnapshot();
    m_last_mem_pct = mem.used_pct;

    if (!force_ui && !IsShownOnScreen()) {
        return;
    }

    const double used_cpu = std::clamp(cpu.total_usage_pct, 0.0, 100.0);
    const double idle_cpu = std::max(0.01, 100.0 - used_cpu);

    std::array<chartplus::kernel::PieSliceSpec, 2> cpu_slices = {{
        {"Active", std::max(0.01, used_cpu), theme::kChartCpu, false, true},
        {"Idle", idle_cpu, p.chart_track, false, true},
    }};
    (void)m_cpu_chart->SetSlices(cpu_slices);
    m_cpu_chart->SetCenterLabels(FormatPct(used_cpu), "CPU");
    m_cpu_ctrl->SetLegendItems({{"Active", theme::kChartCpu}, {"Idle", p.chart_track}});
    m_cpu_ctrl->RefreshChart();

    wxString cpu_text;
    cpu_text << wxString::Format("Cores: %d physical / %d threads\n", cpu.physical_cores,
                                 cpu.logical_threads)
             << wxString::Format("Clock: %.0f MHz avg\n", cpu.avg_mhz)
             << "Load Avg: " << wxString::FromUTF8(cpu.load_avg);
    m_cpu_detail->SetLabel(cpu_text);

    // 2. Memory — exact non-overlapping partition of MemTotal:
    //    used_bytes + reclaimable_cached_bytes + free_bytes == total_bytes
    //    so the Used slice's arc sweep matches the center used_pct exactly.
    const double gb = 1024.0 * 1024.0 * 1024.0;
    const std::uint64_t free_part = std::min(mem.free_bytes, mem.available_bytes);
    const std::uint64_t reclaimable_cached =
        mem.available_bytes > free_part ? (mem.available_bytes - free_part) : 0ULL;
    const double used_gb = std::max(0.01, static_cast<double>(mem.used_bytes) / gb);
    const double cached_gb = std::max(0.01, static_cast<double>(reclaimable_cached) / gb);
    const double free_gb = std::max(0.01, static_cast<double>(free_part) / gb);

    std::array<chartplus::kernel::PieSliceSpec, 3> mem_slices = {{
        {"Used", used_gb, theme::kChartRamUsed, false, true},
        {"Cached", cached_gb, theme::kChartRamCached, false, true},
        {"Free", free_gb, p.chart_track, false, true},
    }};
    (void)m_mem_chart->SetSlices(mem_slices);
    m_mem_chart->SetCenterLabels(FormatPct(mem.used_pct), "RAM");
    m_mem_ctrl->SetLegendItems({{"Used", theme::kChartRamUsed},
                                {"Cached", theme::kChartRamCached},
                                {"Free", p.chart_track}});
    m_mem_ctrl->RefreshChart();

    wxString mem_text;
    mem_text << "Used: " << utils::FormatBytes(mem.used_bytes) << " / "
             << utils::FormatBytes(mem.total_bytes) << "\n"
             << "Available: " << utils::FormatBytes(mem.available_bytes)
             << "  (Cached: " << utils::FormatBytes(mem.cached_bytes) << ")\n"
             << "Swap: " << utils::FormatBytes(mem.swap_used_bytes) << " / "
             << utils::FormatBytes(mem.swap_total_bytes);
    m_mem_detail->SetLabel(mem_text);

    // 3. Uptime & Clock (lightweight sysinfo() syscall, no /etc/os-release re-parse)
    const long uptime_secs = telemetry::ReadUptimeSeconds();
    const wxDateTime now = wxDateTime::Now();
    wxString up_text;
    up_text << "Uptime:        " << utils::FormatUptime(uptime_secs) << "\n"
            << "Local Time:    " << now.Format("%a %b %d, %Y  %H:%M:%S");
    m_uptime_detail->SetLabel(up_text);
}

void SystemInfoPanel::UpdateDiskMetrics() {
    const auto &p = theme::Current();
    const auto disk = telemetry::ReadPrimaryDiskSnapshot();
    const double used = std::max(0.01, disk.used_pct);
    const double avail = std::max(0.01, 100.0 - disk.used_pct);

    std::array<chartplus::kernel::PieSliceSpec, 2> disk_slices = {{
        {"Used", used, theme::kChartDiskUsed, false, true},
        {"Free", avail, p.chart_track, false, true},
    }};
    (void)m_disk_chart->SetSlices(disk_slices);
    m_disk_chart->SetCenterLabels(FormatPct(disk.used_pct), "DISK");
    m_disk_ctrl->SetLegendItems({{"Used", theme::kChartDiskUsed}, {"Free", p.chart_track}});
    m_disk_ctrl->RefreshChart();

    const std::string device_label =
        disk.vendor.empty() ? disk.model : (disk.vendor + " " + disk.model);
    wxString disk_text;
    disk_text << "Device: " << wxString::FromUTF8(device_label) << "\n"
              << "Capacity: " << utils::FormatBytes(disk.capacity_bytes) << " ("
              << wxString::FromUTF8(disk.disk_name) << ")\n"
              << "Disk Usage: " << utils::FormatBytes(disk.used_bytes) << " used, "
              << utils::FormatBytes(disk.free_bytes) << " free";
    m_disk_detail->SetLabel(disk_text);
}

void SystemInfoPanel::UpdatePowerMetrics(bool query_upower) {
    const bool allow_upower = query_upower || !m_power_upower_probed;
    m_power_upower_probed = true;
    const auto bat = telemetry::ReadBatterySnapshot(allow_upower);
    if (!bat.present) {
        m_bat_ctrl->Hide();
        m_bat_detail->SetLabel(
            "Power Source:  AC Mains (Desktop / No Battery Detected)\n"
            "Battery telemetry is automatically enabled on portable systems.");
        Layout();
        return;
    }

    m_bat_ctrl->Show();
    const int charge_pct = std::clamp(bat.percentage, 0, 100);
    const int health_pct = std::clamp(bat.health_pct, 0, 100);

    m_bat_chart->ClearAll();
    std::array<std::string, 2> cats = {"Charge", "Health"};
    m_bat_chart->SetCategories(cats);

    chartplus::kernel::CategoricalSeriesSpec charge_spec;
    charge_spec.m_name = "Charge";
    charge_spec.m_custom_color = theme::BatteryChargeColor(charge_pct);
    charge_spec.m_values = {static_cast<double>(charge_pct), 0.0};
    (void)m_bat_chart->AddSeries(std::move(charge_spec));

    chartplus::kernel::CategoricalSeriesSpec health_spec;
    health_spec.m_name = "Health";
    health_spec.m_custom_color = theme::BatteryHealthColor(health_pct);
    health_spec.m_values = {0.0, static_cast<double>(health_pct)};
    (void)m_bat_chart->AddSeries(std::move(health_spec));

    m_bat_ctrl->SetLegendItems({{"Charge", theme::BatteryChargeColor(charge_pct)},
                                {"Health", theme::BatteryHealthColor(health_pct)}});
    m_bat_ctrl->RefreshChart();

    wxString text;
    text << wxString::Format("State: %s   |   Charge: %d%%   |   Health: %d%%\n",
                             wxString::FromUTF8(bat.state), bat.percentage, bat.health_pct)
         << wxString::Format("Power Draw: %.2f W   |   Voltage: %.2f V   |   Cycles: %d\n",
                             bat.power_rate_w, bat.voltage_v, bat.cycle_count)
         << wxString::Format("Energy: %.2f / %.2f Wh (Design: %.2f Wh)\n", bat.energy_now_wh,
                             bat.energy_full_wh, bat.energy_design_wh)
         << "Model: " << wxString::FromUTF8(bat.vendor) << " " << wxString::FromUTF8(bat.model)
         << "  |  Time: " << wxString::FromUTF8(bat.time_remaining);
    m_bat_detail->SetLabel(text);
    Layout();
}

}  // namespace sysmon::panels
