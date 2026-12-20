#pragma once

#include "telemetry.hpp"
#include "theme.hpp"

#include <wx/checkbox.h>
#include <wx/imaglist.h>
#include <wx/listctrl.h>
#include <wx/panel.h>
#include <wx/srchctrl.h>
#include <wx/stattext.h>
#include <wx/timer.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace sysmon::panels {

class VirtualProcessListCtrl;

class ProcessesPanel final : public wxPanel {
public:
    explicit ProcessesPanel(wxWindow *parent);
    ~ProcessesPanel() override;

    void RefreshNow();
    void ApplyTheme();
    void FocusSearch();

private:
    struct ProcessSearchIndex {
        std::string name_low;
        std::string user_low;
        std::string cmd_low;
        std::string pid_str;
    };

    void BuildUi();
    void IndexDesktopEntries();
    void IndexSystemIcons();
    std::string ResolveProcessIconPath(const wxString &proc_name, const wxString &command) const;
    int ResolveProcessIcon(const wxString &proc_name, const wxString &command);
    wxBitmap ResolveProcessDialogLogo(const wxString &proc_name, const wxString &command) const;
    void RebuildFilteredView();
    void SortFilteredIndices();
    void SendSignalToSelected(int sig, const wxString &action_label);
    void ShowSelectedDetails();
    void ExportCsv();

    void OnColumnClick(wxListEvent &evt);
    void OnContextMenu(wxContextMenuEvent &evt);
    void OnItemActivated(wxListEvent &evt);
    void OnCharHook(wxKeyEvent &evt);

    friend class VirtualProcessListCtrl;

    theme::HigPageHeader *m_header{nullptr};
    theme::HigCardPanel *m_card{nullptr};
    wxSearchCtrl *m_search{nullptr};
    wxCheckBox *m_auto_refresh{nullptr};
    wxStaticText *m_summary{nullptr};
    VirtualProcessListCtrl *m_list{nullptr};
    wxImageList *m_icons{nullptr};
    wxTimer m_timer;
    wxTimer m_warmup_timer;

    telemetry::ProcessSampler m_sampler;
    std::atomic<bool> m_sampling{false};
    std::shared_ptr<std::atomic<bool>> m_alive;
    std::jthread m_sample_worker;

    double m_sys_cpu_pct{0.0};
    std::uint64_t m_mem_total_bytes{0};
    std::uint64_t m_mem_used_bytes{0};
    double m_mem_used_pct{0.0};

    // .desktop icon lookup cache: lowercase binary/app key -> icon name/path
    std::unordered_map<std::string, std::string> m_desktop_icon_map;
    // System icon file index: lowercase icon stem -> best file path (.png/.svg/.xpm)
    std::unordered_map<std::string, std::string> m_system_icon_files;
    // Resolved image list index cache: lowercase proc+cmd key -> wxImageList index
    std::unordered_map<std::string, int> m_icon_idx_cache;

    std::vector<telemetry::ProcessInfo> m_all_procs;
    std::vector<ProcessSearchIndex> m_search_index;
    std::vector<std::size_t> m_filtered_indices;
    int m_sort_col{3};  // Default: CPU %
    bool m_sort_asc{false};
};

}  // namespace sysmon::panels
