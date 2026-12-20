#pragma once

#include "telemetry.hpp"
#include "theme.hpp"

#include <wx/hyperlink.h>
#include <wx/listctrl.h>
#include <wx/panel.h>
#include <wx/srchctrl.h>
#include <wx/stattext.h>

#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace sysmon::panels {

class VirtualAppsListCtrl;

class AppsPanel final : public wxPanel {
public:
    explicit AppsPanel(wxWindow *parent);
    ~AppsPanel() override;

    void RefreshNow();
    void ApplyTheme();
    void FocusSearch();

private:
    struct AppSearchIndex {
        std::string name_low;
        std::string version_low;
        std::string arch_low;
        std::string reason_low;
        std::string license_low;
        std::string depends_low;
        std::string url_low;
        std::string desc_low;
    };

    void BuildUi();
    void RebuildFilteredView();
    void SortFilteredIndices();
    void UpdateInspector(long row_idx);
    void ShowSelectedDetails();

    void OnColumnClick(wxListEvent &evt);
    void OnItemSelected(wxListEvent &evt);
    void OnItemActivated(wxListEvent &evt);
    void OnListLeftUp(wxMouseEvent &evt);
    void OnContextMenu(wxContextMenuEvent &evt);
    void OnCharHook(wxKeyEvent &evt);

    friend class VirtualAppsListCtrl;

    theme::HigPageHeader *m_header{nullptr};
    theme::HigCardPanel *m_card{nullptr};
    theme::HigCardPanel *m_inspector_card{nullptr};
    wxSearchCtrl *m_search{nullptr};
    wxStaticText *m_summary{nullptr};
    VirtualAppsListCtrl *m_list{nullptr};

    wxStaticText *m_insp_meta{nullptr};
    wxHyperlinkCtrl *m_insp_url{nullptr};

    std::vector<telemetry::InstalledAppInfo> m_all_apps;
    std::vector<AppSearchIndex> m_search_index;
    std::vector<std::size_t> m_filtered_indices;
    wxString m_manager_name{"detecting..."};
    int m_sort_col{0};
    bool m_sort_asc{true};

    std::atomic<bool> m_loading{false};
    std::shared_ptr<std::atomic<bool>> m_alive;
    std::jthread m_worker;
};

}  // namespace sysmon::panels
