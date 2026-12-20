#include "panels/misc_panel.hpp"

#include "utils.hpp"

#include <wx/sizer.h>

#include <algorithm>
#include <string>
#include <vector>

namespace sysmon::panels {

namespace {

constexpr std::size_t kMaxHistory = 60;

}  // namespace

MiscPanel::MiscPanel(wxWindow *parent) : wxPanel(parent, wxID_ANY), m_timer(this) {
    BuildUi();
    ApplyTheme();
    LoadStaticHardware();
    UpdateLiveMetrics();

    Bind(wxEVT_TIMER, [this](wxTimerEvent &) {
        if (IsShownOnScreen()) {
            UpdateLiveMetrics();
        }
    }, m_timer.GetId());
    m_timer.Start(1000);
}

MiscPanel::~MiscPanel() {
    m_timer.Stop();
}

void MiscPanel::BuildUi() {
    auto *root = new wxBoxSizer(wxVERTICAL);

    m_scroll = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                    wxVSCROLL | wxBORDER_NONE);
    m_scroll->SetScrollRate(0, 18);

    auto *content = new wxBoxSizer(wxVERTICAL);
    m_header = new theme::HigPageHeader(
        m_scroll, "Miscellaneous Hardware & Telemetry",
        "Live network throughput, display EDID, storage drives, audio, motherboard, and "
        "per-core CPU/GPU diagnostics");
    content->Add(m_header, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 24);
    content->AddSpacer(16);

    // Row 1 (Tall & Prominent): CPU & GPU Hardware — generous height so all per-core labels show clearly
    auto *cpugpu_card =
        new theme::HigCardPanel(m_scroll, "CPU & GPU Hardware", "Per-core load & graphics adapter");
    m_cards.push_back(cpugpu_card);
    {
        chartplus::kernel::ChartConfig cfg;
        cfg.m_theme_preset = theme::Current().chart_preset;
        cfg.m_show_grid = true;
        cfg.m_show_legend = false;
        cfg.m_x_axis_title = "Core Load (%)";
        chartplus::kernel::BarGraphOptions opts;
        opts.m_show_category_labels = true;
        opts.m_show_value_labels = true;
        opts.m_category_fill_ratio = 0.92;
        opts.m_group_gap_ratio = 0.0;
        m_cores_chart = std::make_shared<chartplus::kernel::ChartBarGraph>(cfg, opts);
    }
    m_cores_ctrl = new wxChartPlusCtrl(cpugpu_card, wxID_ANY, wxDefaultPosition, wxSize(460, 440),
                                       wxCP_DEFAULT_STYLE);
    m_cores_ctrl->SetMinSize(wxSize(340, 420));
    m_cores_ctrl->SetChart(m_cores_chart);
    m_cpugpu_detail = new wxStaticText(cpugpu_card, wxID_ANY, "Inspecting CPU & GPU...");
    m_cpugpu_detail->SetFont(theme::FontBody(10));
    cpugpu_card->Body()->Add(m_cores_ctrl, 1, wxEXPAND | wxBOTTOM, 10);
    cpugpu_card->Body()->Add(m_cpugpu_detail, 0, wxEXPAND);

    content->Add(cpugpu_card, 0, wxEXPAND | wxLEFT | wxRIGHT, 24);
    content->AddSpacer(14);

    // Row 2 (Balanced Charts): Network + Storage Devices
    auto *row2 = new wxBoxSizer(wxHORIZONTAL);

    auto *net_card =
        new theme::HigCardPanel(m_scroll, "Network & Live Throughput", "60-second rolling KB/s");
    m_cards.push_back(net_card);
    {
        chartplus::kernel::ChartConfig cfg;
        cfg.m_theme_preset = theme::Current().chart_preset;
        cfg.m_show_grid = true;
        cfg.m_show_legend = true;
        cfg.m_x_axis_title = "Seconds";
        cfg.m_y_axis_title = "KB/s";
        m_net_chart = std::make_shared<chartplus::kernel::ChartLine>(cfg);

        chartplus::kernel::LineSeriesSpec rx_spec;
        rx_spec.m_name = "Download";
        rx_spec.m_custom_color = theme::kChartNetDown;
        rx_spec.m_mode = chartplus::kernel::LineSeriesMode::AREA_FILLED;
        rx_spec.m_line_width = 2.2;

        chartplus::kernel::LineSeriesSpec tx_spec;
        tx_spec.m_name = "Upload";
        tx_spec.m_custom_color = theme::kChartNetUp;
        tx_spec.m_mode = chartplus::kernel::LineSeriesMode::LINE_ONLY;
        tx_spec.m_line_width = 2.2;

        std::vector<chartplus::ds::DataPoint2D> init_pts = {{0.0, 0.0}, {1.0, 0.0}};
        (void)m_net_chart->AddSeries(std::move(rx_spec), init_pts);
        (void)m_net_chart->AddSeries(std::move(tx_spec), init_pts);
    }
    m_net_ctrl = new wxChartPlusCtrl(net_card, wxID_ANY, wxDefaultPosition, wxSize(280, 220),
                                     wxCP_DEFAULT_STYLE);
    m_net_ctrl->SetMinSize(wxSize(220, 200));
    m_net_ctrl->SetChart(m_net_chart);
    m_net_detail = new wxStaticText(net_card, wxID_ANY, "Probing network interfaces...");
    m_net_detail->SetFont(theme::FontBody(10));
    net_card->Body()->Add(m_net_ctrl, 1, wxEXPAND | wxBOTTOM, 10);
    net_card->Body()->Add(m_net_detail, 0, wxEXPAND);
    row2->Add(net_card, 1, wxEXPAND | wxRIGHT, 14);

    auto *storage_card = new theme::HigCardPanel(
        m_scroll, "Storage Devices", "Used vs. free space across physical drives");
    m_cards.push_back(storage_card);
    {
        chartplus::kernel::ChartConfig cfg;
        cfg.m_title = "Drive Space: Used vs. Free (%)";
        cfg.m_theme_preset = theme::Current().chart_preset;
        cfg.m_show_grid = true;
        cfg.m_show_legend = false;  // Rendered by ResponsiveChartView with exact text metrics
        cfg.m_x_axis_title = "Capacity (%)";
        chartplus::kernel::BarGraphOptions opts;
        opts.m_stack_mode = chartplus::kernel::CategoricalStackMode::STACKED;
        opts.m_category_fill_ratio = 0.78;
        opts.m_show_category_labels = true;
        opts.m_show_value_labels = true;
        m_storage_chart = std::make_shared<chartplus::kernel::ChartBarGraph>(cfg, opts);
    }
    m_storage_ctrl = new ResponsiveChartView(storage_card, wxID_ANY, wxDefaultPosition,
                                             wxSize(280, 230), 1.45, 11.0, 22.0);
    m_storage_ctrl->SetMinSize(wxSize(220, 210));
    m_storage_ctrl->SetChart(m_storage_chart);
    m_storage_detail = new wxStaticText(storage_card, wxID_ANY, "Scanning block devices...");
    m_storage_detail->SetFont(theme::FontBody(11));
    storage_card->Body()->Add(m_storage_ctrl, 1, wxEXPAND | wxBOTTOM, 10);
    storage_card->Body()->Add(m_storage_detail, 0, wxEXPAND);
    row2->Add(storage_card, 1, wxEXPAND);

    content->Add(row2, 0, wxEXPAND | wxLEFT | wxRIGHT, 24);
    content->AddSpacer(14);

    // Row 3 (Compact): Display & EDID + Motherboard & BIOS + Audio Devices
    auto *row3 = new wxBoxSizer(wxHORIZONTAL);

    auto *disp_card = new theme::HigCardPanel(m_scroll, "Display & EDID", "Monitor panel & output");
    m_cards.push_back(disp_card);
    m_display_detail = new wxStaticText(disp_card, wxID_ANY, "Inspecting displays...");
    m_display_detail->SetFont(theme::FontBody(10));
    disp_card->Body()->Add(m_display_detail, 0, wxEXPAND);
    row3->Add(disp_card, 1, wxEXPAND | wxRIGHT, 14);

    auto *mobo_card =
        new theme::HigCardPanel(m_scroll, "Motherboard & BIOS", "DMI firmware & board identity");
    m_cards.push_back(mobo_card);
    m_mobo_detail = new wxStaticText(mobo_card, wxID_ANY, "Reading DMI tables...");
    m_mobo_detail->SetFont(theme::FontBody(10));
    mobo_card->Body()->Add(m_mobo_detail, 0, wxEXPAND);
    row3->Add(mobo_card, 1, wxEXPAND | wxRIGHT, 14);

    auto *audio_card =
        new theme::HigCardPanel(m_scroll, "Audio Devices (ALSA)", "Playback & capture hardware");
    m_cards.push_back(audio_card);
    m_audio_detail = new wxStaticText(audio_card, wxID_ANY, "Querying ALSA...");
    m_audio_detail->SetFont(theme::FontBody(10));
    audio_card->Body()->Add(m_audio_detail, 0, wxEXPAND);
    row3->Add(audio_card, 1, wxEXPAND);

    content->Add(row3, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 24);

    m_scroll->SetSizer(content);
    root->Add(m_scroll, 1, wxEXPAND);
    SetSizer(root);
}

void MiscPanel::ApplyTheme() {
    const auto &p = theme::Current();
    SetBackgroundColour(p.canvas_bg);
    if (m_scroll) m_scroll->SetBackgroundColour(p.canvas_bg);
    if (m_header) m_header->ApplyTheme();
    for (auto *card : m_cards) {
        if (card) card->ApplyTheme();
    }

    if (m_net_detail) m_net_detail->SetForegroundColour(p.text_secondary);
    if (m_display_detail) m_display_detail->SetForegroundColour(p.text_primary);
    if (m_storage_detail) m_storage_detail->SetForegroundColour(p.text_secondary);
    if (m_audio_detail) m_audio_detail->SetForegroundColour(p.text_secondary);
    if (m_mobo_detail) m_mobo_detail->SetForegroundColour(p.text_primary);
    if (m_cpugpu_detail) m_cpugpu_detail->SetForegroundColour(p.text_secondary);

    auto update_chart_theme = [&](auto &chart, auto *ctrl) {
        if (!chart || !ctrl) return;
        auto cfg = chart->GetConfig();
        cfg.m_theme_preset = p.chart_preset;
        chart->SetConfig(cfg);
        ctrl->RefreshChart();
    };
    update_chart_theme(m_net_chart, m_net_ctrl);
    update_chart_theme(m_storage_chart, m_storage_ctrl);
    update_chart_theme(m_cores_chart, m_cores_ctrl);
    if (!m_cached_drives.empty()) {
        RebuildStorageChart();
    }

    Refresh(true);
}

void MiscPanel::RefreshNow() {
    LoadStaticHardware();
    UpdateLiveMetrics();
}

void MiscPanel::LoadStaticHardware() {
    // Display
    const auto disp = telemetry::ReadDisplaySnapshot();
    wxString disp_txt;
    disp_txt << "Desktop Env:   " << wxString::FromUTF8(disp.desktop_env) << "\n"
             << wxString::Format("Displays:      %u\n", disp.display_count)
             << "Resolution:    " << wxString::FromUTF8(disp.resolution) << "\n"
             << "Screen Size:   " << wxString::FromUTF8(disp.screen_size_inches) << "\n"
             << "Refresh Rate:  " << wxString::FromUTF8(disp.refresh_rate_hz) << "\n"
             << "Color Depth:   "
             << (disp.color_depth ? wxString::Format("%d-bit", *disp.color_depth) : wxString("N/A"))
             << "\n"
             << "Brightness:    "
             << (disp.brightness_pct ? wxString::Format("%d%%", *disp.brightness_pct)
                                     : wxString("N/A"))
             << "\n"
             << "Panel:         " << wxString::FromUTF8(disp.manufacturer) << " "
             << wxString::FromUTF8(disp.model);
    m_display_detail->SetLabel(disp_txt);

    // Storage
    m_cached_drives = telemetry::ReadStorageDevices();
    RebuildStorageChart();

    // Audio
    const auto audio = telemetry::ReadAudioDevices();
    wxString audio_txt;
    std::size_t shown = 0;
    for (const auto &a : audio) {
        if (shown >= 8) {
            audio_txt << wxString::Format("... and %zu more devices", audio.size() - shown);
            break;
        }
        audio_txt << (a.is_playback ? "[OUT] " : "[IN]  ") << wxString::FromUTF8(a.name);
        if (a.sample_rate > 0) {
            audio_txt << wxString::Format("  (%u ch, %u Hz, %s)", a.channels, a.sample_rate,
                                          wxString::FromUTF8(a.sample_format));
        }
        audio_txt << "\n";
        ++shown;
    }
    if (audio_txt.IsEmpty()) {
        audio_txt = "No ALSA hardware devices detected.";
    }
    m_audio_detail->SetLabel(audio_txt);

    // Motherboard
    const auto mobo = telemetry::ReadMotherboardSnapshot();
    wxString mobo_txt;
    mobo_txt << "Vendor:        " << wxString::FromUTF8(mobo.vendor) << "\n"
             << "Model:         " << wxString::FromUTF8(mobo.model) << "\n"
             << "Revision:      " << wxString::FromUTF8(mobo.version) << "\n"
             << "BIOS Version:  " << wxString::FromUTF8(mobo.bios_version) << "\n"
             << "BIOS Date:     " << wxString::FromUTF8(mobo.bios_date);
    m_mobo_detail->SetLabel(mobo_txt);

    // CPU & GPU static summary
    const auto cpu = m_cpu_sampler.Sample();
    const auto gpu = telemetry::ReadGpuSnapshot();
    wxString cg_txt;
    cg_txt << "CPU:    " << wxString::FromUTF8(cpu.model_name) << "\n"
           << "Arch:   " << wxString::FromUTF8(cpu.architecture) << "  ("
           << wxString::FromUTF8(cpu.vendor_id) << ")\n"
           << "GPU:    " << wxString::FromUTF8(gpu.vendor) << " " << wxString::FromUTF8(gpu.name)
           << "\n"
           << "Driver: " << wxString::FromUTF8(gpu.driver)
           << "   |   VRAM: " << wxString::FromUTF8(gpu.vram);
    m_cpugpu_detail->SetLabel(cg_txt);
}

void MiscPanel::RebuildStorageChart() {
    m_storage_chart->ClearAll();
    std::vector<std::string> cats;
    std::vector<double> used_vals;
    std::vector<double> free_vals;
    wxString storage_txt;
    for (const auto &d : m_cached_drives) {
        const double used_p = std::clamp(d.used_pct, 0.0, 100.0);
        const double free_p = std::max(0.0, 100.0 - used_p);
        cats.push_back(d.name + " (" + utils::FormatBytes(d.total_bytes).ToStdString() + ")");
        used_vals.push_back(used_p);
        free_vals.push_back(free_p);
        storage_txt << wxString::FromUTF8(d.dev_path) << "  (" << wxString::FromUTF8(d.device_type)
                    << " / " << wxString::FromUTF8(d.transport) << ")  -  "
                    << wxString::FromUTF8(d.model) << "\n"
                    << "    Total: " << utils::FormatBytes(d.total_bytes)
                    << "  |  Used: " << utils::FormatBytes(d.used_bytes)
                    << wxString::Format(" (%.1f%%)", used_p)
                    << "  |  Free: " << utils::FormatBytes(d.free_bytes);
        if (!d.mount_points.empty()) {
            storage_txt << "  |  Mounts: ";
            for (std::size_t i = 0; i < d.mount_points.size(); ++i) {
                if (i > 0) storage_txt << ", ";
                storage_txt << wxString::FromUTF8(d.mount_points[i]);
            }
        }
        storage_txt << "\n";
    }
    if (cats.empty()) {
        cats.push_back("root");
        used_vals.push_back(0.0);
        free_vals.push_back(100.0);
        storage_txt = "No physical block devices reported.";
    }
    m_storage_chart->SetCategories(cats);
    chartplus::kernel::CategoricalSeriesSpec used_spec;
    used_spec.m_name = "Used %";
    used_spec.m_custom_color = theme::kChartStorage;
    used_spec.m_values = std::move(used_vals);
    (void)m_storage_chart->AddSeries(std::move(used_spec));

    chartplus::kernel::CategoricalSeriesSpec free_spec;
    free_spec.m_name = "Free %";
    free_spec.m_custom_color = theme::Current().chart_track;
    free_spec.m_values = std::move(free_vals);
    (void)m_storage_chart->AddSeries(std::move(free_spec));
    m_storage_ctrl->SetLegendItems(
        {{"Used %", theme::kChartStorage}, {"Free %", theme::Current().chart_track}});
    m_storage_ctrl->RefreshChart();
    m_storage_detail->SetLabel(storage_txt);
}

void MiscPanel::UpdateLiveMetrics() {
    // 1. Network
    const auto net = m_net_sampler.Sample();
    m_rx_history.push_back(net.download_kbps);
    m_tx_history.push_back(net.upload_kbps);
    if (m_rx_history.size() > kMaxHistory) m_rx_history.pop_front();
    if (m_tx_history.size() > kMaxHistory) m_tx_history.pop_front();

    std::vector<chartplus::ds::DataPoint2D> rx_pts;
    std::vector<chartplus::ds::DataPoint2D> tx_pts;
    rx_pts.reserve(m_rx_history.size() + 1);
    tx_pts.reserve(m_tx_history.size() + 1);
    for (std::size_t i = 0; i < m_rx_history.size(); ++i) {
        rx_pts.push_back({static_cast<double>(i), m_rx_history[i]});
        tx_pts.push_back({static_cast<double>(i), m_tx_history[i]});
    }
    if (rx_pts.size() == 1) {
        rx_pts.push_back({1.0, rx_pts[0].m_y});
        tx_pts.push_back({1.0, tx_pts[0].m_y});
    }
    (void)m_net_chart->UpdateSeriesData(0, rx_pts);
    (void)m_net_chart->UpdateSeriesData(1, tx_pts);
    m_net_ctrl->RefreshChart();

    wxString net_txt;
    net_txt << "Interface: " << wxString::FromUTF8(net.interface_name)
            << (net.online ? "  [Online]" : "  [Offline]") << "\n"
            << "IP: " << wxString::FromUTF8(net.ip_address)
            << "   |   MAC: " << wxString::FromUTF8(net.mac_address)
            << "   |   GW: " << wxString::FromUTF8(net.gateway) << "\n"
            << "Down: " << utils::FormatRateKB(net.download_kbps)
            << "   |   Up: " << utils::FormatRateKB(net.upload_kbps);
    m_net_detail->SetLabel(net_txt);

    // 2. Per-core CPU utilization
    const auto cpu = m_cpu_sampler.Sample();
    if (!cpu.per_core_pct.empty()) {
        const std::size_t max_cores = std::min<std::size_t>(cpu.per_core_pct.size(), 16);
        std::vector<double> vals(cpu.per_core_pct.begin(),
                                 cpu.per_core_pct.begin() + static_cast<std::ptrdiff_t>(max_cores));
        if (!m_cores_initialized) {
            const int target_h = std::max(340, static_cast<int>(max_cores) * 28 + 84);
            m_cores_ctrl->SetMinSize(wxSize(340, target_h));
            std::vector<std::string> cats;
            cats.reserve(max_cores);
            for (std::size_t i = 0; i < max_cores; ++i) {
                cats.push_back("Core " + std::to_string(i));
            }
            m_cores_chart->SetCategories(cats);
            chartplus::kernel::CategoricalSeriesSpec spec;
            spec.m_name = "Core %";
            spec.m_custom_color = theme::kChartCores;
            spec.m_values = vals;
            (void)m_cores_chart->AddSeries(std::move(spec));
            m_cores_initialized = true;
            if (m_scroll) {
                m_scroll->FitInside();
            }
            Layout();
        } else {
            (void)m_cores_chart->UpdateSeriesValues(0, vals);
        }
        m_cores_ctrl->RefreshChart();
    }
}

}  // namespace sysmon::panels
